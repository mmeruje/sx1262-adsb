#ifndef LILYGO_BOARD_H
#define LILYGO_BOARD_H

#include "sdkconfig.h"

#if CONFIG_BOARD_CARDPUTER_ADV
/* M5Stack Cardputer ADV with Cap LoRa-1262 / Cap LoRa868. */
#define BOARD_NAME "M5Stack Cardputer ADV"

#define BOARD_RADIO_CS 5
#define BOARD_RADIO_CLK 40
#define BOARD_RADIO_MISO 39
#define BOARD_RADIO_MOSI 14
#define BOARD_RADIO_RESET 3
#define BOARD_RADIO_BUSY 6
#define BOARD_BUTTON 0

#define BOARD_HAS_LCD 1
#define BOARD_LCD_BL 38
#define BOARD_LCD_RST 33
#define BOARD_LCD_DC 34
#define BOARD_LCD_MOSI 35
#define BOARD_LCD_SCLK 36
#define BOARD_LCD_CS 37

#define BOARD_SD_CS 12
#define BOARD_I2C_SDA 8
#define BOARD_I2C_SCL 9
#define BOARD_KEYBOARD_INT 11
#else
/* LilyGO T3-S3 SX1262 with 128x64 SSD1306 OLED. */
#define BOARD_NAME "LilyGO T3-S3"

#define BOARD_RADIO_CS 7
#define BOARD_RADIO_CLK 5
#define BOARD_RADIO_MISO 3
#define BOARD_RADIO_MOSI 6
#define BOARD_RADIO_RESET 8
#define BOARD_RADIO_BUSY 34
#define BOARD_BUTTON 0

#define BOARD_HAS_LCD 0
#endif

#ifdef CONFIG_RADIO_TCXO_CODE
#define BOARD_RADIO_TCXO CONFIG_RADIO_TCXO_CODE
#else
#define BOARD_RADIO_TCXO 1
#endif

#endif
