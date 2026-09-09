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

## 3. Reset Architecture and Startup Synchronization

The FloatMega328P system is composed of two independently clocked devices: an ATmega328P (Arduino Nano) acting as SPI master and an FPGA acting as SPI slave. Reset and startup behavior shall be designed to support multiple initialization sequences without requiring artificial delays or coupled reset lines.

### 3.1 Physical reset signal

The external reset signal `i_rst_n` is active-low and is connected to both the ATmega328P and FPGA. However, the devices may respond at different rates due to their independent clock domains and initialization sequences.

The firmware and RTL shall not assume that both devices are ready to communicate immediately after reset is released.

### 3.2 FPGA reset behavior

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

### 3.3 Startup race conditions

The specification shall support both possible initialization orderings:

**Case A: Arduino initializes first**
- Arduino boots and completes its initialization.
- Arduino configures CS as an output and drives it HIGH.
- Arduino initializes SPI and other host peripherals.
- Arduino waits for `o_fpga_is_ready` to become HIGH.
- FPGA subsequently boots, performs initialization, and asserts `o_fpga_is_ready`.
- Arduino detects the HIGH level and begins SPI transactions.

**Case B: FPGA initializes first**
- FPGA boots and completes initialization, asserting `o_fpga_is_ready` HIGH.
- Arduino subsequently boots and completes its own initialization.
- Arduino configures CS as HIGH and SPI.
- Arduino detects `o_fpga_is_ready` already HIGH.
- Arduino begins SPI transactions immediately.

There shall be **no requirement for either device to detect or "catch" a short pulse** from the other. The FPGA_READY signal is a persistent level, not an event.

### 3.4 FPGA-ready signal semantics

`o_fpga_is_ready` is a **persistent LEVEL signal**, not a one-clock pulse or strobe.

- `o_fpga_is_ready = 0`: FPGA is not ready. It may be in reset, resynchronizing, or initializing internal state. The Arduino shall not initiate SPI transactions.
- `o_fpga_is_ready = 1`: FPGA is fully initialized and ready for normal SPI communication. The Arduino may begin and maintain SPI transactions.

Once asserted HIGH during normal operation, `o_fpga_is_ready` shall remain HIGH until the FPGA is reset or otherwise returned to its initialization state.

If the FPGA is reset (either by `i_rst_n` or by any internal recovery mechanism), `o_fpga_is_ready` shall immediately return LOW and remain LOW until initialization is again complete.

---

## 4. Functional Requirements

### 4.1 Arithmetic operations

The FPGA accelerator shall support the following operations:

- ADD
- SUB
- MUL
- DIV

These operations shall operate on 64-bit IEEE-754 binary64 floating-point operands.

### 4.2 Reduced IEEE 754 compliance

The implementation shall follow a reduced IEEE 754 model to keep the design feasible within bachelor-level constraints.

The following requirements shall apply:

- only round-to-nearest, ties-to-even rounding shall be supported
- subnormal inputs and outputs shall be flushed to zero
- normalization shall be simplified where practical
- special cases such as Infinity and NaN shall be handled only in clearly defined overflow and underflow scenarios
- an input sanitizer shall be implemented so that exponent values equal to zero are treated as zero and exponent values equal to all 1s are flagged as unsupported or handled by a documented simple fallback

This reduced model shall be treated as the formal arithmetic requirement for the project unless later extended.

### 4.3 Resource and timing constraints

The design shall target the Intel Cyclone 10 LP 10CL120 FPGA and shall be constrained to a practical bachelor-level implementation.

The system shall be designed to:

- use a shared datapath architecture to reduce resource usage
- use a moderate pipeline depth of approximately 6 to 8 stages
- target a clock frequency between 50 MHz and 100 MHz
- rely on on-chip FPGA storage for buffering and control logic
- avoid external memory unless added as an optional extension

---

## 5. Hardware Architecture

### 5.1 Top-level architecture

The FPGA shall contain the following functional blocks:

- SPI slave interface
- command decode and opcode handler
- input operand capture logic
- floating-point datapath
- output result assembly and transmit logic
- FIFO-based buffering for command and result data
- finite-state control logic

### 5.2 Shared datapath strategy

To optimize resource usage, the floating-point unit shall use a shared datapath architecture. Instead of implementing a separate fully independent divider, division shall be integrated into the same arithmetic pipeline and reuse DSP resources where practical.

The design shall be organized as a multi-cycle unit with moderate pipeline depth to reduce logic consumption and improve timing feasibility.

