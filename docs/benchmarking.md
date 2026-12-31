# FloatMega328P Verification and Benchmarking Summary

Machine-readable benchmark and verification data is available in
[results.csv](./results.csv) and summarized in [results.md](./results.md).
The formatted spreadsheet is available as
[benchmark_results.xlsx](https://cdn.eillanrt.com/projects/FloatMega328P/benchmark_results.xlsx).

## 1. Project purpose

FloatMega328P is an FPGA coprocessor for double-precision floating-point arithmetic controlled by an ATmega328P.

The ATmega328P communicates with the FPGA through SPI. The FPGA performs:

- addition;
- subtraction;
- multiplication;
- division.

The project evaluates both:

1. **Numerical correctness:** whether the FPGA produces the expected floating-point result.
2. **Performance:** whether FPGA offloading is faster than native AVR software.

The important principle is that FPGA performance must include communication overhead:

```math
T_{\text{offload}}
=
T_{\text{ready}}
+
T_{\text{SPI send}}
+
T_{\text{FPGA wait}}
+
T_{\text{SPI receive}}
+
T_{\text{host overhead}}
```

The FPGA arithmetic may be fast, but SPI transfers and handshakes can dominate small workloads.

---

# 2. Numerical representation and accuracy

The project exchanges values as raw 64-bit IEEE-754 binary64 bit patterns.

For example:

```text
1.0 = 0x3FF0000000000000
```

Using bit patterns avoids ambiguity from decimal formatting.

The numerical difference between two floating-point values is measured using ULP distance:

```math
\text{ULP distance}(a,b)
=
\left|
\text{orderedBits}(a)
-
\text{orderedBits}(b)
\right|
```

Interpretation:

- `0 ULP`: bit-for-bit identical;
- `1 ULP`: adjacent representable values;
- larger ULP distance: greater floating-point difference.

For simple arithmetic tests, the FPGA results matched the Python IEEE-754 reference exactly:

```text
FPGA ULP error: 0
FPGA exact: PASS
```

The project uses a reduced IEEE-754 model for some edge cases because the FPGA intentionally does not implement every desktop floating-point feature, such as full subnormal handling.

---

# 3. Firmware timer and timing method

The firmware timer is implemented in:

```text
ATmega328P/lib/Timer/Timer.cpp
ATmega328P/lib/Timer/Timer.hpp
```

The ATmega328P runs at:

```text
F_CPU = 16 MHz
```

Timer0 uses a prescaler of 64:

```math
\frac{16\text{ MHz}}{64}
=
250\text{ kHz}
```

Therefore, each timer tick is:

```math
\frac{1}{250000}
=
4\ \mu s
```

Timer0 generates a 1 ms interrupt. The timer library maintains:

```cpp
static volatile uint32_t ms_ticks;
```

The microsecond value is calculated approximately as:

```math
T_{\mu s}
=
1000 \times \text{milliseconds}
+
4 \times \text{timer ticks}
```

`Timer::micros()` disables interrupts briefly while reading the millisecond counter and timer counter so that the two values can be read consistently.

## Timer limitation

The timer has approximately 4 microsecond resolution. This means very short native operations can be difficult to measure individually.

For this reason, benchmarks repeat operations many times:

```math
T_{\text{per operation}}
=
\frac{T_{\text{total}}}{N}
```

A long measurement interval reduces the relative impact of timer quantization.

Benchmark timing must also handle Timer0 rollover. All benchmark programs now
use `Timer::elapsed_micros(start, end)`, whose unsigned subtraction is valid
across one 32-bit timer wrap as long as a timed region is shorter than the
wrap period. A raw subtraction was previously handled inconsistently and was
the source of the earlier impossible sequential result near 46 million
microseconds per operation.

```math
2^{32}-1
=
4{,}294{,}967{,}295
```

The native arithmetic loop must also contain a loop-carried dependency. Repeating
`native_result = native_a + native_b` only overwrites the same value, allowing
the compiler to remove all but one floating-point operation. The benchmark now
accumulates each native result through the loop and uses an inline-assembly
output constraint to keep that dependency chain observable. The separately
reported native result is still calculated from `6.0 op 3.0` for the accuracy
comparison.

---

# 4. Microbenchmark

## Files

```text
ATmega328P/benchmark.cpp
verification/benchmark.py
ATmega328P/lib/FloatMega328P_Host.cpp
ATmega328P/lib/Timer/Timer.cpp
```

## Purpose

The microbenchmark measures the cost of the primitive operations:

- ADD;
- SUB;
- MUL;
- DIV.

It compares three execution paths:

1. Native AVR floating-point;
2. Sequential FPGA offload;
3. Batched FPGA offload.

The benchmark uses:

```cpp
#define BENCHMARK_ITERATIONS 230
#define MEASUREMENT_ROUNDS 5
#define MAX_BATCH 46
```

Each timing result is the median of five measurements.

The median is used because embedded timing can contain outliers caused by:

- timer interrupts;
- SPI timing;
- handshake variation;
- UART or other system activity.

## Benchmark equations

For each path:

```math
T_{\text{per operation}}
=
\frac{T_{\text{median total}}}{230}
```

Speedup is:

```math
\text{Speedup}
=
\frac{T_{\text{baseline}}}{T_{\text{candidate}}}
```

For batch efficiency:

```math
\text{Batch improvement}
=
\frac{T_{\text{sequential FPGA}}}
{T_{\text{batched FPGA}}}
```

## Observed microbenchmark result

From the current microbenchmark output:

| Operation | Native | Sequential FPGA | Batched FPGA |
|---|---:|---:|---:|
| ADD | 102.591 μs | 97.478 μs | 87.722 μs |
| SUB | 102.487 μs | 97.478 μs | 87.739 μs |
| MUL | 108.157 μs | 97.478 μs | 87.757 μs |
| DIV | 228.730 μs | 97.722 μs | 88.974 μs |

The result hex values matched the IEEE-754 Python reference:

| Operation | Native / reference | Sequential FPGA | Batched FPGA |
|---|---|---|---|
| ADD | `0x4002000000000000` | `0x4002000000000000` | `0x4002000000000000` |
| SUB | `0x4000000000000000` | `0x4000000000000000` | `0x4000000000000000` |
| MUL | `0x4020000000000000` | `0x4020000000000000` | `0x4020000000000000` |
| DIV | `0x4000000000000000` | `0x4000000000000000` | `0x4000000000000000` |

For this workload, both FPGA execution paths were exact:

| Metric | ADD | SUB | MUL | DIV |
|---|---:|---:|---:|---:|
| Sequential vs native | 1.05x | 1.05x | 1.11x | 2.34x |
| Batch vs native | 1.17x | 1.17x | 1.23x | 2.57x |
| Batch vs sequential | 1.11x | 1.11x | 1.11x | 1.10x |

The displayed comparisons indicate:

- sequential FPGA is approximately 1.05x faster than native AVR for ADD and SUB,
  1.11x faster for MUL, and 2.34x faster for DIV;
- batching is approximately 1.17x faster than native AVR for ADD and SUB,
  1.23x faster for MUL, and 2.57x faster for DIV;
- batching improves FPGA throughput by approximately 10% relative to sequential
  offload;
- the corrected native loop shows that FPGA offloading wins for this
  230-operation workload, especially for division.

The main reason is fixed transaction overhead:

```math
T_{\text{sequential}}
=
N
\left(
T_{\text{transaction}}
+
T_{\text{arithmetic}}
\right)
```

Batching reduces the number of transactions, which is enough for this corrected
workload to beat native software.

## Important interpretation

The native values are measured over 230 dependent operations before division,
so they are no longer the invalid near-zero timings from the earlier
compiler-elided loop. The timer still has approximately 4 microsecond
resolution, so small differences should not be overinterpreted.

The stronger conclusions are:

1. Sequential FPGA offload has significant communication cost.
2. Batching improves FPGA throughput.
3. Batching reduces transaction overhead enough to outperform native AVR for
   this corrected workload.
4. Numerical results are correct.

## Timing audit of other benchmarks

The scaling benchmarks for Newton-Raphson, Gauss-Jordan, and Kalman use five
timed repeats and report the median per solve. Their native paths operate on
mutable matrix/filter state, so they are not repetitions of a single
constant expression like the original microbenchmark loop.

The stress test uses one 100,000-operation run per operation and reports total
time divided by 100,000. Its displayed value is therefore an average per
operation, not a median across repeated runs. Native stress-test results are
stored in `volatile` variables and use eight changing operand vectors, which
keeps the arithmetic observable.

All of these timing paths now use the same wrap-safe elapsed-time helper. This
prevents a Timer0 rollover from producing a false multi-million-microsecond
result. The helper assumes each individual timed region completes within one
32-bit timer period.

---

# 5. Sequential phase profiling

Profiling is implemented in:

```text
ATmega328P/lib/FloatMega328P_Host.hpp
ATmega328P/lib/FloatMega328P_Host.cpp
ATmega328P/benchmark.cpp
```

For each sequential FPGA transaction, profiling measures:

```text
READY
SEND
WAIT
RECEIVE
```

The total phase estimate is:

```math
T_{\text{phase total}}
=
T_{\text{ready}}
+
T_{\text{send}}
+
T_{\text{wait}}
+
T_{\text{receive}}
```

The microbenchmark accumulates timings over:

```math
230 \times 5 = 1150
```

transactions per operation.

The Python script displays the phase data if it is present.

Profiling is useful for diagnosing where time is spent, but it adds calls to `Timer::micros()`. Therefore:

```math
T_{\text{profiled}}
=
T_{\text{normal}}
+
T_{\text{profiling overhead}}
```

Profiling should be enabled for diagnosis and disabled for final performance measurements.

Batch operations currently do not produce the same per-transaction phase breakdown because `execute_batch()` does not populate `last_timing`.

---

# 6. Stress test

## Files

```text
ATmega328P/stress_test.cpp
verification/stress_test.py
```

## Purpose

The stress test is an endurance test for repeated single-operation FPGA transactions.

It uses:

```cpp
#define BENCHMARK_ITERATIONS 100000
#define STRESS_VECTOR_COUNT 8
```

The eight operand vectors include:

- positive values;
- negative values;
- fractional values;
- very large values;
- very small values;
- repeating fractions.

Each operation is performed 100,000 times.

The expected values are calculated using native AVR arithmetic and compared bit-for-bit against FPGA results.

The mismatch count is:

```math
M
=
\sum_{i=0}^{N-1}
\mathbf{1}
\left(
\text{FPGA}_i \ne \text{Expected}_i
\right)
```

## Observed stress-test result

```text
ADD: 0 mismatches
SUB: 0 mismatches
MUL: 0 mismatches
DIV: 0 mismatches
```

The timing result was:

| Operation | Native | FPGA offload |
|---|---:|---:|
| ADD | 104.725 μs | 104.285 μs |
| SUB | 105.383 μs | 104.285 μs |
| MUL | 118.869 μs | 104.285 μs |
| DIV | 239.219 μs | 101.781 μs |

The division result gives approximately:

```math
\text{Speedup}_{\text{DIV}}
=
\frac{239.219}{101.781}
\approx
2.35\times
```

or approximately 57% less elapsed time.

## What can be inferred?

The stress test indicates:

- no observed result corruption over 100,000 repetitions;
- stable repeated operation behavior;
- division benefits most from FPGA acceleration;
- communication overhead is small enough that FPGA division still wins in this test.

However, this test uses native AVR results as the expected values. It is not as independent as the Python IEEE-754 oracle. Therefore, it should be interpreted together with the randomized scoreboard and algorithm-specific Python validators.

---

# 7. Randomized scoreboard

## Files

```text
ATmega328P/rand_scoreboard.cpp
verification/rand_scoreboard.py
```

## Purpose

The randomized scoreboard tests a broad range of operands and operation codes.

Each command contains:

```text
1 byte opcode
8 bytes operand A
8 bytes operand B
```

Each response contains:

```text
8 bytes result
1 byte status
```

A fixed random seed makes failures reproducible.

## Observed result

```text
Regression Total: 100000
Passed: 100000
Failed: 0
```

The input distribution includes:

- normal operands;
- unsupported operand A cases;
- unsupported operand B cases;
- both operands unsupported;
- division-by-zero cases;
- infinity and NaN combinations.

The randomized run had the following scoreboard distribution:

| Bin | Category | Count |
|---|---|---:|
| Bin 1 | Normal operands and operations | 82,621 |
| Bin 2 | Operand A unsupported | 7,143 |
| Bin 3 | Operand B unsupported | 7,378 |
| Bin 4 | Both operands unsupported | 610 |
| Bin 5 | Division by zero | 1,848 |

The unsupported-bin cases included $+\infty$, $-\infty$, NaN, and subnormal
values. Bin 4 was a combined category containing 610 mixed special-value
operands. This run passed every transaction and produced no failed regression
case.

## What can be inferred?

The scoreboard provides strong evidence that:

- the SPI request/response path works across 100,000 cases;
- result values and status bytes are handled correctly;
- special-value categories are being exercised;
- no randomized transaction failed in the recorded run.

This is broader than a small deterministic test because it explores many operand combinations.

---

# 8. Newton-Raphson demonstration

## Files

```text
ATmega328P/newton_raphson.cpp
verification/newton_raphson.py
```

## Purpose

This is a simple, understandable demonstration of an iterative numerical method.

It calculates:

```math
\sqrt{2}
```

using Newton-Raphson.

For:

```math
f(x)=x^2-2
```

the derivative is:

```math
f'(x)=2x
```

The Newton-Raphson update is:

```math
x_{n+1}
=
x_n-\frac{x_n^2-2}{2x_n}
```

which simplifies to:

```math
x_{n+1}
=
\frac{1}{2}
\left(
x_n+\frac{2}{x_n}
\right)
```

The firmware uses the equivalent form:

```math
x_{n+1}
=
0.5x_n+\frac{1}{x_n}
```

Starting from:

```math
x_0=1
```

the sequence converges to:

```math
\sqrt{2}
\approx
1.414213562373095
```

## Observed result

```text
Native error: 0 ULP
FPGA error:   0 ULP
```

Both paths converged correctly.

The timing was:

```text
Native AVR:       2560 us
FloatMega328P:   19188 us
FPGA overhead:     7.50x
```

## Why is FPGA slower here?

Each iteration depends on the previous iteration:

```math
x_{n+1}
\text{ depends on }
x_n
```

Only the multiplication and division inside one iteration are independent. The addition must wait for them.

This means the FPGA cannot fully parallelize the six iterations. The small workload also cannot amortize SPI overhead.

---

# 9. Newton-Raphson scaling benchmark

## Files

```text
ATmega328P/newton_raphson_benchmark.cpp
verification/newton_raphson_benchmark.py
```

## Purpose

This benchmark evaluates multiple independent square-root problems:

```text
1, 2, 4, 8, 16 values
```

It compares:

- native;
- sequential FPGA;
- hybrid FPGA;
- fully batched FPGA.

The hybrid path batches multiplication and division but performs additions individually.

The fully batched path batches all dependency-safe operations.

## Observed largest-case result

For 16 values and 288 operations:

| Path | Time |
|---|---:|
| Native AVR | 42,504 μs |
| Sequential FPGA | 28,120 μs |
| Hybrid FPGA | 28,420 μs |
| Fully batched FPGA | 28,584 μs |

The complete scaling result was:

| Values | Operations | FPGA calls: seq/hybrid/batch | Native | Sequential | Hybrid | Batch | Seq/native | Hybrid/native | Batch/native | Batch/seq |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 18 | 18 / 12 / 12 | 2,664 μs | 1,780 μs | 1,972 μs | 2,124 μs | 1.50x | 1.35x | 1.25x | 0.84x |
| 2 | 36 | 36 / 16 / 12 | 5,292 μs | 3,536 μs | 3,728 μs | 3,876 μs | 1.50x | 1.42x | 1.37x | 0.91x |
| 4 | 72 | 72 / 30 / 12 | 10,656 μs | 7,048 μs | 7,232 μs | 7,384 μs | 1.51x | 1.47x | 1.44x | 0.96x |
| 8 | 144 | 144 / 54 / 18 | 21,256 μs | 14,072 μs | 14,248 μs | 14,400 μs | 1.51x | 1.49x | 1.48x | 0.94x |
| 16 | 288 | 288 / 108 / 18 | 42,504 μs | 28,120 μs | 28,420 μs | 28,584 μs | 1.51x | 1.50x | 1.49x | 0.98x |

The sequential FPGA path was:

```math
\frac{42504}{28120}
\approx
1.51\times
```

or approximately 33.8% faster than native.

The fully batched path was:

```math
\frac{42504}{28584}
\approx
1.49\times
```

or approximately 32.7% faster.

## What can be inferred?

Independent workloads change the result significantly.

The single square-root demonstration was too small and dependency-limited. With 16 independent values:

- the FPGA becomes faster than native AVR;
- the workload has enough parallelism to amortize communication;
- the hybrid strategy performs slightly better than fully batched in this particular measurement;
- batching strategy must be evaluated empirically rather than assumed to be faster.

All sequential, hybrid, and batched FPGA results matched the Python reference.

---

# 10. Gauss-Jordan demonstration

## Files

```text
ATmega328P/gauss_jordan.cpp
verification/gauss_jordan.py
```

## Purpose

This demonstrates solving a system of linear equations using Gauss-Jordan elimination.

The system is:

```math
3x+y=7
```

```math
x+2y=4
```

The exact solution is:

```math
x=2,\qquad y=1
```

The firmware performs:

```math
a_{01}=\frac{A_{01}}{A_{00}}
```

```math
b_0=\frac{B_0}{A_{00}}
```

```math
a_{11}=A_{11}-A_{10}a_{01}
```

```math
b_1=B_1-A_{10}b_0
```

```math
y=\frac{b_1}{a_{11}}
```

```math
x=b_0-a_{01}y
```

The demo reports every intermediate step, not only the final solution.

## Observed result

The FPGA matched the expected intermediate values with:

```text
FPGA ULP error: 0
```

The timing was:

```text
Native AVR:      1340 us
FloatMega328P:    928 us
FPGA speedup:    1.44x
```

## What can be inferred?

For this particular small system, the FPGA is already faster because the sequence contains relatively expensive divisions and enough offloaded arithmetic to compensate for communication overhead.

The intermediate-step comparison also confirms that the FPGA preserved the required operation order.

---

# 11. Gauss-Jordan scaling benchmark

## Files

```text
ATmega328P/gauss_jordan_benchmark.cpp
verification/gauss_jordan_benchmark.py
```

## Purpose

This evaluates matrix sizes:

```text
N = 2, 3, 4, 6, 8, 10
```

Gauss-Jordan elimination has approximately cubic computational complexity:

```math
T(n)=O(n^3)
```

The benchmark compares:

- native AVR;
- sequential FPGA;
- hybrid FPGA;
- fully batched FPGA.

## Observed largest-case result

For \(N=10\) and 1045 operations:

| Path | Time |
|---|---:|
| Native AVR | 107,868 μs |
| Sequential FPGA | 102,572 μs |
| Hybrid FPGA | 105,412 μs |
| Fully batched FPGA | 112,908 μs |

The complete scaling result was:

| $N$ | Operations | FPGA calls: seq/hybrid/batch | Native | Sequential | Hybrid | Batch |
|---:|---:|---:|---:|---:|---:|---:|
| 2 | 9 | 9 / 6 / 6 | 984 μs | 904 μs | 976 μs | 1,124 μs |
| 3 | 30 | 30 / 18 / 12 | 3,138 μs | 1,372 μs | 1,372 μs | 1,484 μs |
| 4 | 70 | 70 / 30 / 12 | 7,480 μs | 6,908 μs | 7,280 μs | 7,760 μs |
| 6 | 231 | 231 / 72 / 42 | 24,812 μs | 22,742 μs | 23,652 μs | 23,632 μs |
| 8 | 540 | 540 / 340 / 42 | 56,572 μs | 53,048 μs | 53,048 μs | 54,796 μs |
| 10 | 1045 | 1045 / 640 / 70 | 107,868 μs | 102,572 μs | 105,412 μs | 112,908 μs |

The sequential FPGA result was approximately:

```math
\frac{107868}{102572}
\approx
1.05\times
```

or 4.9% faster than native.

The fully batched result was:

```math
\frac{107868}{112908}
\approx
0.95\times
```

so it was approximately 4.8% slower than native.

## What can be inferred?

Matrix size and batching strategy matter.

For small matrices, communication overhead is a large portion of total execution time. For larger matrices, the computational workload becomes large enough for sequential FPGA offload to approach or exceed native performance.

However, fully batching every stage was not best for the \(N=10\) case. Possible reasons include:

- extra batching setup;
- additional result bookkeeping;
- synchronization between dependency stages;
- memory movement;
- batch sizes that do not perfectly match the workload.

The benchmark demonstrates that “more batching” is not automatically equivalent to “better performance.”

All FPGA variants matched the Python reference.

---

# 12. Kalman filter benchmark

## Files

```text
ATmega328P/kalman.cpp
verification/kalman.py
```

## Purpose

The Kalman benchmark evaluates a two-state constant-velocity filter.

The state vector is:

```math
\mathbf{x}
=
\begin{bmatrix}
\text{position}\\
\text{velocity}
\end{bmatrix}
```

Each filter state also contains covariance values:

```math
x,\quad v,\quad p_{00},\quad p_{01},\quad p_{11}
```

The benchmark executes 64 iterations and evaluates:

```text
1, 2, 4 filters
```

Each filter step requires 23 floating-point operations.

The test compares:

1. native AVR;
2. sequential FPGA;
3. hybrid FPGA;
4. fully batched FPGA.

## Observed results

For four filters and 5888 operations:

| Path | Time |
|---|---:|
| Native AVR | 663,248 μs |
| Sequential FPGA | 581,848 μs |
| Hybrid FPGA | 576,904 μs |
| Fully batched FPGA | 681,744 μs |

The complete filter-scaling result was:

| Filters | Operations | FPGA calls: seq/hybrid/batch | Native | Sequential | Hybrid | Batch |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1,472 | 1472 / 1152 / 512 | 165,832 μs | 145,520 μs | 144,292 μs | 179,020 μs |
| 2 | 2,944 | 2944 / 2304 / 512 | 312,660 μs | 290,960 μs | 288,496 μs | 346,600 μs |
| 4 | 5,888 | 5888 / 4608 / 896 | 663,244 μs | 581,848 μs | 576,904 μs | 681,744 μs |

Relative to native:

- sequential FPGA: approximately 1.14x faster;
- hybrid FPGA: approximately 1.15x faster;
- fully batched FPGA: approximately 0.97x, or 2.8% slower.

The minimum free SRAM was:

```text
826 bytes
```

## Accuracy

The FPGA paths had:

```text
Sequential ULP: 0
Hybrid ULP:     0
Batch ULP:      0
```

The native AVR path differed from the desktop IEEE reference by 632 ULP. This is reported as an informational baseline difference, not as an FPGA failure.

## What can be inferred?

The Kalman benchmark shows:

- independent filters provide useful parallelism;
- hybrid batching was the best strategy in this run;
- fully batching all stages introduced enough overhead to become slower;
- FPGA arithmetic remained numerically exact against the Python reference;
- SRAM usage must be measured because batching requires additional buffers.

---

# 13. Verification summary

| Test | Main purpose | Result |
|---|---|---|
| Deterministic scoreboard | Check known arithmetic and status cases | Used for explicit edge cases |
| Randomized scoreboard | Broad randomized protocol and arithmetic coverage | 100,000 passed, 0 failed |
| Stress test | Long-running repeated single-operation reliability | 0 mismatches for ADD, SUB, MUL, DIV |
| Microbenchmark | Primitive latency and batching cost | FPGA results exact; batch faster than sequential |
| Newton-Raphson demo | Iterative convergence demonstration | Native and FPGA: 0 ULP error |
| Newton-Raphson scaling | Independent square-root throughput | FPGA faster for 16 values |
| Gauss-Jordan demo | Intermediate matrix-elimination correctness | FPGA matched every step |
| Gauss-Jordan scaling | Matrix-size and batching behavior | FPGA exact; performance near native at larger sizes |
| Kalman benchmark | Stateful workload, parallel filters, SRAM usage | FPGA exact; hybrid path fastest in largest case |

---

# 14. How the Python scripts work

The Python verification scripts generally perform the following steps:

1. Open the serial port.
2. Read UART lines from the ATmega328P.
3. Parse timing values, result bit patterns, status values, and counters.
4. Recompute expected results using Python reference arithmetic.
5. Compare received and expected binary64 values.
6. Calculate ULP distances.
7. Compute speedups and percentage differences.
8. Return a failure code if output is incomplete or numerical limits are exceeded.

For example, the microbenchmark parser extracts:

```text
NATIVE_ADD_US
SEQUENTIAL_ADD_US
BATCH_ADD_US
```

Then calculates:

```math
T_{\text{native/op}}
=
\frac{T_{\text{native total}}}{92}
```

and:

```math
\text{Batch speedup over sequential}
=
\frac{T_{\text{sequential}}}{T_{\text{batch}}}
```

The scripts also require completion markers such as:

```text
BENCHMARK_END
```

or:

```text
KALMAN_BENCHMARK_END
```

This prevents an incomplete serial run from being reported as a successful test.

---

# 15. Overall conclusions

## Numerical correctness

The results provide strong evidence that the FPGA arithmetic and algorithm integrations are correct:

- 100,000 randomized scoreboard cases passed;
- 100,000 stress iterations per operation had zero mismatches;
- microbenchmark FPGA results matched Python exactly;
- Newton-Raphson matched the expected square root;
- Gauss-Jordan matched every intermediate step;
- Kalman sequential, hybrid, and batched paths matched the Python reference.

## Performance

The FPGA is not universally faster.

Performance depends on:

- operation type;
- number of operations;
- dependency structure;
- number of independent data items;
- number of SPI transactions;
- batching strategy;
- memory and bookkeeping overhead.

Small workloads often lose because:

```math
T_{\text{communication}}
>
T_{\text{arithmetic}}
```

Larger or more parallel workloads can win because:

```math
T_{\text{arithmetic}}
\gg
T_{\text{fixed communication}}
```

The strongest observed improvements were:

- single-operation division in the stress test;
- 16 independent Newton-Raphson values;
- the small Gauss-Jordan demonstration;
- larger Kalman and Gauss-Jordan workloads using suitable batching strategies.

## Batching

Batching is beneficial, but not automatically optimal.

It reduces transaction overhead:

```math
T_{\text{batch}}
=
T_{\text{fixed}}
+
N \cdot T_{\text{per-result}}
```

However, batching can introduce:

- setup cost;
- dependency synchronization;
- result bookkeeping;
- SRAM usage;
- extra control logic.

Therefore, the best strategy is workload-dependent:

- sequential FPGA for simple or latency-sensitive operations;
- hybrid batching for partial independence;
- full batching only when the dependency structure and batch size justify it.

## Final conclusion

The project successfully demonstrates a complete hardware/software floating-point accelerator flow:

1. raw binary64 communication over SPI;
2. FPGA arithmetic execution;
3. ATmega328P firmware control;
4. timer-based end-to-end measurement;
5. UART result reporting;
6. Python reference validation;
7. randomized and stress testing;
8. application-level numerical demonstrations;
9. workload scaling and batching analysis.

The main engineering conclusion is:

> The FPGA accelerator is numerically reliable, but its performance advantage appears only when the workload contains enough expensive arithmetic or independent operations to amortize SPI and control overhead.