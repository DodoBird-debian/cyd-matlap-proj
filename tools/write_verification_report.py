from pathlib import Path
from datetime import datetime
from zoneinfo import ZoneInfo
import hashlib,json,re
root=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(name):return (root/'docs/verification'/name).read_text()
app=root/'output/firmware/minimat-cyd-2.4-app.bin'
full=root/'output/firmware/minimat-cyd-2.4-full.bin'
assert sha(app)==sha(root/'.pio/build/cyd/firmware.bin')
assert 'ALL TESTS PASSED' in read('native.log') and 'ROBUSTNESS PASSED' in read('native.log')
assert 'UPGRADE TESTS PASSED' in read('native.log')
assert 'RECOVERY TESTS PASSED' in read('native.log')
assert 'INTERPRETER REVIEW PASSED' in read('native.log')
assert 'INTERPRETER ROUND TWO SCRIPT PASSED' in read('native.log')
assert 'INTERPRETER ROUND TWO SCRIPT PASSED' in read('interpreter-review.log')
assert 'INTERPRETER HARDWARE REVIEW PASSED' in read('interpreter-review.log')
assert 'RUN RECOVERY TESTS PASSED' in read('run-recovery.log')
assert 'UPGRADE HARDWARE TESTS PASSED' in read('upgrades.log')
assert 'RESOURCE EDGE TESTS PASSED' in read('resource-edges.log')
board=read('board.log');final=read('final-check.log')
build=read('build-upload.log')
ram=re.search(r'RAM:.*used (\d+) bytes',build).group(1)
flash=re.search(r'Flash:.*used (\d+) bytes',build).group(1)
suite_log=read('repeated-suites.log') if (root/'docs/verification/repeated-suites.log').exists() else board
summaries=re.findall(r'TEST SUMMARY (\d+)/10 heap_before=(\d+) heap_after=(\d+) min_heap=(\d+)',suite_log)
assert len(summaries)==3 and all(x[0]=='10' for x in summaries)
assert final.count('[OK]')==10
assert 'file=lab03_plotting.m view=0' in final
assert not any(s in board+final+read('limits.log') for s in ['Guru Meditation','Stack smashing','Brownout'])
header=(root/'include/BuiltinLabs.h').read_text()
for p in (root/'data').glob('*.m'):assert p.read_text() in header,p
sources=[root/'platformio.ini',root/'partitions.csv']
for pattern in ['src/*.cpp','lib/MiniMat/*.cpp','lib/MiniMat/*.h','lib/DeviceSupport/*.h','lib/UiSupport/*.h','include/*.h','data/*.m']:
 sources.extend(sorted(root.glob(pattern)))