### 5.3 Buffering strategy

The system shall implement command and result buffering to allow the host processor to stream operations without waiting after every transmission.

The buffering structure shall provide:

- command storage for pending operations
- output storage for computed results
- asynchronous handshaking between ATmega328P and FPGA

---

## 6. Communication Protocol

### 6.1 SPI role assignment

- ATmega328P shall operate as SPI master.
- FPGA shall operate as SPI slave.

### 6.2 Active-low chip select

The FPGA shall consider the transaction active while `CS` is low. When `CS` is high, the FPGA shall ignore incoming data and return to idle.

### 6.3 Data ordering

All multi-byte operands and results shall be transferred in MSB-first order. This shall match the bit ordering expected by the host and FPGA datapath.

### 6.4 Command frame format

The ATmega328P shall transmit a command frame of 17 bytes total:

- 1 byte opcode
- 8 bytes operand A
- 8 bytes operand B

The command frame shall be organized as:

```
[OPCODE][A0..A7][B0..B7]
```

In simple terms, the command is the task that tells the FPGA: "perform this operation on these two numbers." The opcode identifies the operation, while the operands carry the data to be processed.

### 6.5 Result frame format

The FPGA shall return one result frame of 8 bytes:

```
[R0..R7]
```

The result shall be the IEEE-754 binary64 representation of the computed value. In plain terms, the FPGA sends back the answer in the same 64-bit double format that the host expects.

### 6.6 Byte order and endianness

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

### 6.7 Opcode encoding

The opcode shall be a single byte with the operation encoded in the low two bits.

| Bits [1:0] | Operation |
|---|---|
| 00 | ADD |
| 01 | SUB |
| 10 | MUL |
| 11 | DIV |

Upper opcode bits shall be reserved and shall not be used by the initial design.

---

## 7. Handshaking Requirements

The FPGA shall provide handshaking mechanisms to indicate operation readiness, transaction state, and result availability.

### 7.1 MCU-to-FPGA handshake (i_hs_to_fpga)

A request-valid signal `i_hs_to_fpga` shall be provided from the ATmega328P to the FPGA indicating that a new command/operation is ready to be processed.

This signal is part of the protocol-level handshake and indicates command validity, independent of the SPI chip-select signal.

### 7.2 FPGA-to-MCU handshake (o_hs_to_mcu)

A result-ready signal `o_hs_to_mcu` shall be provided from the FPGA to the ATmega328P indicating that a computed result is valid and available for reading.

This signal is part of the protocol-level handshake and indicates result readiness.

### 7.3 FPGA startup-ready signal (o_fpga_is_ready)

`o_fpga_is_ready` is a separate, persistent LEVEL signal that indicates FPGA operational readiness. This signal is **distinct from** SPI chip select and the result-ready handshake.

**Behavior:**

- `o_fpga_is_ready = 0`: FPGA is not ready for any SPI transactions. This occurs:
  - While external reset `i_rst_n` is asserted (LOW)
  - While the FPGA is resynchronizing reset to the FPGA clock domain
  - While the FPGA is performing internal initialization
  
- `o_fpga_is_ready = 1`: FPGA has completed initialization and is ready to accept normal SPI transactions under CS control

**Critical semantics:**

- `o_fpga_is_ready` is a **persistent level**, not a pulse or strobe. It shall remain stable between edges.
- The Arduino shall poll or monitor this signal and only begin SPI transactions when it is HIGH.
- Once HIGH during normal operation, it shall remain HIGH.
- When the FPGA is reset (i_rst_n goes LOW), `o_fpga_is_ready` shall immediately go LOW.
- After reset is released and initialization is complete, `o_fpga_is_ready` shall return HIGH and remain HIGH until the FPGA is reset again.
- There is no requirement for the Arduino to "catch" a rising edge; the persistent level is sufficient.

**Relationship to other signals:**

- `o_fpga_is_ready` does NOT replace CS. CS still controls individual SPI transactions.
- `o_fpga_is_ready` does NOT replace the result-ready handshake (`o_hs_to_mcu`). Both signals serve distinct protocol roles.
- Reset, FPGA_READY, CS, and handshake signals are independent and should not be conflated.

### 7.4 Arduino startup sequence

The ATmega328P firmware shall follow this initialization order:

1. ATmega328P boots and begins execution.
2. Configure CS GPIO as an output.
3. Immediately drive CS HIGH to ensure idle state.
4. Configure the GPIO pin connected to `o_fpga_is_ready` as an input.
5. Initialize SPI (SPI master mode, appropriate clock speed).
6. Initialize any other required host-side peripherals and internal state.
7. Poll or wait for `o_fpga_is_ready` to become HIGH. **Do NOT assume FPGA is ready after a fixed timeout.** The persistent level is the synchronization mechanism.
8. Once `o_fpga_is_ready` is HIGH, Arduino may begin issuing SPI transactions (drive CS LOW, transfer bytes, drive CS HIGH).

### 7.5 No artificial startup delay

The Arduino firmware shall not rely on fixed delays such as "wait 100 ms after reset" as the primary startup synchronization mechanism. The FPGA shall assert `o_fpga_is_ready` based on completion of actual internal initialization, and the Arduino shall wait for that persistent level signal.

### 7.6 Interrupt-driven operation

The design shall support interrupt-driven or event-driven communication so that the host processor does not need to constantly poll for completion when new data is available.

---

## 8. SPI Transaction Management

The FPGA shall implement robust SPI transaction handling to support the required startup and recovery scenarios.

### 8.1 Chip select role

`i_spi_cs_n` is active-low and controls the scope of individual SPI transactions.

- `i_spi_cs_n = HIGH`: SPI transaction is inactive/idle. The FPGA shall ignore incoming SPI data, ignore SPI clock, and return to a default state for the MISO line. No command processing shall occur.

- `i_spi_cs_n = LOW`: SPI transaction is active. The FPGA shall capture incoming bytes from MOSI according to the current protocol state. When `i_spi_cs_n` returns HIGH, the FPGA shall complete or abort the transaction as appropriate.

### 8.2 Arduino CS behavior

The Arduino shall maintain CS HIGH (inactive) during all of the following conditions:

- During ATmega328P reset/boot
- During firmware initialization
- While waiting for `o_fpga_is_ready` to become HIGH
- Between SPI transactions when no command is being sent
- While the Arduino is being reprogrammed (firmware upload)

The Arduino shall drive CS LOW only when `o_fpga_is_ready` is HIGH and when actively transmitting a complete command frame.

### 8.3 Aborted SPI transactions

The FPGA shall handle the case where a SPI transaction is terminated incompletely before the full frame is received.

**Example scenario:**
- CS transitions LOW (transaction begins)
- Some bytes are transferred over SPI
- Arduino resets or the transaction is otherwise interrupted
- CS transitions HIGH before the complete 17-byte command frame is received

**Required FPGA behavior:**

When `i_spi_cs_n` transitions from LOW to HIGH before a complete command frame has been received:

- The FPGA shall discard the incomplete/partial command data.
- The FPGA shall reset the SPI receive state machine to idle.
- The FPGA shall clear all SPI transaction-specific receive buffers and counters.
- The FPGA shall return its SPI interface to the idle state and be ready to accept a completely new transaction.
- **The FPGA shall NOT require a hard reset to recover from an aborted transaction.**

### 8.4 Complete transaction definition

A SPI transaction is considered a **complete, valid command** only when:

- `i_spi_cs_n` has been LOW (active) for the entire duration of receiving the frame
- Exactly 17 bytes have been successfully received under active CS
- `o_fpga_is_ready` was HIGH when the transaction began (or remained HIGH throughout)
- `i_spi_cs_n` then transitions HIGH (transaction completes)

If CS transitions HIGH before 17 bytes are received, the transaction is **aborted** and the partial data shall be discarded.

### 8.5 Arduino firmware upload and reset

The Arduino Nano supports in-system programming via a serial bootloader. Normal firmware upload resets/restarts the ATmega328P without affecting the FPGA.

**Required system behavior:**

When the Arduino is being reprogrammed or resets:

- The FPGA shall continue operating normally. `o_fpga_is_ready` shall remain HIGH (unless the FPGA itself is being reset).
- Arduino CS shall return to HIGH (due to GPIO reset or default state).
- Any in-flight SPI transaction is aborted (treated per Section 8.3).
- Arduino shall re-initialize, following the startup sequence (Section 7.4).
- Arduino shall wait for `o_fpga_is_ready` (which should already be HIGH if FPGA was not reset).
- Arduino may resume normal SPI communication.

**Critical design principle:** Do NOT couple Arduino reset and FPGA reset in hardware or firmware. Normal Arduino firmware upload shall not require or force an FPGA reset. However, the system-level reset button (when present) may reset both devices together.

