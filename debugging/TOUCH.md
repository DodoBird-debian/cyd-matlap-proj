# Touch-only trace sketch

`src/touch.cpp` is a separate firmware target, **touch-debug**, for testing the XPT2046 on the connected CYD. LEDs are held OFF (HIGH): GPIO17 green, GPIO4 red, GPIO16 blue. GPIO34/brightness sampling is left to the LDR sketch. The LCD backlight stays at duty 180.

## Use

Draw strokes, tap around the panel, and drag to all four edges. Each new stroke gets a different colour. The canvas retains the ink until `CLEAR` or a reboot. The small information area at the top is refreshed over the canvas.

The header shows:

- Last accepted raw XPT2046 **X**, **Y**, and pressure **Z** (controller rotation 1).
- **EVER X min..max** and **Y min..max**, from all accepted physical touches. These are the original raw coordinates **before** the display X/Y swap.
- The mapped pixel position, point count for this boot, and pending/saved status.

**X/Y swapping defaults ON**. Mapping otherwise uses the existing display orientation and calibration. `SWAP OFF` allows comparison without changing the recorded raw axis definitions. The tester does not continually rescale the canvas as extrema change; the limits are measurements for selecting a later calibration.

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
