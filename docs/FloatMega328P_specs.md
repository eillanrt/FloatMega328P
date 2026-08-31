# FloatMega328P Hardware Accelerator Specification

This document defines the design intent and technical requirements for the FloatMega328P floating-point accelerator DUT. It specifies the required interfaces, arithmetic behavior, communication protocol, and implementation constraints for the complete system. The content is written as a formal specification, but it is kept readable and practical for engineering review and student understanding.

In plain language, the FPGA hosts the FloatMega328P hardware accelerator, while the ATmega328P runs the host-side `FloatMega328P_Host` library to issue tasks, send operands, and read results. The microcontroller sends a task to the FPGA, the FPGA performs the floating-point operation, and the FPGA returns the answer. The design is intentionally constrained to a practical bachelor-level implementation while still preserving the core concepts of floating-point acceleration.

---

## 1. System Overview

FloatMega328P is the FPGA hardware accelerator designed to accelerate binary64 floating-point arithmetic for an ATmega328P-based embedded system. The ATmega328P shall act as the host controller and SPI master through the `FloatMega328P_Host` library. The FPGA shall act as the arithmetic accelerator and SPI slave.

The system shall perform the following sequence:

- the microcontroller sends a command, two 64-bit operands, and an opcode
- the FPGA receives the command and operands
- the FPGA executes the requested arithmetic operation
- the FPGA returns a single 64-bit result

The accelerator shall support double-precision floating-point arithmetic for addition, subtraction, multiplication, and division under a reduced but implementable IEEE 754-compatible model. This reduced model is intended to keep the design feasible while still demonstrating meaningful hardware acceleration.

---

## 2. Design Objectives

The project shall satisfy the following objectives:

1. Develop a custom AVR-side host library, `FloatMega328P_Host`, for 64-bit operand storage and transfer using union-based byte manipulation.
2. Implement 64-bit floating-point add, subtract, multiply, and divide operations in Verilog using FloPoCo-generated datapaths on the FloatMega328P FPGA DUT.
3. Implement SPI-based command transfer, handshaking, FIFO buffering, and a finite-state interface between the ATmega328P and FPGA.
4. Analyze logic element and DSP utilization, timing closure, and resource trade-offs on the Intel Cyclone 10 LP 10CL120.
5. Benchmark the implementation using a discrete-time Kalman Filter workload and compare against baseline ATmega328P-only execution. (TBD)

---

## 3. Functional Requirements

### 3.1 Arithmetic operations

The FPGA accelerator shall support the following operations:

- ADD
- SUB
- MUL
- DIV

These operations shall operate on 64-bit IEEE-754 binary64 floating-point operands.

### 3.2 Reduced IEEE 754 compliance

The implementation shall follow a reduced IEEE 754 model to keep the design feasible within bachelor-level constraints.

The following requirements shall apply:

- only round-to-nearest, ties-to-even rounding shall be supported
- subnormal inputs and outputs shall be flushed to zero
- normalization shall be simplified where practical
- special cases such as Infinity and NaN shall be handled only in clearly defined overflow and underflow scenarios
- an input sanitizer shall be implemented so that exponent values equal to zero are treated as zero and exponent values equal to all 1s are flagged as unsupported or handled by a documented simple fallback

This reduced model shall be treated as the formal arithmetic requirement for the project unless later extended.

### 3.3 Resource and timing constraints

The design shall target the Intel Cyclone 10 LP 10CL120 FPGA and shall be constrained to a practical bachelor-level implementation.

The system shall be designed to:

- use a shared datapath architecture to reduce resource usage
- use a moderate pipeline depth of approximately 6 to 8 stages
- target a clock frequency between 50 MHz and 100 MHz
- rely on on-chip FPGA storage for buffering and control logic
- avoid external memory unless added as an optional extension

---

## 4. Hardware Architecture

### 4.1 Top-level architecture

The FPGA shall contain the following functional blocks:

- SPI slave interface
- command decode and opcode handler
- input operand capture logic
- floating-point datapath
- output result assembly and transmit logic
- FIFO-based buffering for command and result data
- finite-state control logic

### 4.2 Shared datapath strategy

To optimize resource usage, the floating-point unit shall use a shared datapath architecture. Instead of implementing a separate fully independent divider, division shall be integrated into the same arithmetic pipeline and reuse DSP resources where practical.

