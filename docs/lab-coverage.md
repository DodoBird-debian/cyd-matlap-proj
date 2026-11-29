# Lab coverage audit

The local Computer II manual contains ten experiments, despite its PDF filename. This audit compares its task headings with the interpreter and bundled sources. The original PDF and extracted text remain local reference inputs and are not redistributed.

Each on-device guide provides an objective, expected result, a bounded numeric parameter form, a generated editable personal copy, and executable assertions. The original embedded source has a separate read-only viewer. Guided experiments are representative exercises, not a transcription of the whole manual.

| Experiment | Guided experiment | Additional original-lab coverage | Known adaptation |
| --- | --- | --- | --- |
| 1 | Copy/index an energy table; change one reading | Rows, columns, colon, index lists, safe copies | Embedded table values differ from the manual |
| 2 | Resistor power versus voltage | Table summaries, rounding, sorting, array versus matrix operators | Guided parameter form focuses on power |
| 3 | RC charging and time constant | Plot styles, legends, subplots, sampled curves | One retained figure; markers/styles simplified |
| 4 | RLC impedance versus frequency | Complex arithmetic, phase, conjugation, power factor | Guided form exposes frequency; other component values are editable in the copy |
| 5 | Resistor rating decision | Input, fprintf, if/elseif/else | Manual task 3.4 uses switch/case, currently unsupported; rewrite it as if/elseif/else |
| 6 | Loop-generated resistor powers | while, continue/break, named two-output function | Functions live in separate .m files |
| 7 | Integer to binary/hex round trip | Text/codes, logical arrays, bit masks | Guided input restricted to an integer 0..255 |
| 8 | Mesh currents, residual and polynomial roots | Bounded symbolic simplify/expand/subs/solve; anonymous functions | Numeric roots instead of general exact algebraic solutions; float tolerances replace 1e-10 |
| 9 | Charge/current derivative and trapezoid integral | Polynomial/partial derivatives, bounded integrals, limits, series | Symbolic subset and degree/term limits apply |
| 10 | Noise filtering and FFT spectrum | Original lab exercises filter, convolution, step response; manual API supports sampling/quantization/AM/channel scripts | The guide adds FFT; it does not reproduce every manual sampling, quantization or AM task |

## Task inventory

“Available” below means the command families are implemented. It does not claim that each original task or its homework answers was executed verbatim. Native and device verification exercise the embedded labs and new generated guides; those tests are linked in the verification report.

### Experiment 1

| Manual item | Status in this project |
| --- | --- |
| 3.1: Quick start | Available command families; embedded adaptation covers selected examples |
| 3.2: Vectors and number sequences | Available command families; embedded adaptation covers selected examples |
| 3.3: A data table | Available command families; embedded adaptation covers selected examples |
| 3.4: Whole rows, whole columns and end | Available command families; embedded adaptation covers selected examples |
| 3.5: Blocks, lists and ranges | Available command families; embedded adaptation covers selected examples |
| Lab exercise: data analysis and corrections | Personal script; original exercise not supplied as a guided preset |
| Homework 1 | Independent work; not supplied as solved homework |
| Homework 2 | Independent work; not supplied as solved homework |
| Homework 3 | Independent work; not supplied as solved homework |
| Homework 4 | Independent work; not supplied as solved homework |
| Homework 5: Challenge | Independent work; not supplied as solved homework |

### Experiment 2

| Manual item | Status in this project |
| --- | --- |
| 3.1: Describe the data and build arrays | Available command families; embedded adaptation covers selected examples |
| 3.2: Summarise and order the table | Available command families; embedded adaptation covers selected examples |
| 3.3: Parts of a matrix and the dot rule | Available command families; embedded adaptation covers selected examples |
| 3.4: Radians, rounding and a condition | Available command families; embedded adaptation covers selected examples |
| Lab exercise: data analysis and corrections | Personal script; original exercise not supplied as a guided preset |
| Homework 1 | Independent work; not supplied as solved homework |
| Homework 2 | Independent work; not supplied as solved homework |
| Homework 3 | Independent work; not supplied as solved homework |
| Homework 4 | Independent work; not supplied as solved homework |
| Homework 5: Challenge | Independent work; not supplied as solved homework |

