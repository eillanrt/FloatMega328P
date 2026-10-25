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

## Repository structure

```text
.
├── ATmega328P/
│   ├── main.cpp                 Example firmware and basic tests
│   ├── benchmark.cpp            Firmware benchmark
│   ├── rand_scoreboard.cpp      Firmware UART bridge for randomized tests
│   ├── scoreboard.cpp           Deterministic firmware scoreboard
│   ├── stress_test.cpp          Firmware stress benchmark
│   ├── Makefile                 AVR build and upload targets
│   └── lib/                     AVR host, SPI, UART, and timer code
├── RTL/
│   ├── TopFP64.sv               FPGA top-level integration
│   ├── reset_controller.sv      Shared-button reset handling
│   ├── FIFO64.sv                FPGA FIFO storage
│   ├── FP64_Add.sv              Add/subtract datapath support
│   ├── Compiled_*.sv            Generated or integrated FP arithmetic
│   └── Batch64*.sv              Packet and handshake support
├── docs/
│   ├── FloatMega328P_specs.md   Detailed system and RTL specification
│   └── Resources.md             Schematics, datasheets, and board references
├── verification/
│   ├── README.md                Verification strategy and procedures
│   ├── benchmark.py             Benchmark output reader
│   ├── rand_scoreboard.py       Randomized UART scoreboard
│   └── stress_test.py           Stress-test output reader
├── CONTRIBUTING.md
└── LICENSE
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
