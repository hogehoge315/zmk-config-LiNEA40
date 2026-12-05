/* SPDX-License-Identifier: MIT */
#define DT_DRV_COMPAT zmk_behavior_encoder_direct_scroll

#include <drivers/behavior.h>
#include <zephyr/input/input.h>
#include <dt-bindings/zmk/pointing.h>
#include <zmk/behavior.h>
#include "encoder_direct_math.h"

/* The macOS input listener consumes 120 fine wheel units per detent. */
#define REL_WHEEL_HI_RES 0x0b
#define REL_HWHEEL_HI_RES 0x0c

static int64_t sample_angle;
static int64_t remainder[2];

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
    const uint32_t param = sample_angle > 0 ? binding->param1 : binding->param2;
    const bool horizontal = MOVE_X_DECODE(param) != 0;
    const int direction = horizontal ? MOVE_X_DECODE(param) : MOVE_Y_DECODE(param);
    const int64_t magnitude = sample_angle < 0 ? -sample_angle : sample_angle;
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
