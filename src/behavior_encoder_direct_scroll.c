/* SPDX-License-Identifier: MIT */
#define DT_DRV_COMPAT zmk_behavior_encoder_direct_scroll

#include <drivers/behavior.h>
#include <zephyr/input/input.h>
#include <dt-bindings/zmk/pointing.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>
#include "encoder_direct_math.h"

/* The macOS input listener consumes 120 fine wheel units per detent. */
#define REL_WHEEL_HI_RES 0x0b
#define REL_HWHEEL_HI_RES 0x0c

static int64_t sample_angle;
static int64_t remainder[2];

/* At 24 encoder steps per turn, two steps distinguish a reversal from
 * an isolated opposite edge. A pause starts a fresh gesture. */
#define REVERSAL_ANGLE (2 * ENCODER_TURN_UDEG / DT_PROP(DT_NODELABEL(left_encoder), steps))
#define NEW_GESTURE_MS 250
#define BOUNCE_RETURN_MS 5

static int64_t filter_reversal(int64_t angle, int64_t now, uint8_t layer) {
    static int direction;
    static int64_t pending, last_time;
    static uint8_t last_layer;
    if (!angle) {
        return 0;
    }

    const int sign = angle > 0 ? 1 : -1;
    if (!direction || layer != last_layer || now - last_time >= NEW_GESTURE_MS) {
        direction = sign;
        pending = 0;
    }
    const int64_t elapsed = now - last_time;
    last_time = now;
    last_layer = layer;
    if (direction == sign) {
        /* An immediate retrace of a pending edge adds no physical travel. */
        if (pending && elapsed <= BOUNCE_RETURN_MS) {
            const int64_t net = pending + angle;
            if ((sign > 0 && net < 0) || (sign < 0 && net > 0)) {
                pending = net;
                return 0;
            }
            angle = net;
        }
        pending = 0;
        return angle;
    }

    pending += angle;
    if (pending > -REVERSAL_ANGLE && pending < REVERSAL_ANGLE) {
        return 0;
    }
    direction = sign;
    angle = pending;
    pending = 0;
    return angle;
}

static int accept(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event,
                  const struct zmk_sensor_config *config, size_t count,
                  const struct zmk_sensor_channel_data *channels) {
    sample_angle = count ? (int64_t)channels[0].value.val1 * 1000000 + channels[0].value.val2 : 0;
    return 0;
}

static int process(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event,
                   enum behavior_sensor_binding_process_mode mode) {
    if (mode != BEHAVIOR_SENSOR_BINDING_PROCESS_MODE_TRIGGER) {
        return ZMK_BEHAVIOR_TRANSPARENT;
    }
    /* Stock rotate bindings fall through between whole media-key triggers. */
    const uint8_t media_layers[] = {
        DT_NODE_CHILD_IDX(DT_NODELABEL(encoder_volume_layer)),
        DT_NODE_CHILD_IDX(DT_NODELABEL(encoder_brightness_layer)),
    };
    for (size_t i = 0; i < ARRAY_SIZE(media_layers); ++i) {
        if (media_layers[i] > event.layer &&
            zmk_keymap_layer_active(media_layers[i])) {
            return ZMK_BEHAVIOR_OPAQUE;
        }
    }
    const int64_t angle = filter_reversal(sample_angle, event.timestamp, event.layer);
    const uint32_t param = angle > 0 ? binding->param1 : binding->param2;
    const bool horizontal = MOVE_X_DECODE(param) != 0;
    const int direction = horizontal ? MOVE_X_DECODE(param) : MOVE_Y_DECODE(param);
    const int64_t magnitude = angle < 0 ? -angle : angle;
    if (direction && magnitude) {
        const int units = encoder_direct_accumulate(&remainder[horizontal],
            direction > 0 ? magnitude : -magnitude, CONFIG_LINEA40_ENCODER_DETENTS_PER_TURN * 120);
        if (units) {
            input_report_rel(zmk_behavior_get_binding(binding->behavior_dev),
                             horizontal ? REL_HWHEEL_HI_RES : REL_WHEEL_HI_RES, units, true, K_FOREVER);
        }
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api api = {
    .sensor_binding_accept_data = accept,
    .sensor_binding_process = process,
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);
