# FloatMega328P Verification and Benchmarks

This directory contains host-side Python validators and UART readers for the
ATmega328P and FPGA system.

## Default serial settings

- Port: `COM9`
- Baud: `115200`

All Python tools accept `--port` and most accept `--baud`. Pass `PORT` and
`MONITOR_BAUD` to Makefile flash targets as needed:

```bash
cd ATmega328P
make flash-kalman PORT=COM9 MONITOR_BAUD=115200
```

Do not run a serial monitor and a Python verifier on the same COM port
simultaneously.

## Verification tools

| Tool | Firmware | Purpose |
| --- | --- | --- |
| `rand_scoreboard.py` | `rand_scoreboard.cpp` | Random 64-bit transactions against an RTL-compatible reference |
| `benchmark.py` | `benchmark.cpp` | Native, sequential-FPGA, and batched-FPGA primitive operations |
| `stress_test.py` | `stress_test.cpp` | 100,000-operation sequential stress test |
| `kalman.py` | `kalman.cpp` | Two-state Kalman filter comparison |
| `newton_raphson.py` | `newton_raphson.cpp` | Square-root iteration trace |
| `newton_raphson_benchmark.py` | `newton_raphson_benchmark.cpp` | Native, hybrid, and fully batched square-root benchmark |
| `gauss_jordan.py` | `gauss_jordan.cpp` | 2x2 Gauss-Jordan native/offload demo |
| `gauss_jordan_benchmark.py` | `gauss_jordan_benchmark.cpp` | Matrix scaling benchmark |
| `float_calculator.py` | `calculator_bridge.cpp` | Tkinter interactive calculator |

## Randomized UART scoreboard

```bash
cd ATmega328P
make flash-rand-scoreboard PORT=COM9
cd ..
python verification/rand_scoreboard.py --port COM9 --baud 115200 --count 1000 --seed 12345
```

The UART command is 17 bytes:

```text
[opcode][operand A: 8 bytes][operand B: 8 bytes]
```

The response is 9 bytes:

```text
[status][result: 8 bytes]
```

The Python reference flushes subnormal operands and results, models overflow,
unsupported operands, divide-by-zero status, and round-to-nearest ties-to-even.
Use `--seed` to reproduce a run and `--no-unsupported` to generate only finite,
non-special operands.

## Algorithm and application checks

### Kalman filter

```bash
cd ATmega328P
make flash-kalman PORT=COM9
```

The firmware tests native AVR, sequential-FPGA, hybrid-batched FPGA, and fully
batched FPGA paths across 1, 2, and 4 filters. Each filter runs for 64
iterations, with 23 floating-point operations per step. The validator reports
ULP divergence and FPGA status errors.

### Newton-Raphson

```bash
cd ATmega328P
make flash-newton-raphson PORT=COM9
make flash-newton-raphson-benchmark PORT=COM9
```

The benchmark version evaluates 1, 2, 4, 8, and 16 independent values for six
iterations each. It batches independent multiplication/division operations and
includes a batched addition stage.

### Gauss-Jordan

```bash
cd ATmega328P
make flash-gauss-jordan PORT=COM9
make flash-gauss-jordan-benchmark PORT=COM9
```

The 2x2 demo validates elimination steps; the scaling benchmark compares
native, sequential, hybrid, and fully batched execution.

### Primitive benchmark and stress test

```bash
cd ATmega328P
make flash-benchmark PORT=COM9
make flash-stress-test PORT=COM9
```

The benchmark reports native, sequential-FPGA, and batch-FPGA timing for all
four operations. The stress test runs 100,000 operations across eight operands
and reports native/offload mismatches and status timing breakdowns.

The Makefile also provides `flash-stress-batch`, `flash-obj-3-4`, and
`flash-obj-3-8` for FIFO pressure and fault-recovery tests.

## Calculator GUI

```bash
cd ATmega328P
make flash-calculator-bridge PORT=COM9
cd ..
python verification/float_calculator.py --port COM9 --baud 115200
```

Install `pyserial` with:

```bash
python -m pip install pyserial
```

Do not open a serial monitor on the calculator COM port while the GUI is
connected.

The GUI displays finite values using Python's shortest round-tripping decimal
representation, so the displayed value retains the full precision of the
returned binary64 bits instead of being rounded to six significant digits.
This improves display fidelity; it does not change or compensate for the
FPGA's arithmetic limitations.
