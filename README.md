# FloatMega328P

FloatMega328P is an embedded hardware-acceleration project that offloads
double-precision floating-point arithmetic from an ATmega328P microcontroller
to an FPGA. The system demonstrates how a small microcontroller can use a
dedicated FPGA coprocessor for arithmetic-intensive workloads.

The project combines:

- ATmega328P firmware that controls transactions and provides a host library;
- an FPGA RTL design that receives arithmetic requests and returns results;
- an SPI-based command and response interface; and
- Python- and firmware-based verification against a software reference model.

The design is intended as a practical, undergraduate-level embedded systems
project. It focuses on a complete hardware/software system: electrical
interfaces, firmware, RTL, numerical behavior, measurement, and verification.

## Overall system

The ATmega328P acts as the host and SPI master. The FPGA acts as the
floating-point coprocessor and SPI slave.

```text
+-------------------+        SPI and handshakes        +----------------------+
| ATmega328P / Nano | -------------------------------> | FPGA coprocessor     |
|                   | <------------------------------- |                      |
| - host library    |        status and result         | - SPI interface      |
| - SPI master      |                                  | - control logic      |
| - UART reporting  |                                  | - FP64 datapath       |
+-------------------+                                  +----------------------+
          |
          | UART
          v
   Development computer
   Python tools and logs
```

For a normal operation, the host sends an opcode and two 64-bit binary64
operands. The FPGA performs the requested operation and returns a status byte
and a 64-bit result. The public interface supports:

- addition;
- subtraction;
- multiplication; and
- division.

The project uses raw IEEE-754 binary64 bit patterns at the hardware interface.
It is not intended to be a complete IEEE-754 implementation; its supported
numeric rules and error statuses are defined in the
[hardware specification](docs/FloatMega328P_specs.md).

## Objectives

The project objectives are to:

1. Build an AVR host library that packs, sends, receives, and reports 64-bit
   floating-point operands and results.
2. Implement a synthesizable FPGA accelerator for the four supported
   arithmetic operations.
3. Define a reliable SPI request/response protocol with explicit readiness,
   start, and result handshakes.
4. Integrate the ATmega328P and FPGA across their different voltage domains.
5. Measure the accelerator's latency, resource usage, and practical throughput.
6. Verify both numerical results and communication behavior using deterministic
   test vectors, randomized tests, stress tests, and application-level
   benchmarks.
7. Compare FPGA-offloaded execution with ATmega328P-only software execution.

The detailed RTL architecture, timing assumptions, buffering strategy,
arithmetic rules, status encoding, and verification requirements belong in the
[hardware specification](docs/FloatMega328P_specs.md), not in this overview.

## System requirements

### Hardware

The complete system requires:

- an ATmega328P board, such as an Arduino Nano;
- a compatible Intel Cyclone 10 FPGA development board;
- the FloatMega328P FPGA design and board interconnect;
- 5 V to 3.3 V SPI signal translation;
- a UART connection for firmware output and Python communication; and
- the shared reset circuit for coordinated ATmega328P and FPGA reset.

The ATmega328P and FPGA use different logic-voltage domains. Do not connect
their SPI signals directly unless the electrical requirements have been
verified. The board-level parts, pin assignments, and reset wiring are
documented in the [project resources](docs/Resources.md).

### Software and tools

Depending on the workflow, the project uses:

- an AVR-GCC toolchain and `make` for firmware builds;
- an FPGA HDL toolchain suitable for the target Cyclone 10 board;
- Python 3 for host-side verification tools;
- the Python `pyserial` package for UART communication; and
- a serial terminal or equivalent tool for inspecting UART output.

Build, flashing, and board-specific setup instructions are maintained in the
[ATmega328P documentation](ATmega328P/README.md) and
[verification documentation](verification/README.md). The repository does not
claim that every required vendor tool is installed automatically.

## Default communication settings

The standard host configuration is:

- Serial port: `COM9`
- UART baud rate: `115200`
- Monitor/verification baud rate: `115200`
- ATmega328P SPI clock: `8 MHz`

