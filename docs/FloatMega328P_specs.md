# FloatMega328P Hardware Accelerator Specification

This document defines the interfaces, arithmetic behavior, communication protocol, and implementation limits for the FloatMega328P floating-point accelerator DUT. It uses formal requirements where precision matters and plain language where it helps explain the design.

The FPGA hosts the accelerator. The ATmega328P runs the host-side `FloatMega328P_Host` library, sends each operation and its operands, and reads the result. The design is limited to a practical bachelor-level implementation while retaining the main concepts of hardware floating-point acceleration.

## Table of Contents

- [1. System Overview](#1-system-overview)
- [2. FPGA Top-Level Interface](#2-fpga-top-level-interface)
- [3. Design Objectives](#3-design-objectives)
- [4. Reset Architecture and Startup Synchronization](#4-reset-architecture-and-startup-synchronization)
- [5. Functional Requirements](#5-functional-requirements)
- [6. Hardware Architecture](#6-hardware-architecture)
- [7. Communication Protocol](#7-communication-protocol)
- [8. Handshaking Requirements](#8-handshaking-requirements)
- [9. SPI Transaction Management](#9-spi-transaction-management)
- [10. Circuitry and Voltage-Level Requirements](#10-circuitry-and-voltage-level-requirements)
- [11. Verification and Validation](#11-verification-and-validation)
- [12. Implementation Constraints](#12-implementation-constraints)
- [13. Example Transactions](#13-example-transactions)
- [14. RTL Implementation Expectations](#14-rtl-implementation-expectations)
- [15. Summary](#15-summary)
- [16. Physical Pin Assignments](#16-physical-pin-assignments)

---

## 1. System Overview

This section describes the system roles and the end-to-end command and result flow.

FloatMega328P is the FPGA hardware accelerator designed to accelerate binary64 floating-point arithmetic for an ATmega328P-based embedded system. The ATmega328P shall act as the host controller and SPI master through the `FloatMega328P_Host` library. The FPGA shall act as the arithmetic accelerator and SPI slave.

The system shall perform the following sequence:

- the ATmega328P waits until `o_fpga_is_ready` is HIGH
- the ATmega328P drives the chip select line LOW and sends a 17-byte command: one opcode and two 64-bit operands
- the ATmega328P drives the chip select line HIGH, then generates a pulse on `i_hs_to_fpga` to start computation
- the FPGA computes the requested arithmetic operation
- the FPGA drives `o_hs_to_mcu` HIGH and holds it HIGH until the complete 72-bit result frame has been transmitted
- the ATmega328P detects the result-ready level, drives the chip select line LOW, and clocks out the 64-bit result payload followed by the status byte
- after all 72 bits have been transmitted, the FPGA drives `o_hs_to_mcu` LOW; the ATmega328P then drives the chip select line HIGH

The accelerator shall support double-precision floating-point arithmetic for addition, subtraction, multiplication, and division under a reduced but implementable IEEE 754-compatible model. This reduced model is intended to keep the design feasible while still demonstrating meaningful hardware acceleration.

---

## 2. FPGA Top-Level Interface

This section defines the FPGA module ports and their roles in the host interface.

The top-level FPGA module shall expose the following ports. The ATmega328P is the SPI master and the FPGA is the SPI slave.

### 2.1 Inputs

This subsection lists the signals driven into the FPGA.

| Port | Direction | Width | Description |
|---|---|---:|---|
| `i_clk_fpga` | input | 1 | FPGA system clock |
| `i_rst_n` | input | 1 | Active-low reset |
| `i_spi_sck` | input | 1 | SPI clock from ATmega328P |
| `i_spi_mosi` | input | 1 | SPI data from ATmega328P to FPGA |
| `i_spi_cs_n` | input | 1 | Active-low chip select |
| `i_hs_to_fpga` | input | 1 | Command-start pulse from ATmega328P |

### 2.2 Outputs

This subsection lists the signals driven from the FPGA.

| Port | Direction | Width | Description |
|---|---|---:|---|
| `o_spi_miso` | output | 1 | SPI data from FPGA to ATmega328P |
| `o_hs_to_mcu` | output | 1 | Result-transfer handshake level |
| `o_fpga_is_ready` | output | 1 | Persistent FPGA initialization-ready level |

`o_fpga_is_ready` is the persistent FPGA-ready signal. It shall remain HIGH while the FPGA is initialized and operational and is distinct from both `i_spi_cs_n` and `o_hs_to_mcu`.

---

## 3. Design Objectives

This section lists the project objectives that guide the implementation and evaluation.

The project shall satisfy the following objectives:

1. Develop a custom AVR-side host library, `FloatMega328P_Host`, for 64-bit operand storage and transfer using union-based byte manipulation.
2. Implement 64-bit floating-point add, subtract, multiply, and divide operations in Verilog using FloPoCo-generated datapaths on the FloatMega328P FPGA DUT.
3. Implement SPI-based command transfer, handshake signals, FIFO buffering, and a finite-state interface between the ATmega328P and FPGA.
4. Analyze logic element and DSP utilization, timing closure, and resource trade-offs on the Intel Cyclone 10 LP 10CL025.
5. Benchmark the implementation using a discrete-time Kalman Filter workload and compare against baseline ATmega328P-only execution. The workload definition, measured performance results, and performance baselines shall be determined empirically during physical hardware testing.

---

## 4. Reset Architecture and Startup Synchronization

This section defines the shared reset, startup ordering, and FPGA-ready behavior.

The FloatMega328P system is composed of two independently clocked devices: an ATmega328P (Arduino Nano) acting as SPI master and an FPGA acting as SPI slave. The devices shall use one shared external reset mechanism. Independent Arduino reset recovery is outside the scope of this design.

### 4.1 Physical reset signal

This subsection defines the external reset signal and the shared-reset hardware assumption.

The external reset signal `i_rst_n` is active-low and is connected to both the ATmega328P and FPGA. A universal system reset button shall assert this reset for both devices simultaneously. The devices may respond at different rates due to their independent clock domains and initialization sequences.

The firmware and RTL shall not assume that both devices are ready to communicate immediately after reset is released.

### 4.2 FPGA reset behavior

This subsection defines how the FPGA asserts and releases reset internally.

The FPGA shall use **asynchronous reset assertion and synchronous reset deassertion** relative to `i_clk_fpga`.

During reset assertion (`i_rst_n = 0`):
- All internal state machines, counters, and buffers shall be held in reset.
- The SPI slave interface shall return to idle.
- The output `o_fpga_is_ready` shall be driven LOW.
- No command processing shall occur.

After `i_rst_n` is released (`i_rst_n = 1`):
- The FPGA shall perform internal synchronization and initialization.
- Reset deassertion shall be synchronized to the FPGA clock domain to prevent metastability.
- After reset synchronization is complete and internal initialization is finished, the FPGA shall assert `o_fpga_is_ready` HIGH.
- The FPGA shall only then be ready to accept SPI transactions.

### 4.3 Startup race conditions

This subsection defines the supported relative startup orderings of the Arduino and FPGA.

The specification shall support both possible initialization orderings:

**Case A: Arduino initializes first**
- Arduino boots and completes its initialization.
- Arduino configures the chip-select GPIO as an output and drives it HIGH.
- Arduino initializes SPI and other host peripherals.
- Arduino waits for `o_fpga_is_ready` to become HIGH.
- FPGA subsequently boots, performs initialization, and asserts `o_fpga_is_ready`.
- Arduino detects the HIGH level and begins SPI transactions.

**Case B: FPGA initializes first**
- FPGA boots and completes initialization, asserting `o_fpga_is_ready` HIGH.
- Arduino subsequently boots and completes its own initialization.
- Arduino configures the chip-select GPIO as HIGH and initializes SPI.
- Arduino detects `o_fpga_is_ready` already HIGH.
- Arduino begins SPI transactions immediately.

There shall be **no requirement for either device to detect or "catch" a short pulse** from the other. `o_fpga_is_ready` is a persistent level, not an event.

The design does not support or require recovery from the Arduino being reset independently by its own reset button. Such a reset may leave the FPGA and protocol state out of synchronization. The supported recovery action is to press the universal system reset button, which resets both the ATmega328P and FPGA and returns both devices to their defined startup sequences.

### 4.4 FPGA-ready signal semantics

This subsection defines the level semantics of `o_fpga_is_ready`.

`o_fpga_is_ready` is a **persistent LEVEL signal**, not a one-clock pulse or strobe.

- `o_fpga_is_ready = 0`: FPGA is not ready. It may be in reset, resynchronizing, or initializing internal state. The Arduino shall not initiate SPI transactions.
- `o_fpga_is_ready = 1`: FPGA is fully initialized and ready for normal SPI communication. The Arduino may begin and maintain SPI transactions.

Once asserted HIGH during normal operation, `o_fpga_is_ready` shall remain HIGH until the FPGA is reset or otherwise returned to its initialization state.

If the FPGA is reset (either by `i_rst_n` or by any internal recovery mechanism), `o_fpga_is_ready` shall immediately return LOW and remain LOW until initialization is again complete.

---

## 5. Functional Requirements

This section defines the supported arithmetic operations, floating-point model, and implementation limits.

### 5.1 Arithmetic operations

This subsection defines the operations supported by the accelerator.

The FPGA accelerator shall support the following operations:

- ADD
- SUB
- MUL
- DIV

These operations shall operate on 64-bit IEEE-754 binary64 floating-point operands.

### 5.2 Reduced IEEE 754 compliance

This subsection defines the reduced binary64 behavior required for the initial implementation.

The implementation shall follow a reduced IEEE 754 model to keep the design feasible within bachelor-level constraints.

The following requirements shall apply:

- only round-to-nearest, ties-to-even rounding shall be supported
- subnormal inputs and outputs shall be flushed to zero
- normalization shall be simplified where practical
- special cases such as Infinity and NaN shall be handled only in clearly defined overflow and underflow scenarios
- an input sanitizer shall be implemented so that exponent values equal to zero are treated as zero and exponent values equal to all 1s are flagged as unsupported
- when an input operand is unsupported, the FPGA shall set the Unsupported Operand status flag, drive the entire 64-bit result payload to `0x0000000000000000`, and not present the fallback payload as a valid mathematical result
- when a divide-by-zero exception occurs, the FPGA shall set the Divide-by-Zero status flag and drive the entire 64-bit result payload to `0x0000000000000000`, identical to the Unsupported Operand fallback behavior
- the ATmega328P host software shall check the status byte before consuming the result payload so that it does not mistakenly evaluate the unsupported-operand fallback as a valid mathematical `0.0`
- the ATmega328P host software shall check the status byte before consuming a divide-by-zero result payload so that it does not mistakenly evaluate the fallback as a valid mathematical `0.0`

This reduced model shall be treated as the formal arithmetic requirement for the project unless later extended.

### 5.3 Resource and timing constraints

This subsection defines the target device, clock range, datapath approach, and storage limits.

The design shall target the Intel Cyclone 10 LP 10CL025 FPGA on the QMTECH 10CL025 development board and shall be constrained to a practical bachelor-level implementation.

The system shall be designed to:

- use a shared datapath architecture to reduce resource usage
- use a moderate pipeline depth targeted at approximately 6 to 8 stages. The exact datapath pipeline depth shall be finalized during physical testing and timing closure.
- target a clock frequency between 50 MHz and 100 MHz
- rely on on-chip FPGA storage for buffering and control logic
- avoid external memory unless added as an optional extension

---

## 6. Hardware Architecture

This section describes the FPGA blocks, shared datapath, and buffering strategy.

### 6.1 Top-level architecture

This subsection identifies the functional blocks in the FPGA.

The FPGA shall contain the following functional blocks:

- SPI slave interface
- command decode and opcode handler
- input operand capture logic
- floating-point datapath
- output result assembly and transmit logic
- FIFO-based buffering for command and result data
- finite-state control logic

### 6.2 Shared datapath strategy

This subsection defines how arithmetic resources are shared across operations.

To optimize resource usage, the floating-point unit shall use a shared datapath architecture. Instead of implementing a separate fully independent divider, division shall be integrated into the same arithmetic pipeline and reuse DSP resources where practical.

The design shall be organized as a multi-cycle unit with moderate pipeline depth to reduce logic consumption and improve timing feasibility.

### 6.3 Buffering strategy

This subsection defines the command and result storage requirements.

The host processor shall use a synchronous, blocking communication model. The host shall wait for each command transaction to complete, wait for the corresponding result-ready indication, and read the result before issuing another command.

The buffering structure shall provide:

- command storage with a strict depth of one (1), for one pending operation
- result storage with a strict depth of one (1), for one computed result
- asynchronous handshake signaling between the ATmega328P and FPGA

The FPGA shall only need to store one pending command and one computed result at a time. Concurrent queued operations and streaming command submission are outside the scope of the initial design.

---

## 7. Communication Protocol

This section defines SPI ownership, framing, byte order, and opcode encoding.

### 7.1 SPI role assignment

This subsection assigns the SPI master and slave roles.

- ATmega328P shall operate as SPI master.
- FPGA shall operate as SPI slave.

### 7.2 Active-low chip select

This subsection defines the meaning of active-low `i_spi_cs_n`.

The FPGA shall consider the transaction active while `i_spi_cs_n` is LOW. When `i_spi_cs_n` is HIGH, the FPGA shall ignore incoming data and return to idle.

### 7.3 Data ordering

This subsection states the required ordering for multi-byte transfers.

All multi-byte operands and results shall be transferred in MSB-first order. This shall match the bit ordering expected by the host and FPGA datapath.

### 7.4 Command frame format

This subsection defines the command frame sent from the ATmega328P to the FPGA.

The ATmega328P shall transmit a command frame of 17 bytes total while `i_spi_cs_n` is LOW:

- 1 byte opcode
- 8 bytes operand A
- 8 bytes operand B

The command frame shall be organized as:

```
[OPCODE][A0..A7][B0..B7]
```

In simple terms, the command is the task that tells the FPGA: "perform this operation on these two numbers." The opcode identifies the operation, while the operands carry the data to be processed.

### 7.5 Result frame format

This subsection defines the result frame sent from the FPGA to the ATmega328P.

The FPGA shall return one result frame of 9 bytes (72 bits):

```
[R0..R7][STATUS]
```

The first 8 bytes are the IEEE-754 binary64 result payload, transmitted most-significant byte first. The ninth byte is the status byte, transmitted after the result payload. The result frame is transmitted only after the ATmega328P has detected `o_hs_to_mcu = HIGH`, driven `i_spi_cs_n` LOW, and begun the result transaction.

The status byte shall use the following bit encoding:

| Bit | Flag | Meaning |
|---:|---|---|
| 0 | FTZ (Underflow) | Set to 1 if the result was subnormal and flushed to zero. |
| 1 | Overflow | Set to 1 if the computed result exceeded the maximum representable binary64 value. |
| 2 | Unsupported Operand | Set to 1 if an input operand had an exponent of all 1s. |
| 3 | Divide-by-Zero | Set to 1 if a division by zero was attempted. |
| 4-7 | Reserved | Reserved for future use and driven to 0. |

When the Divide-by-Zero flag is set, the 64-bit result payload shall be `0x0000000000000000`. This is the same zero-payload fallback used when the Unsupported Operand flag is set.

### 7.6 Byte order and endianness

This subsection defines the byte order for operands, result data, and status.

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

The status byte is transmitted immediately after R7. The complete result transfer is therefore 72 bits: 64 bits of result payload followed by 8 bits of status.

In practice, each 64-bit value is an 8-byte array sent from the highest-order byte to the lowest-order byte. This makes host-side unpacking straightforward.

### 7.7 Opcode encoding

This subsection defines the opcode values for the four arithmetic operations.

The opcode shall be a single byte with the operation encoded in the low two bits.

| Bits [1:0] | Operation |
|---|---|
| 00 | ADD |
| 01 | SUB |
| 10 | MUL |
| 11 | DIV |

Upper opcode bits shall be reserved and shall not be used by the initial design.

---

## 8. Handshaking Requirements

This section defines the command-start pulse, result-ready level, FPGA-ready level, and startup handshake behavior.

The FPGA shall provide handshake signals for command acceptance, transaction state, and result availability.

### 8.1 MCU-to-FPGA handshake (i_hs_to_fpga)

This subsection defines the command-start handshake signal.

A command-start pulse `i_hs_to_fpga` shall be provided from the ATmega328P to the FPGA after the complete 17-byte command has been received and `i_spi_cs_n` has returned HIGH. The pulse shall request that the FPGA begin processing the captured command.

`i_hs_to_fpga` is a pulse, not a persistent level. It shall be asserted for one defined host/FPGA interface event and then deasserted. The FPGA shall accept the pulse only when `o_fpga_is_ready` is HIGH and a complete command is pending. It is independent of `i_spi_cs_n`: `i_spi_cs_n` frames the command transfer, while `i_hs_to_fpga` starts computation.

The `i_hs_to_fpga` pulse generated by the ATmega328P must remain HIGH for a minimum duration of 3 FPGA clock cycles (for example, more than 60 ns at 50 MHz) to ensure reliable synchronization in the FPGA clock domain.

### 8.2 FPGA-to-MCU handshake (o_hs_to_mcu)

This subsection defines the result-ready handshake signal.

A result-ready signal `o_hs_to_mcu` shall be provided from the FPGA to the ATmega328P when a computed result and its status byte are ready for transmission.

`o_hs_to_mcu` is a persistent level, not a pulse. The FPGA shall drive it HIGH when the 72-bit result frame is ready and shall keep it HIGH while the ATmega328P reads the result with `i_spi_cs_n` LOW. After all 72 bits have been transmitted, the FPGA shall drive `o_hs_to_mcu` LOW. The ATmega328P shall detect this LOW transition and then drive `i_spi_cs_n` HIGH to end the result transaction.

### 8.3 FPGA startup-ready signal (o_fpga_is_ready)

This subsection defines the persistent FPGA initialization-ready signal.

`o_fpga_is_ready` is a separate, persistent LEVEL signal that indicates FPGA operational readiness. This signal is **distinct from** SPI chip select and the result-ready handshake.

**Behavior:**

- `o_fpga_is_ready = 0`: FPGA is not ready for any SPI transactions. This occurs:
  - While external reset `i_rst_n` is asserted (LOW)
  - While the FPGA is resynchronizing reset to the FPGA clock domain
  - While the FPGA is performing internal initialization
  
- `o_fpga_is_ready = 1`: FPGA has completed initialization and is ready to accept normal SPI transactions under `i_spi_cs_n` control

**Critical semantics:**

- `o_fpga_is_ready` is a **persistent level**, not a pulse or strobe. It shall remain stable between edges.
- The Arduino shall poll or monitor this signal and only begin SPI transactions when it is HIGH.
- Once HIGH during normal operation, it shall remain HIGH.
- When the FPGA is reset (i_rst_n goes LOW), `o_fpga_is_ready` shall immediately go LOW.
- After reset is released and initialization is complete, `o_fpga_is_ready` shall return HIGH and remain HIGH until the FPGA is reset again.
- There is no requirement for the Arduino to "catch" a rising edge; the persistent level is sufficient.

**Relationship to other signals:**

- `o_fpga_is_ready` does NOT replace `i_spi_cs_n`. `i_spi_cs_n` still controls individual SPI transactions.
- `o_fpga_is_ready` does NOT replace the result-ready handshake (`o_hs_to_mcu`). Both signals serve distinct protocol roles.
- Reset, `o_fpga_is_ready`, `i_spi_cs_n`, and the handshake signals are independent and should not be conflated.

### 8.4 Arduino startup sequence

This subsection defines the Arduino initialization order before normal transactions.

The ATmega328P firmware shall follow this initialization order:

1. ATmega328P boots and begins execution.
2. Configure the chip-select GPIO as an output.
3. Immediately drive the chip-select GPIO HIGH to ensure the SPI interface is idle.
4. Configure the GPIO pin connected to `o_fpga_is_ready` as an input.
5. Initialize SPI in Mode 0 (`CPOL = 0`, `CPHA = 0`) with a clock frequency no greater than 8 MHz. The ATmega328P host firmware shall also enable its internal pull-up resistor on the MISO pin to prevent floating logic levels while the FPGA MISO output is inactive.
6. Initialize any other required host-side peripherals and internal state.
7. Poll or wait for `o_fpga_is_ready` to become HIGH. **Do NOT assume FPGA is ready after a fixed timeout.** The persistent level is the synchronization mechanism.
8. Once `o_fpga_is_ready` is HIGH, Arduino may begin a command transaction by driving the chip-select GPIO LOW.

### 8.5 No artificial startup delay

This subsection defines the startup synchronization rule.

The Arduino firmware shall not rely on fixed delays such as "wait 100 ms after reset" as the primary startup synchronization mechanism. The FPGA shall assert `o_fpga_is_ready` based on completion of actual internal initialization, and the Arduino shall wait for that persistent level signal.

### 8.6 Interrupt-driven operation

This subsection defines the expected host-side completion notification model.

The design shall support interrupt-driven or event-driven communication so that the host processor does not need to constantly poll for completion when new data is available.

---

## 9. SPI Transaction Management

This section defines `i_spi_cs_n`-controlled transactions, fatal aborted-frame behavior, and the shared reset behavior during operation.

The FPGA shall treat unexpected transaction termination as a fatal host-sync error at the SPI transaction boundary.

The SPI interface shall use Mode 0 timing (`CPOL = 0`, `CPHA = 0`). The ATmega328P shall not drive `i_spi_sck` above 8 MHz. The ATmega328P host firmware shall enable its internal pull-up resistor on the MISO pin so that the host input does not float while the FPGA drives `o_spi_miso` High-Z when `i_spi_cs_n` is HIGH.

### 9.1 Chip select role

This subsection defines how `i_spi_cs_n` starts and ends an SPI transaction.

`i_spi_cs_n` is active-low and controls the scope of individual SPI transactions.

- `i_spi_cs_n = HIGH`: SPI transaction is inactive/idle. The FPGA shall ignore incoming SPI data, ignore SPI clock, and return to a default state for the MISO line. No command processing shall occur.

- `i_spi_cs_n = LOW`: SPI transaction is active. The FPGA shall capture incoming bytes from MOSI according to the current protocol state. When `i_spi_cs_n` returns HIGH, the FPGA shall complete or abort the transaction as appropriate.

### 9.2 Arduino CS behavior

This subsection defines when the Arduino must hold the chip-select GPIO inactive or assert it.

The Arduino shall maintain the chip-select GPIO HIGH (inactive) during all of the following conditions:

- During ATmega328P reset/boot
- During firmware initialization
- While waiting for `o_fpga_is_ready` to become HIGH
- Between SPI transactions when no command is being sent
- During normal operation when no SPI transaction is active

The Arduino shall drive its chip-select GPIO LOW only when `o_fpga_is_ready` is HIGH and when actively transmitting a command frame or reading a complete result frame.

### 9.3 Aborted SPI transactions

This subsection defines the behavior for an incomplete command or result transaction.

The FPGA shall handle the case where a SPI transaction is terminated incompletely before the full frame is received.

**Example scenario:**
- `i_spi_cs_n` transitions LOW (transaction begins)
- Some bytes are transferred over SPI
- The transaction is interrupted before the complete frame is received
- `i_spi_cs_n` transitions HIGH before the complete 17-byte command frame is received

**Required FPGA behavior:**

Unexpected deassertion of `i_spi_cs_n` (transitioning HIGH before the full 17-byte command or 9-byte result is transferred) is considered a fatal host-sync error and is out of scope for the RTL recovery logic. If an aborted transaction occurs, the system state is undefined, and recovery requires pressing the universal system reset button to re-initialize both the ATmega328P and the FPGA.

### 9.4 Complete transaction definition

This subsection defines when command and result transactions are complete.

A command transaction is **complete and valid** only when:

- `i_spi_cs_n` has been LOW (active) for the entire duration of receiving the frame
- Exactly 17 bytes have been successfully received while `i_spi_cs_n` is LOW
- `o_fpga_is_ready` was HIGH when the transaction began (or remained HIGH throughout)
- `i_spi_cs_n` then transitions HIGH, after which the ATmega328P pulses `i_hs_to_fpga`

A result transaction is considered complete only after exactly 72 bits have been shifted out: the 64-bit result payload followed by the 8-bit status byte. The FPGA shall lower `o_hs_to_mcu` after the 72nd bit. The ATmega328P shall then drive `i_spi_cs_n` HIGH.

If `i_spi_cs_n` transitions HIGH before the full 17-byte command or 9-byte result is transferred, the transaction is **aborted** and the system state is undefined. Recovery requires pressing the universal system reset button to re-initialize both the ATmega328P and the FPGA.

### 9.5 Universal system reset during operation

This subsection defines the supported reset action while the system is operating.

The supported system reset mechanism is a universal active-low reset button connected to both the ATmega328P and FPGA. Pressing this button shall reset both devices together. Independent reset of the Arduino, including pressing an Arduino-only reset button or an automatic bootloader reset, is outside the supported operating model.

**Required system behavior:**

When the universal system reset is pressed:

- External reset `i_rst_n` transitions LOW and resets both the ATmega328P and FPGA.
- `o_fpga_is_ready` immediately goes LOW.
- The Arduino chip-select GPIO shall return to HIGH.
- Any in-flight SPI transaction is aborted (treated per Section 9.3).
- Any arithmetic operation in progress is abandoned.
- `i_rst_n` transitions HIGH and both devices begin their startup sequences.
- FPGA performs reset synchronization and initialization.
- `o_fpga_is_ready` returns HIGH after initialization.
- Arduino initializes SPI and resumes communication only after detecting `o_fpga_is_ready` HIGH.


---

## 10. Circuitry and Voltage-Level Requirements

This section defines the logic-voltage domains and required level-shifting device.

The ATmega328P and FPGA operate at different logic levels. The ATmega328P shall operate at 5 V logic, while the Cyclone 10 LP FPGA shall operate at 3.3 V logic.

The system shall therefore use a voltage-level shifting interface between the MCU and FPGA domains. The required component for this design shall be the SN74LVC245AN. This device shall be used to translate unidirectional logic signals between the ATmega328P and FPGA to ensure safe and reliable electrical communication.

---

## 11. Verification and Validation

This section defines how the implementation shall be compared with the C++ reference model.

The project shall validate functionality through an automated test framework that compares the FPGA result to a C++ baseline implementation using the standard library.

### 11.1 Validation method

This subsection defines the reference-model comparison procedure.

The validation framework shall:

- generate test vectors for normal arithmetic cases
- generate edge-case inputs for zero, overflow, underflow, and signed zero behavior
- compare FPGA output against the baseline software result
- report mismatches and numerical error metrics

### 11.2 Required test categories

This subsection lists the required functional and boundary tests.

- basic arithmetic correctness
- signed zero handling
- overflow behavior
- underflow and flush-to-zero handling
- divide-by-zero handling
- large-magnitude operand cases
- boundary condition checks

---

## 12. Implementation Constraints

This section records the scope limits for the initial proof of concept.

The following constraints shall define the final implementation scope:

- no external memory is required for the primary proof-of-concept
- all storage shall be implemented using on-chip FPGA resources where possible
- no broad IEEE 754 compliance beyond the stated reduced model shall be required
- no multi-mode rounding support shall be implemented
- no aggressive high-throughput division architecture shall be required
- no concurrent multi-operation arithmetic engine shall be required for the initial design

The design shall prioritize feasibility, correctness, and verification over maximum throughput or broad standard compliance.

---

## 13. Example Transactions

This section gives complete command and result examples for the four supported operations.

The following examples define the expected transaction format and data ordering for command and result packets.

### 13.1 Example A: Addition

This subsection gives a complete addition transaction.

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

Result packet (status byte shown symbolically):

```
[40 08 00 00 00 00 00 00][STATUS]
```

### 13.2 Example B: Subtraction

This subsection gives a complete subtraction transaction.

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

Result packet (status byte shown symbolically):

```
[40 1C 00 00 00 00 00 00][STATUS]
```

### 13.3 Example C: Multiplication

This subsection gives a complete multiplication transaction.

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

Result packet (status byte shown symbolically):

```
[40 20 00 00 00 00 00 00][STATUS]
```

### 13.4 Example D: Division

This subsection gives a complete division transaction.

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

Result packet (status byte shown symbolically):

```
[40 0C 00 00 00 00 00 00][STATUS]
```

---

## 14. RTL Implementation Expectations

This section translates the protocol and reset requirements into observable RTL behavior.

The top-level FPGA RTL design shall exhibit the following behavior characteristics.

### 14.1 Reset and initialization behavior

This subsection defines the required RTL behavior during reset release and initialization.

After reset is released (`i_rst_n = 1`):

- All state machines shall be driven to known idle states (not waiting indefinitely for inputs).
- All SPI receive/transmit buffers and counters shall be cleared.
- Any partial or pending transaction state shall be discarded.
- `o_fpga_is_ready` shall remain LOW during reset synchronization and initialization.
- After initialization is complete, `o_fpga_is_ready` shall transition HIGH. The exact initialization cycle count before this assertion shall be formally characterized during physical hardware testing.
- `o_spi_miso` shall have a defined, stable idle behavior consistent with the SPI implementation (typically HIGH or LOW depending on SPI protocol chosen).
- Normal command processing shall NOT begin before `o_fpga_is_ready` is asserted HIGH.

### 14.2 SPI interface idle behavior

This subsection defines the idle behavior of the SPI interface.

When `i_spi_cs_n` is HIGH (transaction inactive):

- The FPGA shall not capture or process incoming MOSI data.
- The FPGA shall not drive clock-domain state changes based on `i_spi_sck`.
- The MISO line shall be placed in a high-impedance (High-Z) state when `i_spi_cs_n` is HIGH, conforming to standard SPI bus sharing rules.
- The SPI interface shall be ready to accept a new transaction when `i_spi_cs_n` transitions LOW (while `o_fpga_is_ready` is HIGH).

### 14.3 CS transition handling

This subsection defines the RTL response to `i_spi_cs_n` assertion and deassertion.

When `i_spi_cs_n` transitions from HIGH to LOW (start of transaction):

- The FPGA shall begin capturing incoming bytes on MOSI, synchronized to `i_spi_sck`.
- The FPGA shall track the number of bytes received within this transaction.

When `i_spi_cs_n` transitions from LOW to HIGH (end of transaction):

- If exactly 17 bytes have been received while `i_spi_cs_n` remains LOW:
  - The transaction is COMPLETE. The command shall be queued for processing (subject to `o_fpga_is_ready`).
  
- If fewer than 17 bytes have been received:
  - The transaction is ABORTED. The system state is undefined, and recovery requires pressing the universal system reset button to re-initialize both the ATmega328P and the FPGA.

### 14.4 FPGA-ready and command processing

This subsection defines when the RTL may accept and process a command.

Normal command processing (moving a command from receive buffer to the arithmetic datapath) shall only occur when `o_fpga_is_ready` is HIGH. Once asserted HIGH, `o_fpga_is_ready` shall NEVER transition LOW during an active SPI transaction or computation unless a hard system reset is triggered by `i_rst_n = 0`. The FPGA shall not abandon or arbitrarily terminate an active transaction or in-flight computation by changing `o_fpga_is_ready`; readiness may return LOW only as part of the reset behavior defined in Section 14.5.

### 14.5 Reset while operating

This subsection defines the RTL response to reset during a transaction or computation.

If `i_rst_n` transitions LOW at any time:

- All state machines shall immediately enter reset.
- `o_fpga_is_ready` shall immediately go LOW (not wait for synchronization to complete).
- Any SPI transaction in progress is aborted.
- Any arithmetic operation in progress is abandoned.
- Reset synchronization and initialization shall proceed as described in Section 14.1.

### 14.6 Handshake signal behavior

This subsection defines the RTL behavior of both handshake signals.

`i_hs_to_fpga` and `o_hs_to_mcu` are protocol-level handshake signals that are **independent** of `o_fpga_is_ready` and `i_spi_cs_n`.

- `i_hs_to_fpga` is a one-event command-start pulse after the command `i_spi_cs_n` transaction.
- `o_hs_to_mcu` is held HIGH from result completion until the 72-bit result/status transfer is complete, then is driven LOW before `i_spi_cs_n` returns HIGH.
- `i_hs_to_fpga` shall not start a command while `o_fpga_is_ready` is LOW. A reset shall clear any pending handshake or result state.
- These handshakes are NOT replaced or superseded by `o_fpga_is_ready`.

---

## 15. Summary

This section summarizes the required architecture, protocol, validation scope, and reset model.

The FloatMega328P system shall provide an FPGA floating-point coprocessor for an ATmega328P host. The devices may initialize at different rates, but they use the shared reset mechanism defined in Section 4.

### 15.1 System design principles

This subsection summarizes the reset, readiness, transaction, and clock-domain principles.

1. **Shared reset requirement:** The supported reset mechanism is one universal button that resets both the ATmega328P and FPGA together. Independent Arduino reset recovery is outside the scope of this design.

2. **Persistent synchronization signal:** The `o_fpga_is_ready` output is a persistent LEVEL signal that indicates FPGA readiness. It is not a pulse or strobe, allowing Arduino startup to be delayed relative to FPGA startup (or vice versa).

3. **Aborted transaction handling:** Unexpected deassertion of `i_spi_cs_n` before the full command or result frame is transferred is a fatal host-sync error. Recovery requires pressing the universal system reset button to re-initialize both the ATmega328P and the FPGA.

4. **Independent clock domains:** The Arduino and FPGA may start at different times and proceed at different rates. The protocol shall not assume synchronized startup.

### 15.2 Functional scope

This subsection summarizes the supported protocol and arithmetic scope.

The system shall:

- Receive a 17-byte command frame (opcode + two 64-bit operands) via SPI
- Process one of four arithmetic operations: ADD, SUB, MUL, or DIV
- Return a 9-byte result frame (64-bit result payload plus an 8-bit status byte)
- Support a reduced IEEE 754 model suitable for bachelor-level implementation
- Implement SPI-based handshake signaling and buffering
- Operate under deterministic, synthesizable RTL on the Intel Cyclone 10 LP 10CL025
- Use moderate pipeline depth (6–8 stages) and shared datapath architecture
- Target 50–100 MHz operation

### 15.3 High-level startup and operation flow

This subsection summarizes the normal startup and transaction sequence.

```
RESET (external active-low pulse)
  ↓
Arduino and FPGA begin independent initialization
  ↓
Arduino: Set CS HIGH, initialize SPI, wait for FPGA_READY
FPGA:    Initialize internal state, assert o_fpga_is_ready HIGH
  ↓
Arduino detects o_fpga_is_ready HIGH
  ↓
Arduino: Drive CS LOW (begin SPI transaction)
  ↓
Arduino transfers 17-byte command, FPGA receives
  ↓
Arduino: Drive CS HIGH (end transaction)
  ↓
FPGA: Process command, compute result
  ↓
FPGA: Signal result ready via o_hs_to_mcu and hold it HIGH
  ↓
Arduino drives CS LOW and reads 72 bits via SPI
  ↓
FPGA drives o_hs_to_mcu LOW; Arduino drives CS HIGH
  ↓
Repeat from step "Arduino: Drive CS LOW"
```

### 15.4 Validation

This subsection summarizes the required validation approach.

The implementation shall be validated against a C++ reference model using test vectors covering basic arithmetic, edge cases, and boundary conditions. Verification shall confirm correct operation across normal operation, reset scenarios, and fatal aborted-transaction handling.

### 15.5 Constraints and scope

This subsection summarizes the implementation boundaries.

- No external memory required (proof-of-concept design).
- All storage on-chip.
- Reduced IEEE 754 compliance as specified.
- Practical bachelor-level implementation suitable for coursework and embedded system integration.
- Future extension to full IEEE 754 or higher throughput shall be supported by the modular design.

## 16. Physical Pin Assignments

This section defines the physical connections between the Arduino Nano or an equivalent ATmega328P implementation and the QMTECH 10CL025 FPGA board. Signal names in the tables use the RTL top-level port names from Section 2.

### 16.1 Arduino Nano and ATmega328P pins

The Arduino Nano and the equivalent ATmega328P SPI signals use the following pins. Arduino digital pin names are shown together with their ATmega328P port names.

| Function | Arduino Nano pin | ATmega328P pin | Direction | RTL signal |
|---|---|---|---|---|
| SPI chip select | D10 | PB2 | Arduino to FPGA | `i_spi_cs_n` |
| SPI clock (SCK) | D13 | PB5 | Arduino to FPGA | `i_spi_sck` |
| SPI data out (MOSI) | D11 | PB3 | Arduino to FPGA | `i_spi_mosi` |
| SPI data in (MISO) | D12 | PB4 | FPGA to Arduino | `o_spi_miso` |
| Result-ready handshake | D8 | PB0 | FPGA to Arduino | `o_hs_to_mcu` |
| Command-start handshake | D7 | PD7 | Arduino to FPGA | `i_hs_to_fpga` |
| FPGA-ready indicator | D4 | PD4 | FPGA to Arduino | `o_fpga_is_ready` |

`D10` shall remain HIGH whenever no SPI transaction is active. The handshake and FPGA-ready pins are separate from the SPI pins: `D7` carries the command-start event, `D8` indicates that a result is ready, and `D4` indicates persistent FPGA readiness.

### 16.2 QMTECH 10CL025 FPGA pins

The following package pins are assigned on the QMTECH 10CL025 board. The active-low signals retain the `_n` suffix used by the RTL.

| Board function | QMTECH FPGA pin | Direction | RTL port |
|---|---|---|---|
| SPI chip select | R11 | Input | `i_spi_cs_n` |
| SPI clock (SCK) | R12 | Input | `i_spi_sck` |
| SPI data in (MOSI) | M10 | Input | `i_spi_mosi` |
| Command-start handshake | P11 | Input | `i_hs_to_fpga` |
| FPGA reset, active-low | R13 | Input | `i_rst_n` |
| Result-ready handshake | T11 | Output | `o_hs_to_mcu` |
| SPI data out (MISO) | T12 | Output | `o_spi_miso` |
| FPGA-ready indicator | P9 | Output | `o_fpga_is_ready` |

The FPGA system-clock pin `i_clk_fpga` is not listed because no board pin was specified for it in this pin assignment. It shall be assigned separately in the project constraints file together with the required I/O standards and timing constraints.

The `i_clk_fpga` physical pin is deliberately omitted from this table and shall be defined directly in the Quartus `.qsf` constraints file once the oscillator routing is confirmed.