### Experiment 3

| Manual item | Status in this project |
| --- | --- |
| 3.1: Plot measured data | Available command families; embedded adaptation covers selected examples |
| 3.2: Calculate a signal and compare the number of points | Available command families; embedded adaptation covers selected examples |
| 3.3: Two curves, styles and a legend | Available command families; embedded adaptation covers selected examples |
| 3.4: Several graphs in one figure | Available command families; embedded adaptation covers selected examples |
| Lab exercise 1: Battery discharge | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 2: Two signals | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 3: Find and correct the mistakes | Can be entered as a personal script; original task not supplied as a guided preset |
| Homework 1 | Independent work; not supplied as solved homework |
| Homework 2 | Independent work; not supplied as solved homework |
| Homework 3 | Independent work; not supplied as solved homework |
| Homework 4 | Independent work; not supplied as solved homework |
| Homework 5: Challenge | Independent work; not supplied as solved homework |

### Experiment 4

| Manual item | Status in this project |
| --- | --- |
| 3.1: Complex numbers, size and angle | Available command families; embedded adaptation covers selected examples |
| 3.2: Arithmetic and polar form | Available command families; embedded adaptation covers selected examples |
| 3.3: The impedance of a coil and a capacitor at 50 Hz | Available command families; embedded adaptation covers selected examples |
| 3.4: A series-parallel circuit | Available command families; embedded adaptation covers selected examples |
| Lab exercise 1: Complex data | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 2: A coil in series with a resistor | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 3: A capacitor in a parallel branch | Can be entered as a personal script; original task not supplied as a guided preset |
| Homework 1 | Independent work; not supplied as solved homework |
| Homework 2 | Independent work; not supplied as solved homework |
| Homework 3 | Independent work; not supplied as solved homework |
| Homework 4 | Independent work; not supplied as solved homework |
| Homework 5: Challenge | Independent work; not supplied as solved homework |

### Experiment 5

| Manual item | Status in this project |
| --- | --- |
| 3.1: A first script: the power in a resistor | Available command families; embedded adaptation covers selected examples |
| 3.2: Overloaded or safe? if and else | Available command families; embedded adaptation covers selected examples |
| 3.3: Logic levels: if, elseif and else | Available command families; embedded adaptation covers selected examples |
| 3.4: Choosing a range: switch | Unsupported syntax; use if/elseif/else |
| Lab exercise 1: A supply selector | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 2: Find and correct the faulty script | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 3: Resistor tolerance | Can be entered as a personal script; original task not supplied as a guided preset |
| Homework 1 | Independent work; not supplied as solved homework |
| Homework 2 | Independent work; not supplied as solved homework |
| Homework 3 | Independent work; not supplied as solved homework |
| Homework 4 | Independent work; not supplied as solved homework |
| Homework 5: Challenge | Independent work; not supplied as solved homework |

### Experiment 6

| Manual item | Status in this project |
| --- | --- |
| 3.1: A power table with for, and keeping the results | Available command families; embedded adaptation covers selected examples |
| 3.2: A total with for, checked with sum, and continue | Available command families; embedded adaptation covers selected examples |
| 3.3: A voltage that falls: while | Available command families; embedded adaptation covers selected examples |
| 3.4: Your own function | Available command families; embedded adaptation covers selected examples |
| Lab exercise 1: From repeated lines to a loop | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 2: Find and correct the faulty script | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 3: A function and a loop: a wire | Can be entered as a personal script; original task not supplied as a guided preset |
| Homework 1 | Independent work; not supplied as solved homework |
| Homework 2 | Independent work; not supplied as solved homework |
| Homework 3 | Independent work; not supplied as solved homework |
| Homework 4 | Independent work; not supplied as solved homework |
| Homework 5: Challenge | Independent work; not supplied as solved homework |

### Experiment 7

