/* SPDX-License-Identifier: MIT */
#define DT_DRV_COMPAT zmk_behavior_encoder_direct_scroll
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)
#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zephyr/sys/util.h>
#include <zephyr/input/input.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <dt-bindings/zmk/pointing.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/event_manager.h>
#include "encoder_direct_math.h"

struct cfg { int units; };
struct data {
    struct k_mutex lock;
    int64_t sample_angle;
    int64_t remainder;
    int axis;
    int direction;
};

/* Accept is called for inactive layers too; only TRIGGER emits input. */
static int accept(struct zmk_behavior_binding *binding,
                  struct zmk_behavior_binding_event event,
                  const struct zmk_sensor_config *sensor_config,
                  size_t channel_data_size,
                  const struct zmk_sensor_channel_data *channel_data) {
    struct data *d = zmk_behavior_get_binding(binding->behavior_dev)->data;
    ARG_UNUSED(event);
    ARG_UNUSED(sensor_config);
    d->sample_angle = channel_data_size ?
        (int64_t)channel_data[0].value.val1 * 1000000 + channel_data[0].value.val2 : 0;
    return 0;
}

static int process(struct zmk_behavior_binding *binding,
                   struct zmk_behavior_binding_event event,
                   enum behavior_sensor_binding_process_mode mode) {
    ARG_UNUSED(event);
    if (mode != BEHAVIOR_SENSOR_BINDING_PROCESS_MODE_TRIGGER) return ZMK_BEHAVIOR_TRANSPARENT;
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    struct data *d = dev->data;
    const struct cfg *c = dev->config;
    int64_t angle = d->sample_angle;
    if (!angle) return ZMK_BEHAVIOR_OPAQUE;

    uint32_t param = angle > 0 ? binding->param1 : binding->param2;
    int x = MOVE_X_DECODE(param), y = MOVE_Y_DECODE(param);
    if (!x && !y) return ZMK_BEHAVIOR_OPAQUE;
    int axis = x ? INPUT_REL_HWHEEL : INPUT_REL_WHEEL;
    int direction = (x ? x : y) > 0 ? 1 : -1;
    int64_t magnitude = angle < 0 ? -angle : angle;
    magnitude = MIN(magnitude, ENCODER_TURN_UDEG);

    k_mutex_lock(&d->lock, K_FOREVER);
    if (d->axis != axis || d->direction != direction) {
        /* Do not carry partial movement across axes or direction changes. */
        d->remainder = 0;
    }
    d->axis = axis;
    d->direction = direction;
    int32_t whole = encoder_direct_accumulate(&d->remainder, direction * magnitude, c->units);
    if (whole) {
        /* Drop rather than replay a report if the input queue is full.
         * There is no work item, timer, or artificial post-stop motion. */
        (void)input_report_rel(dev, axis, whole, true, K_NO_WAIT);
    }
    k_mutex_unlock(&d->lock);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int init(const struct device *dev) {
    struct data *d = dev->data;
    k_mutex_init(&d->lock);
    return 0;
}
static const struct behavior_driver_api api = {
    .sensor_binding_accept_data = accept,
    .sensor_binding_process = process,
};

#define INST(n) \
    BUILD_ASSERT(DT_INST_PROP(n, scroll_units_per_turn) > 0 && DT_INST_PROP(n, scroll_units_per_turn) <= 120); \
    static const struct cfg config_##n = { .units = DT_INST_PROP(n, scroll_units_per_turn) }; \
    static struct data data_##n; \
    BEHAVIOR_DT_INST_DEFINE(n, init, NULL, &data_##n, &config_##n, POST_KERNEL, \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);

DT_INST_FOREACH_STATUS_OKAY(INST)

/* Keep the fractional remainder only while the effective scroll axis stays
 * unchanged. Existing layer IDs 0/1 are vertical, 2 horizontal, 3/4
 * media controls; layers 5/6 fall through (no sensor bindings). */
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
    if (d->axis != axis) {
        d->remainder = 0;
        d->direction = 0;
        d->axis = 0;
    }
    k_mutex_unlock(&d->lock);
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(encoder_direct_layer, layer_changed);
ZMK_SUBSCRIPTION(encoder_direct_layer, zmk_layer_state_changed);
#else
/* Peripheral only forwards the sensor data. */
static const struct behavior_driver_api api = {0};
#define INST(n) BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL, \
                                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);
DT_INST_FOREACH_STATUS_OKAY(INST)
#endif
#endif
