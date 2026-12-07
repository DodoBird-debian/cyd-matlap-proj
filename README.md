# CYD MiniMat

**Developer handoff:** [HANDOFF.md](HANDOFF.md) records the current firmware, exact calibration, hardware findings, testing procedures, outstanding work and recovery instructions.

Standalone C++ firmware for the **ESP32-2432S024R 2.4-inch CYD**, with an ILI9341 320×240 landscape display, XPT2046 resistive touch, a script editor, plots, and a MATLAB R2011-style mini-interpreter. No Octave, network connection, or computer is needed after flashing.

## Use the board

- The editor opens with the RC charging example. Tap **RUN** for a plot and **BACK** to edit again. **TEXT/PLOT** switches the result display.
- **KB− / KB+** hides or shows the keyboard; reading mode shows 15 lines. **EDIT** opens undo/redo, selection, copy/cut/paste, templates, indentation, Clear, Make copy, and **Clear & Run**. To select text, choose SELECT, move the cursor to extend the selection, then COPY or CUT. The shortcut strip inserts pairs, operators and templates. Enter inherits indentation and indents a block body. Keyboard visibility and indentation preference persist.
- **RUN** preserves the existing workspace. **EDIT → Clear & Run** clears variables and the figure first. Execution errors include filename, line and column; **GO ERROR** in the result console positions the cursor. Errors in another function file open a read-only preview; BACK restores the original editor and unsaved edits.
- **MENU** contains Save, Save as, Load, Pre-burned Labs, Editor tools, Display settings, and Workspace / console. The ten lab guides provide objectives, expected results, a bounded parameter field, **RUN GUIDED**, **EDIT COPY**, and a separate read-only original viewer. Guided copies use `my_lab...m` names and are only written to a named file when saved. Parameter choices persist. [Manual coverage and adaptations](docs/lab-coverage.md) are documented explicitly.
- **Workspace** lists names, dimensions, type and array payload bytes (excluding object/allocator overhead). Tap a variable for a matrix viewer with row and column paging. **COMMAND >>** opens an on-device command prompt; Enter executes and Up/Down recall up to 16 commands. BACK returns to results.
- On a plot, **MEASURE** enlarges one panel. Tap a visible sample to place cursor A or B; coordinates and Δx/Δy appear below. Controls zoom, pan and reset the view; PANEL cycles subplots and OVERVIEW restores the full figure. Measurement changes the view without changing the script's axes or samples.
- Edits get a separate recovery autosave after 2.5 seconds. Run, Clear & Run, console execution and TEST also protect pending editor changes before starting, so a reboot during execution restores the latest source. This recovery save does not overwrite the named `.m` file. A failed recovery write remains pending for retry and produces a warning before execution. **Save** writes the named script. **Save as** allows a new filename; Enter confirms it. The last recovery buffer survives resets. Read-only originals require **EDIT → Make copy** before editing or saving. Undo/redo and command history are bounded RAM state and restart empty. Each undo/redo stack retains at most 20 states and 32 KiB of source snapshots.
- Each new physical press settles for 50 ms before a fresh coordinate is registered. Contacts released sooner are ignored; holding the panel produces one tap.
- If taps are offset, choose **MENU → Display / touch / brightness → Calibrate touch** and tap the four crosses with a stylus. Calibration is saved in NVS, detects swapped/reversed axes, and follows screen rotation. The initial mapping uses raw controller X 280–3850 and Y 570–3770 with X/Y swapped, matching the confirmed touch test. The default landscape orientation is now 180° from the original build.
- `input('Prompt')` opens the keyboard during execution. Enter submits a MATLAB expression; the top-right button cancels. Serial can supply the value too. During other execution, the top-right Stop button cancels.

## USB Serial, 115200 baud

Commands are uppercase and line oriented. Script filenames are case sensitive; `.m` is added when omitted.

