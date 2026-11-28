# FloatMega328P Hardware Accelerator Specification

This document describes the behavior of the FloatMega328P prototype as it is
implemented by the FPGA RTL and the ATmega328P host library. The design is
intentionally small and practical: the Arduino sends one operation, waits for
the FPGA, reads one result, and then repeats.

The accelerator is not intended to be a complete IEEE 754 processor. It uses
64-bit binary floating-point bit patterns and a reduced set of rules that is
appropriate for an undergraduate hardware project.

## Table of Contents

- [1. System Overview](#1-system-overview)
- [2. Normal Operation](#2-normal-operation)
- [3. Startup and Reset](#3-startup-and-reset)
- [4. SPI Command and Result Frames](#4-spi-command-and-result-frames)
- [5. Handshake Signals](#5-handshake-signals)
- [6. Arithmetic Behavior](#6-arithmetic-behavior)
- [7. Arduino Host Behavior](#7-arduino-host-behavior)
- [8. RTL Behavior](#8-rtl-behavior)
- [9. Examples](#9-examples)
- [10. Verification Scope](#10-verification-scope)
- [11. Implementation Limits](#11-implementation-limits)

---

## 1. System Overview

The ATmega328P is the controller and SPI master. The FPGA is the SPI slave
and performs the arithmetic.

The default host communication settings are a `115200` baud UART on `COM9`
and an `8 MHz` ATmega328P SPI clock. The FPGA RTL SPI interface is compatible
with this 8 MHz SPI clock. Use the project Makefile and verification tools'
configuration options when a different serial port or baud rate is required.

For each operation:

1. The Arduino waits until the FPGA reports that it is ready.
2. The Arduino sends an opcode and two 64-bit operands over SPI.
3. The Arduino ends the command transaction.
4. The Arduino sends a short start request to the FPGA.
5. The FPGA performs the operation.
6. The FPGA raises its result-ready signal.
7. The Arduino reads the status byte and 64-bit result over SPI.
8. The Arduino checks the status before using the result.

Only one command is issued by the Arduino at a time. The FPGA contains FIFOs
and can represent several pending packets internally, but queued or streaming
operation from the Arduino is outside the normal host-library use case.

## 2. Normal Operation

The normal sequence is deliberately split into two SPI transactions.

### Command transaction

The Arduino pulls chip select LOW and clocks exactly 17 bytes into the FPGA:

```text
[opcode][operand A: 8 bytes][operand B: 8 bytes]
```

The Arduino then returns chip select HIGH. The FPGA recognizes the command
when the complete 136-bit frame has been received.

### Start request

After ending the command transaction, the Arduino raises the command-start
handshake for approximately 5 microseconds and then drives it LOW again. This
is much longer than the minimum needed by the FPGA synchronizer, so the FPGA
can reliably see the request even though the Arduino and FPGA use different
clocks.

The FPGA latches the request and starts the next available command. The
request does not carry operands; it only tells the FPGA to process the command
that was just received.

### Result transaction

When the result is available, the FPGA raises its result-ready handshake. The
Arduino pulls chip select LOW and clocks exactly 9 bytes from the FPGA:

```text
[status][result: 8 bytes]
```

The Arduino returns chip select HIGH after the ninth byte. The FPGA then makes
the result-ready handshake LOW again. The host library performs this entire
sequence synchronously, so a call such as `add()` does not return until the
result has been read or a timeout has occurred.

## 3. Startup and Reset

The system uses one shared active-low reset. It resets both the Arduino and the
FPGA together. Resetting only the Arduino is not a supported recovery method,
because the two devices may then disagree about the current SPI transaction.

On the FPGA, reset assertion immediately clears the control state, FIFOs,
arithmetic operation, SPI receive state, and result state. The FPGA-ready
signal is LOW during reset.

After reset is released, the FPGA reset controller releases the internal reset
and the ready signal becomes HIGH. In this implementation, the ready signal is
effectively the FPGA's synchronized-reset-complete indication; it is not a
separate command or a one-clock startup pulse.

The Arduino initializes its SPI and GPIO hardware, leaves chip select
inactive, and waits for the ready signal before sending a command. This works
whether the Arduino starts before or after the FPGA.

> **Important: Do not press the reset button while a Python verification
> program is running.** Resetting the shared system interrupts the current
> UART/SPI transaction, clears the FPGA state and FIFOs, and restarts the
> Arduino. The Python program is not reset with the hardware, so it can remain
> out of sync and report incomplete responses, timeouts, or misleading
> verification failures. Stop the Python program, release the button, wait for
> both devices to finish starting, and then restart the verification run.

If an incomplete SPI frame is abandoned by raising chip select early, the
frame is not accepted. The prototype does not attempt sophisticated recovery
from this host synchronization error. The supported recovery action is to use
the shared reset and start again.

## 4. SPI Command and Result Frames

SPI uses mode 0 and transfers the most significant byte first.

### Opcode

Only the low two bits of the opcode are used:

| Opcode | Operation |
|---:|---|
| `0x00` | Add |
| `0x01` | Subtract |
| `0x02` | Multiply |
| `0x03` | Divide |

### 64-bit values

Each operand and result is sent as eight bytes, from the most significant byte
to the least significant byte. For example:

```text
0x3FF0000000000000
```

is transferred as:

```text
3F F0 00 00 00 00 00 00
```

### Status byte

The result status byte uses these bits:

| Bit | Name | Meaning |
|---:|---|---|
| 0 | Underflow / FTZ | The result was subnormal and was flushed to zero. |
| 1 | Overflow | The result exceeded the supported binary64 range. |
| 2 | Unsupported operand | An input had an all-ones exponent, such as NaN or infinity. |
| 3 | Divide by zero | Division was attempted with a zero divisor. |
| 4-7 | Reserved | Always zero for normal results. |

The host library may also return status `0xFF` when it times out waiting for
the FPGA-ready or result-ready signal. This is a host communication error,
not an arithmetic status generated by the FPGA.

## 5. Handshake Signals

There are three simple control signals between the devices:

- **FPGA ready:** a persistent HIGH level meaning that the FPGA can accept a
  command. It stays HIGH until reset.
- **Command start:** a short Arduino-to-FPGA request after a complete command
  frame has been sent. The FPGA synchronizes this signal into its clock domain.
- **Result ready:** a persistent FPGA-to-Arduino HIGH level while at least one
  computed result is waiting to be read. It is lowered after the result
  transaction is complete.

The ready and result-ready signals are levels, not events that must be caught
at one exact instant. The command-start signal is an event, but the Arduino
holds it long enough for the FPGA synchronizer to detect it.

## 6. Arithmetic Behavior

The supported operations are add, subtract, multiply, and divide on binary64
bit patterns.

The reduced arithmetic rules are:

- finite normal values are the main supported inputs;
- an input with exponent `0` is treated as zero, which flushes subnormal input
  values to zero;
- an input with exponent `0x7FF` is unsupported;
- subnormal results are flushed to zero and set the underflow status bit;
- overflow sets the overflow status bit;
- only round-to-nearest, ties-to-even is required;
- NaN and infinity propagation is not implemented as full IEEE 754 behavior.

When an operand is unsupported, the FPGA returns a zero result and sets the
unsupported-operand status bit.

When division by zero occurs, the FPGA returns a zero result and sets the
divide-by-zero status bit. In the current RTL, divide by zero also contributes
the unsupported-operand bit, so the normal divide-by-zero status is:

```text
0x0C = 0000 1100b
```

The zero payload in these cases is an error fallback, not a mathematical result
that the Arduino should use without checking the status byte.

## 7. Arduino Host Behavior

The `FloatMega328P_Host` class stores values as `uint64_t` binary64 bit
patterns. Its `add()`, `sub()`, `mul()`, and `div()` functions all use the same
blocking execution sequence.

For every call, the host library:

1. waits up to approximately one second for FPGA ready;
2. sends the 17-byte command;
3. generates the command-start request;
4. waits up to approximately one second for result ready;
5. reads status first and result second;
6. stores the status for the application to inspect.

Applications should always check `get_status()` or the individual status
helpers before treating the returned 64-bit value as valid.

## 8. RTL Behavior

The RTL has four main jobs:

1. synchronize the SPI clock, chip select, and MOSI into the FPGA clock
   domain;
2. assemble a complete 136-bit command packet;
3. select the add/subtract or multiply/divide datapath and wait for its valid
   result;
4. place the 72-bit status-plus-result frame in the output FIFO and shift it
   out over SPI.

The add/subtract datapath is pipelined. The multiply/divide datapath is shared
and iterative. A watchdog prevents a stuck multiply/divide operation from
waiting forever; the watchdog returns a zero result with status `0x80`.

The RTL can process a batch of packets through its input and output FIFOs.
That capability is useful for hardware verification, but the current Arduino
library still follows the simpler one-command/one-result sequence.

### 8.1 Clock domains and CDC

The FPGA design contains two relevant clock domains:

- the SPI slave interface is driven by the external SPI clock (`SCLK`); and
- the FPU control and arithmetic datapath are driven by the FPGA system clock.

These clocks are asynchronous to one another. SPI-side packet capture and
result shifting must therefore cross a clock-domain boundary through
dual-clock (asynchronous) FIFOs rather than ordinary single-clock registers.
The FPU datapath itself remains in one system-clock domain and does not require
internal CDC logic.

The handshake signals also cross between devices. The command-start request is
synchronized into the FPGA clock domain. FPGA-to-Arduino readiness signals are
held as levels long enough for the ATmega328P to poll them; a one-clock done
pulse must not be used as the only indication of a completed result.

### 8.2 FIFO buffering

The design uses two small on-chip queues, nominally approximately eight entries
each:

1. an input FIFO stores complete command packets received from the SPI side;
2. an output FIFO stores status-plus-result frames waiting to be read by SPI.

The queues decouple SPI transfer timing from FPU execution timing. They also
allow the RTL to support batch testing, where several command packets are
submitted before the corresponding result frames are read. FIFO memory is kept
on chip; external memory is not required.

Reset clears the FIFO control state and discards all queued packets and
results. Consequently, a reset during a transaction cannot preserve or resume
that transaction.

### 8.3 Floating-point datapaths and pipeline depth

The add/subtract path is implemented with the FloPoCo
`FPAdd_11_52_Freq300_uid2` core and is designed as a six-cycle pipeline.
The multiply path uses `FPMult_11_52_uid2_Freq765_uid3` and is designed as an
eight-cycle pipeline. These pipeline depths are implementation details and
must not be confused with the complete SPI round-trip latency.

Division reuses the shared multiply datapath through Newton-Raphson iteration
instead of instantiating a separate full divider. The current implementation
uses:

- four iterations;
- a UQ4.60 fixed-point reciprocal representation;
- a minimax linear seed with `C0` approximately equal to `1.457`; and
- no special-case branching inside the iterative core datapath.

Unsupported operands, divide-by-zero handling, underflow, and overflow are
resolved according to the externally visible rules in
[Section 6](#6-arithmetic-behavior). The watchdog in the multiply/divide
control path aborts an operation that does not complete within its allowed
window and returns a zero result with status `0x80`.

FloPoCo frequency targets are intentionally over-targeted in the generated
cores. With the `DummyFPGA` target model, low or realistic frequency targets
can produce zero-cycle combinational cores. The higher generator targets are
used to force the required registered pipeline structure; final timing must
still be checked using the actual FPGA synthesis and timing tools.

### 8.4 Throughput and latency measurements

Measurements must distinguish:

- **FPU compute latency:** time from the FPGA accepting a command until its
  arithmetic result is available; and
- **end-to-end transaction latency:** command transfer, handshake waits,
  computation, and result transfer.

These values must not be combined when reporting datapath performance. SPI
bandwidth can dominate system throughput even when the FPU is substantially
faster. For example, at a 1 MHz SPI clock, the packet and response framing
places a practical upper bound of roughly 5,200 sequential operations per
second, independent of the internal arithmetic pipeline speed.

Verification should measure sequential and batch modes separately. Both modes
use the same hardware; only the host submission pattern changes:

- **sequential mode:** send one command, wait for its result, then send the
  next command;
- **batch mode:** submit several commands through the input FIFO, then read
  result frames as they become available.

### 8.5 Reset implementation

The shared active-low reset button is pulled up during normal operation. The
FPGA reset controller synchronizes the button input, debounces it, stretches
the asserted reset interval, and registers the internal reset output. Reset
assertion initializes the FPGA control logic and clears both FIFOs.

The BAT54C diode network participates in the shared reset mechanism for the
FPGA and Arduino Nano. The system can operate without that component, but the
hardware reset function is unavailable.

**Do not press the reset button while a Python verification program is
running.** The hardware resets while the Python process continues, so active
UART/SPI transactions are lost and the host-side test can become
desynchronized. Stop the Python program and restart the complete verification
run after both devices have initialized.

## 9. Examples

### 9.1 Addition: 1.0 + 2.0

Binary64 values:

```text
A      = 0x3FF0000000000000
B      = 0x4000000000000000
result = 0x4008000000000000
```

The command bytes are:

```text
00 3F F0 00 00 00 00 00 00 40 00 00 00 00 00 00 00
```

The result bytes are status first, then result:

```text
00 40 08 00 00 00 00 00 00
```

The first byte is zero, meaning that the result is valid.

### 9.2 Division by zero: 7.0 / 0.0

Binary64 values:

```text
A = 0x401C000000000000
B = 0x0000000000000000
```

The FPGA returns:

```text
0C 00 00 00 00 00 00 00 00
```

The result payload is zero, but the status is `0x0C`, so the Arduino must
report an error rather than interpret the payload as a valid zero.

### 9.3 Unsupported operand

An input with an all-ones exponent is rejected. For example, an infinity-like
input has an exponent of `0x7FF`:

```text
A = 0x7FF0000000000000
```

The FPGA returns:

```text
04 00 00 00 00 00 00 00 00
```

The status is `0x04`, and the zero result is only a fallback payload.

### 9.4 Host timeout

If the Arduino never sees FPGA ready or result ready before its timeout, the
host library returns zero and sets its local status to:

```text
FF
```

This means that the transaction did not complete. It is different from the
FPGA's arithmetic flags.

## 10. Verification Scope

Verification compares the FPGA result with a software reference model that
uses the same reduced rules. Tests should cover:

- ordinary addition, subtraction, multiplication, and division;
- negative values and signed zero;
- subnormal inputs and outputs;
- overflow;
- unsupported operands such as NaN and infinity encodings;
- division by zero;
- reset and startup ordering;
- complete and incomplete SPI frames.

The reference model must check the status byte as well as the 64-bit result.
For error cases, a zero result with an error status is correct behavior.

## 11. Implementation Limits

The initial design is intentionally limited:

- one normal host command is active at a time;
- all buffering uses FPGA on-chip storage;
- no external memory is required;
- no full IEEE 754 special-case behavior is required;
- no selectable rounding modes are required;
- division favors a simple iterative implementation over maximum throughput;
- the target operating range is approximately 50 to 100 MHz;
- the supported recovery from a broken transaction is the shared system reset.

These limits keep the project understandable, synthesizable, and suitable for
an undergraduate demonstration while still showing clock-domain crossing,
SPI framing, handshaking, FIFOs, pipelined arithmetic, and host-side
verification.
