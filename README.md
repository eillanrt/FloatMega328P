# FloatMega328P

## Overview

FloatMega328P is a hardware accelerator project that offloads double-precision floating-point arithmetic from an ATmega328P microcontroller to an FPGA. The system is designed to be a simple but practical embedded accelerator for add, subtract, multiply, and divide operations on binary64 values.

The project combines:
- AVR firmware for control and SPI communication
- FPGA hardware for arithmetic acceleration
- a structured verification flow against a software reference model

This repository is intended to support a bachelor-level hardware acceleration system that demonstrates how a microcontroller can offload heavy floating-point math to FPGA hardware.

## High-level system block diagram

```text
+-------------------+        SPI        +----------------------+
| ATmega328P        | ----------------> | FPGA / FloatMega328P  |
| - host controller |  opcode + A + B   | - SPI slave          |
| - SPI master      | <---------------- | - datapath           |
| - UART debug      |   result         | - pipeline + control |
+-------------------+                  +----------------------+
```

## Core idea

The ATmega328P sends a command packet containing:
- an opcode
- operand A (64-bit double)
- operand B (64-bit double)

The FPGA receives the command, performs the arithmetic operation, and sends back a 64-bit result.

This creates a simple request/response accelerator model suited for embedded systems and hardware verification.

## Scope

The project is intentionally scoped to a reduced but implementable floating-point design:
- binary64 floating-point operations only
- add, subtract, multiply, and divide
- round-to-nearest, ties-to-even
- flush-to-zero for subnormals
- simplified unsupported-case handling for extreme values
- shared datapath and moderate pipeline depth
- SPI communication between MCU and FPGA

## Project objectives

1. Design a custom AVR-based library to store and transfer 64-bit operands using union-based byte manipulation, supported by an automated test framework that validates FPGA results against the C++ standard library baseline using comprehensive test vectors.
2. Develop Verilog HDL modules utilizing the FloPoCo framework for 64-bit floating-point add, subtract, multiply, and divide operations, implementing exception handling, a single rounding mode, and a 6–8 stage pipeline targeting a 50–100 MHz clock on the Intel Cyclone 10 LP 10CL120 FPGA.
3. Develop SPI communication protocol and handshaking mechanism with command/opcode protocol, interrupt-driven handshaking, input/output FIFO buffers, and finite state machine for robust ATmega328P-FPGA communication.
4. Measure logic element and DSP block consumption on the FPGA by implementing the shared additive and multiplicative datapath architectures, while analyzing timing closure and verifying timing constraints.
5. Evaluate the system's computational performance by executing a discrete-time Kalman Filter benchmark, comparing execution latency, IEEE 754 compliance, and error tracking against baseline ATmega328P-only implementations and commercial MCUs with native FPUs. (TBD)

## Hardware interface summary

The system shall use:
- SPI for command and result transfer
- active-low chip select for transaction framing
- MSB-first byte ordering for 64-bit data transfers
- a result-ready handshake from FPGA to MCU
- a request-ready handshake from MCU to FPGA
- SN74LVC245AN as the voltage-level shifter between the 5 V ATmega328P and 3.3 V FPGA domains

## Repository organization

- [ATmega328P](ATmega328P) — MCU firmware and AVR-side library
- [RTL](RTL) — FPGA hardware implementation and datapath modules
- [docs](docs) — formal project specification and design notes
- [verification](verification) — validation and testing-related materials

## Notes

This README provides the high-level project overview only. Detailed installation, rebuild, and environment setup instructions will be added later when the project is ready for reproduction and use.