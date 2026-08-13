# FloatMega328P — Hardware Specification Manual

**Device Under Test (DUT):** FloatMega328P<br>
**Function:** FPGA-based IEEE-754 double-precision (FP64) floating-point coprocessor for an ATmega328P host<br>
**Target FPGA:** Intel Cyclone 10 LP 10CL120<br>
**Host MCU:** ATmega328P (UNO R3–compatible board)<br>
**Interface:** SPI (Mode 0–3, configurable), 5V↔3.3V level-shifted<br>
**Revision:** v0.1 (Draft — derived from thesis manuscript, May 2026)<br>

> **Note on status:** Fields marked **[TBD]** are not yet fixed by the manuscript's methodology chapter and require a design decision before RTL freeze (e.g., exact opcode bit-widths, exact handshake polarity). Everything else reflects values explicitly stated in the thesis scope.

---

## 1. Overview

FloatMega328P is a shared-datapath FP64 coprocessor that offloads IEEE-754 double-precision **add, subtract, multiply, and divide** from an ATmega328P host over SPI. It is not a full IEEE-754 implementation — it targets a **reduced-compliance subset** appropriate for bachelor-thesis scope:

- Single rounding mode: round-to-nearest, ties-to-even
- Subnormal inputs/outputs flushed to zero (FTZ)
- Inputs assumed pre-normalized
- Inf/NaN only generated on documented overflow/underflow, not full exception coverage
- Shared (time-multiplexed) datapaths rather than fully parallel, independent units

The FPGA is the **SPI slave**; the ATmega328P is the **SPI master**.

---

## 2. Top-Level Block Diagram (textual)

```
 ATmega328P (SPI Master)                     FloatMega328P (SPI Slave / FPGA)
 ┌─────────────────────────┐                 ┌───────────────────────────────────┐
 │ Main App & Control Logic│                 │        SPI Slave Interface & FSM   │
 │        │                │  17B: opcode+A+B│  ┌───────────────┐                 │
 │ Custom AVR C++ Library  │ ───────────────► │  │ Opcode Decoder│                 │
 │        │                │                 │  └───────────────┘                 │
 │ Byte-serialize 64-bit   │  8B: 64-bit result│ Interrupt-Driven Handshaking      │
 │        │                │ ◄─────────────── │                                   │
 │ SPI Master (MOSI/MISO/  │                 │        I/O FIFO Buffers            │
 │ SCK/SS)                 │  Handshake(→FPGA)│ Reassembly of 8 bytes → 64-bit reg │
 │                         │ ───────────────► │                                   │
 │                         │  Handshake(→MCU) │      IEEE-754 FPU DataPath         │
 │                         │ ◄─────────────── │        (6–8 stage pipeline)        │
 │                         │                 │  ┌───────────────┐┌──────────────┐ │
 │                         │                 │  │Add/Sub DP     ││Mul/Div DP    │ │
 │                         │                 │  │(Shared LEs)   ││(Shared DSPs) │ │
 │                         │                 │  └───────────────┘└──────────────┘ │
 └─────────────────────────┘                 └───────────────────────────────────┘
```

---

## 3. Top-Level Port List

| Port Name | Dir (FPGA side) | Width | Description |
|---|---|---|---|
| `i_clk_fpga` | in | 1 | FPGA core clock, target 50–100 MHz |
| `i_rst_n` | in | 1 | Active-low async/sync reset **[TBD polarity]** |
| `i_spi_sck` | in | 1 | SPI clock, driven by ATmega328P master |
| `i_spi_mosi` | in | 1 | Master Out / Slave In — opcode + operand bytes |
| `o_spi_miso` | out | 1 | Master In / Slave Out — 8-byte result |
| `i_spi_cs_n` | in | 1 | Chip/Slave Select, active-low, frames one transaction |
| `i_hs_to_fpga` | in | 1 | Handshake line: MCU signals FPGA that a new request is staged (interrupt to FPGA) |
| `o_hs_to_mcu` | out | 1 | Handshake line: FPGA signals MCU that result is ready (interrupt to MCU) / BUSY-READY status |
| `o_status_flag` | out | 1–2 **[TBD]** | Optional: Inf/NaN/overflow/underflow indicator accompanying result |