### 8.6 FPGA reset during Arduino operation

The system shall also support the case where the FPGA is reset independently while the Arduino is running.

**Required behavior:**

- External reset `i_rst_n` transitions LOW (FPGA enters reset).
- `o_fpga_is_ready` immediately goes LOW.
- FPGA SPI interface returns to idle; any in-flight transaction is aborted.
- Arduino should detect `o_fpga_is_ready` going LOW and halt new SPI transactions.
- If a transaction was in progress, it is aborted when `i_spi_cs_n` eventually returns HIGH.
- `i_rst_n` transitions HIGH (FPGA exits reset).
- FPGA performs reset synchronization and initialization.
- `o_fpga_is_ready` returns HIGH after initialization is complete.
- Arduino detects this and may resume normal SPI communication.

---

## 9. FPGA Top-Level Interface

The top-level FPGA module shall expose the following ports.

### 9.1 Inputs

| Port | Direction | Width | Description |
|---|---|---:|---|
| `i_clk_fpga` | input | 1 | FPGA system clock |
| `i_rst_n` | input | 1 | Active-low reset |
| `i_spi_sck` | input | 1 | SPI clock from ATmega328P |
| `i_spi_mosi` | input | 1 | SPI data from ATmega328P to FPGA |
| `i_spi_cs_n` | input | 1 | Active-low chip select |
| `i_hs_to_fpga` | input | 1 | Request/command ready signal |

### 9.2 Outputs

| Port | Direction | Width | Description |
|---|---|---:|---|
| `o_spi_miso` | output | 1 | SPI result data from FPGA to ATmega328P |
| `o_hs_to_mcu` | output | 1 | Result-ready handshake signal |
| `o_fpga_is_ready` | output | 1 | FPGA is initialized and ready to accept SPI transactions |

---

## 10. Circuitry and Voltage-Level Requirements

The ATmega328P and FPGA operate at different logic levels. The ATmega328P shall operate at 5 V logic, while the Cyclone 10 LP FPGA shall operate at 3.3 V logic.

The system shall therefore use a voltage-level shifting interface between the MCU and FPGA domains. The required component for this design shall be the SN74LVC245AN. This device shall be used to translate unidirectional logic signals between the ATmega328P and FPGA to ensure safe and reliable electrical communication.

---

## 11. Verification and Validation

The project shall validate functionality through an automated test framework that compares the FPGA result to a C++ baseline implementation using the standard library.

### 11.1 Validation method

The validation framework shall:

- generate test vectors for normal arithmetic cases
- generate edge-case inputs for zero, overflow, underflow, and signed zero behavior
- compare FPGA output against the baseline software result
- report mismatches and numerical error metrics

### 11.2 Required test categories

- basic arithmetic correctness
- signed zero handling
- overflow behavior
- underflow and flush-to-zero handling
- divide-by-zero handling
- large-magnitude operand cases
- boundary condition checks

---

## 12. Implementation Constraints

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

The following examples define the expected transaction format and data ordering for command and result packets.

### 13.1 Example A: Addition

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

### 13.2 Example B: Subtraction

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

### 13.3 Example C: Multiplication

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

### 13.4 Example D: Division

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

## 14. RTL Implementation Expectations

The top-level FPGA RTL design shall exhibit the following behavior characteristics.

### 14.1 Reset and initialization behavior

After reset is released (`i_rst_n = 1`):

- All state machines shall be driven to known idle states (not waiting indefinitely for inputs).
- All SPI receive/transmit buffers and counters shall be cleared.
- Any partial or pending transaction state shall be discarded.
- `o_fpga_is_ready` shall remain LOW during reset synchronization and initialization.
- After initialization is complete (typically within a few clock cycles), `o_fpga_is_ready` shall transition HIGH.
- `o_spi_miso` shall have a defined, stable idle behavior consistent with the SPI implementation (typically HIGH or LOW depending on SPI protocol chosen).
- Normal command processing shall NOT begin before `o_fpga_is_ready` is asserted HIGH.

### 14.2 SPI interface idle behavior

When `i_spi_cs_n` is HIGH (transaction inactive):

- The FPGA shall not capture or process incoming MOSI data.
- The FPGA shall not drive clock-domain state changes based on `i_spi_sck`.
- The MISO line shall present a defined idle value (not a floating or switching state).
- The SPI interface shall be ready to accept a new transaction when CS transitions LOW (while `o_fpga_is_ready` is HIGH).

