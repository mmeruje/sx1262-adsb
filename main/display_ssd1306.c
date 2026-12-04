/* The SSD1306 has eight pages of 128 bytes. Each byte is a vertical column
 * of eight pixels, exactly the layout of the font. */
#include "display_backend.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include <stdbool.h>

static const i2c_port_t bus = I2C_NUM_0;
static bool installed;

static esp_err_t send(const uint8_t *bytes, size_t count) {
    return i2c_master_write_to_device(bus,0x3c,bytes,count,pdMS_TO_TICKS(100));
}

esp_err_t display_backend_init(void) {
    i2c_config_t cfg = {.mode=I2C_MODE_MASTER,.sda_io_num=18,.scl_io_num=17,
        .sda_pullup_en=true,.scl_pullup_en=true,.master.clk_speed=400000};
    esp_err_t err = i2c_param_config(bus,&cfg);
    if (err==ESP_OK) err = i2c_driver_install(bus,cfg.mode,0,0,0);
    if (err!=ESP_OK) return err;
    installed=true;
    const uint8_t init[] = {0,0xae,0x20,0,0x40,0xa1,0xc8,0xa8,63,0xd3,0,
        0xda,0x12,0xd5,0x80,0xd9,0xf1,0xdb,0x30,0x81,0xcf,0xa4,0xa6,0x8d,0x14,0xaf};
    return send(init,sizeof(init));
}

esp_err_t display_backend_present(const uint8_t *image) {
    if (!installed) return ESP_ERR_INVALID_STATE;
    const uint8_t address[] = {0,0x21,0,127,0x22,0,7};
    esp_err_t err=send(address,sizeof(address));
    if (err==ESP_OK) err=send(image,1+128*8);
    return err;
}
