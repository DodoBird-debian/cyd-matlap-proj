# Touch-only trace sketch

`src/touch.cpp` is a separate firmware target, **touch-debug**, for testing the XPT2046 on the connected CYD. LEDs are held OFF (HIGH): GPIO17 green, GPIO4 red, GPIO16 blue. GPIO34/brightness sampling is left to the LDR sketch. The LCD backlight stays at duty 180.

## Measured calibration and accuracy check

The mapping uses the corrected controller ranges supplied on 2026-12-07: **raw X 280..3850, raw Y 570..3770**. These are controller axes before swapping. When X/Y is swapped, the bounds follow their axes: display X uses raw Y's 570..3770 range, and display Y uses raw X's 280..3850 range. The existing screen/reference rotations remain unchanged.

Nine numbered crosshairs provide an accuracy check. Tap the centre of each one. The nearest crosshair is highlighted on initial contact; the footer reports `dx`, `dy`, and total distance in pixels from that crosshair. Positive offsets mean right/down. The target stays selected during that stroke. These are observed touch offsets from the nearest target, not an automatic correction or proof of stylus placement. Synthetic Serial `DOT` points do not score accuracy or update lifetime raw limits.

The portable check can be run from the repository root:

```sh
g++ -std=c++17 -Ilib/DeviceSupport -Idebugging/src debugging/test_accuracy.cpp -o /tmp/cyd-touch-accuracy
/tmp/cyd-touch-accuracy
```

## Use

Draw strokes, tap around the panel, and drag to all four edges. Each new stroke gets a different colour. The canvas retains the ink until `CLEAR` or a reboot. The small information area at the top is refreshed over the canvas.

The header shows:

- Last accepted raw XPT2046 **X**, **Y**, and pressure **Z** (controller rotation 1).
- **EVER X min..max** and **Y min..max**, from all accepted physical touches. These are the original raw coordinates **before** the display X/Y swap.
- The mapped pixel position, point count for this boot, and pending/saved status.

**X/Y swapping defaults ON**. Mapping uses the measured ranges above with the existing display orientation. `SWAP OFF` allows comparison without changing the recorded raw axis definitions. The tester does not continually rescale the canvas as extrema change; new lifetime limits remain diagnostic measurements and do not move the fixed calibration during this accuracy check.

Lifetime extrema are stored in the independent **`cyd-touch`** NVS namespace, with one packed record and readback verification. New extrema are automatically saved after release (at most once per second), or every five seconds during continuous drawing. `SAVE` forces an immediate write. A sudden power cut before that write can lose the latest pending extremes. Lifetime extrema survive reboot; traces and the per-boot point/stroke counters do not. `CLEAR` preserves limits. Only explicit `RESET LIMITS` starts the lifetime range over. Display settings in `minimat` are read-only and LittleFS is not mounted.

## Build / flash

From the repository root:

```sh
.venv/bin/pio run -d debugging -e touch-debug
.venv/bin/pio run -d debugging -e touch-debug -t upload --upload-port /dev/ttyUSB0
```

The source filters keep `main.cpp` (LDR/LED) and `touch.cpp` in separate applications. Both use the original partition layout, preserving scripts and other settings. Build the LDR version with `-e hardware-debug` when needed.

## Serial: 115200 baud

| Command | Action |
| --- | --- |
| `STATUS` | Raw coordinates, pressure, mapped position, lifetime limits, counters, heap and save state |
| `CLEAR` | Clear ink; retain measured limits |
| `SAVE` | Persist and read back the current extrema immediately |
| `RESET LIMITS` | Explicitly clear the lifetime extrema, including the saved record |
| `SWAP ON` / `SWAP OFF` | Select raw-axis swapping; save the setting and clear the canvas |
| `STREAM ON` / `STREAM OFF` | Stream accepted physical touches, limited to ten reports/second |
| `DOT rawX rawY` | Draw a **synthetic** mapped test point. Never add it to lifetime extrema or physical point counters |
| `SCREEN` | Read the actual LCD as binary P6 PPM; disables streaming |
| `HELP` | List commands |

Coordinates outside 0..4095 and physical pressure outside 400..8190 are rejected. Shared-HSPI full-duplex mode is restored before reading the touch controller after TFT drawing.

The acceptance tool is `.venv/bin/python debugging/verify_touch.py`. It checks swapped/unswapped mapping and clipping using explicit synthetic `DOT` points, checks a real LCD pixel, confirms that synthetic points and clearing ink preserve lifetime measurements, and checks save/reboot behavior for the existing measurements. It never resets lifetime limits or invents physical touch data. The tool finishes with swapping ON and a fresh canvas after reboot. Physical stroke alignment still needs the user's touch observations.