**Naming convention:** all top-level ports use `i_<name>` for inputs and `o_<name>` for outputs, relative to the FPGA (FloatMega328P) top module. Internal signals (Section 3.1 below) are not top-level ports and do not carry the prefix.

**Level shifting:** All signals above cross a 5V (ATmega328P) ↔ 3.3V (Cyclone 10 LP I/O bank) boundary on the custom PCB (Step 6A/6B). The FPGA-side port list above is post level-shift, 3.3V LVCMOS.

### 3.1 Internal-Only Signals

Not off-chip, but part of the datapath interface, for simulation/verification:

| Signal | Width | Description |
|---|---|---|
| `opcode` | 8b (nominally 2b used) **[TBD]** | Decoded operation select: `00`=ADD, `01`=SUB, `10`=MUL, `11`=DIV **[proposed encoding]** |
| `operand_a` | 64b | Reassembled IEEE-754 double, Operand A |
| `operand_b` | 64b | Reassembled IEEE-754 double, Operand B |
| `result` | 64b | IEEE-754 double result, valid on `result_valid` |
| `result_valid` | 1b | Pulses/holds high one cycle when result is ready to push to TX FIFO |
| `rx_fifo_full` / `rx_fifo_empty` | 1b each | RX FIFO (input byte stream) status |
| `tx_fifo_full` / `tx_fifo_empty` | 1b each | TX FIFO (output byte stream) status |

---

## 4. SPI Transaction Format

### 4.1 Command (Host → FPGA): 17-byte payload

| Byte offset | Field | Size |
|---|---|---|
| 0 | Opcode | 1 byte |
| 1–8 | Operand A (64-bit double, byte-serialized) | 8 bytes |
| 9–16 | Operand B (64-bit double, byte-serialized) | 8 bytes |

- Byte order: **[TBD]** — must be fixed (recommend MSB-first to match network/IEEE bit-order conventions and simplify the shift-register reassembly logic).
- Framed by `spi_cs_n` asserted low for the full 17-byte burst.

### 4.2 Result (FPGA → Host): 8-byte payload

| Byte offset | Field | Size |
|---|---|---|
| 0–7 | Result (64-bit double, byte-serialized) | 8 bytes |

- Clocked back to the host on MISO once `o_hs_to_mcu` indicates readiness.
- Full round-trip transaction = 17B (TX) + 8B (RX) = **25 bytes total** per operation (communication-latency metric in benchmarking, Step 8).

### 4.3 Opcode Table **[proposed — confirm bit-width in RTL]**

| Opcode | Operation |
|---|---|
| `00` | ADD |
| `01` | SUB |
| `10` | MUL |
| `11` | DIV |

---

## 5. FSM Specification (SPI Slave / Control)

States, per manuscript Step 4:

| State | Behavior |
|---|---|
| `IDLE` | Waiting for `i_spi_cs_n` assertion / `i_hs_to_fpga`. No FIFO activity. |
| `RX_OPCODE` | Shift in byte 0 from `i_spi_mosi`; decode into `opcode`; advance on byte-complete. |
| `RX_OPERANDS` | Shift in bytes 1–16 (Operand A then B) into RX FIFO; reassemble into two 64-bit registers. |
| `COMPUTE / MUX` | Route `operand_a`, `operand_b`, `opcode` into the shared datapath (Add/Sub or Mul/Div per opcode); datapath executes over its pipeline latency. |
| `TX_RESULT` | Push 64-bit `result` into TX FIFO as 8 bytes; shift out on `o_spi_miso`; assert `o_hs_to_mcu`; return to `IDLE`. |

**Handshaking:** Application-level (SPI itself has no native ACK). FPGA holds/asserts a BUSY-style status until setup/compute is complete; MCU only clocks the next transaction after observing READY (per Renesas-style BUSY/READY pattern referenced in the design rationale).

---

## 6. Datapath Specification

### 6.1 Shared Additive Datapath (Add/Sub)
- Single unified pipeline for both ADD and SUB, opcode-multiplexed.
- Implements: exponent comparison → significand alignment → add/sub → normalization → rounding/packing.
- Uses two-path (far-path / near-path) architecture:
  - **Far path:** large exponent difference — compound adder, rounding logic selects sum vs. sum+1 based on carry, followed by 1-bit normalization shift.
  - **Near path:** exponent difference of 0 or 1 — direct subtraction with cancellation handling.
