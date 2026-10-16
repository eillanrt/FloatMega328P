# FloatMega328P_Host Library

This library lets an ATmega328P send floating-point operations to the
FloatMega328P FPGA.

The ATmega328P is the host. It sends two 64-bit floating-point values to the
FPGA. The FPGA performs the operation and sends back a 64-bit result and an
8-bit status value.

This manual explains how to use the library from an AVR program.

## Contents

- [What You Need](#what-you-need)
- [Files](#files)
- [Basic Use](#basic-use)
- [Floating-Point Data](#floating-point-data)
- [Arithmetic API](#arithmetic-api)
- [Status API](#status-api)
- [Printing API](#printing-api)
- [Advanced `_execute()` Function](#advanced-_execute-function)
- [Hardware Connections](#hardware-connections)
- [How an Operation Works](#how-an-operation-works)
- [Complete Example](#complete-example)
- [Build, Flash, and Monitor](#build-flash-and-monitor)
- [Important Notes](#important-notes)

## What You Need

You need:

- An ATmega328P, such as an Arduino Uno or a compatible board.
- A FloatMega328P FPGA connected to the SPI and handshake pins.
- A UART connection for debug and result printing.
- The AVR-GCC toolchain and `make`.

The library uses raw IEEE-754 binary64 values. It does not use the AVR's
native floating-point types.

## Files

| File | Purpose |
| --- | --- |
| `main.cpp` | Example firmware and test program. |
| `lib/FloatMega328P_Host.hpp` | Public host-library API. |
| `lib/FloatMega328P_Host.cpp` | SPI, handshake, arithmetic, and printing implementation. |
| `lib/SPI/` | SPI setup and data transfer functions. |
| `lib/UART/` | UART setup and text output functions. |
| `lib/Timer.cpp` and `lib/Timer.hpp` | Millisecond timer used by the host timeout. |

## Basic Use

Include the library header, create a host object, and call `init()` before
using any other library function.

```cpp
#include <stdint.h>
#include "lib/FloatMega328P_Host.hpp"

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();

    const uint64_t one = 0x3FF0000000000000ULL;
    const uint64_t two = 0x4000000000000000ULL;
    const uint64_t result = fpu.add(one, two);

    while (1) {
    }
}
```

`init()` initializes SPI, UART, the timer, and the FPGA handshake pins.

## Floating-Point Data

The library uses the bit pattern of an IEEE-754 binary64 value.

Common values are:

| Value | 64-bit bit pattern |
| ---: | --- |
| `0.0` | `0x0000000000000000ULL` |
| `1.0` | `0x3FF0000000000000ULL` |
| `2.0` | `0x4000000000000000ULL` |
| `3.0` | `0x4008000000000000ULL` |
| `-1.0` | `0xBFF0000000000000ULL` |

For example, `1.0 + 2.0` is written like this:

```cpp
const uint64_t a = 0x3FF0000000000000ULL;
const uint64_t b = 0x4000000000000000ULL;
const uint64_t result = fpu.add(a, b);
```

The expected result is `0x4008000000000000ULL`, which is `3.0`.

Every 64-bit value is transferred over SPI most-significant byte first.

## Arithmetic API

These four functions are the normal way to use the FPGA.

```cpp
uint64_t add(uint64_t A, uint64_t B);
uint64_t sub(uint64_t A, uint64_t B);
uint64_t mul(uint64_t A, uint64_t B);
uint64_t div(uint64_t A, uint64_t B);
```

Each function sends the operands to the FPGA, waits for the calculation, and
returns the result bits.

| Function | Operation code | Operation |
| --- | ---: | --- |
| `add(A, B)` | `0x00` | `A + B` |
| `sub(A, B)` | `0x01` | `A - B` |
| `mul(A, B)` | `0x02` | `A * B` |
| `div(A, B)` | `0x03` | `A / B` |

Example:

```cpp
const uint64_t six = 0x4018000000000000ULL;
const uint64_t two = 0x4000000000000000ULL;

const uint64_t sum = fpu.add(six, two);
const uint64_t difference = fpu.sub(six, two);
const uint64_t product = fpu.mul(six, two);
const uint64_t quotient = fpu.div(six, two);
```

The result is a bit pattern. Always check the status after an operation before
treating the result as a valid mathematical value.

## Status API

The FPGA sends an 8-bit status byte with every result. The host stores the
most recently received status byte.

```cpp
uint8_t status = fpu.get_status();
```

The low four bits have these meanings:

| Constant | Bit | Meaning |
| --- | ---: | --- |
| `UNDERFLOWED_FLAG_MASK` | 0 | The result underflowed or was flushed to zero. |
| `OVERFLOWED_FLAG_MASK` | 1 | The result overflowed. |
| `UNSUPPORTED_OPERAND_FLAG_MASK` | 2 | An operand is not supported by the FPGA. |
| `DIVISION_BY_ZERO_FLAG_MASK` | 3 | Division by zero was requested. |

You can test the flags with the helper functions:

```cpp
const uint64_t result = fpu.div(a, b);

if (fpu.is_division_by_zero()) {
    // Do not use result as a normal quotient.
}

if (fpu.is_overflowed()) {
    // The result is too large for binary64.
}
```

The status helpers are:

```cpp
bool is_underflowed() const;
bool is_overflowed() const;
bool is_unsupported_operand() const;
bool is_division_by_zero() const;
```

The host sets `status` to `0xFF` if the FPGA does not assert the result-ready
signal within the one-second result timeout. The current API does not provide
a separate timeout flag, so an application that needs to detect this case
should also check for `fpu.get_status() == 0xFF`.

## Printing API

The printing functions write to the UART initialized by `fpu.init()`.

```cpp
FloatMega328P_Host::print_hex8(value);
FloatMega328P_Host::print_hex64(value);
FloatMega328P_Host::print_operation(op_code);
fpu.print_fp64_breakdown(value);
fpu.print_status_byte();
```

The functions do the following:

| Function | Output |
| --- | --- |
| `print_hex8(value)` | Prints an 8-bit value as two hexadecimal digits. |
| `print_hex64(value)` | Prints a 64-bit value as sixteen hexadecimal digits. |
| `print_operation(op_code)` | Prints `ADD`, `SUB`, `MUL`, `DIV`, or `???`. |
| `print_fp64_breakdown(value)` | Prints the sign, exponent, and mantissa fields. |
| `print_status_byte()` | Prints the stored status as eight bits. |

Example output:

```text
Sign: + | Exp: 2^1 | Mantissa: 0x8000000000000
Status: 00000000
```

The static functions can be called without an object. The object functions
read the current host state.

## Advanced `_execute()` Function

The library also exposes this lower-level function:

```cpp
uint64_t _execute(uint64_t A, uint64_t B, uint8_t op_code);
```

**Prefer `add()`, `sub()`, `mul()`, and `div()` instead.** They give the
operation a clear name and automatically use the correct operation code.

`_execute()` takes the operation code as its third argument:

```cpp
const uint64_t result = fpu._execute(a, b, 0x00); // add
```

Only the lowest two bits of `op_code` are used by the current RTL. The upper
six bits are ignored. This means that these values select the same operation:

```cpp
fpu._execute(a, b, 0x00); // add
fpu._execute(a, b, 0x04); // also treated as add by the RTL
fpu._execute(a, b, 0xFC); // also treated as add by the RTL
```

This behavior is an RTL detail and may be easy to misunderstand. Use
`_execute()` only when you understand the FPGA command format and have a
specific reason to bypass the named functions. For normal application code,
use `add()`, `sub()`, `mul()`, or `div()`.

## Hardware Connections

The host uses these ATmega328P pins:

| Signal | AVR pin | Direction | Active level | Purpose |
| --- | --- | --- | --- | --- |
| SPI CS | `PB2` / D10 | Host to FPGA | LOW | Selects an SPI transfer. |
| SPI MOSI | `PB3` / D11 | Host to FPGA | N/A | Sends command bytes. |
| SPI MISO | `PB4` / D12 | FPGA to host | N/A | Sends result bytes. |
| SPI SCK | `PB5` / D13 | Host to FPGA | N/A | SPI clock. |
| `HS_TO_FPGA` | `PD7` / D7 | Host to FPGA | HIGH pulse | Starts an operation. |
| `HS_TO_MCU` | `PB0` / D8 | FPGA to host | HIGH level | Says that a result is ready. |
| `FPGA_IS_READY` | `PD4` / D4 | FPGA to host | HIGH level | Says that the FPGA is initialized. |

The host expects external pull-down resistors on `HS_TO_MCU` and
`FPGA_IS_READY`. The host disables its internal pull-ups on these pins.

SPI uses mode 0, MSB-first, at approximately 1 MHz when the AVR clock is
16 MHz.

## How an Operation Works

When you call an arithmetic function, the host performs these steps:

1. Waits until `FPGA_IS_READY` is HIGH.
2. Pulls SPI CS LOW.
3. Sends one operation byte, eight bytes of operand `A`, and eight bytes of
   operand `B`.
4. Pulls SPI CS HIGH.
5. Pulses `HS_TO_FPGA` HIGH for approximately 5 microseconds.
6. Waits for `HS_TO_MCU` to become HIGH.
7. Pulls SPI CS LOW.
8. Reads one status byte followed by eight result bytes.
9. Pulls SPI CS HIGH and returns the result.

The result-ready wait has a timeout of approximately one second. If it times
out, the function returns `0` and stores `0xFF` in the status byte.

The FPGA must keep `HS_TO_MCU` HIGH while the host reads the complete response.

## Complete Example

This example adds two values, prints the result, and checks for errors.

```cpp
#include <stdint.h>
#include "lib/FloatMega328P_Host.hpp"
#include "lib/UART/UART.hpp"

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();

    const uint64_t a = 0x4000000000000000ULL; // 2.0
    const uint64_t b = 0x4008000000000000ULL; // 3.0
    const uint64_t result = fpu.add(a, b);

    fpu.print_hex64(result);
    UART::print("\r\n");
    fpu.print_fp64_breakdown(result);
    fpu.print_status_byte();

    if (fpu.is_underflowed() ||
        fpu.is_overflowed() ||
        fpu.is_unsupported_operand() ||
        fpu.is_division_by_zero() ||
        fpu.get_status() == 0xFF) {
        UART::print("Operation failed or needs attention\r\n");
    }

    while (1) {
    }
}
```

## Build, Flash, and Monitor

Run these commands from the `ATmega328P` directory.

Build the simple library-usage example:

```bash
make compile-main
```

Flash the example to the board:

```bash
make run-main
```

Build the 100-case scoreboard:

```bash
make compile-scoreboard
```

Flash the scoreboard to the board:

```bash
make run-scoreboard
```

Open the UART monitor after flashing either program:

```bash
make monitor
```

`make` is also an alias for `make compile-main`.

Before flashing, check the `PORT` setting in the `Makefile`. On Windows it may
look like `COM9`.

The monitor baud rate must match `MONITOR_BAUD` in the `Makefile`.

## Important Notes

- Call `fpu.init()` before calling an arithmetic or printing function.
- The arithmetic functions are blocking. They wait for the FPGA to finish.
- Pass raw 64-bit IEEE-754 bit patterns, not AVR `float` or `double` values.
- Always check the status after an operation when correctness matters.
- A result status of `0xFF` means that the result-ready wait timed out.
- The host does not expose a separate timeout helper in the current API.
- The FPGA must hold `FPGA_IS_READY` HIGH when it can accept commands.
- The FPGA must hold `HS_TO_MCU` HIGH until the complete response is read.
- Use `_execute()` only for advanced code that intentionally handles opcodes.
