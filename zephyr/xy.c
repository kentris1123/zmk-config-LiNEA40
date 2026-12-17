#include <zephyr/kernel.h>
// Two-axis bursts use one ESB packet. Single-axis synchronized events pass through.
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <stdint.h>
#include <errno.h>
#include <zmk/split/transport/types.h>

#define XY_CODE 0x4c40
#define MOTION ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_INPUT_EVENT
typedef struct zmk_split_transport_peripheral_event event_t;

#ifdef CONFIG_ZMK_SPLIT_ROLE_CENTRAL
#include <zmk/split/transport/central.h>
#include <zmk/keymap.h>

// LiNEA40 stock layout: the two innermost thumb positions are 35 and 36.
// The ESB receiver drains both pipes serially. Update after dispatching &mo
// so either release order leaves the other thumb's own layer intact.
static void sync_thumb_layer(uint32_t position, bool pressed) {
    enum { LOWER_POS = 35, RAISE_POS = 36, TRI_ID = 4 };
    static bool lower_down, raise_down;
    if (position == LOWER_POS) {
        lower_down = pressed;
    } else if (position == RAISE_POS) {
        raise_down = pressed;
    } else {
        return;
    }

    bool both = lower_down && raise_down;
    if (both != zmk_keymap_layer_active(TRI_ID)) {
        if (both) {
            zmk_keymap_layer_activate(TRI_ID, false);
        } else {
            zmk_keymap_layer_deactivate(TRI_ID, false);
        }
    }
}

typedef struct zmk_split_transport_central central_t;
#define deliver __real_zmk_split_transport_central_peripheral_event_handler
int deliver(const central_t *, uint8_t, event_t);

int __wrap_zmk_split_transport_central_peripheral_event_handler(
    const central_t *transport, uint8_t src, event_t ev) {
    if (ev.type == ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_KEY_POSITION_EVENT) {
        int rc = deliver(transport, src, ev);
        if (rc >= 0) {
            sync_thumb_layer(ev.data.key_position_event.position,
                             ev.data.key_position_event.pressed);
        }
        return rc;
    }
    if (ev.type == MOTION && ev.data.input_event.code == XY_CODE) {
        if (src != 1 || ev.data.input_event.reg != 0 ||
            ev.data.input_event.type != INPUT_EV_REL) {
            return -EINVAL;
        }
        uint32_t xy = ev.data.input_event.value;
        ev.data.input_event.code = INPUT_REL_X;
        ev.data.input_event.value = (int16_t)(xy & 0xffff);
        ev.data.input_event.sync = 0;
        int rc = deliver(transport, src, ev);
        if (rc < 0) return rc;
        ev.data.input_event.code = INPUT_REL_Y;
        ev.data.input_event.value = (int16_t)(xy >> 16);
        ev.data.input_event.sync = 1;
    }
    return deliver(transport, src, ev);
}
#else
#include <zmk/split/peripheral.h>
int __real_zmk_split_peripheral_report_event(const event_t *ev);

int __wrap_zmk_split_peripheral_report_event(const event_t *ev) {
    // Only the input thread writes these. Key events bypass this path.
    static int16_t x;
    static bool pending;
    if (ev->type != MOTION || ev->data.input_event.reg != 0 ||
        ev->data.input_event.type != INPUT_EV_REL)
        return __real_zmk_split_peripheral_report_event(ev);
    if (ev->data.input_event.code == INPUT_REL_X && !ev->data.input_event.sync) {
        x = ev->data.input_event.value;
        pending = true;
        return 0;
    }
    if (pending && ev->data.input_event.code == INPUT_REL_Y && ev->data.input_event.sync) {
        pending = false;
        event_t packet = *ev;
        packet.data.input_event.code = XY_CODE;
        packet.data.input_event.value =
            ((uint32_t)(uint16_t)ev->data.input_event.value << 16) | (uint16_t)x;
        return __real_zmk_split_peripheral_report_event(&packet);
    }
    return __real_zmk_split_peripheral_report_event(ev);
}
#endif
