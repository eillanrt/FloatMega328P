# FloatMega328P Host Library

This directory contains the ATmega328P library that communicates with the FloatMega328P FPGA accelerator.

The ATmega328P is the **host**. It does not perform the floating-point calculation. It sends an operation code and two 64-bit operands to the FPGA, waits for the FPGA to calculate, and reads back a 64-bit result and an 8-bit status byte.

This document explains the firmware in simple terms and describes the exact signals and SPI frames that the FPGA RTL must support.

## Big Picture

The application uses a small API:

```cpp
FloatMega328P_Host fpu;
fpu.init();

uint64_t result = fpu.add(a, b);
```

The call to `add()` hides the hardware details. Internally, the library performs this conversation:

```text
ATmega328P                         FPGA
    |                                |
    |-- wait for FPGA_READY -------->|
    |-- SPI: opcode, A, B ---------->|
    |-- request pulse -------------->|
    |<-- result-ready ---------------|
    |-- SPI: result, status -------->|
    |<-- result-ready goes LOW ------|
```

The FPGA must provide an SPI slave, a persistent ready output, a command-start input, a persistent result-ready output, and a result/status shift-out path.

## Files

| File | Purpose |
| --- | --- |
| `main.cpp` | Example firmware that uses the library. |
| `lib/FloatMega328P_Host.hpp` | Public host API and status flags. |
| `lib/FloatMega328P_Host.cpp` | High-level command and handshake sequence. |
| `lib/SPI/` | SPI setup and byte/64-bit transfers. |
| `lib/UART/` | UART setup and debug output. |

## Hardware Signals

The pin names below are the ATmega328P pins.

| Signal | AVR pin | Direction from host view | Active level | Meaning |
| --- | --- | --- | --- | --- |
| SPI CS | `PB2` / D10 | Host to FPGA | LOW | Selects an SPI transaction. |
| SPI MOSI | `PB3` / D11 | Host to FPGA | N/A | Command bytes sent to the FPGA. |
| SPI MISO | `PB4` / D12 | FPGA to host | N/A | Result bytes sent by the FPGA. |
| SPI SCK | `PB5` / D13 | Host to FPGA | N/A | SPI clock. |
| `HS_TO_FPGA` | `PD7` / D7 | Host to FPGA | HIGH pulse | Tells the FPGA that a complete command is ready. |
| `HS_TO_MCU` | `PB0` / D8 | FPGA to host | HIGH level | Tells the host that the result can be read. |
| `FPGA_IS_READY` | `PD4` / D4 | FPGA to host | HIGH level | Tells the host that FPGA initialization is complete. |

The handshake and ready inputs use external pull-down resistors on the PCB. The host disables its internal pull-ups for `PB0` and `PD4`, so they read LOW until the FPGA actively drives them HIGH.

CS uses an external pull-up and is also configured as a host output. The host initializes it HIGH, meaning “FPGA not selected,” and drives it LOW only during an SPI transfer.

## Initialization

The application must call:

```cpp
fpu.init();
```

`init()` does the following:

1. Initializes SPI.
2. Initializes UART.
3. Configures `PD7` as an output and drives it LOW.
4. Configures `PB0` as an input with its internal pull-up disabled.
5. Configures `PD4` as an input with its internal pull-up disabled.

SPI uses master mode, SPI mode 0 (`CPOL = 0`, `CPHA = 0`), and approximately a 1 MHz clock when the AVR clock is 16 MHz. MOSI, SCK, and CS are outputs; MISO is an input.

`init()` does not wait for the FPGA and does not perform a calculation. The wait happens when an arithmetic method is called.

## Data Format

The API uses raw IEEE-754 binary64 bit patterns stored in `uint64_t`. The caller passes the bits of the value, not a native AVR `double`.

```cpp
const uint64_t a = 0x3FF0000000000000ULL; // 1.0
const uint64_t b = 0x4000000000000000ULL; // 2.0
```

Every 64-bit value is transferred most-significant byte first. For example:

```text
0x3FF0000000000000 -> 3F F0 00 00 00 00 00 00
```

The result uses the same byte order.

## Public Methods

| Method | What it does |
| --- | --- |
| `init()` | Configures SPI, UART, and the handshake pins. |
| `add(A, B)` | Sends opcode `0x00`. |
| `sub(A, B)` | Sends opcode `0x01`. |
| `mul(A, B)` | Sends opcode `0x02`. |
| `div(A, B)` | Sends opcode `0x03`. |
| `get_status()` | Returns the most recently received status byte. |
| `is_underflowed()` | Tests status bit 0. |
| `is_overflowed()` | Tests status bit 1. |
| `is_unsupported_operand()` | Tests status bit 2. |
| `is_division_by_zero()` | Tests status bit 3. |
| `fpga_timed_out()` | Tests the host timeout flag. |
| `print_status_byte()` | Prints the stored status byte as bits 7 through 0. |
| `print_fp64_breakdown(raw_bits)` | Prints the sign, exponent, and mantissa fields. |

