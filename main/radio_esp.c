/* ESP32-S3 wiring and SPI transport for the selected receiver board. */
#include "board.h"
#include "radio_bus.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#if CONFIG_BOARD_CARDPUTER_ADV
#include "i2c_bus.h"
#endif

enum { CS=BOARD_RADIO_CS, CLK=BOARD_RADIO_CLK, MISO=BOARD_RADIO_MISO,
       MOSI=BOARD_RADIO_MOSI, RESET=BOARD_RADIO_RESET, BUSY=BOARD_RADIO_BUSY };
static spi_device_handle_t spi;
#define TRY(call) ESP_RETURN_ON_ERROR((call),"radio",#call)

#if CONFIG_BOARD_CARDPUTER_ADV
/* Cap LoRa-1262 hides its antenna switch behind a PI4IOE5V6408 at 0x43.
 * Cap LoRa868 has no expander; a missing device simply leaves the RF path
 * alone. Probe with the direction write so the first failure is the absent
 * part, not a later register in the sequence. */
static esp_err_t antenna_switch(void) {
    if (i2c_bus_init()!=ESP_OK) return ESP_OK;
    const uint8_t direction[] = {0x03,0x01}; /* P0 output */
    if (i2c_bus_write(0x43,direction,sizeof(direction))!=ESP_OK) return ESP_OK;
    const uint8_t high_z[] = {0x07,0x00};    /* P0 not high-impedance */
    const uint8_t high[] = {0x05,0x01};      /* P0 drives the switch */
    TRY(i2c_bus_write(0x43,high_z,sizeof(high_z)));
    TRY(i2c_bus_write(0x43,high,sizeof(high)));
    return ESP_OK;
}
#endif

esp_err_t radio_bus_init(void) {
    gpio_config_t pins = {.pin_bit_mask=1ULL<<BUSY,.mode=GPIO_MODE_INPUT};
    TRY(gpio_config(&pins));
    pins.pin_bit_mask = 1ULL<<RESET;
    pins.mode = GPIO_MODE_OUTPUT;
    TRY(gpio_config(&pins));
    TRY(gpio_set_level(RESET,1));
#if CONFIG_BOARD_CARDPUTER_ADV
    /* The microSD slot shares SCK/MOSI/MISO with the radio. Keep its chip
     * select deasserted while the receiver owns the bus. */
    gpio_config_t sd = {.pin_bit_mask=1ULL<<BOARD_SD_CS,.mode=GPIO_MODE_OUTPUT};
    TRY(gpio_config(&sd));
    TRY(gpio_set_level(BOARD_SD_CS,1));
    TRY(antenna_switch());
#endif
    spi_bus_config_t bus = {.mosi_io_num=MOSI,.miso_io_num=MISO,.sclk_io_num=CLK,
        .quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=RADIO_SPI_BYTES};
    TRY(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO));
    spi_device_interface_config_t chip = {.clock_speed_hz=8000000,.spics_io_num=CS,.queue_size=1};
    return spi_bus_add_device(SPI2_HOST,&chip,&spi);
}

int radio_exchange(const uint8_t *tx, uint8_t *rx, size_t bytes) {
    esp_rom_delay_us(2);
    int64_t deadline = esp_timer_get_time()+100000;
    while (gpio_get_level(BUSY))
        if (esp_timer_get_time() >= deadline) return ESP_ERR_TIMEOUT;
    spi_transaction_t t = {.length=bytes*8,.tx_buffer=tx,.rx_buffer=rx};
    return spi_device_polling_transmit(spi,&t);
}

void radio_reset_pin(bool high) { gpio_set_level(RESET,high); }
void radio_delay_us(unsigned us) { esp_rom_delay_us(us); }
uint32_t radio_clock_us(void) { return (uint32_t)esp_timer_get_time(); }
unsigned radio_tcxo(void) { return BOARD_RADIO_TCXO; }
