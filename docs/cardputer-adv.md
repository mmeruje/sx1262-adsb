# M5Stack Cardputer ADV + Cap LoRa-1262/868

## Board

- ESP32-S3FN8, 8 MB flash, no PSRAM
- ST7789V2 1.14-inch LCD, 240 x 135 in landscape
- TCA8418 keyboard on I2C, address `0x34`
- microSD slot on the same SPI bus as the LoRa Cap
- GPIO0 side button
- USB-Serial-JTAG console

## Pins

| Function | GPIO |
| --- | --- |
| LCD backlight | 38 |
| LCD reset | 33 |
| LCD DC | 34 |
| LCD MOSI | 35 |
| LCD SCLK | 36 |
| LCD CS | 37 |
| LoRa NSS | 5 |
| LoRa IRQ / DIO1 | 4 |
| LoRa reset | 3 |
| LoRa BUSY | 6 |
| LoRa SCK | 40 |
| LoRa MOSI | 14 |
| LoRa MISO | 39 |
| microSD CS | 12 |
| keyboard / expander SDA | 8 |
| keyboard / expander SCL | 9 |
| keyboard interrupt | 11 |
| user button | 0 |

The receiver holds microSD CS high and uses SPI2 for the radio. The LCD uses SPI3.

## Cap LoRa-1262 antenna switch

Cap LoRa-1262 has a PI4IOE5V6408 at I2C `0x43`. Before the radio starts, the firmware writes:

| Register | Value | Meaning |
| --- | --- | --- |
| `0x03` | `0x01` | P0 is an output |
| `0x07` | `0x00` | P0 is not high-impedance |
| `0x05` | `0x01` | P0 is HIGH, enabling the RF path |

The first write doubles as the probe. If `0x43` does not acknowledge, the firmware assumes Cap LoRa868 or no Cap and leaves the bus alone.

## TCXO

The M5Stack vendor example uses a 3.0 V DIO3 TCXO setting; Meshtastic uses 1.8 V. The build selects code 6 (3.0 V) by default. Change `CONFIG_RADIO_TCXO_CODE` to 2 for 1.8 V if the radio initialises but never receives.

## 1090 MHz

The Cap is specified for 868–923 MHz. The SX1262 can tune to 1090 MHz, and this firmware uses the same on-radio sampler as the T3-S3, but the Cap's RF path is not designed for that band. Expect reduced sensitivity compared with the T3-S3.

## Launcher

The app-only binary is built with the `factory` app slot set to the same `0x170000` size Launcher uses. Launcher installs it into an OTA slot.

`Exit launcher` in the settings menu erases `otadata`, sets NVS `launcher/bootToApp` to 0 and restarts. The ROM bootloader then selects the factory/test home partition. If Launcher loads an SD `config.conf` with auto-boot enabled, press G0 during the Launcher boot screen instead.
