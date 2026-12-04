#ifndef LILYGO_I2C_BUS_H
#define LILYGO_I2C_BUS_H
#include "esp_err.h"
#include <stddef.h>
#include <stdint.h>

esp_err_t i2c_bus_init(void);
esp_err_t i2c_bus_write(uint8_t address, const uint8_t *data, size_t count);
esp_err_t i2c_bus_read(uint8_t address, uint8_t reg, uint8_t *data, size_t count);

#endif