The print methods only read object state, so they are `const`. Arithmetic methods update `status` after receiving a response, so they are not `const`.

## Exact Operation Sequence

When the application calls:

```cpp
uint64_t result = fpu.mul(a, b);
```

the host performs the following steps.

### 1. Wait for FPGA Ready

The host waits for `FPGA_IS_READY` (`PD4`) to become HIGH. The FPGA should hold this signal HIGH continuously while it can accept commands. It is a level, not a short pulse.

The host uses a counter starting at `60000`. If the counter reaches zero, the host sets its timeout flag and returns:

```text
0xFFFFFFFFFFFFFFFF
```

This value is generated locally by the host and is not an FPGA result.

### 2. Send the Command

The host asserts CS LOW and sends exactly 17 bytes:

| Byte | Contents |
| ---: | --- |
| 0 | Operation code. |
| 1..8 | Operand A, bits 63..0, MSB first. |
| 9..16 | Operand B, bits 63..0, MSB first. |

The operation codes are:

| Opcode | Operation |
| ---: | --- |
| `0x00` | Add |
| `0x01` | Subtract |
| `0x02` | Multiply |
| `0x03` | Divide |

The FPGA should capture the command while CS is LOW. The command is complete after byte 16.

### 3. End the Command Transaction

The host deasserts CS HIGH. The FPGA should use this edge to recognize that the 17-byte command frame has ended. CS remains HIGH while the FPGA calculates.

### 4. Send the Command-Start Pulse

The host drives `HS_TO_FPGA` HIGH for approximately 1 microsecond, then drives it LOW:

```text
HS_TO_FPGA:  ____|---- 1 us ----|____
```

This means: “The command is complete; start the requested operation.” The FPGA should accept the pulse only when it is ready and has a complete command. The pulse is deliberately long enough for FPGA clock-domain synchronization.

### 5. Wait for Result Ready

The host waits for `HS_TO_MCU` (`PB0`) to become HIGH. The FPGA should raise this signal only after it has prepared the result and status byte.

`HS_TO_MCU` is a level, not a short pulse. It must remain HIGH while the host reads the complete response.

This wait also uses a counter starting at `60000`. On timeout, the host sets its timeout flag and returns `0xFFFFFFFFFFFFFFFF`.

### 6. Send the Result

When `HS_TO_MCU` is HIGH, the host asserts CS LOW and clocks exactly 9 bytes from the FPGA:

| Byte | Contents |
| ---: | --- |
| 0..7 | Result bits 63..0, MSB first. |
| 8 | Status byte. |

For each received byte, the AVR sends a dummy `0x00` byte to generate the SPI clock. The FPGA must drive the next result byte on MISO using SPI mode 0.

### 7. Finish the Result Transaction

After the ninth byte, the host waits for `HS_TO_MCU` to become LOW. The FPGA should lower it after all 72 result bits have been shifted out.

Only after observing LOW does the host deassert CS HIGH. The FPGA can then return to its idle state and accept the next command.

## Simple RTL State Machine

An FPGA implementation can be organized like this:

```text
RESET
  |
  v
NOT_READY -- initialization complete --> READY_IDLE
                                      |
                                      | CS LOW
                                      v
                         RECEIVE_COMMAND (17 bytes)
                                      |
                                      | CS HIGH
                                      v
                         WAIT_FOR_START_PULSE
                                      |
                                      | HS_TO_FPGA pulse
                                      v
                         COMPUTE_OPERATION
                                      |
                                      | result and status ready
                                      v
                         RESULT_READY (HS_TO_MCU HIGH)
                                      |
                                      | CS LOW
                                      v
                         SEND_RESULT (9 bytes)
                                      |
                                      | 72 bits sent
                                      v
                    HS_TO_MCU LOW; wait for CS HIGH
                                      |
                                      v
                                  READY_IDLE
```

The internal state names may differ, but the external sequence must remain the same.

## SPI Details for RTL

The AVR SPI peripheral is configured as an SPI master in mode 0:

| Property | Value |
| --- | --- |
| Clock polarity | `CPOL = 0` |
| Clock phase | `CPHA = 0` |
| Bit order | MSB first |
| Approximate clock | 1 MHz at 16 MHz AVR clock |
| Command frame | 17 bytes while CS is LOW |
| Result frame | 9 bytes while CS is LOW |

