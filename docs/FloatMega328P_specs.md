# FloatMega328P — Simple Spec Draft

This document is a simple, student-friendly description of the project. It is not the final hardware specification. It is meant to explain the current idea clearly and make the design easier to understand.

> Important: the MCU-side code and SPI protocol are already defined in the repo, but the FPGA-side top module is still a draft. This spec describes the intended design in a practical, easy-to-follow way.

---

## 1. Purpose

The ATmega328P can do floating-point math, but doing 64-bit IEEE-754 operations in software is slow and messy. FloatMega328P is meant to act like a small floating-point coprocessor.

The idea is:

- the ATmega328P sends a command and two 64-bit numbers over SPI
- the FPGA performs the requested operation
- the FPGA sends back the 64-bit result

This is a simple hardware accelerator for double-precision floating-point arithmetic.

---

## 2. Current project status

The repo currently shows:

- MCU SPI master code in ATmega328P/FloatMega328P/SPI/SPI.cpp
- an MCU wrapper function in ATmega328P/FloatMega328P/FloatMega328P.cpp
- a basic main test in ATmega328P/main.cpp
- an FPGA top module skeleton in RTL/FloatMega328P_top.sv

So the protocol is clear, but the FPGA-side slave logic is still unfinished. This document describes the intended behavior, not a fully verified implementation.

---

## 3. Basic idea of the operation

The ATmega328P acts as SPI master.
The FPGA acts as SPI slave.

For one transaction:

1. MCU selects the FPGA by pulling CS low
2. MCU sends 1 byte opcode
3. MCU sends operand A as 8 bytes
4. MCU sends operand B as 8 bytes
5. FPGA computes the result
6. FPGA sends back 8 bytes of result
7. MCU releases CS

In plain English:

```
MCU -> FPGA: opcode + A + B
FPGA -> MCU: result
```

The entire request is 17 bytes total:

- 1 opcode byte
- 8 bytes for operand A
- 8 bytes for operand B

The result is 8 bytes total.

---

## 4. Arithmetic scope and implementation limits

The hardware accelerator will be limited to double-precision floating-point addition, subtraction, multiplication, and division with reduced IEEE 754 support in order to keep the design feasible at bachelor scope.

### 4.1 Supported operations
- Addition
- Subtraction
- Multiplication
- Division

### 4.2 Reduced IEEE 754 behavior
- Only round-to-nearest, ties-to-even rounding mode will be supported.
- Subnormal values will be flushed to zero instead of implementing gradual underflow.
- Inputs are assumed to be normalized where possible to keep normalization logic simple.
- Special results such as Infinity and NaN will be generated only in clearly documented overflow or underflow situations rather than full IEEE 754-compliant behavior.
- A simple input sanitizer block will be used: if exponent == 0, treat it as zero; if exponent == all 1s, flag it as unsupported and handle it in an easy-to-verify way.

This reduced scope keeps the datapath simpler and makes debugging easier for a student project.

---

## 5. Hardware architecture strategy

To optimize resource usage and maximize efficiency on the Intel Cyclone 10 LP 10CL120, the hardware architecture will use a shared multiplicative datapath. Instead of implementing a fully isolated iterative divider, division operations will be integrated directly into the multiplication datapath and reuse the FPGA DSP blocks for both multiplication and division-related calculations.

The floating-point coprocessor will be organized as a single shared multi-cycle unit with a datapath of moderate pipeline depth, approximately 6 to 8 stages. This lowers logic usage and reduces timing risk while still providing a practical accelerator architecture.

A command/result queue, implemented using block RAM or registers, will be used so the ATmega328P can stream multiple operations and receive asynchronous results without waiting after each transmission. This buffering helps hide communication overhead and improves host utilization.

---

## 6. Memory and implementation constraints

All buffering and control storage in this study will rely on on-chip FPGA resources such as registers and block memory. No external memory is required to demonstrate correctness, numerical behavior under the chosen rounding and flush-to-zero policy, and overall speedup.

If time and resources allow, an SDRAM interface may be added as an optional extension to support larger test workloads or deeper buffering, but this is not essential to the main research objective. The main goal is to accelerate double-precision floating-point workloads from the microcontroller using the FPGA.

This study will not explicitly aim for:
- full IEEE 754 feature coverage
- multiple rounding modes
- high-throughput division
- concurrent execution of multiple independent floating-point operations

These are intentionally excluded so the project remains aligned with bachelor-level design constraints.

---

## 7. Circuitry and voltage interfacing

The core communication interface is SPI. The ATmega328P acts as SPI master and the FPGA acts as SPI slave.

The ATmega328P and FPGA operate at different logic levels. The ATmega328P is a 5 V system, while the Cyclone 10 LP FPGA is a 3.3 V system. To safely connect these domains, the design uses the SN74LVC245AN as a voltage-level shifter.

This chip is used to translate signals between the 5 V ATmega328P domain and the 3.3 V FPGA domain. This is essential for reliable digital communication and safe operation of the FPGA I/O pins.

---

## 8. What is sent over SPI?

### 4.1 Operand format

The operands are treated as IEEE-754 binary64 values.
That means each operand is a 64-bit floating-point number, stored in 8 bytes.

The code uses byte-by-byte transfer, and the repo is written so the bytes are sent in MSB-first order.

This is the usual way to send a 64-bit value over SPI:

- send the most significant byte first
- send the least significant byte last

### 4.2 Opcode format

The operation code is 1 byte.
The repo currently uses only the lower 2 bits, as shown in the enum:

- 00 = ADD
- 01 = SUB
- 10 = MUL
- 11 = DIV

So in simple terms:

```
opcode bits [1:0]
00 = add
01 = subtract
10 = multiply
11 = divide
```

The upper bits are currently not used.

