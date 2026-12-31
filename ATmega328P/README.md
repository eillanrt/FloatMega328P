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
- [Batched API](#batched-api)
- [Advanced `_execute()` Function](#advanced-_execute-function)
- [Hardware Connections](#hardware-connections)
- [How an Operation Works](#how-an-operation-works)
- [Complete Example](#complete-example)
- [Build, Flash, and Verify](#build-flash-and-verify)
- [Important Notes](#important-notes)

## What You Need

You need:

- An ATmega328P, such as an Arduino Uno or a compatible board.
- A FloatMega328P FPGA connected to the SPI and handshake pins.
- A UART connection for debug and result printing.
- The AVR-GCC toolchain and `make`.

The library uses raw IEEE-754 binary64 values. It does not use the AVR's
native floating-point types.

## Default communication settings

The default board and serial settings are:

- Programmer/serial port: `COM9`
- Programmer baud rate: `115200`
- UART monitor baud rate: `115200`
- SPI clock: `8 MHz`

These defaults are used by the Makefile, firmware examples, and verification
instructions. Override `PORT`, `BAUD`, or `MONITOR_BAUD` on a Make command when
using different hardware.

## Files

| File | Purpose |
| --- | --- |
| `main.cpp` | One-shot 2.5 x 2.0 Signal Tap/MUL test. |
| `rand_scoreboard.cpp` | Binary UART bridge for host-driven randomized verification. |
| `calculator_bridge.cpp` | Binary UART bridge for the calculator GUI demonstration. |
| `scoreboard.cpp` | Self-contained fixed-test firmware for legacy board-side testing. |
| `lib/FloatMega328P_Host.hpp` | Public host-library API. |
| `lib/FloatMega328P_Host.cpp` | SPI, handshake, arithmetic, and printing implementation. |
| `lib/SPI/` | SPI setup and data transfer functions. |
| `lib/UART/` | UART setup and text output functions. |
| `lib/Timer/` | Millisecond timer used by the host timeout. |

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

## Signal-tap test

The current `main.cpp` is a single-operation logic-analyzer and board test.
It sends `2.5 * 2.0 = 5.0` exactly once, waits for the result, prints the
actual result/status and PASS/FAIL result, then leaves the MCU idle. Trigger
on the falling edge of SPI chip select and capture:

| Signal | ATmega328P pin | Meaning |
| --- | --- | --- |
| CS | `PB2` / D10 | Start and end of each SPI frame |
| MOSI | `PB3` / D11 | Command, opcode, and operands |
| MISO | `PB4` / D12 | Received status and result |
| SCK | `PB5` / D13 | 8 MHz SPI clock |
| Command start | `PD7` / D7 | Short pulse after the command frame |
| Result ready | `PB0` / D8 | FPGA-held-high result handshake |
| FPGA ready | `PD4` / D4 | FPGA initialized and able to accept commands |

The operation contains a 17-byte command frame, a command-start pulse, a wait
for the result-ready line, and a 9-byte response frame. `FPGA ready` is asserted
during normal operation and can be used as a startup/availability reference.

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

## Batched API

Independent operations can be submitted in one FIFO-backed batch:

```cpp
bool execute_batch(
    const uint64_t* A_array,
    const uint64_t* B_array,
    const uint8_t* op_array,
    uint64_t* result_array,
    uint8_t* status_array,
    uint16_t batch_size);
```

`batch_size` must be from 1 through 50. The method sends every 17-byte command
with its own SPI chip-select frame, pulses `HS_TO_FPGA` once, waits for
`HS_TO_MCU`, and then reads every 9-byte result/status frame. Per-operation
statuses are written to `status_array`.

The method rejects:

- an empty batch;
- a batch larger than 50;
- a batch when FPGA-ready is not asserted;
- a batch while result-ready remains HIGH from unread prior results; and
- a result-ready timeout.

On rejection or timeout it sets the host status to `0xFF` and returns `false`.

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

SPI uses mode 0, MSB-first, at 8 MHz when the AVR clock is 16 MHz.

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

## Build, Flash, and Verify

The Makefile is in this directory. On Windows, use `make` if it is installed,
or use `mingw32-make` with the same targets.

### 1. Configure the serial port

The Makefile defaults are `PORT=COM9`, `BAUD=115200`, and
`MONITOR_BAUD=115200`. Override them consistently on any flash target:

```text
make flash-benchmark PORT=COM9
make flash-stress-test PORT=COM9
make flash-latency PORT=COM9
make flash-kalman PORT=COM9
```

The `PORT` argument is optional when the default is correct. Close any serial
monitor before flashing or running a Python verifier because only one program
can use the COM port at a time.

### 2. Choose a firmware workflow

| Goal | Build | Flash |
| --- | --- | --- |
| Run the 2.5 x 2.0 Signal Tap test | `make build-main` | `make flash-main` |
| Run the legacy board-side tests | `make build-scoreboard` | `make flash-scoreboard` |
| Run randomized host-side tests | `make build-rand-scoreboard` | `make flash-rand-scoreboard` |
| Run the calculator GUI bridge | `make build-calculator-bridge` | `make flash-calculator-bridge` |
| Run the arithmetic benchmark | `make build-benchmark` | `make flash-benchmark` |
| Run the arithmetic stress test | `make build-stress-test` | `make flash-stress-test` |
| Run the operation latency test | `make build-latency` | `make flash-latency` |
| Run the Kalman benchmark | `make build-kalman` | `make flash-kalman` |
| Run the Newton-Raphson demo | `make build-newton-raphson` | `make flash-newton-raphson` |
| Run the batched Newton-Raphson benchmark | `make build-newton-raphson-benchmark` | `make flash-newton-raphson-benchmark` |
| Run the 2x2 Gauss-Jordan demo | `make build-gauss-jordan` | `make flash-gauss-jordan` |
| Run the Gauss-Jordan scaling benchmark | `make build-gauss-jordan-benchmark` | `make flash-gauss-jordan-benchmark` |
| Run objective 3.4 fault tests | `make build-obj-3-4` | `make flash-obj-3-4` |
| Run objective 3.8 FIFO tests | `make build-obj-3-8` | `make flash-obj-3-8` |
| Run the batched stress test | `make build-stress-batch` | `make flash-stress-batch` |

The `flash-*` targets automatically build the required firmware first, so the
separate build command is optional. The randomized workflow is the
recommended verification flow described below.

The Newton-Raphson target demonstrates calculating `sqrt(2)` using
`x_next = 0.5 * (x + 2 / x)`. It prints native AVR and FPGA values for every
iteration, followed by accuracy and timing comparisons. The flash target is
named `flash-newton-raphson`.

For throughput testing across independent calculations, use:

```text
make flash-newton-raphson-benchmark
```

This evaluates 1, 2, 4, 8, and 16 independent values for six iterations each.
It batches independent multiplication and division operations, with up to 16
operations per batch, and the fully batched variant also batches additions.

### 3. Run randomized verification

From the repository root, build and flash the binary UART bridge:

```bash
cd ATmega328P
make flash-rand-scoreboard
cd ..
```

Then run the Python scoreboard manually from the repository root. The default
run performs 1000 transactions:

```bash
python verification/rand_scoreboard.py --port COM9 --baud 115200 --count 1000 --seed 12345
```

The Python program:

1. Opens the UART at `115200` baud.
2. Waits for the ATmega328P bootloader reset to finish.
3. Generates random opcodes and 64-bit operands.
4. Sends each 17-byte command to the ATmega328P.
5. Receives the 9-byte `[result][status]` response.
6. Compares the response with the RTL-compatible Python reference model.

Use `--seed` to reproduce a run. Start with a small count while debugging:

```bash
python verification/rand_scoreboard.py --port COM9 --count 10 --seed 12345
```

Useful options:

```text
--port COM9             Serial port
--count 1000            Number of transactions
--seed 12345            Reproducible random sequence
--timeout 2             UART response timeout in seconds
--startup-delay 2       Bootloader wait after opening the port
--no-unsupported       Generate only finite, non-special operands
```

### 4. Monitor text output

The example and legacy board-side scoreboard print text over UART. Start the
monitor from `ATmega328P` after flashing:

```bash
make monitor
```

Do not run `make monitor` at the same time as `rand_scoreboard.py`; the
randomized scoreboard uses the same serial port for binary packets.

### 5. Clean generated files

To remove object files, ELF files, and HEX files:

```bash
make clean
```

If the Python scoreboard reports `received 0 of 9 bytes`, verify that the
randomized firmware was flashed, the selected COM port is correct, no monitor
has the port open, and the FPGA is powered and asserting `FPGA_IS_READY`.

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