| Command | Result |
| --- | --- |
| `HELP` | Command summary |
| `LIST` | List saved scripts |
| `LOAD lab03_plotting` | Load into editor and print its source |
| `SAVE myscript` | Save editor under that name |
| `RUN` | Run editor in the existing workspace and display results |
| `CLEAR_RUN` | Clear variables/figure, then run the editor |
| `GOTOERROR` | Navigate to the latest script error |
| `UI WORKSPACE/CONSOLE/TOOLS/GUIDES` | Open an on-device tool |
| `UISTATE` | Inspect editor/cursor/plot-tool state for diagnostics |
| `BENCH` | Compare float/double storage and arithmetic on the ESP32 |
| `REMOVE name` | Delete a saved `.m` file (bundled labs are restored on a later boot) |
| `BEGIN` | Receive a replacement editor buffer, terminated by `.END` |
| `PUT myscript` | Receive and save a script, terminated by `.END` |
| `.ABORT` | Abort a pending upload |
| `STOP` or Ctrl-C | Stop execution or a pending input |
| `BUFFER` | Print the current editor buffer |
| `TEST` | Run all 10 firmware lab examples and report heap/stack usage |
| `STATUS` | Report heap, stack margin, current file, filesystem, scroll and input state |
| `DEVICE` | Show rotation, calibration, phase, RGB/LDR configuration, brightness and colour settings |
| `ROTATE 180` or `ROTATE 1/3` | Flip the display or select a landscape orientation; touch mapping follows |
| `INVERT ON/OFF` | Correct the panel’s hardware colour inversion |
| `THEME DARK/LIGHT` | Select the UI palette |
| `CAL RESET` | Restore static touch calibration |
| `CAL x0 x1 y0 y1 swap ref` | Set validated raw endpoints, axis swap and reference screen rotation |
| `BRIGHTNESS 40..255` | Set manual backlight duty and disable automatic brightness |
| `RGB r g b activeLow` | Configure three free output GPIOs; all `-1` disables RGB |
| `LDR pin [dark bright]` | Set an ADC1 input; optional measured endpoints override the range |
| `LDRMODE INVERSE/NORMAL` | Select voltage-to-brightness direction and save it |
| `AUTOBRIGHT ON/OFF` | Enable/disable filtered LDR brightness when an input is configured |
| `EDITOR` | Return to the editor |
| any MATLAB expression | Execute in the current interpreter workspace |

Example upload:

```text
PUT hello
x=linspace(0,2*pi,100);
plot(x,sin(x)); grid on;
title('Hello CYD'); xlabel('Radians'); ylabel('sin(x)');
.END
RUN
```

Host helper (requires `pyserial`):

```bash
.venv/bin/python tools/minimat.py upload data/lab03_plotting.m --run
.venv/bin/python tools/minimat.py command TEST
.venv/bin/python tools/minimat.py command 'disp(fft([1 2 3 4]))'
```

Diagnostics: `TAP x y` injects an event into the same dispatcher used by physical touch; `TOUCH` reports raw XPT2046 readings; `SCREEN` emits a binary PPM read directly from LCD memory. `tools/capture.py` saves that PPM.

## Display, touch, and hardware configuration

Startup shows **“matlap interpruter”** in green at twice the original title size for two seconds, then a second two-second page with Abbas Fadhil, Ali Yasser, Hisham Al-Fateh, and Hassan Safaa. Text size is restored before opening the editor.

Edit [DeviceConfig.h](include/DeviceConfig.h) for the static profile:

```cpp
ScreenRotation = 3; // 1 = original; 3 = 180-degree flip
ScreenInverted = true;
LightTheme = false;
TouchRotation = 1; // XPT2046 sampling rotation, independent of TFT rotation
TouchCalibration{570, 3770, 280, 3850, true, 1}; // raw X 280..3850, Y 570..3770 before swap
StatusRgb{-1, -1, -1, false};
Backlight{-1, 4095, 0, false, 180, 40, 255};
```

