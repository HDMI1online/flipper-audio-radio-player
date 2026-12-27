#include "tembed_compat.h"

const SubGhzDeviceInterconnect* tembed_radio(void) {
    static const SubGhzDeviceInterconnect* radio;
    if(!radio) {
        subghz_devices_init();
        const SubGhzDevice* device = subghz_devices_get_by_name(SUBGHZ_DEVICE_CC1101_INT_NAME);
        furi_check(device);
        radio = device->interconnect; // const data in the firmware, outlives the registry
        subghz_devices_deinit();
    }
    return radio;
}