The command bytes arrive on MOSI. During the result frame, the AVR writes dummy zero bytes and samples MISO. The FPGA must have the first result bit ready according to normal SPI mode-0 timing before the host samples it.

## Status Byte

The FPGA sends one status byte after the 64-bit result. The low four bits mean:

| Bit | Mask | Meaning |
| ---: | ---: | --- |
| 0 | `0x01` | Underflow / flush-to-zero. |
| 1 | `0x02` | Overflow. |
| 2 | `0x04` | Unsupported operand. |
| 3 | `0x08` | Division by zero. |
| 7..4 | `0xF0` | Reserved; normally zero. |

Example:

```text
Status: 00001010
             ||||
             |||+-- bit 0: underflow = 0
             ||+--- bit 1: overflow = 1
             |+---- bit 2: unsupported operand = 0
             +----- bit 3: divide by zero = 1
```

The host stores the received byte in `status`:

```cpp
uint64_t result = fpu.div(a, 0x0000000000000000ULL);

if (fpu.is_division_by_zero()) {
    // Do not treat result as a valid quotient.
}

fpu.print_status_byte();
```

`print_status_byte()` prints bits 7 through 0, for example:

```text
Status: 00001000
```

The timeout flag is host-local. The current header defines `TIMEOUT_FLAG_MASK` as `0x16`, which overlaps normal FPGA status bits. It should not be generated by the FPGA or treated as a separate wire-level status bit.

## Examples

### Add 1.0 and 2.0

```cpp
#include <avr/io.h>
#include <util/delay.h>
#include "lib/FloatMega328P_Host.hpp"

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();

    const uint64_t a = 0x3FF0000000000000ULL; // 1.0
    const uint64_t b = 0x4000000000000000ULL; // 2.0

    while (1) {
        uint64_t result = fpu.add(a, b);
        fpu.print_fp64_breakdown(result);
        fpu.print_status_byte();
        _delay_ms(500);
    }
}
```

Expected result bits:

```text
1.0 + 2.0 = 0x4008000000000000
```

### Multiply 2.0 and 3.0

```cpp
FloatMega328P_Host fpu;
fpu.init();

const uint64_t a = 0x4000000000000000ULL; // 2.0
const uint64_t b = 0x4008000000000000ULL; // 3.0

uint64_t result = fpu.mul(a, b);
fpu.print_fp64_breakdown(result);
```

Expected result bits:

```text
2.0 * 3.0 = 0x4018000000000000
```

### Handle division by zero

```cpp
uint64_t result = fpu.div(a, 0x0000000000000000ULL);

if (fpu.is_division_by_zero()) {
    // The FPGA payload is a fallback value, not a valid quotient.
    fpu.print_status_byte();
}
```

The FPGA should set status bit 3 and return its defined fallback payload. The host checks the status so the fallback is not mistaken for a valid mathematical result.

## Important Limitations

- Call `init()` before using an arithmetic method.
- The FPGA must be connected and must assert `FPGA_IS_READY`.
- The host transfers raw bits; it does not convert values to AVR floating-point types.
- SPI transfers are blocking. The host waits for each byte to finish.
- The host uses a `60000`-iteration timeout for ready, result-ready, and result-ready deassertion waits.
- On timeout, `execute()` returns `0xFFFFFFFFFFFFFFFF` and sets the host timeout flag.
- On the result-read timeout path, the current code returns before calling `SPI::deassert_chip_select()`. Recovery may require resetting the SPI/FPGA interface.
- The FPGA should not generate the host timeout flag.

## Build and Run

From this directory:

```bash
make
make flash
make monitor
```

`make` builds the AVR program. `make flash` programs the configured board. `make monitor` opens the UART monitor using the port and baud rate configured in the `Makefile`.

## Summary for the RTL Author

The FPGA must:

1. Keep `FPGA_IS_READY` LOW during reset and initialization.
2. Drive `FPGA_IS_READY` HIGH when ready.
3. Receive 17 bytes while CS is LOW: opcode, 8 bytes of A, and 8 bytes of B.
4. Wait for CS HIGH, then detect the `HS_TO_FPGA` HIGH pulse.
5. Compute the selected operation.
6. Prepare 8 result bytes and 1 status byte.
7. Drive `HS_TO_MCU` HIGH and hold it HIGH.
8. When CS goes LOW, shift out the 9-byte response MSB first.
9. After 72 bits, drive `HS_TO_MCU` LOW.
10. Wait for CS HIGH, then accept the next command.

If the RTL follows this sequence, the high-level calls `add()`, `sub()`, `mul()`, and `div()` can use the FPGA without knowing the low-level SPI details.