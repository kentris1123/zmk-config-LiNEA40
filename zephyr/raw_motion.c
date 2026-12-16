#include <zmk/keymap.h>

// ZMK v0.2.1 omits keymap.c on peripherals. The right half always sends
// base-CPI motion. Only the dongle knows the current keyboard layer.
zmk_keymap_layer_index_t zmk_keymap_highest_layer_active(void) {
    return 0;
}
