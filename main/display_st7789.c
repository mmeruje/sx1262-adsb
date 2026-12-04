/* ST7789V2 1.14-inch LCD on the Cardputer ADV. The receiver still renders
 * its 128x64 logical screen; this backend scales it onto the 240x135 panel. */
#include "board.h"
#include "display_backend.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

enum { LCD_WIDTH=240, LCD_HEIGHT=135, LOGICAL_HEIGHT=128, LOGICAL_TOP=3,
       /* Native portrait offset is (52,40); swap_xy makes the driver apply
        * the gap in swapped coordinates. */
       LCD_GAP_X=40, LCD_GAP_Y=52 };

static esp_lcd_panel_handle_t panel;
static esp_lcd_panel_io_handle_t io;
static SemaphoreHandle_t done;
static uint16_t *line;
static bool installed;

static bool on_color_done(esp_lcd_panel_io_handle_t handle,
                          esp_lcd_panel_io_event_data_t *event, void *context) {
    (void)handle;
    (void)event;
    BaseType_t woken=pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)context,&woken);
    return woken==pdTRUE;
}

esp_err_t display_backend_init(void) {
    gpio_config_t backlight = {.pin_bit_mask=1ULL<<BOARD_LCD_BL,.mode=GPIO_MODE_OUTPUT};
    esp_err_t err=gpio_config(&backlight);
    if (err!=ESP_OK) return err;
    gpio_set_level(BOARD_LCD_BL,1);

    spi_bus_config_t bus = {.mosi_io_num=BOARD_LCD_MOSI,.miso_io_num=-1,
        .sclk_io_num=BOARD_LCD_SCLK,.quadwp_io_num=-1,.quadhd_io_num=-1,
        .max_transfer_sz=LCD_WIDTH*2};
    err=spi_bus_initialize(SPI3_HOST,&bus,SPI_DMA_CH_AUTO);
    if (err!=ESP_OK && err!=ESP_ERR_INVALID_STATE) return err;

    done=xSemaphoreCreateBinary();
    if (!done) return ESP_ERR_NO_MEM;

    esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num=BOARD_LCD_CS,.dc_gpio_num=BOARD_LCD_DC,.spi_mode=0,
        .pclk_hz=40*1000*1000,.trans_queue_depth=4,
        .on_color_trans_done=on_color_done,.user_ctx=done,
        .lcd_cmd_bits=8,.lcd_param_bits=8};
    err=esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI3_HOST,&io_config,&io);
    if (err!=ESP_OK) return err;

    esp_lcd_panel_dev_config_t dev = {.reset_gpio_num=BOARD_LCD_RST,
        .rgb_endian=LCD_RGB_ENDIAN_BGR,.bits_per_pixel=16};
    err=esp_lcd_new_panel_st7789(io,&dev,&panel);
    if (err!=ESP_OK) return err;
    if ((err=esp_lcd_panel_reset(panel))!=ESP_OK) return err;
    if ((err=esp_lcd_panel_init(panel))!=ESP_OK) return err;
    esp_lcd_panel_invert_color(panel,true);
    esp_lcd_panel_swap_xy(panel,true);
    esp_lcd_panel_mirror(panel,true,false);
    esp_lcd_panel_set_gap(panel,LCD_GAP_X,LCD_GAP_Y);
    esp_lcd_panel_disp_on_off(panel,true);

    line=heap_caps_malloc(LCD_WIDTH*sizeof(uint16_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
    if (!line) return ESP_ERR_NO_MEM;
    installed=true;
    return ESP_OK;
}

esp_err_t display_backend_present(const uint8_t *image) {
    if (!installed) return ESP_ERR_INVALID_STATE;
    const uint8_t *bitmap=image+1;
    for (int y=0; y<LCD_HEIGHT; y++) {
        int sy=(y-LOGICAL_TOP)*64/LOGICAL_HEIGHT;
        bool valid=sy>=0 && sy<64;
        for (int x=0; x<LCD_WIDTH; x++) {
            int sx=x*128/LCD_WIDTH;
            bool on=valid && (bitmap[128*(sy/8)+sx] & (1u<<(sy%8)));
            line[x]=on ? 0xffff : 0x0000;
        }
        esp_err_t err=esp_lcd_panel_draw_bitmap(panel,0,y,LCD_WIDTH,y+1,line);
        if (err!=ESP_OK) return err;
        if (xSemaphoreTake(done,pdMS_TO_TICKS(100))!=pdTRUE) return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}
