/* Leave a Launcher-installed app cleanly. Launcher boots apps from an OTA
 * partition through otadata and keeps its own menu in a factory/test slot.
 * Clearing otadata makes the ROM bootloader fall back to that home slot. The
 * NVS flag stops Launcher from immediately launching this app again. */
#include "launcher.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

static const esp_partition_t *home_partition(void) {
    const esp_partition_t *home=esp_partition_find_first(ESP_PARTITION_TYPE_APP,
        ESP_PARTITION_SUBTYPE_APP_TEST,NULL);
    if (!home) home=esp_partition_find_first(ESP_PARTITION_TYPE_APP,
        ESP_PARTITION_SUBTYPE_APP_FACTORY,NULL);
    return home;
}

bool launcher_available(void) {
    const esp_partition_t *running=esp_ota_get_running_partition();
    const esp_partition_t *otadata=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_DATA_OTA,NULL);
    return running && running->subtype>=ESP_PARTITION_SUBTYPE_APP_OTA_0 &&
           otadata && home_partition();
}

bool launcher_exit(void) {
    const esp_partition_t *otadata=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_DATA_OTA,NULL);
    if (!otadata) return false;

    /* Launcher reads bootToApp from NVS when no SD config.conf overrides it. */
    nvs_handle_t handle;
    if (nvs_open("launcher",NVS_READWRITE,&handle)==ESP_OK) {
        if (nvs_set_u8(handle,"bootToApp",0)==ESP_OK) nvs_commit(handle);
        nvs_close(handle);
    }

    if (esp_partition_erase_range(otadata,0,otadata->size)!=ESP_OK) return false;
    vTaskDelay(pdMS_TO_TICKS(100));
    esp_restart();
    return true;
}
