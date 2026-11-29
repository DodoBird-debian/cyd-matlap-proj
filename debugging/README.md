# CYD LDR / LED hardware calibrator

A separate PlatformIO firmware for the connected ESP32 2.4-inch CYD. It does not run the interpreter. Its partition layout matches the interpreter, it never mounts LittleFS, and it only **reads** the interpreter's display/touch settings. Range writes use the separate `cyd-debug` NVS namespace. LED state resets to OFF on every boot.

## Wiring verified from the supplied schematic

- GPIO34: R15 **1 MΩ** to +3.3 V; R19 **1 MΩ** and GT36516 photoresistor R21 in parallel to ground.
- LED channels: **GPIO17, GPIO4, GPIO16**, each through 1 kΩ to the common +3.3 V anode circuit. **LOW = ON; HIGH = OFF**. The schematic does not identify which channel is red/green/blue, so the controls name the GPIOs.
- Existing TFT/backlight/touch pins and orientation are reused. XPT2046 shares HSPI, including the required full-duplex restoration after TFT drawing.

For the stated divider, `Rbottom = 1 MΩ || RLDR` and `V34 = 3.3 × Rbottom / (1 MΩ + Rbottom)`. Therefore brighter light lowers the ADC reading; the theoretical dark/open-LDR limit is about **1.65 V**, rather than 3.3 V. This is derived from the supplied wiring; measure the actual board for precise voltages.

The firmware averages 16 12-bit raw ADC samples per update. Millivolts are a separate four-sample average from Arduino's calibrated `analogReadMilliVolts`, not `raw × 3.3 / 4095`. GPIO34 uses `ADC_11db`, matching the interpreter's current sampling configuration so measured raw endpoints are comparable. Backlight duty stays at 180 while measuring. At raw 0 or 4095 the screen displays **FLOOR** or **CEILING**, rather than a misleading voltage estimate. Serial reports the SDK millivolt estimate alongside explicit `floor`/`ceiling` flags; the SDK can return a nonzero millivolt offset even at raw zero. Cover the sensor if the reading is at its floor. These are ADC estimates, not a lux meter or a calibrated external voltmeter. Espressif documents the [ADC API](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/adc.html) and [ADC noise/calibration limitations](https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-reference/peripherals/adc.html).

## On-screen controls

1. Tap **RESET MIN/MAX** to start a fresh range from the current reading.
2. Cover the LDR, then illuminate it. Watch **MIN**, **MAX**, and **Span**. Bright corresponds to MIN; dark corresponds to MAX.
3. Tap **SAVE RANGE** to retain the range across reboots. A span below 32 ADC counts is rejected. The live min/max starts fresh each boot; the saved range remains visible independently.
4. Tap **IO17**, **IO4**, and **IO16** to toggle each channel independently. Green button = ON/LOW. **ALL OFF** sets all three HIGH.

A saved debug range does not silently reconfigure the interpreter. Once the physical colour mapping and light/dark readings are known, they can be applied to its normal device settings.

## Build / flash

From the repository root:

```sh
.venv/bin/pio run -d debugging -e hardware-debug
.venv/bin/pio run -d debugging -e hardware-debug -t upload --upload-port /dev/ttyUSB0
```

This target uses the parent repository's `partitions.csv`, `include/DeviceConfig.h`, and header-only `DeviceSupport` library; it has its own application and build directory. No filesystem upload or full-chip erase is used. To restore the interpreter later, run its normal application upload from the root:

```sh
.venv/bin/pio run -e cyd -t upload --upload-port /dev/ttyUSB0
```

## USB Serial: 115200 baud

| Command | Action |
| --- | --- |
| `STATUS` | ADC average/mV, observed min/max, saved limits, LED mask and GPIO output latch levels |
| `LED 17 1` / `LED 17 0` | Turn GPIO17 channel on/off; also accepts GPIO4 and GPIO16 |
| `OFF` | All channels off |
| `RESET` | Reset observed min/max |
| `SAVE` | Save the observed range |
| `CAL 100 2000` | Save an explicitly supplied low/high range; does not inject ADC samples |
| `CLEAR SAVED` | Remove the debug range only |
| `STREAM ON` / `STREAM OFF` | Start/stop half-second Serial readings |
| `TAP x y` | Invoke the same button handler as physical touch |
| `TOUCH` | Read XPT2046 position/pressure and interrupt state |
| `SCREEN` | Read the actual LCD as binary P6 PPM; disables streaming |
| `HELP` | List commands |

The LED mask uses bit0=GPIO17, bit1=GPIO4, bit2=GPIO16. Reported levels are GPIO output **latches**, not an external measurement of LED current or colour. Serial commands are bounded to 96 characters and only the three specified LED pins can be driven.

Run `python debugging/verify.py` with the root `.venv` after flashing. It checks all eight LED combinations, button dispatch, ADC bounds/range tracking, rejected inputs, saved-range persistence across a real reset, and safe all-off startup. It preserves any previously saved debug range, disables streaming and leaves all LEDs OFF. Physical stylus contact, optical LED colours and controlled dark/bright illumination require observation at the device. Evidence is saved under `verification/`.

## Verified board result

The [hardware log](verification/hardware.log), [build/upload record](verification/build-upload.log), [LCD readback](verification/calibrator.png), and [binary/source manifest](verification/manifest.json) record the connected-board run. All eight GPIO output-latch patterns and the three button handlers passed. A manual test range of 123..2048 survived a real reset; the prior saved range was restored afterwards. Those test endpoints are not measured light levels. The final ambient reading was raw **0** at the ADC floor, so a real dark/light sweep is still needed before saving a useful calibration. No controlled illumination or physical stylus/LED-colour observation was performed remotely.

The exported application is `output/cyd-hardware-debug-app.bin` (flash at `0x10000` with the existing matching bootloader/partition layout). The normal PlatformIO upload above is preferred.
