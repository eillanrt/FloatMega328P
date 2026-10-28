# Verification Strategy

This directory documents the verification approach for the FloatMega328P accelerator.

## Default serial settings

Verification commands use these defaults:

- Port: `COM9`
- Baud rate: `115200`

The Makefile passes `PORT=COM9` and `MONITOR_BAUD=115200` to the Python
verifiers unless they are overridden on the command line. For example:

```bash
cd ATmega328P
make flash-kalman
```

Use `PORT=<port>` and `MONITOR_BAUD=<baud>` for a different board or UART
configuration.

## Scoreboard-Based Verification on ATmega328P

Since external simulation tools (ModelSim, cocotb) are not available, verification is performed directly on the ATmega328P using a scoreboard approach.

### Architecture

The scoreboard runs on the same ATmega328P that controls the FPGA:

```
┌──────────────┐                      ┌──────────────┐
│  ATmega328P  │◄─────── SPI ────────►│    FPGA      │
│              │                      │              │
│  Scoreboard  │                      │  Arithmetic  │
│  + Reference │                      │   Datapath   │
│    Model     │                      │              │
└──────────────┘                      └──────────────┘
       │
       │ UART (results)
       ▼
   Terminal/Host
```

### Reference Model: Reduced IEEE 754

The verification reference model implements a **reduced IEEE 754 model** that matches the FPGA design constraints:

- **Flush-To-Zero (FTZ)**: Subnormal inputs and outputs are treated as zero
- **Round-to-nearest**: Only ties-to-even rounding is supported
- **Simplified overflow/underflow**: Follows the FPGA behavior, not full IEEE 754

This is critical because standard C++ `double` cannot be used as the golden reference—it supports full IEEE 754 with subnormals, which will cause false failures on any edge case.

### Test Vectors

The scoreboard includes test cases covering:

| Category | Examples |
|---|---|
| **Basic arithmetic** | 1.0 + 2.0, 5.0 - 3.0, 1.0 × 2.0, 5.0 ÷ 2.0 |
| **Signed zero** | -0 + 0, -0 × anything |
| **Subnormal inputs** | Flush-to-zero behavior validation |
| **Divide by zero** | 1.0 ÷ 0.0 → ±Inf |
| **Large magnitudes** | Potential overflow cases |
| **Negative numbers** | Full sign handling |

### Running the Scoreboard

1. **Compile** the ATmega328P firmware (which includes the scoreboard):
   ```bash
   cd ATmega328P
   make
   ```

2. **Flash** to the ATmega328P via UART/ISP programmer.

3. **Monitor UART output** at 115200 baud to see scoreboard results:
   ```
   ========================================
   FloatMega328P Scoreboard Verification
   ========================================
   
   [PASS] 1.0 + 2.0 = 3.0
   [PASS] 5.0 - 3.0 = 2.0
   [FAIL] 1.0 * 2.0 = 2.0
          FPGA: 0x4000000000000000
          SW:   0x3FFFFFFFFFFFFFFF
   ...
   
   ========================================
   Scoreboard Results:
   PASS: 11 | FAIL: 0
   ========================================
   ```

### Test Results Interpretation

- **[PASS]**: FPGA result matches reference model (bit-for-bit)
- **[FAIL]**: Mismatch detected—indicates FPGA implementation error or reference model bug
- **Hex dumps**: Both FPGA and software results are printed on failure for detailed inspection

### Extending the Test Suite

Add new test cases to the `test_cases[]` array in [ATmega328P/main.cpp](../ATmega328P/main.cpp):

```cpp
{
    0x3FF0000000000000ULL,  // operand A (1.0)
    0x4000000000000000ULL,  // operand B (2.0)
    0,                       // opcode (0=ADD, 1=SUB, 2=MUL, 3=DIV)
    "description of test"    // label
},
```

### Constraints & Limitations