Calibration fields are `x0, x1, y0, y1, swapAxes, referenceRotation`. Endpoints may be reversed; the reference says which screen orientation those endpoints were measured against. Switching the screen between 1 and 3 rotates both display and touch coordinates together. Saved settings survive reboots and firmware updates. Static fields are first-boot defaults; editing the static touch calibration or sampling rotation resets only calibration, while preserving colour, orientation, brightness and GPIO preferences. Older settings are migrated without discarding display preferences. Interactive calibration and runtime settings are stored together in a versioned, checksummed NVS blob. Invalid settings fall back to the static profile.

**Display inversion and theme are separate controls.** Inversion defaults to ON for the reported white-background/magenta-text panel behavior. Theme defaults to DARK. Both can be changed from the device settings menu or over Serial, and persist across reboot.

RGB output and LDR sampling are **still disabled in the normal interpreter defaults and last recorded production settings**. Diagnostics identified red GPIO4, green GPIO17, blue GPIO16 (active LOW), and LDR GPIO34; see [the handoff](HANDOFF.md#8-rgb-and-ldr-findings-and-production-integration) before enabling them. The known physical divider has an approximate 1.65 V dark limit; the generic brightness mapping described below is not a measured calibration of that divider.

RGB configuration is R/G/B GPIO order plus an active-low/common-anode flag. GPIO validation rejects flash, display/touch, UART, SD, input-only, duplicate and conflicting assignments. LDR inputs use ADC1 (32, 34, 35 or 39), with a divider output within 0–3.3 V. The default uses the complete nominal 0–3.3 V / 0–4095 ADC range in **inverse** mode: 0 V requests maximum brightness and 3.3 V requests minimum brightness. The adjacent **LDR: INVERSE/NORMAL** button or `LDRMODE` command reverses it. Measured dark/bright ADC endpoints can also be supplied. Automatic brightness uses smoothing and hysteresis, and never intentionally turns the backlight off. Its ON/OFF choice persists even before a pin is assigned: **Auto: WAIT PIN** keeps manual brightness and performs no ADC sampling until a valid pin is configured. Manual brightness overrides automatic mode. LEDC raw readback uses 256 for 100% duty even though the user setting is 255.

| Phase | RGB status colour |
| --- | --- |
| Boot | Blue |
| Ready / success | Green |
| Editing | Cyan |
| Running | Blinking blue |
| Waiting for input | Blinking amber |
| Saving | Magenta |
| Error | Red, retained until another action |
| Stopped | Amber |

Diagnostic `MAPTOUCH x y` reports the transformed point. `RAWTOUCH x y pressure` injects a raw sample into the production touch/calibration handler. `SPLASH 1/2` previews the same pages used at startup for LCD readback tests. These are software injection/preview tools; they do not simulate electrical contact with the panel.

## Interpreter

| Area | Implemented |
| --- | --- |
| Arrays | Real/complex scalars and 2D matrices; `[1 2;3 4]`; whitespace/comma concatenation; one-based column-major indexing; `A(:,end)`; logical-mask indexing; submatrix indexing and indexed assignment to existing arrays |
| Operators | `+ - * .* / ./ \ .\ ^ .^ ' .' :`; unary signs, comparisons, `& \| ~ && \|\|` |
| Construction | `linspace zeros ones eye rand reshape size length numel` |
| Maths | `sin cos tan exp sqrt log log10 abs angle real imag conj complex round fix floor ceil mod rem inv roots polyval` |
| Data | `sum mean min max median std sort diag tril triu fliplr flipud any all` |
| Scripts | `%` comments, `...` continuation, semicolon suppression, `clear clc who whos`, `disp fprintf input assert` |
| Control flow | Nested `for`, `while`, `if/elseif/else/end`, `break`, `continue`, `return` |
| Functions | Named `.m` functions with private workspaces and multiple outputs; single-expression anonymous `@(x)`/`@()` functions with captured values |
| Text/bits | Character arrays; `strcat double char upper lower num2str str2num str2double`; binary/hex/general-base conversion; `and or xor not bitand bitor bitxor` |
| Signals/control | Vector `conv fft ifft filter`; continuous-time proper real SISO `tf` and `step` |
| Plotting | `plot stem hold on/off grid on/off title xlabel ylabel figure clf axis legend subplot`; up to four subplot cells, including rectangular spans such as `subplot(2,2,3:4)` |
| Symbolic subset | `syms expand simplify subs solve diff int limit symsum`; polynomial/elementary expressions and the guided symbolic examples in experiments 8–9 |

`std(A,w,dim)` supports sample (`w=0`) and population (`w=1`) normalization. `str2double` parses numeric text without evaluating expressions; `str2num` evaluates the supported expression subset. Semicolons suppress printing while preserving `ans` updates. See the [interpreter edge-case review](docs/interpreter-review.md) for corrected cases, regression coverage and remaining grammar limits.

Plots auto-scale finite values, clip lines to axes, include zero for stems, and support MATLAB color/style strings and legends. The compact screen uses solid lines and circular markers; dash patterns are not reproduced.

This is a bounded educational subset, **not full MATLAB or its toolboxes**:

- Numeric matrices use `complex<float>`; use tolerances around `1e-4` rather than the manual's desktop-double `1e-10` checks. Symbolic expression evaluation uses double precision internally; final numeric arrays remain floats.
- Each array: 2048 elements. Workspace: 8192 elements and 96 names. Script: 16 KiB. Figure: 8192 points, eight curves per axes, four subplot cells. Limits produce diagnostics. Token-heavy scripts can exhaust parser memory before reaching 16 KiB; this produces a recoverable memory error. Workspace limits also apply to symbolic declarations, loop variables and arrays retained by anonymous functions. Shared capture environments count once; at most 96 distinct environments and eight nested capture levels are retained.
- Expression nesting: 12; executing blocks: 8; function call depth: 4. A separate hardware stack-headroom check can stop a deeply combined expression sooner. Execution stops after 200,000 checkpoints; Stop remains available through cooperative callbacks.
- Matrix division scales rows and solves square nonsingular systems, rejecting unresolved pivots at float precision. Roots must pass a scaled residual check. Nonfinite filter results and transfer-function coefficients are rejected. [Numerical design and board benchmark](docs/numerics.md) explain the accuracy/memory tradeoffs.
- Matrix powers require square arrays and integer exponents from -64 to 64. There is no automatic array growth or implicit expansion beyond scalars.
- FFT/IFFT use radix-2 FFTs for power-of-two lengths and a double-accumulated direct DFT otherwise, supporting arbitrary vector lengths and optional transform length. The arbitrary-length fallback is intended for short lab signals. `filter` starts with zero state.
- `tf` accepts proper real continuous-time SISO systems of order at most eight. `step` uses a subdivided RK4 controllable-canonical realization and requires increasing time samples starting at zero. An unassigned `step(...)` draws the response; assigned calls return samples. It is not a general Control System Toolbox implementation.
- Symbolic algebra limits polynomial degree to 16 and expanded terms to 128. `solve` handles one-variable polynomials (numeric roots), Newton iteration for elementary equations, and two-equation systems where the second equation is linear in the second variable. Elementary polynomial/trigonometric/exponential integrals, convergent sampled limits, and bounded series are supported. Unsupported algebra raises an error instead of inventing an answer.
- A single current figure is retained; `figure` starts a fresh figure. There is no desktop window manager, symbolic toolbox package, cells/structs, objects, or arbitrary MATLAB toolbox support.

## Built-in labs

1. Creating/indexing vectors and matrices
2. Statistics, sorting, and array operators
3. RC circuit plots
4. Complex RLC impedance and power factor
5. Decisions and formatted script output
6. Loops and a two-output function
7. Text, ASCII, bases, and bit masks
8. Linear systems, roots, symbolic algebra, and anonymous functions
9. Symbolic/numerical derivatives, integrals, limits, and series
10. Communication signals, moving-average filter, FFT round trip, convolution, and transfer-function step response

The examples are adaptations of the project's laboratory manual, with assertions for their expected results. They do not reproduce every exercise in the manual.

## Build and flash

```bash
uv venv --python 3.12 .venv
uv pip install --python .venv/bin/python platformio pyserial
python3 tools/embed_labs.py
.venv/bin/pio run
.venv/bin/pio run -t upload --upload-port /dev/ttyUSB0
.venv/bin/pio device monitor --baud 115200
```

Normal PlatformIO application uploads preserve NVS settings. The merged full-flash image replaces NVS; use it for a fresh installation.

The compiled firmware embeds the labs, so `uploadfs` is unnecessary. Do not use `uploadfs` on a board containing scripts you want to keep: it replaces the filesystem. A blank filesystem is formatted on first mount; normal boots preserve files. The partition table reserves two 1.875 MiB application slots and 192 KiB for LittleFS.

The pin profile is specifically for the 2.4-inch **S024R**, not the common 2.8-inch S028R. Display/touch share HSPI: SCLK 14, MOSI 13, MISO 12; TFT CS 15, DC 2, no reset GPIO; XPT2046 CS 33, IRQ 36; backlight 27. TFT_eSPI uses its alternative ILI9341 initialization. The shared-bus adapter restores full duplex before XPT2046 reads because TFT_eSPI sets transmit-only mode during drawing. The pin map follows the [Sunton board definition](https://github.com/rzeldent/platformio-espressif32-sunton/blob/main/esp32-2432S024R.json).

Compiled application and merged flash images are in `output/firmware/`; address instructions are included there.

## Verification

```bash
./tools/test_native.sh
.venv/bin/python tools/verify_board.py
```

Native tests use AddressSanitizer, UndefinedBehaviorSanitizer and float-cast-overflow checks, numerical residual checks, symbolic examples, user functions, control flow, resource-limit/error recovery checks, and 3000 malformed scripts. Hardware verification installs and reads back the `.m` files, executes every lab from LittleFS, repeats the ROM suite, exercises keyboard/menu dispatch, saving/loading, input, cancellation, and recovery from errors. **The hardware verifier overwrites the named bundled lab files and creates test scripts.** Close serial monitors before running it.

The six workflow upgrades are covered by `tests/upgrades.cpp` and the actual-device tap tests in `tools/verify_upgrades.py`, including all ten guided experiments. The hardware test temporarily changes the editor and creates uniquely named scripts, then restores the editor and removes its files.

`tests/recovery.cpp` injects failures during named/anonymous function parameter binding and verifies caller variables, handles and call depth are restored. `tools/verify_run_recovery.py` checks immediate execution/reboot recovery through Run, Clear & Run, console and TEST, plus idle source/filename recovery and failed-parameter recovery on the actual board.

`tools/verify_resource_edges.py` checks parser-memory exhaustion, workspace limits, execution-budget exhaustion and recovery on the real board. It backs up/restores the editor and removes only its uniquely named files; the full execution-limit check can take about a minute.

Device-specific edge cases are exercised by `tools/verify_device_review.py`; calibration/rotation, colour settings, startup timing, empty files, quick-save recovery, input hitboxes, oversized USB lines/uploads, and numeric conversion failures are checked on the ESP32. `tools/verify_settings_persistence.py` additionally tests preservation across a firmware upgrade and repeated real reboots, including pending-auto mode and inverse/normal direction.

The [verification report](docs/verification/README.md) links the test output, firmware hashes, and LCD readbacks. LCD memory readback verifies rendered content; injected taps exercise firmware event routing. These do not substitute for physically pressing the resistive panel with a stylus.
