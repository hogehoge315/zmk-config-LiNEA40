#define DT_DRV_COMPAT linea40_behavior_tab_scroll

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/hid.h>
#include <zmk/keymap.h>
#include <dt-bindings/zmk/keys.h>
#include "../config/tab_scroll_layers.h"

/* Only one scroll layer is active. Turning it off also cancels its coast. */
static uint8_t active_layer;
static uint8_t last_axis;
static bool vertical, horizontal, free_override;

static void select_layer(uint8_t next) {
    if (next == active_layer) {
        return;
    }
    if (active_layer) {
        zmk_keymap_layer_deactivate(active_layer);
    }
    active_layer = next;
    if (next) {
        zmk_keymap_layer_activate(next);
    }
}

static void update_axis(uint8_t key, bool pressed) {
    switch (key) {
    case TAB_VERTICAL:
        vertical = pressed;
        break;
    case TAB_HORIZONTAL:
        horizontal = pressed;
        break;
    case TAB_FREE:
        free_override = pressed;
        break;
    default:
        return;
    }
    if (pressed && key != TAB_FREE) {
        last_axis = key;
    }
    if (free_override || (!vertical && !horizontal)) {
        select_layer(TAB_FREE);
    } else if (vertical && horizontal) {
        select_layer(last_axis);
    } else {
        select_layer(vertical ? TAB_VERTICAL : TAB_HORIZONTAL);
    }
}

static int on_press(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    if (binding->param1 == TAB_GATE) {
        if (!zmk_hid_is_pressed(F) && !zmk_hid_is_pressed(V)) {
            select_layer(TAB_FREE);
        }
    } else if (active_layer) {
        update_axis(binding->param1, true);
    }
    return 0;
}

static int on_release(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    if (binding->param1 == TAB_GATE) {
        vertical = horizontal = free_override = false;
        select_layer(0);
    } else if (active_layer) {
        update_axis(binding->param1, false);
    }
    return 0;
}

static const struct behavior_driver_api tab_scroll_api = {
    .binding_pressed = on_press,
    .binding_released = on_release,
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &tab_scroll_api);
