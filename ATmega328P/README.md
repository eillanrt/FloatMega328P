# FloatMega328P Host Library API

This directory contains the ATmega328P firmware and the host-side software library that talks to the FloatMega328P FPGA accelerator.

The ATmega328P is the host controller. It does not do the floating-point math itself. Instead, it sends operands and an operation code to the FPGA over SPI, waits for the result, and returns the computed value to the caller.

This folder is the software interface to the FPGA floating-point unit. The library name is intentionally different from the DUT name to keep the host API and the FPGA module clearly separated.

## What this library does

The library gives your ATmega328P firmware a simple API for using the external floating-point accelerator:

- initialize the MCU-side peripherals
- send IEEE-754 64-bit values to the FPGA
- issue add, subtract, multiply, and divide requests
- receive the result back from the FPGA
- print debug information for verification

## File layout

- `main.cpp` — example/test program using the library
- `lib/FloatMega328P_Host.hpp` — public API for the host-side library
- `lib/FloatMega328P_Host.cpp` — FPGA communication logic
- `lib/SPI/` — low-level SPI driver
- `lib/UART/` — debug print utilities

## API overview

| Function | Description | Returns |
| --- | --- | --- |
| `init()` | Initializes the MCU-side SPI and UART communication layer. | `void` |
| `add(uint64_t A, uint64_t B)` | Sends a 64-bit floating-point add request to the FPGA and waits for the result. | `uint64_t` raw IEEE-754 result bits |
| `sub(uint64_t A, uint64_t B)` | Sends a 64-bit floating-point subtract request to the FPGA and waits for the result. | `uint64_t` raw IEEE-754 result bits |
| `mul(uint64_t A, uint64_t B)` | Sends a 64-bit floating-point multiply request to the FPGA and waits for the result. | `uint64_t` raw IEEE-754 result bits |
| `div(uint64_t A, uint64_t B)` | Sends a 64-bit floating-point divide request to the FPGA and waits for the result. | `uint64_t` raw IEEE-754 result bits |
| `print_fp64_breakdown(uint64_t raw_bits)` | Decodes a raw 64-bit IEEE-754 value into sign, exponent, and mantissa for debugging. | `void` |

### Notes

- All math operations accept and return raw IEEE-754 64-bit values as `uint64_t`.
- The library hides the SPI transfer and FPGA handshake details from the caller.
- `print_fp64_breakdown()` is mainly a debug/verification helper, not part of the normal compute path.

## Important note about data format

The library works with raw IEEE-754 64-bit bit patterns encoded as `uint64_t`.

This means the caller is expected to pass the binary representation of the floating-point value, not a native `double` on the AVR.

Example:

```cpp
const uint64_t a = 0x3FF0000000000000ULL; // 1.0
const uint64_t b = 0x4000000000000000ULL; // 2.0
```

This is the natural format for FPGA communication because the FPGA is receiving raw bits across SPI.

## Quickstart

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
        _delay_ms(500);
    }
}
```

## Typical operation flow

When you call `fpu.add(a, b)`, the library does this:

1. asserts the FPGA request-valid signal
2. selects the FPGA over SPI
3. sends the operation code (`ADD`)
4. sends operand A
5. sends operand B
6. releases CS
7. waits until FPGA reports result-ready
8. reselects the FPGA
9. reads the 64-bit computed result
10. clears the request-valid signal
11. returns the result to the caller

## Example: add

```cpp
FloatMega328P_Host fpu;
fpu.init();

const uint64_t a = 0x3FF0000000000000ULL; // 1.0
const uint64_t b = 0x4000000000000000ULL; // 2.0

uint64_t result = fpu.add(a, b);
```

This sends an ADD request to the FPGA and returns the resulting 64-bit IEEE-754 value.

## Example: multiply

```cpp
FloatMega328P_Host fpu;
fpu.init();

const uint64_t a = 0x4000000000000000ULL; // 2.0
const uint64_t b = 0x4008000000000000ULL; // 3.0

uint64_t result = fpu.mul(a, b);
```

## Example: print raw result breakdown

```cpp
FloatMega328P_Host fpu;
fpu.init();

uint64_t raw = fpu.add(a, b);
fpu.print_fp64_breakdown(raw);
```

This prints the sign bit, unbiased exponent, and mantissa of the result as decoded IEEE-754 fields.

## Notes for the user

- The ATmega328P is a controller; the FPGA is the compute engine.
- The API accepts and returns raw IEEE-754 64-bit bit patterns.
- The FPGA must be properly configured and connected over SPI for any operation to work.
- `init()` sets up the MCU-side communication layer, but it does not by itself perform a floating-point calculation.

## Build and run

From this directory:

```bash
make
make flash
make monitor
```

This will compile the ATmega328P firmware and run it in the development environment.

## Summary

This library is the software interface for the FloatMega328P FPGA accelerator. It hides the low-level SPI and handshake details, giving the user a clean API for floating-point operations on the FPGA without having to manually manage the hardware protocol.