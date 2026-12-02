/*
 * SPDX-License-Identifier: MIT
 * Algorithm reference: mjmjm0101/zmk-input-processor-scroll-inertia,
 * MIT, src/scroll_inertia_math.h (EMA, multiplicative decay,
 * Coulomb friction, fractional accumulation). Independent 1D implementation
 * using angle/time samples and the standard ZMK input listener.
 */
#define DT_DRV_COMPAT zmk_behavior_encoder_inertia_scroll
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)
#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <stdint.h>
#include <zephyr/sys/util.h>
#include <zephyr/input/input.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <dt-bindings/zmk/pointing.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/event_manager.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define Q 65536LL
#define TURN_UDEG 360000000LL
#define EMA_MS 65
#define SESSION_GAP_MS 250

enum phase { IDLE, TRACKING, COASTING };
struct cfg {
    int units, rpm, min_events, tick, decay, friction, stop, span, limit;
};
struct data {
    const struct device *dev;
    struct k_mutex lock;
    struct k_work_delayable work;
    int64_t sample_angle;
    int64_t last_event, speed_time, speed_angle, coast_start, last_tick;
    int64_t velocity, remainder;
    int mean_dt, count, axis, dir;
    enum phase phase;
};

static int64_t magnitude(int64_t x) { return x < 0 ? -x : x; }

static void reset_tracking(struct data *d, bool clear_fraction) {
    d->phase = IDLE;
    d->velocity = 0;
    d->count = 0;
    d->mean_dt = 0;
    d->speed_angle = 0;
    d->last_event = 0;
    d->speed_time = 0;
    if (clear_fraction) {
        d->remainder = 0;
        d->axis = 0;
        d->dir = 0;
    }
}

static int release_ms(const struct data *d) {
    return CLAMP(d->mean_dt ? d->mean_dt * 3 / 2 : 100, 35, 180);
}

/* Input reports are routed by ZMK; no direct mutation of shared HID state.
 * Keep unsent units on queue-full, but never block the system workqueue. */
static void emit(struct data *d) {
    int64_t whole = d->remainder / Q;
    if (!whole || !d->axis) return;
    int32_t out = (int32_t)CLAMP(whole, -8, 8);
    if (!input_report_rel(d->dev, d->axis, out, true, K_NO_WAIT)) {
        d->remainder -= (int64_t)out * Q;
    }
}

static void tick(struct k_work *work) {
    struct data *d = CONTAINER_OF(k_work_delayable_from_work(work), struct data, work);
    const struct cfg *c = d->dev->config;
    k_mutex_lock(&d->lock, K_FOREVER);
    int64_t now = k_uptime_get();
    if (d->phase == TRACKING) {
        int64_t age = now - d->last_event;
        if (age < release_ms(d)) {
            k_work_reschedule(&d->work, K_MSEC(release_ms(d) - age));
            goto out;
        }
        emit(d);
        int64_t threshold = (int64_t)c->units * c->rpm * Q / 60;
        if (d->count < c->min_events || d->velocity < threshold ||
            d->velocity <= (int64_t)c->stop * Q) {
            /* Retain direct-input fractions across slow isolated movements. */
            reset_tracking(d, false);
            goto out;
        }
        d->phase = COASTING;
        d->coast_start = now;
        d->last_tick = now;
        k_work_reschedule(&d->work, K_MSEC(c->tick));
        goto out;
    }
    if (d->phase == COASTING) {
        if (now - d->coast_start >= c->span || now - d->last_tick > 4 * c->tick) {
            reset_tracking(d, true);
            goto out;
        }
        /* Fixed-point velocity is in wheel units/second. The decay
         * and constant friction are defined per configured tick. */
        int64_t old = d->velocity;
        int64_t next = MAX(0LL, old * c->decay / 1000 - (int64_t)c->friction * Q / 1000);
        d->velocity = next;
        d->last_tick = now;
        if (next < (int64_t)c->stop * Q) {
            reset_tracking(d, true);
            goto out;
        }
        d->remainder += d->dir * (old + next) * c->tick / 2000;
        emit(d);
        k_work_reschedule(&d->work, K_MSEC(c->tick));
    }
out:
    k_mutex_unlock(&d->lock);
}