The design shall be organized as a multi-cycle unit with moderate pipeline depth to reduce logic consumption and improve timing feasibility.

### 4.3 Buffering strategy

The system shall implement command and result buffering to allow the host processor to stream operations without waiting after every transmission.

The buffering structure shall provide:

- command storage for pending operations
- output storage for computed results
- asynchronous handshaking between ATmega328P and FPGA

---

## 5. Communication Protocol

### 5.1 SPI role assignment

- ATmega328P shall operate as SPI master.
- FPGA shall operate as SPI slave.

### 5.2 Active-low chip select

The FPGA shall consider the transaction active while `CS` is low. When `CS` is high, the FPGA shall ignore incoming data and return to idle.

### 5.3 Data ordering

All multi-byte operands and results shall be transferred in MSB-first order. This shall match the bit ordering expected by the host and FPGA datapath.

### 5.4 Command frame format

The ATmega328P shall transmit a command frame of 17 bytes total:

- 1 byte opcode
- 8 bytes operand A
- 8 bytes operand B

The command frame shall be organized as:

```
[OPCODE][A0..A7][B0..B7]
```

In simple terms, the command is the task that tells the FPGA: "perform this operation on these two numbers." The opcode identifies the operation, while the operands carry the data to be processed.

### 5.5 Result frame format

The FPGA shall return one result frame of 8 bytes:

```
[R0..R7]
```

The result shall be the IEEE-754 binary64 representation of the computed value. In plain terms, the FPGA sends back the answer in the same 64-bit double format that the host expects.

### 5.6 Byte order and endianness

All multi-byte operands and results shall be transmitted in **MSB-first (big-endian) byte order**. This means the most significant byte shall be transmitted first.

For operand A (A0..A7):
- A0 is transmitted first and contains the highest-order 8 bits
- A7 is transmitted last and contains the lowest-order 8 bits
- together: [A0 A1 A2 A3 A4 A5 A6 A7]

For operand B (B0..B7):
- B0 is transmitted first and contains the highest-order 8 bits
- B7 is transmitted last and contains the lowest-order 8 bits
- together: [B0 B1 B2 B3 B4 B5 B6 B7]

For result R (R0..R7):
- R0 is transmitted first and contains the highest-order 8 bits
- R7 is transmitted last and contains the lowest-order 8 bits
- together: [R0 R1 R2 R3 R4 R5 R6 R7]

In plain English: think of each 64-bit value as an 8-byte array, and send them from left to right (highest byte first). This ordering matches the SPI standard and makes host-side unpacking straightforward.

### 5.7 Opcode encoding

The opcode shall be a single byte with the operation encoded in the low two bits.

| Bits [1:0] | Operation |
|---|---|
| 00 | ADD |
| 01 | SUB |
| 10 | MUL |
| 11 | DIV |

Upper opcode bits shall be reserved and shall not be used by the initial design.

---

## 6. Handshaking Requirements

The FPGA shall provide a simple handshaking mechanism to indicate operation readiness and completion.

### 6.1 MCU-to-FPGA handshake

A request-valid signal shall be provided from the ATmega328P to the FPGA indicating that a new operation is ready to be processed.

### 6.2 FPGA-to-MCU handshake

A result-ready signal shall be provided from the FPGA to the ATmega328P indicating that a computed result is valid and available for reading.

### 6.3 Interrupt-driven operation

The design shall support interrupt-driven or event-driven communication so that the host processor does not need to constantly poll for completion when new data is available.

---

## 7. FPGA Top-Level Interface

The top-level FPGA module shall expose the following ports.

### 7.1 Inputs

| Port | Direction | Width | Description |
|---|---|---:|---|
| `i_clk_fpga` | input | 1 | FPGA system clock |
| `i_rst_n` | input | 1 | Active-low reset |
| `i_spi_sck` | input | 1 | SPI clock from ATmega328P |
| `i_spi_mosi` | input | 1 | SPI data from ATmega328P to FPGA |
| `i_spi_cs_n` | input | 1 | Active-low chip select |
| `i_hs_to_fpga` | input | 1 | Request/command ready signal |

### 7.2 Outputs

