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
typedef struct zmk_split_transport_central central_t;
#define deliver __real_zmk_split_transport_central_peripheral_event_handler
int deliver(const central_t *, uint8_t, event_t);

int __wrap_zmk_split_transport_central_peripheral_event_handler(
    const central_t *transport, uint8_t src, event_t ev) {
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
