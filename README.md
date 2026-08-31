# FloatMega328P

## Overview

FloatMega328P is a hardware accelerator project that offloads double-precision floating-point arithmetic from an ATmega328P microcontroller to an FPGA. The system is designed to be a simple but practical embedded accelerator for add, subtract, multiply, and divide operations on binary64 values.

The project combines:
- AVR firmware for control and SPI communication
- FPGA hardware for Floating Point arithmetic acceleration
- a structured verification flow against a software reference model via Python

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
- FloPoCo will be used for floating-point optimization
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
5. Evaluate the system's computational performance by executing a discrete-time Kalman Filter benchmark, comparing execution latency and numerical accuracy, measured through IEEE 754 bit-level compliance and cumulative error tracking across filter iterations, against baseline ATmega328P-only software implementations, using a Python-based double-precision reference model to validate the numerical accuracy of the FPGA coprocessor's results.

Objective Reference: a Python double-precision reference model serves as the IEEE-754 objective that both the FPGA FPU64 core and the ATmega328P software-float baseline are checked against, alongside the C++ standard library test vectors noted in objective 1.

## FPU64 core architecture

- FP_AS_datapath (add/subtract) uses the FloPoCo core FPAdd_11_52_Freq300_uid2, a 6-cycle pipeline generated with a frequency=300 target.
- FPMulDiv_datapath64 uses the FloPoCo core FPMult_11_52_uid2_Freq765_uid3, an 8-cycle pipeline generated with a frequency=765 target.
= Division is implemented via Newton-Raphson iteration that reuses the shared multiplier rather than instantiating a separate divider core: 4 iterations, UQ4.60 fixed-point representation, minimax linear seed constant C0 ≈ 1.457, and no edge-case branching inside the core datapath.
- FloPoCo frequency over-targeting rationale: FloPoCo's DummyFPGA target model produces 0-cycle combinational cores when given low/realistic frequency targets, so over-targeting frequency is the mechanism used to force the required pipeline depth out of the generator.
- The design uses a single clock domain throughout the FPU core itself — no CDC handling is needed internal to the FPU datapath. A CDC boundary does exist at the SPI interface

## SPI interface notes
- FIFOs: Two small on-chip queues (~8 entries each) sit between the SPI slave and the FPU — one holds incoming requests, one holds finished results waiting to be read.
- Why async: SPI runs on its own clock (SCLK), the FPU runs on the FPGA's system clock — different, unsynced clocks. So the FIFOs need to be async (dual-clock) type, not a plain single-clock FIFO.
- Timing reported separately: FPU compute time and full SPI round-trip time are measured and reported as two separate numbers, never combined.
o_done as a single-cycle pulse risks being missed by Arduino-side polling; It is recommended to stay high until the next command is sent, so it can't be missed.
SPI is the bottleneck: at 1MHz, SPI caps out around 5,200 ops/sec no matter how fast the FPU is — SPI is the real limit, not the FPU core.
Test plan: an SPI test progression, one variable at a time, building up to the Python software/full Kalman filter benchmark.
Sequential vs. batch: same hardware, two ways of sending requests — sequential (send one, wait for the answer, send the next) vs. batch (send several without waiting, read answers as they come back). Only the sending pattern changes between the two test runs.

## Hardware interface summary

The system shall use:
- SPI for command and result transfer
- active-low chip select for transaction framing
- MSB-first byte ordering for 64-bit data transfers
- a result-ready handshake from FPGA to MCU
- a request-ready handshake from MCU to FPGA
- SN74LVC245AN as the voltage-level shifter between the 5 V ATmega328P and 3.3 V FPGA domains

Level shifting is implemented with two SN74LVC245 chips: one locked A→B for the SCK/MOSI/CS lines, and one locked B→A for the MISO line. OE is tied permanently to GND and DIR is hardwired (not auto-sensing) on both chips. This fixed-direction approach was chosen over auto-sensing parts like the TXS0108E/TXB0104, which were rejected due to unreliable auto-sensing behavior on toggling clock lines. The thesis defense justification: SPI is bidirectional at the protocol level but unidirectional per physical wire, which justifies using fixed-direction buffers instead of auto-sensing transceivers.

## Repository organization

- [ATmega328P](ATmega328P) — MCU firmware and AVR-side library
- [RTL](RTL) — FPGA hardware implementation and datapath modules
- [docs](docs) — formal project specification and design notes
- [verification](verification) — validation and testing-related materials

## Notes

This README provides the high-level project overview only. Detailed installation, rebuild, and environment setup instructions will be added later when the project is ready for reproduction and use.