| Port | Direction | Width | Description |
|---|---|---:|---|
| `o_spi_miso` | output | 1 | SPI result data from FPGA to ATmega328P |
| `o_hs_to_mcu` | output | 1 | Result-ready handshake signal |
| `o_status_flag` | output | 1 | Optional status output for overflow or unsupported cases |

---

## 8. Circuitry and Voltage-Level Requirements

The ATmega328P and FPGA operate at different logic levels. The ATmega328P shall operate at 5 V logic, while the Cyclone 10 LP FPGA shall operate at 3.3 V logic.

The system shall therefore use a voltage-level shifting interface between the MCU and FPGA domains. The required component for this design shall be the SN74LVC245AN. This device shall be used to translate unidirectional logic signals between the ATmega328P and FPGA to ensure safe and reliable electrical communication.

---

## 9. Verification and Validation

The project shall validate functionality through an automated test framework that compares the FPGA result to a C++ baseline implementation using the standard library.

### 9.1 Validation method

The validation framework shall:

- generate test vectors for normal arithmetic cases
- generate edge-case inputs for zero, overflow, underflow, and signed zero behavior
- compare FPGA output against the baseline software result
- report mismatches and numerical error metrics

### 9.2 Required test categories

- basic arithmetic correctness
- signed zero handling
- overflow behavior
- underflow and flush-to-zero handling
- divide-by-zero handling
- large-magnitude operand cases
- boundary condition checks

---

## 10. Implementation Constraints

The following constraints shall define the final implementation scope:

- no external memory is required for the primary proof-of-concept
- all storage shall be implemented using on-chip FPGA resources where possible
- no broad IEEE 754 compliance beyond the stated reduced model shall be required
- no multi-mode rounding support shall be implemented
- no aggressive high-throughput division architecture shall be required
- no concurrent multi-operation arithmetic engine shall be required for the initial design

The design shall prioritize feasibility, correctness, and verification over maximum throughput or broad standard compliance.

---

## 11. Example Transactions

The following examples define the expected transaction format and data ordering for command and result packets.

### 11.1 Example A: Addition

Operation:

```
1.0 + 2.0 = 3.0
```

Binary64 values:

- A = 1.0 = `0x3FF0000000000000`
- B = 2.0 = `0x4000000000000000`
- Result = 3.0 = `0x4008000000000000`

Command packet:

```
[00][3F F0 00 00 00 00 00 00][40 00 00 00 00 00 00 00]
```

Result packet:

```
[40 08 00 00 00 00 00 00]
```

### 11.2 Example B: Subtraction

Operation:

```
10.0 - 3.0 = 7.0
```

Binary64 values:

- A = 10.0 = `0x4024000000000000`
- B = 3.0 = `0x4008000000000000`
- Result = 7.0 = `0x401C000000000000`

Command packet:

```
[01][40 24 00 00 00 00 00 00][40 08 00 00 00 00 00 00]
```

Result packet:

```
[40 1C 00 00 00 00 00 00]
```

### 11.3 Example C: Multiplication

Operation:

```
2.0 * 4.0 = 8.0
```

Binary64 values:

- A = 2.0 = `0x4000000000000000`
- B = 4.0 = `0x4010000000000000`
- Result = 8.0 = `0x4020000000000000`

Command packet:

```
[10][40 00 00 00 00 00 00 00][40 10 00 00 00 00 00 00]
```

Result packet:

```
[40 20 00 00 00 00 00 00]
```

### 11.4 Example D: Division

Operation:

```
7.0 / 2.0 = 3.5
```

Binary64 values:

- A = 7.0 = `0x401C000000000000`
- B = 2.0 = `0x4000000000000000`
- Result = 3.5 = `0x400C000000000000`

Command packet:

```
[11][40 1C 00 00 00 00 00 00][40 00 00 00 00 00 00 00]
```

Result packet:

```
[40 0C 00 00 00 00 00 00]
```

---

## 12. Summary

The FloatMega328P system shall function as a compact FPGA-based floating-point coprocessor for an ATmega328P host. It shall receive two 64-bit operands and an opcode over SPI, process the requested arithmetic operation, and return a single 64-bit result. The design shall operate under a reduced IEEE 754 model, use a shared datapath and moderate pipeline depth, and target a practical FPGA implementation on the Cyclone 10 LP 10CL120. The system shall be validated against a software reference model and shall be documented to support future extension to a more complete floating-point implementation.