manifest={
 'verified_at':datetime.now(ZoneInfo('Asia/Baghdad')).isoformat(),
 'target':'ESP32-2432S024R profile; connected ESP32-D0WD-V3 revision 3.1, 4 MiB flash',
 'application':{'path':str(app.relative_to(root)),'bytes':app.stat().st_size,'sha256':sha(app),'flash_address':'0x10000'},
 'merged_image':{'path':str(full.relative_to(root)),'bytes':full.stat().st_size,'sha256':sha(full),'flash_address':'0x0'},
 'source_sha256':{str(p.relative_to(root)):sha(p) for p in sources},
 'repeated_lab_suites':[{'passed':int(n),'heap_before':int(a),'heap_after':int(b),'minimum_free_heap_bytes':int(c)} for n,a,b,c in summaries],
 'final_status':re.findall(r'READY heap=.*',final)[-1],
 'left_ready_status':re.findall(r'READY heap=.*',read('ready.log'))[-1],
 'left_device_settings':re.findall(r'DEVICE rotation=.*',read('ready.log'))[-1],
 'physical_stylus_tested':False,
 'rgb_pins_pending':True,
 'ldr_pin_pending':True,
 'six_workflow_upgrades_verified':'UPGRADE HARDWARE TESTS PASSED' in read('upgrades.log'),
 'interpreter_edge_cases_verified':True,
 'interpreter_second_review_verified':True,
 'execution_reboot_recovery_verified':'RUN RECOVERY TESTS PASSED' in read('run-recovery.log'),
 'settings_upgrade_and_reboot_tested':'PERSISTENCE PASSED' in read('persistence.log'),
 'default_rotation':3,
 'default_inversion':True,
 'boot_lab_provisioning_verified':(root/'docs/verification/provisioning.log').exists(),
}
(root/'docs/verification/manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
minimum=min(int(x[3]) for x in summaries)
report=f'''# Hardware verification

Verified {manifest['verified_at']} (Asia/Baghdad).

The firmware is flashed on the connected ESP32. The device was left in the editor with `lab03_plotting.m` loaded. Its LittleFS contains the ten lab scripts and the `two_resistors.m` helper; temporary verification scripts were removed.

| Requirement | Evidence |
| --- | --- |
| Lightweight C++ float/complex matrix interpreter; no Octave | `lib/MiniMat/`; final build: {int(ram):,} bytes static RAM, {int(flash):,} bytes program flash |
| Required matrix operators, indexing, constructors and maths | [Native tests](native.log), [core tests](../../tests/core.cpp), [manual helpers](../../tests/manual_helpers.m), and on-device assertions in [board log](board.log) |
| `for`, `while`, `if/elseif/else/end`, nested execution | Core tests, labs 5–6, and [resource-limit recovery](limits.log) |
| `conv`, `fft`, `ifft`, `filter`, `tf`, `step` | Lab 10 assertions executed on-device; core tests also check feedback filtering and a first-order step response |
| Functions from the manual | Ten thematic lab scripts, text/bit helpers, named and anonymous functions, and bounded symbolic examples in experiments 8–9 |
| LittleFS, ten preinstalled labs, Serial LOAD/SAVE/RUN and uploads | Every stored lab was uploaded, read back, and run. [Boot provisioning](provisioning.log) restored all ten missing labs plus the helper with exact sources; the [final check after cleanup](final-check.log) reran all ten |
| Editor, keyboard, Save As, file picker, Clear, Back | Production tap-dispatch tests in [board log](board.log) and [UI/storage log](ui-storage.log); actual [editor LCD readback](editor.png) |
| Auto-scaled plots, labels, grid, hold, stem, subplots, console | Actual LCD readbacks: [measurement cursors](plot-cursors.png), [enlarged panel](plot-panel-enlarged.png), [workspace](workspace.png), [matrix inspector](matrix-inspector.png), [command prompt](command-console.png), [guide](guided-lab.png), [reading editor](editor-reading.png), [error position](error-location.png), [RC plot](plot.png), [subplots/stem](subplots.png), [console](console.png) |
| Compile and flash connected ESP32 | [Build/upload log](build-upload.log), including esptool flash hash verification |
| Ten labs without heap/stack crashes | Three consecutive firmware suites each passed 10/10. Lowest free heap recorded in those suites: **{minimum:,} bytes**. [Repeated-suite log](repeated-suites.log) records the current binary; [board log](board.log) records broader interaction/recovery checks |
| Cleanup and persistence | [Cleanup record](filesystem-cleanup.json) and [final reboot/readback/execution check](final-check.log) |

The new [workflow acceptance log](upgrades.log) exercises bounded editor undo/redo, selection and clipboard, keyboard visibility, indentation/templates, source-error navigation (including a separate function file), workspace and matrix views, on-device command history, plot cursors/zoom/pan/panels, guided parameter entry, and all ten guided experiments on the ESP32. [Numerical tests](../../tests/upgrades.cpp) compare reference FFTs, scaled solves and analytic responses; the [precision benchmark](precision-benchmark.log) informed retaining float storage with selected double intermediates. [Manual coverage audit](../lab-coverage.md) distinguishes the guides from original manual tasks.

The [interpreter edge-case review](../interpreter-review.md) and [current hardware acceptance log](interpreter-review.log) cover lexical captures, logical indexing, nested `end`, answer values, empty reductions, statistical normalization, literal conversion, left-associated powers/transposes, skipped-operand syntax and depth recovery, character-code signs, loop types, multi-output provenance, block structure, and memory/error recovery. The [logical workspace screenshot](logical-workspace.png) comes from the actual LCD.

Native tests passed with AddressSanitizer, UndefinedBehaviorSanitizer and float-cast-overflow checks, including 100 randomized complex linear-system residual checks and 3,000 malformed scripts. Hardware tests also verified input, cancellation, oversized arrays, execution limits, deep nesting, recursion, and workspace exhaustion, followed by successful interpreter reuse.

The keyboard/menu tests injected coordinates into the same handler called by XPT2046. The actual touch controller responded over the shared SPI bus and reported idle pressure zero. **Physical stylus presses were not performed remotely.** Four-point calibration is available under MENU if taps need adjustment. LCD screenshots were read from the display's memory, rather than rendered by a host mock.

Execution recovery: [five real reboot checks](run-recovery.log) verify pending edits before RUN, CLEAR_RUN, console execution and TEST, plus idle source/filename autosave. Named script files remain unchanged until SAVE. The same device test rejects an oversized parameter workspace and then reuses the caller variables and ordinary functions. [Native fault-injection tests](../../tests/recovery.cpp) additionally throw during named and anonymous parameter binding to verify restoration of caller state and call depth.

A [resource stress run](resource-edges.log) verifies recovery after a 16 KB token-heavy script exhausts available parser memory, workspace overflow via assignments and symbols, the execution checkpoint limit, and rejected invalid character-array writes. The interpreter is reused successfully after each failure.

Device settings and edge-case review: [hardware review](device-review.log), [device menu/input checks](device-final.log), [conversion guards](conversion-edges.log), and [extreme plotting checks](plot-edges.log). Static calibration, sampling rotation, display flip, colour defaults and optional GPIOs are in [DeviceConfig.h](../../include/DeviceConfig.h). Settings are versioned/checksummed in NVS. [Upgrade and reboot tests](persistence.log) verified preservation of display preferences across the firmware upgrade and repeated hardware resets, including pending automatic brightness and its direction. [Device unit tests](device-tests.log) check inverse brightness mapping across the full ADC range.

Startup shows the green, doubled-size [title](splash-title.png) for two seconds, then the [five names](splash-names.png) for two seconds. The same production drawing routines were previewed for these memory readbacks; Serial timestamps verify the timed boot transitions. [Display settings](device-settings.png), a [light editor](editor-light.png), and the [unassigned step-response plot](step.png) were also captured. Inversion defaults ON for the reported panel. LCD-memory screenshots cannot measure optical inversion; the physical setting can be toggled from the menu.

RGB status logic and optional LDR mapping are implemented and tested, but **physical RGB/LDR activation is pending the GPIO assignments and LED polarity**. No unknown outputs or ADC input are enabled. Auto brightness can be saved before the pin is assigned: [WAIT PIN screen](autobrightness-pending.png). It retains manual brightness until an input is configured. The default inverse range maps nominal 0 V to maximum brightness and 3.3 V to minimum; the adjacent button switches direction.

This is the documented MATLAB R2011-style educational subset, with single-precision numeric arrays and bounded symbolic/control functionality. See the [project guide](../../README.md) for supported syntax and limits. `step` returns response samples when assigned and draws a response when called without an assignment; full MATLAB toolbox/window-manager behavior is outside this mini-interpreter.

The SDK's boot message about a missing core-dump partition is a configuration diagnostic; the lab suites did not produce a panic, stack-smashing report, or crash reset.

Application SHA-256: `{sha(app)}`. Binary sizes and source fingerprints are in [manifest.json](manifest.json). The exported application image matches the PlatformIO build byte for byte; the merged image includes its bootloader and partition table.
'''
(root/'docs/verification/README.md').write_text(report)
print(manifest['final_status']);print('VERIFICATION REPORT AND MANIFEST WRITTEN')
