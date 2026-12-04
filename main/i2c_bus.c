/* The Cardputer ADV shares one I2C bus between the keyboard controller, the
 * antenna switch on Cap LoRa-1262 and several on-board sensors. */
#include "board.h"
#include "i2c_bus.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"

static bool installed;

esp_err_t i2c_bus_init(void) {
    if (installed) return ESP_OK;
    i2c_config_t cfg = {.mode=I2C_MODE_MASTER,.sda_io_num=BOARD_I2C_SDA,
        .scl_io_num=BOARD_I2C_SCL,.sda_pullup_en=true,.scl_pullup_en=true,
        .master.clk_speed=100000};
    esp_err_t err=i2c_param_config(I2C_NUM_0,&cfg);
    if (err==ESP_OK) err=i2c_driver_install(I2C_NUM_0,cfg.mode,0,0,0);
    if (err==ESP_ERR_INVALID_STATE) err=ESP_OK;
    if (err==ESP_OK) installed=true;
    return err;
}

esp_err_t i2c_bus_write(uint8_t address, const uint8_t *data, size_t count) {
    if (!installed) return ESP_ERR_INVALID_STATE;
    return i2c_master_write_to_device(I2C_NUM_0,address,data,count,pdMS_TO_TICKS(100));
}

esp_err_t i2c_bus_read(uint8_t address, uint8_t reg, uint8_t *data, size_t count) {
    if (!installed) return ESP_ERR_INVALID_STATE;
    return i2c_master_write_read_device(I2C_NUM_0,address,&reg,1,data,count,pdMS_TO_TICKS(100));
}