These are the defaults used by the Makefile and verification examples. Pass
an explicit `PORT`, `BAUD`, or `MONITOR_BAUD` value when using different
hardware. The FPGA SPI interface is compatible with the ATmega328P's default
8 MHz SPI clock.

## Repository structure

```text
.
├── ATmega328P/      AVR firmware, host library, benchmarks, demos, and Makefile
├── RTL/             FPGA SystemVerilog design, arithmetic datapaths, and FIFOs
├── docs/            Hardware specifications, resources, and project documentation
├── verification/    Python reference models, UART tools, and verification guides
├── CONTRIBUTING.md  Contribution guidelines
└── LICENSE          Project license
```

## Where to start

1. Read this README for the project purpose, requirements, and repository map.
2. Read the [hardware specification](docs/FloatMega328P_specs.md) before
   changing the SPI protocol, reset behavior, numeric rules, or RTL structure.
3. Review the [ATmega328P README](ATmega328P/README.md) before building or
   flashing firmware.
4. Review the [verification README](verification/README.md) before running
   scoreboards or benchmarks.
5. Use [Resources.md](docs/Resources.md) for board documentation, schematics,
   component datasheets, and pinout references.
6. Use [results.md](docs/results.md) for the machine-readable benchmark and
   verification result export.

## Newton-Raphson square-root demonstrations

For a short step-by-step demonstration, run:

```text
cd ATmega328P
make flash-newton-raphson
```

It calculates `sqrt(2)` repeatedly using
`x_next = 0.5 * (x + 2 / x)`. The host checker prints the native AVR and FPGA
iteration values, ULP accuracy, status, and timing.

For the optimized throughput demonstration, use:

```text
cd ATmega328P
make flash-newton-raphson-benchmark
```

This version evaluates 1, 2, 4, 8, and 16 independent values for six iterations
each. Targets repeat the pattern 2 through 10. It uses `execute_batch()` for
independent multiplication/division stages and, in the fully batched variant,
the additions. It is intended for throughput comparison rather than
step-by-step explanation.

## Additional application benchmarks

The Makefile also provides:

```text
make flash-benchmark
make flash-stress-test
make flash-kalman
make flash-gauss-jordan
make flash-gauss-jordan-benchmark
make flash-latency
make flash-stress-batch
make flash-obj-3-4
make flash-obj-3-8
```

Targets such as `flash-benchmark`, `flash-stress-test`, `flash-kalman`,
`flash-gauss-jordan`, and `flash-gauss-jordan-benchmark` automatically run
their matching Python checker after flashing. Separate build targets are
available in [ATmega328P/README.md](ATmega328P/README.md).

## Calculator GUI demonstration

For a layperson-friendly demonstration, flash the binary UART bridge and run
the Tkinter calculator:

```text
cd ATmega328P
make flash-calculator-bridge PORT=COM9
cd ..
python verification/float_calculator.py --port COM9
```

Enter two numbers, choose `+`, `-`, `*`, or `/`, and press `=`. The GUI
packs both values as IEEE-754 binary64 bit patterns, sends the 17-byte command
over UART to the ATmega328P, and displays the 9-byte result returned after the
ATmega328P has sent the operation through SPI to the FPGA. The `pyserial`
package is required (`python -m pip install pyserial`).

The calculator includes preset buttons for signed zero, infinity, NaN, and a
subnormal value. These presets intentionally exercise the FPGA's reduced
IEEE-754 support and make its status flags visible. Do not run a serial
monitor on the same port while the calculator is connected.

## Important operating rule

The shared reset restarts both the ATmega328P and FPGA, but it does not restart
an already-running Python process. **Do not press the reset button while a
Python verification script is running.** Stop the script first. If reset is
pressed during a run, the active transaction and FPGA queues are lost, and the
Python process can become out of sync with the restarted hardware. Release the
button, wait for both devices to initialize, and start a fresh verification run.

## Project status

This repository contains the prototype firmware, RTL, documentation, and
verification flow. Some board-specific build and reproduction steps depend on
the FPGA toolchain and connected hardware, so consult the subsystem
documentation before attempting a complete build.