/* ZMK calls accept and process consecutively for EACH layer, including
 * inactive ones. Only the TRIGGER pass is allowed to affect scroll state. */
static int accept(struct zmk_behavior_binding *binding,
                  struct zmk_behavior_binding_event event,
                  const struct zmk_sensor_config *sensor_config,
                  size_t channel_data_size,
                  const struct zmk_sensor_channel_data *channel_data) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    struct data *d = dev->data;
    ARG_UNUSED(event);
    ARG_UNUSED(sensor_config);
    if (!channel_data_size) {
        d->sample_angle = 0;
        return 0;
    }
    d->sample_angle = (int64_t)channel_data[0].value.val1 * 1000000 +
                      channel_data[0].value.val2;
    return 0;
}

static int process(struct zmk_behavior_binding *binding,
                   struct zmk_behavior_binding_event event,
                   enum behavior_sensor_binding_process_mode mode) {
    if (mode != BEHAVIOR_SENSOR_BINDING_PROCESS_MODE_TRIGGER) {
        return ZMK_BEHAVIOR_TRANSPARENT;
    }
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    struct data *d = dev->data;
    const struct cfg *c = dev->config;
    int64_t angle = d->sample_angle;
    if (!angle) return ZMK_BEHAVIOR_OPAQUE;

    uint32_t param = angle > 0 ? binding->param1 : binding->param2;
    int x = MOVE_X_DECODE(param), y = MOVE_Y_DECODE(param);
    int axis = x ? INPUT_REL_HWHEEL : INPUT_REL_WHEEL;
    int direction = (x ? x : y) > 0 ? 1 : -1;
    if (!x && !y) return ZMK_BEHAVIOR_OPAQUE;
    int64_t now = k_uptime_get();
    int64_t ts = event.timestamp;
    int64_t a = MIN(magnitude(angle), TURN_UDEG);
    k_mutex_lock(&d->lock, K_FOREVER);
    bool changed = d->axis != axis || d->dir != direction;
    if (changed || d->phase == COASTING) {
        reset_tracking(d, true);
    } else if (d->phase == TRACKING && now - d->last_event > SESSION_GAP_MS) {
        reset_tracking(d, false);
    }
    d->axis = axis;
    d->dir = direction;
    if (d->phase == IDLE) {
        d->phase = TRACKING;
        d->count = 1;
        d->speed_time = ts;
        d->speed_angle = 0;
    } else {
        d->count = MIN(d->count + 1, 1000);
        d->speed_angle = MIN(d->speed_angle + a, TURN_UDEG);
        int64_t dt = ts - d->speed_time;
        /* BLE can deliver several events at the same central timestamp.
         * Aggregate until a real elapsed interval is available. */
        if (dt >= 8) {
            int64_t instant = d->speed_angle * c->units * Q * 1000 / TURN_UDEG / dt;
            instant = MIN(instant, (int64_t)c->limit * Q);
            d->velocity = d->mean_dt ?
                (instant * dt + d->velocity * EMA_MS) / (dt + EMA_MS) : instant;
            d->mean_dt = d->mean_dt ? (d->mean_dt + (int)dt) / 2 : (int)dt;
            d->speed_time = ts;
            d->speed_angle = 0;
        }
    }
    d->last_event = now;
    d->remainder += direction * a * c->units * Q / TURN_UDEG;
    /* Cap backlog rather than replay stale scrolling after input congestion. */
    d->remainder = CLAMP(d->remainder, -16 * Q, 16 * Q);
    emit(d);
    k_work_reschedule(&d->work, K_MSEC(release_ms(d)));
    LOG_DBG("encoder angle=%lld t=%lld speed_q=%lld count=%d",
            (long long)angle, (long long)ts, (long long)d->velocity, d->count);
    k_mutex_unlock(&d->lock);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int init(const struct device *dev) {
    struct data *d = dev->data;
    d->dev = dev;
    k_mutex_init(&d->lock);
    k_work_init_delayable(&d->work, tick);
    return 0;
}

static const struct behavior_driver_api api = {
    .sensor_binding_accept_data = accept,
    .sensor_binding_process = process,
};

/* One encoder instance in LiNEA40. Guard configuration at build time. */
#define INST(n) \
    BUILD_ASSERT(DT_INST_PROP(n, tick_ms) >= 4 && DT_INST_PROP(n, tick_ms) <= 32); \
    BUILD_ASSERT(DT_INST_PROP(n, decay_permille) > 0 && DT_INST_PROP(n, decay_permille) < 1000); \
    BUILD_ASSERT(DT_INST_PROP(n, scroll_units_per_turn) > 0 && DT_INST_PROP(n, scroll_units_per_turn) <= 120); \
    BUILD_ASSERT(DT_INST_PROP(n, max_units_per_second) > 0 && DT_INST_PROP(n, max_units_per_second) <= 1000); \
    BUILD_ASSERT(DT_INST_PROP(n, min_events) >= 2 && DT_INST_PROP(n, min_events) <= 100); \
    BUILD_ASSERT(DT_INST_PROP(n, start_rpm) > 0 && DT_INST_PROP(n, start_rpm) <= 1000); \
    BUILD_ASSERT(DT_INST_PROP(n, friction_milli) >= 0 && DT_INST_PROP(n, friction_milli) <= 10000); \
    BUILD_ASSERT(DT_INST_PROP(n, max_coast_ms) > 0 && DT_INST_PROP(n, max_coast_ms) <= 5000); \
    BUILD_ASSERT(DT_INST_PROP(n, stop_units_per_second) > 0 && DT_INST_PROP(n, stop_units_per_second) < DT_INST_PROP(n, max_units_per_second)); \
    static const struct cfg config_##n = { \
        .units = DT_INST_PROP(n, scroll_units_per_turn), .rpm = DT_INST_PROP(n, start_rpm), \
        .min_events = DT_INST_PROP(n, min_events), .tick = DT_INST_PROP(n, tick_ms), \
        .decay = DT_INST_PROP(n, decay_permille), .friction = DT_INST_PROP(n, friction_milli), \
        .stop = DT_INST_PROP(n, stop_units_per_second), .span = DT_INST_PROP(n, max_coast_ms), \
        .limit = DT_INST_PROP(n, max_units_per_second), \
    }; \
    static struct data data_##n; \
    BEHAVIOR_DT_INST_DEFINE(n, init, NULL, &data_##n, &config_##n, POST_KERNEL, \
                           CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);