- **No subnormal support**: Subnormals are flushed to zero, matching FPGA constraints
- **Limited rounding modes**: Only round-to-nearest, ties-to-even
- **No NaN propagation**: Edge cases are handled with documented fallbacks
- **Sequential testing**: Tests run one at a time with UART output delays

## Kalman Filter Stress Benchmark

The Kalman benchmark combines the arithmetic operations into a reproducible
two-state constant-velocity filter. The firmware runs a native binary64
baseline and the same state transition through the FPGA batch interface for
256 measurements. It emits every state as six raw IEEE-754 binary64 words.
`kalman.py` recomputes the reference model, checks native and offloaded states
bit-for-bit, and reports maximum ULP distance and cumulative absolute error.

Build and run it with:

```bash
cd ATmega328P
make flash-kalman PORT=COM9
```

Exact bit mismatches and ULP distances are always reported. The validator
allows small, bounded cross-platform rounding differences between the AVR
floating-point library, FPGA arithmetic, and desktop Python reference; it
fails when the run is incomplete or the maximum divergence exceeds 2048 ULP.

The Kalman firmware explicitly flushes binary64 subnormal values to signed
zero on the software path and before and after FPGA operations. This workload
stays in the normal binary64 range, so FTZ does not change its expected
values. The benchmark uses a hybrid execution path: independent prediction and
covariance multiplications use small batches, while dependency-sensitive
additions, divisions, and state corrections remain individual operations.
This avoids the overhead of batching every dependency stage.

The optimized filter stores the covariance symmetrically (`p10 = p01`), which
is valid for this constant-velocity model and removes duplicate covariance
operations without changing the model.

## Batch-Size Crossover Benchmark

The batch crossover benchmark runs five warm-up trials and 30 measured trials
for batch sizes 1, 2, 4, 8, 16, 32, and 50. The firmware emits raw timing
samples; `batch_crossover.py` reports median, minimum, maximum, P25, P75, IQR,
time per result, throughput, and speedup. It identifies the first stable
crossover where the FPGA median is faster than the native AVR median at that
batch size and every larger tested size.

Native timing covers AVR arithmetic only. FPGA timing covers the complete
`execute_batch` transaction, including AVR control, SPI transfers, handshake
waits, FPGA arithmetic, and result reads. Keep profiling disabled for the
official crossover measurements.

Run it with:

```bash
cd ATmega328P
make flash-batch-crossover PORT=COM9
```

## Newton-Raphson demonstration

For a layperson-friendly demonstration, the project includes a square-root
calculation using:

```text
x_next = 0.5 * (x + 2 / x)
```

The firmware calculates `sqrt(2)` from an initial guess of `1.0`. The terminal
shows each iteration from both the native AVR and FPGA paths, then reports the
final answer, ULP error, and execution time:

```bash
cd ATmega328P
make flash-newton-raphson
```

This uses the default `COM9` port and `115200` baud rate. The target name uses
the standard `newton-raphson` spelling.

For the optimized throughput version, run:

```bash
cd ATmega328P
make flash-newton-raphson-benchmark
```

It evaluates four independent square roots and batches eight independent
FPGA operations per iteration. The dependency-sensitive additions remain
individual operations so the numerical method stays correct.

## Randomized UART Scoreboard

For host-driven randomized verification, flash the binary UART bridge:

```bash
cd ATmega328P
make build-rand-scoreboard
make flash-rand-scoreboard
```

Then run the Python oracle manually from the repository root. The default port is `COM9` and the default baud rate is `115200`; pass
`--port` or `--baud` for a different board:

```bash
python verification/rand_scoreboard.py --port COM9 --baud 115200 --count 1000 --seed 12345
```

The Python process sends each 17-byte command (`[opcode][operand A][operand B]`)
and receives a 9-byte response (`[result][status]`). It compares each response
with its reduced binary64 reference model. Use `--seed` to reproduce a failing
run and `--no-unsupported` to restrict random operands to finite, non-special
values.