### 14.3 CS transition handling

When `i_spi_cs_n` transitions from HIGH to LOW (start of transaction):

- The FPGA shall begin capturing incoming bytes on MOSI, synchronized to `i_spi_sck`.
- The FPGA shall track the number of bytes received within this transaction.

When `i_spi_cs_n` transitions from LOW to HIGH (end of transaction):

- If exactly 17 bytes have been received under continuous CS LOW:
  - The transaction is COMPLETE. The command shall be queued for processing (subject to `o_fpga_is_ready`).
  
- If fewer than 17 bytes have been received:
  - The transaction is ABORTED. All partial state shall be discarded. The SPI interface shall return to idle.
  - The FPGA shall NOT require a hard reset to recover.

### 14.4 FPGA-ready and command processing

Normal command processing (moving a command from receive buffer to the arithmetic datapath) shall only occur when `o_fpga_is_ready` is HIGH.

If `o_fpga_is_ready` transitions LOW while a command is being processed, the FPGA may:
- Complete the current in-flight operation (if far enough along) and deliver the result, or
- Abandon the in-flight operation and return to idle.

This is an implementation detail, but the interface shall be robust (no permanent hangs or undefined states).

### 14.5 Reset while operating

If `i_rst_n` transitions LOW at any time:

- All state machines shall immediately enter reset.
- `o_fpga_is_ready` shall immediately go LOW (not wait for synchronization to complete).
- Any SPI transaction in progress is aborted.
- Any arithmetic operation in progress is abandoned.
- Reset synchronization and initialization shall proceed as described in Section 14.1.

### 14.6 Handshake signal behavior

`o_hs_to_fpga` and `o_hs_to_mcu` are protocol-level handshake signals that are **independent** of `o_fpga_is_ready` and CS.

- These signals shall reflect the state of command validity and result readiness as designed in the original protocol.
- They are NOT affected by `o_fpga_is_ready` being LOW (except in the sense that no new commands are accepted while ready is LOW, so the protocol state may not progress).
- They are NOT replaced or superseded by `o_fpga_is_ready`.

---

## 15. Summary

The FloatMega328P system shall function as a robust FPGA-based floating-point coprocessor for an ATmega328P host, supporting independent initialization of both devices without requiring artificial startup delays or coupled reset behavior.

### 15.1 System design principles

1. **No coupled reset requirement:** Normal Arduino firmware upload (which resets the Arduino) shall not require or force an FPGA reset. However, the system reset button may reset both devices together.

2. **Persistent synchronization signal:** The `o_fpga_is_ready` output is a persistent LEVEL signal that indicates FPGA readiness. It is not a pulse or strobe, allowing Arduino startup to be delayed relative to FPGA startup (or vice versa).

3. **Robust transaction handling:** The FPGA shall gracefully handle incomplete SPI transactions terminated by CS going HIGH before the full frame is received. No hard reset is required to recover.

4. **Independent clock domains:** The Arduino and FPGA may start at different times and proceed at different rates. The protocol shall not assume synchronized startup.

### 15.2 Functional scope

The system shall:

- Receive a 17-byte command frame (opcode + two 64-bit operands) via SPI
- Process one of four arithmetic operations: ADD, SUB, MUL, or DIV
- Return an 8-byte result frame (64-bit result)
- Support a reduced IEEE 754 model suitable for bachelor-level implementation
- Implement SPI-based handshaking and buffering
- Operate under deterministic, synthesizable RTL on the Intel Cyclone 10 LP 10CL120
- Use moderate pipeline depth (6–8 stages) and shared datapath architecture
- Target 50–100 MHz operation

### 15.3 High-level startup and operation flow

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
FPGA: Signal result ready via o_hs_to_mcu
  ↓
Arduino reads 8-byte result via SPI (or uses second transaction)
  ↓
Repeat from step "Arduino: Drive CS LOW"
```

### 15.4 Validation

The implementation shall be validated against a C++ reference model using test vectors covering basic arithmetic, edge cases, and boundary conditions. Verification shall confirm correct operation across normal operation, reset scenarios, and aborted transaction recovery.

### 15.5 Constraints and scope

- No external memory required (proof-of-concept design).
- All storage on-chip.
- Reduced IEEE 754 compliance as specified.
- Practical bachelor-level implementation suitable for coursework and embedded system integration.
- Future extension to full IEEE 754 or higher throughput shall be supported by the modular design.