DT_INST_FOREACH_STATUS_OKAY(INST)

/* Layer IDs 0/1 share vertical scrolling; 2 is horizontal, 3/4 are
 * non-scroll controls. Layers 5/6 have no sensor binding and fall through. */
static int active_axis(void) {
    for (int i = zmk_keymap_highest_layer_active(); i >= 0; --i) {
        int id = zmk_keymap_layer_index_to_id(i);
        if (id < 0 || id > 4 || !zmk_keymap_layer_active(id)) continue;
        if (id <= 1) return INPUT_REL_WHEEL;
        if (id == 2) return INPUT_REL_HWHEEL;
        return 0;
    }
    return 0;
}
static int layer_changed(const zmk_event_t *eh) {
    ARG_UNUSED(eh);
    struct data *d = &data_0;
    int axis = active_axis();
    k_mutex_lock(&d->lock, K_FOREVER);
    if (d->axis && d->axis != axis) {
        reset_tracking(d, true);
        k_work_cancel_delayable(&d->work);
    }
    k_mutex_unlock(&d->lock);
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(encoder_inertia_layer, layer_changed);
ZMK_SUBSCRIPTION(encoder_inertia_layer, zmk_layer_state_changed);

#else
/* Peripheral only forwards EC11 sensor data. A device stub satisfies
 * Devicetree references without linking central-only keymap/HID APIs. */
static const struct behavior_driver_api api = {0};
#define INST(n) BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL, \
                                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);
DT_INST_FOREACH_STATUS_OKAY(INST)
#endif
#endif
