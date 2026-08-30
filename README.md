# FloatMega328P

## About
FloatMega328P is the primary Device Under Test (DUT) for the Bachelor's thesis of Joross Juele and Allan Robert Tan, submitted in partial fulfillment of the requirements for the degree of BS in Computer Engineering at the University of Negros Occidental–Recoletos.

## Purpose
FloatMega328P is a hardware coprocessor that offloads floating-point arithmetic from the ATmega328P microcontroller. It provides 64-bit floating-point computation and communicates with the ATmega328P over SPI. The overall goal is to accelerate double-precision floating-point workloads from the microcontroller using an FPGA hardware datapath while keeping the project feasible within bachelor-level design scope.

## Project scope

The hardware accelerator will be limited to binary64 floating-point addition, subtraction, multiplication, and division under a reduced form of IEEE 754 support. This keeps the design feasible while still demonstrating a useful FPGA-based acceleration architecture.

### Supported operations
- Addition
- Subtraction
- Multiplication
- Division

### Reduced IEEE 754 behavior
- Only round-to-nearest, ties-to-even rounding mode will be supported.
- Subnormal values will be flushed to zero instead of implementing gradual underflow.
- Inputs are assumed to be normalized where possible to keep normalization logic simple.
- Special results such as Infinity and NaN will only be generated in clearly defined overflow or underflow situations rather than full IEEE 754-compliant handling.
- A simple input sanitizer block will be included: if exponent == 0, treat it as zero; if exponent == all 1s, flag it as unsupported and handle it in a simple, easy-to-verify way.

## Hardware architecture strategy

To optimize resource usage and maximize efficiency on the Intel Cyclone 10 LP 10CL120, the design will use a shared multiplicative datapath. Division will be integrated into the same datapath rather than implemented as a fully separate iterative divider. This reuses the FPGA DSP resources for both multiplication and division-related calculations.

The floating-point coprocessor will be organized as a single shared multi-cycle unit with a datapath of moderate pipeline depth, approximately 6 to 8 stages. This reduces logic usage and helps manage timing risk while preserving a workable datapath architecture.

A command/result queue will also be used so the ATmega328P can stream multiple operations and receive results asynchronously without waiting after every transmission. This buffering strategy helps hide communication overhead and improves host utilization.

## Memory and implementation constraints

All buffering and control storage in this study will rely on on-chip FPGA resources such as registers and block memory. No external memory is required for the main objective, which is to demonstrate correctness, numerical behavior under the chosen rounding and flush-to-zero policy, and practical speedup.

If time and resources allow, an SDRAM interface may be added as an optional extension to support larger test workloads or deeper buffering. This is not required for the main research objective.

The project does not explicitly aim for full IEEE 754 feature coverage, multiple rounding modes, high-throughput division, or concurrent execution of many independent floating-point operations. These are intentionally left out to keep the hardware and verification effort aligned with bachelor-level constraints.

## Circuitry and signal interfacing

The system uses an SPI-based communication link between the ATmega328P and the FPGA. The MCU acts as SPI master, while the FPGA acts as the SPI slave. The FPGA top-level module includes the standard SPI control and data lines plus simple handshake signals.

A voltage level shifter is used between the ATmega328P and FPGA domains. The selected device is the SN74LVC245AN, which is used to safely interface the 5 V ATmega328P side with the 3.3 V FPGA side. This is important because the FPGA I/O is operating at a lower voltage level, and the logic level must be translated correctly to avoid damaged or non-functional interface lines.

## Objectives

1. Design a custom AVR-based library to store and transfer 64-bit operands using union-based byte manipulation, supported by an automated test framework that validates FPGA results against the C++ standard library baseline using comprehensive test vectors.
2. Develop Verilog HDL modules utilizing the FloPoCo framework for 64-bit floating-point add, subtract, multiply, and divide operations, implementing exception handling, a single rounding mode, and a 6–8 stage pipeline targeting a 50–100 MHz clock on the Intel Cyclone 10 LP 10CL120 FPGA.
3. Develop SPI communication protocol and handshaking mechanism with command/opcode protocol, interrupt-driven handshaking, input/output FIFO buffers, and finite state machine for robust ATmega328P-FPGA communication.
4. Measure logic element and DSP block consumption on the FPGA by implementing the shared additive and multiplicative datapath architectures, while analyzing timing closure and verifying timing constraints.
5. Evaluate the system's computational performance by executing a discrete-time Kalman Filter benchmark, comparing execution latency, IEEE 754 compliance, and error tracking against baseline ATmega328P-only implementations and commercial MCUs with native FPUs. (TBD)

## Documentation

- Main design details: [docs/FloatMega328P_specs.md](docs/FloatMega328P_specs.md)
- RTL source: [RTL](RTL)
- MCU firmware: [ATmega328P](ATmega328P)

## Typical transaction flow

1. MCU sends opcode and two 64-bit operands over SPI.
2. FPGA receives command and operands.
3. FPGA executes the selected operation.
4. FPGA returns one 64-bit result over MISO.
5. MCU reads result and continues processing.

This is the core communication model used by the whole project.