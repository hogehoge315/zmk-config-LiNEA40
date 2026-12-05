#define DT_DRV_COMPAT linea40_behavior_tab_scroll

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/hid.h>
#include <zmk/keymap.h>
#include <dt-bindings/zmk/keys.h>
#include <dt-bindings/zmk/pointing.h>
#include "../config/tab_scroll_layers.h"

/* Only one scroll layer is active. Turning it off also cancels its coast. */
static uint8_t active_layer;
static uint8_t last_axis;
static bool vertical, horizontal, dragging;
static const struct zmk_behavior_binding left_button = {
    .behavior_dev = DEVICE_DT_NAME(DT_NODELABEL(mkp)), .param1 = MB1,
};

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

static void refresh_mode(void) {
    if (dragging) {
        select_layer(TAB_DRAG);
    } else if (vertical && horizontal) {
        select_layer(last_axis);
    } else if (vertical || horizontal) {
        select_layer(vertical ? TAB_VERTICAL : TAB_HORIZONTAL);
    } else {
        select_layer(TAB_FREE);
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
    default:
        return;
    }
    if (pressed) {
        last_axis = key;
    }
    refresh_mode();
}

static int on_press(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    if (binding->param1 == TAB_GATE) {
        if (!zmk_hid_is_pressed(F) && !zmk_hid_is_pressed(V)) {
            select_layer(TAB_FREE);
        }
    } else if (active_layer && binding->param1 == TAB_DRAG) {
        dragging = true;
        refresh_mode();
        zmk_behavior_invoke_binding(&left_button, event, true);
    } else if (active_layer) {
        update_axis(binding->param1, true);
    }
    return 0;
}

static int on_release(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    if (binding->param1 == TAB_GATE) {
        if (dragging) {
            dragging = false;
            zmk_behavior_invoke_binding(&left_button, event, false);
        }
        vertical = horizontal = false;
        select_layer(0);
    } else if (binding->param1 == TAB_DRAG) {
        if (dragging) {
            dragging = false;
            zmk_behavior_invoke_binding(&left_button, event, false);
            refresh_mode();
        }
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
