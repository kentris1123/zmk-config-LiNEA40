#include <zephyr/kernel.h>
#include <esb.h>

// The split transport skips channel selection altogether when hopping is off.
// Select A's initial channel on every radio before RX/TX starts.
BUILD_ASSERT(CONFIG_ZMK_SPLIT_ESB_RF_CH_HOP_CH_MIN == 5);
int __real_esb_init(const struct esb_config *config);

int __wrap_esb_init(const struct esb_config *config) {
    int rc = __real_esb_init(config);
    if (rc != 0) {
        return rc;
    }
    return esb_set_rf_channel(CONFIG_ZMK_SPLIT_ESB_RF_CH_HOP_CH_MIN);
}