- Resource target: Logic Elements (LEs), no dedicated DSP use.

### 6.2 Shared Multiplicative Datapath (Mul/Div)
- Single time-multiplexed unit; division is **integrated into the multiplication datapath** rather than implemented as an isolated iterative divider (resource-sharing decision).
- Multiplication: 53×53-bit significand multiply (including hidden bit), mapped onto Cyclone 10 LP DSP blocks; exponent addition with bias adjustment; normalization; rounding.
- Division: iterative, lower-throughput approach, reusing the same DSP resources as multiply.
- Resource target: DSP blocks (shared across MUL and DIV).

### 6.3 Pipeline
- Depth: **6–8 stages** (moderate depth, chosen to balance logic usage vs. timing closure).
- Clock target: **50–100 MHz**.
- One operation in flight at a time per the single shared time-multiplexed FPU model (opcode-gated) — not fully pipelined back-to-back independent ops in this scope.

### 6.4 Generation Tooling
- Arithmetic cores generated via **FloPoCo** (open-source parameterizable arithmetic core generator), output as Verilog/VHDL, then wrapped with the muxing/control logic described above.

---

## 7. Numeric Format & Compliance

| Item | Behavior |
|---|---|
| Format | IEEE-754 binary64 (double precision): 1 sign, 11 exponent, 52 fraction bits |
| Rounding mode | Round-to-nearest, ties-to-even (banker's rounding) — the **only** supported mode |
| Subnormals | **Flush-to-zero (FTZ)** on input and output — not gradually underflowed |
| Input assumption | Operands assumed pre-normalized; sanitizer treats `exponent == 0` as zero, flags `exponent == all-1s` as unsupported |
| Special values | Infinity / NaN generated **only** in documented overflow/underflow cases — not full IEEE-754 exception coverage |
| Exceptions/flags | Limited to signaling Inf/NaN on documented overflow/underflow; no full flag bank (inexact, invalid, etc. not individually tracked) |

---

## 8. Timing / Performance Targets

| Metric | Target / Note |
|---|---|
| FPGA clock | 50–100 MHz |
| Datapath latency | 5–15 cycles per op at FPGA clock (vs. 50–200 AVR instruction cycles in software) |
| Communication overhead | 25-byte SPI round trip (17B command + 8B result) per operation |
| Expected speedup | ~10–100× per single operation vs. ATmega328P software emulation |
| Benchmark workload | Discrete-time Kalman filter (matrix ops serialized into sequential API calls, since the shared datapath accepts one op at a time) |

---

## 9. FIFO / Buffering

- **RX FIFO:** absorbs incoming SPI byte stream (opcode + operands) before reassembly into 64-bit registers; block RAM/register-based.
- **TX FIFO:** holds outgoing 64-bit result as 8 bytes pending MISO shift-out.
- **Command/result queue:** optional deeper queue so the host can stream multiple ops without waiting after each transmission (hides communication overhead) — implemented via block RAM/registers, on-chip only (no external memory in this scope).

---

## 10. Verification Hooks

- **Automated Test Framework:** ATmega328P streams randomized 64-bit test vectors over SPI; hardware output is compared bit-exact against a C++ double-precision reference model.
- **Co-simulation:** ModelSim testbench replays the exact byte sequence the C++ API would send, to confirm FSM transitions (`RX_OPCODE → RX_OPERANDS → COMPUTE → TX_RESULT`) match expected timing before physical bring-up.
- **Metrics logged:** end-to-end latency (mean/SD/min/max), RMSE/MAE vs. software reference (Kalman filter benchmark), bit-accurate pass/fail, FPGA resource utilization (LEs, registers, BRAM, DSP blocks), Fmax from Quartus Timing Analyzer.

---

## 11. Open Items Before RTL Freeze

1. Exact opcode field width/encoding (proposed 2-bit value above).
2. Byte order (endianness) for 64-bit operand/result serialization.
3. Handshake line polarity and exact protocol (single BUSY/READY vs. separate interrupt lines to FPGA and to MCU).
4. Whether `status_flag` (Inf/NaN/overflow/underflow) is exposed as a separate SPI byte or packed into the 64-bit result's own bit pattern only.
5. Reset strategy (sync vs. async, polarity).