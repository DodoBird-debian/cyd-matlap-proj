# Hardware verification

Verified 2026-11-29T08:03:50.825606+03:00 (Asia/Baghdad).

The firmware is flashed on the connected ESP32. The device was left in the editor with `lab03_plotting.m` loaded. Its LittleFS contains the ten lab scripts and the `two_resistors.m` helper; temporary verification scripts were removed after checking their contents.

| Requirement | Evidence |
| --- | --- |
| Lightweight C++ float/complex matrix interpreter; no Octave | `lib/MiniMat/`; final build: 29,272 bytes static RAM, 795,161 bytes program flash |
| Required matrix operators, indexing, constructors and maths | [Native tests](native.log), [core tests](../../tests/core.cpp), [manual helpers](../../tests/manual_helpers.m), and on-device assertions in [board log](board.log) |
| `for`, `while`, `if/elseif/else/end`, nested execution | Core tests, labs 5–6, and [resource-limit recovery](limits.log) |
| `conv`, `fft`, `ifft`, `filter`, `tf`, `step` | Lab 10 assertions executed on-device; core tests also check feedback filtering and a first-order step response |
| Functions from the manual | Ten thematic lab scripts, text/bit helpers, named and anonymous functions, and bounded symbolic examples in experiments 8–9 |
| LittleFS, ten preinstalled labs, Serial LOAD/SAVE/RUN and uploads | Every stored lab was uploaded, read back, and run. [Boot provisioning](provisioning.log) restored all ten missing labs plus the helper with exact sources; the [final check after cleanup](final-check.log) reran all ten |
| Editor, keyboard, Save As, file picker, Clear, Back | Production tap-dispatch tests in [board log](board.log) and [UI/storage log](ui-storage.log); actual [editor LCD readback](editor.png) |
| Auto-scaled plots, labels, grid, hold, stem, subplots, console | Actual LCD readbacks: [RC plot](plot.png), [subplots/stem](subplots.png), [console](console.png) |
| Compile and flash connected ESP32 | [Build/upload log](build-upload.log), including esptool flash hash verification |
| Ten labs without heap/stack crashes | Three consecutive firmware suites each passed 10/10. Lowest free heap recorded in those suites: **241,936 bytes**. [Repeated-suite log](repeated-suites.log) records the current binary; [board log](board.log) records broader interaction/recovery checks |
| Cleanup and persistence | [Cleanup record](filesystem-cleanup.json) and [final reboot/readback/execution check](final-check.log) |

Native tests passed with AddressSanitizer, UndefinedBehaviorSanitizer and float-cast-overflow checks, including 100 randomized complex linear-system residual checks and 3,000 malformed scripts. Hardware tests also verified input, cancellation, oversized arrays, execution limits, deep nesting, recursion, and workspace exhaustion, followed by successful interpreter reuse.

The keyboard/menu tests injected coordinates into the same handler called by XPT2046. The actual touch controller responded over the shared SPI bus and reported idle pressure zero. **Physical stylus presses were not performed remotely.** Four-point calibration is available under MENU if taps need adjustment. LCD screenshots were read from the display's memory, rather than rendered by a host mock.

Device settings and edge-case review: [hardware review](device-review.log), [device menu/input checks](device-final.log), [conversion guards](conversion-edges.log), and [extreme plotting checks](plot-edges.log). Static calibration, sampling rotation, display flip, colour defaults and optional GPIOs are in [DeviceConfig.h](../../include/DeviceConfig.h). Settings are versioned/checksummed in NVS.

Startup shows the green, doubled-size [title](splash-title.png) for two seconds, then the [five names](splash-names.png) for two seconds. The same production drawing routines were previewed for these memory readbacks; Serial timestamps verify the timed boot transitions. [Display settings](device-settings.png), a [light editor](editor-light.png), and the [unassigned step-response plot](step.png) were also captured. Inversion defaults ON for the reported panel. LCD-memory screenshots cannot measure optical inversion; the physical setting can be toggled from the menu.

RGB status logic and optional LDR mapping are implemented and tested, but **physical RGB/LDR activation is pending the GPIO assignments and LED polarity**. No unknown outputs or ADC input are enabled.

This is the documented MATLAB R2011-style educational subset, with single-precision numeric arrays and bounded symbolic/control functionality. See the [project guide](../../README.md) for supported syntax and limits. `step` returns response samples when assigned and draws a response when called without an assignment; full MATLAB toolbox/window-manager behavior is outside this mini-interpreter.

The SDK's boot message about a missing core-dump partition is a configuration diagnostic; the lab suites did not produce a panic, stack-smashing report, or crash reset.

Application SHA-256: `98fc5819787c4cc0f78466ee3e71baae37336bb9732c06d3d13255a6fbcaa09e`. Binary sizes and source fingerprints are in [manifest.json](manifest.json). The exported application image matches the PlatformIO build byte for byte; the merged image includes its bootloader and partition table.