---

## 5. Transaction example

A simple transaction is:

```
1.0 + 2.0 = 3.0
```

The raw 64-bit double representations are:

- 1.0 = 0x3FF0000000000000
- 2.0 = 0x4000000000000000
- 3.0 = 0x4008000000000000

The MCU transaction in the repo does this:

- sends opcode = ADD
- sends A = 1.0
- sends B = 2.0
- reads back the result

This is the same structure used in ATmega328P/main.cpp.

---

## 6. SPI packet layout

### Command packet (MCU to FPGA)

```
[opcode][A bytes 0..7][B bytes 0..7]
```

Total size:

```
1 + 8 + 8 = 17 bytes
```

### Result packet (FPGA to MCU)

```
[result bytes 0..7]
```

Total size:

```
8 bytes
```

---

## 7. Simple protocol summary

| Item | Value |
|---|---|
| Interface | SPI |
| Master | ATmega328P |
| Slave | FPGA |
| Chip select | Active-low CS |
| Data order | MSB-first |
| Opcode width | 8 bits |
| Operand width | 64 bits each |
| Result width | 64 bits |
| Operations | ADD, SUB, MUL, DIV |

---

## 8. What is already implemented

From the current repo, these parts are already defined:

- SPI initialization and bit transfer on the MCU side
- operation selection enum for add/sub/mul/div
- transaction function that performs CS-low, send op + operands, receive result, and CS-high
- UART support for printing debug output

The implementation is straightforward and easy to follow.

---

## 9. What is still a draft

The following are not yet complete in the current RTL:

- full SPI slave FSM on the FPGA
- operand capture logic
- result send-back logic
- floating-point datapath connection to the SPI interface
- completion/ready handshake behavior

The current top module in RTL/FloatMega328P_top.sv is only a skeleton, so this is a design draft rather than a finished hardware module.

---

## 9. Port list (input first)

The FPGA top module is still a draft, so the port list below is a simple working version for understanding the design.

### 9.1 Inputs

| Port name | Direction | Width | Simple meaning |
|---|---|---:|---|
| `i_clk_fpga` | input | 1 | FPGA clock. This is the signal that drives the whole digital logic. |
| `i_rst_n` | input | 1 | Reset signal, active-low. When low, the FPGA resets. When high, it runs normally. |
| `i_spi_sck` | input | 1 | SPI clock from the ATmega328P. This tells the FPGA when to sample or shift data. |
| `i_spi_mosi` | input | 1 | SPI data coming from the MCU to the FPGA. This carries the opcode and operands. |
| `i_spi_cs_n` | input | 1 | Chip select, active-low. Low means a transaction is active. High means idle. |
| `i_hs_to_fpga` | input | 1 | Handshake signal from MCU to FPGA. It means: "new command is ready." |

### 9.2 Outputs

| Port name | Direction | Width | Simple meaning |
|---|---|---:|---|
| `o_spi_miso` | output | 1 | SPI data going from FPGA to MCU. This carries the result back to the microcontroller. |
| `o_hs_to_mcu` | output | 1 | Handshake signal from FPGA to MCU. It means: "result is ready." |
| `o_status_flag` | output | 1 | Optional status signal. It could indicate overflow, invalid result, or other special cases. |

### 9.3 Simple explanation of the port list

- Inputs are the signals coming into the FPGA.
- Outputs are the signals leaving the FPGA.
- The most important signals are the SPI lines: `SCK`, `MOSI`, `MISO`, and `CS`.
- The handshake lines are there to tell the two devices when a transaction starts and when the result is ready.
- The status flag is optional and may become unnecessary if the result itself already shows conditions like NaN or Infinity.

---

## 10. Design assumptions for now

These are the assumptions the project is using while the design is still being developed:

- the MCU sends 64-bit double values in IEEE-754 format
- the FPGA uses the same byte order and bit order as the MCU
- the opcode is decoded from the lower 2 bits of the first byte
- the result is returned as a 64-bit double value
- the design is intended to be simple, testable, and easy for students to debug

---

## 11. Project objectives

The project is organized around the following objectives:

1. Design a custom AVR-based library to store and transfer 64-bit operands using union-based byte manipulation, supported by an automated test framework that validates FPGA results against the C++ standard library baseline using comprehensive test vectors.
2. Develop Verilog HDL modules utilizing the FloPoCo framework for 64-bit floating-point add, subtract, multiply, and divide operations, implementing exception handling, a single rounding mode, and a 6–8 stage pipeline targeting a 50–100 MHz clock on the Intel Cyclone 10 LP 10CL120 FPGA.
3. Develop SPI communication protocol and handshaking mechanism with command/opcode protocol, interrupt-driven handshaking, input/output FIFO buffers, and finite state machine for robust ATmega328P-FPGA communication.
4. Measure logic element and DSP block consumption on the FPGA by implementing the shared additive and multiplicative datapath architectures, while analyzing timing closure and verifying timing constraints.
5. Evaluate the system's computational performance by executing a discrete-time Kalman Filter benchmark, comparing execution latency, IEEE 754 compliance, and error tracking against baseline ATmega328P-only implementations and commercial MCUs with native FPUs. (TBD)

These objectives define the scope and direction of the project, with objective 5 left as a future benchmark milestone to be completed later.

---

## 12. Simple final note

This project is best understood as a small FPGA accelerator for double-precision math.

The important idea is simple:

- send two 64-bit floating-point values
- send an opcode
- receive one 64-bit result

That is the core of the design.

The project is still in a draft stage, and the hardware interface must be completed before it can be called fully working. But the basic communication model itself is sound and easy to understand.

The project is still in a draft stage, and the hardware interface must be completed before it can be called fully working. But the basic communication model itself is sound and easy to understand.