| Manual item | Status in this project |
| --- | --- |
| 3.1: Text, positions and codes | Available command families; embedded adaptation covers selected examples |
| 3.2: Text and numbers | Available command families; embedded adaptation covers selected examples |
| 3.3: Number bases and bits as numbers | Available command families; embedded adaptation covers selected examples |
| 3.4: Logic on bits and the bit functions | Available command families; embedded adaptation covers selected examples |
| Lab exercise 1: A word from codes | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 2: A device code | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 3: A status number | Can be entered as a personal script; original task not supplied as a guided preset |
| Homework 1: Text | Independent work; not supplied as solved homework |
| Homework 2: Text and numbers | Independent work; not supplied as solved homework |
| Homework 3: Number bases | Independent work; not supplied as solved homework |
| Homework 4: Logic on bits | Independent work; not supplied as solved homework |
| Homework 5: Challenge: A word from eight switches | Independent work; not supplied as solved homework |

### Experiment 8

| Manual item | Status in this project |
| --- | --- |
| 3.1: Two and three equations | Available command families; embedded adaptation covers selected examples |
| 3.2: Mesh currents of a bridge circuit | Available command families; embedded adaptation covers selected examples |
| 3.3: Roots of polynomials | Available command families; embedded adaptation covers selected examples |
| 3.4: Symbols, expand, simplify and subs | Available command families; embedded adaptation covers selected examples |
| 3.5: Solve and double | Available command families; embedded adaptation covers selected examples |
| Lab exercise 1: A circuit with two meshes | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 2: Repair the command | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 3: Exact solutions | Can be entered as a personal script; original task not supplied as a guided preset |
| Homework 1: Three equations | Independent work; not supplied as solved homework |
| Homework 2: Roots | Independent work; not supplied as solved homework |
| Homework 3: A three-mesh circuit | Independent work; not supplied as solved homework |
| Homework 4: Symbols | Independent work; not supplied as solved homework |
| Homework 5: Challenge: The load that absorbs 10 W | Independent work; not supplied as solved homework |

### Experiment 9

| Manual item | Status in this project |
| --- | --- |
| 3.1: Derivatives of a polynomial | Available command families; embedded adaptation covers selected examples |
| 3.2: Partial derivatives | Available command families; embedded adaptation covers selected examples |
| 3.3: Integrals | Available command families; embedded adaptation covers selected examples |
| 3.4: Limits | Available command families; embedded adaptation covers selected examples |
| 3.5: Series | Available command families; embedded adaptation covers selected examples |
| Lab exercise 1: Current from charge | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 2: An area | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 3: A correction and a final value | Can be entered as a personal script; original task not supplied as a guided preset |
| Homework 1: Derivatives | Independent work; not supplied as solved homework |
| Homework 2: Limits and series | Independent work; not supplied as solved homework |
| Homework 3: Inductor voltage | Independent work; not supplied as solved homework |
| Homework 4: Area and volume | Independent work; not supplied as solved homework |
| Homework 5: Challenge: The change in charge of a capacitor | Independent work; not supplied as solved homework |

### Experiment 10

| Manual item | Status in this project |
| --- | --- |
| 3.1: Generate and plot a signal | Available command families; embedded adaptation covers selected examples |
| 3.2: Sampling | Available command families; embedded adaptation covers selected examples |
| 3.3: Quantize | Available command families; embedded adaptation covers selected examples |
| 3.4: Fixed noise, SNR and a moving average | Available command families; embedded adaptation covers selected examples |
| 3.5: AM and a small channel | Available command families; embedded adaptation covers selected examples |
| Lab exercise 1: Sampling | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 2: Quantization | Can be entered as a personal script; original task not supplied as a guided preset |
| Lab exercise 3: A small channel | Can be entered as a personal script; original task not supplied as a guided preset |
| Homework 1: Read a signal | Independent work; not supplied as solved homework |
| Homework 2: Is the rate high enough? | Independent work; not supplied as solved homework |
| Homework 3: How many bits? | Independent work; not supplied as solved homework |
| Homework 4: Window size | Independent work; not supplied as solved homework |
| Homework 5: Challenge: Quantize, modulate and send a message | Independent work; not supplied as solved homework |

## Validation

`tests/upgrades.cpp` runs every generated guide at its minimum, default and maximum input, checks FFTs against an independent double reference DFT, tests scaled solves and analytic step responses, and verifies editor/plot models. `tools/verify_upgrades.py` runs the ten guided experiments through the actual touch dispatcher and exercises editor, console, workspace, error navigation and plot controls on the ESP32.
