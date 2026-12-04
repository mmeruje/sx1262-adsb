#ifndef LILYGO_DISPLAY_BACKEND_H
#define LILYGO_DISPLAY_BACKEND_H
#include "esp_err.h"
#include <stdint.h>

/* image[0] is the SSD1306 data-control byte, image+1 is the 128x64 bitmap.
 * The backend decides how to present that same logical screen. */
esp_err_t display_backend_init(void);
esp_err_t display_backend_present(const uint8_t *image);

#endif
