MiniMat for ESP32-2432S024R 2.4-inch CYD (ILI9341 + XPT2046)

The connected board has already been flashed. No further upload is needed.

Preferred rebuild/upload: run PlatformIO from the project root (see README.md).
minimat-cyd-2.4-app.bin is the application image, flash address 0x10000.
minimat-cyd-2.4-full.bin includes bootloader, partition table, boot_app0,
and application. Flash this merged image at address 0x0 on a matching board.
The full image replaces NVS settings, including touch calibration.

Example (requires esptool):
python -m esptool --chip esp32 --port /dev/ttyUSB0 --baud 460800 write_flash 0x0 minimat-cyd-2.4-full.bin

Do not flash these images onto the 2.8-inch S028R or an ST7789 variant.
The embedded examples install into LittleFS on the first boot. Existing .m
files are preserved. Serial commands use 115200 baud.

Device-settings revision:
- Landscape rotation 3 (180 degrees from the original build), inversion ON,
  dark theme, and two 2-second startup pages.
- GPIOs for RGB and LDR are disabled until supplied. Edit DeviceConfig.h or
  use the RGB/LDR Serial commands; settings persist in NVS.
