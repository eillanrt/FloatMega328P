#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

// Scaling benchmark: Newton-Raphson square roots, x_next = 0.5*x + (target/2)/x,
// ITERATIONS iterations each, for 1 ... 16 independent values, run four ways
// with an identical operation order:
//   1. native AVR software floating point
//   2. FPGA, one call per operation                      (sequential)
//   3. FPGA, mul+div batched, adds one call each         (hybrid - the old benchmark)
//   4. FPGA, mul+div batched, then adds batched too      (fully batched)
// Per value and iteration there are 3 operations: mul, div (independent of each
// other) and add (needs both results). The fully batched path therefore uses
// only two dependent stages per iteration.
//
// Targets cycle through 2 ... 10, for which 6 iterations converge to full double
// precision, so the result can also be compared with the true square root.

// Largest batch sent to the FPGA. 8 is known to work. If you raise it, check the
// library's real limit; a rejected batch is reported as BENCHMARK_STATUS_ERROR.
#ifndef MAX_BATCH
#define MAX_BATCH 16
#endif
#ifndef REPEATS
#define REPEATS 128   // every case is timed REPEATS times and averaged
#endif

static const uint8_t ITERATIONS = 6;
static const uint8_t MAX_VALUES = 16;
static const uint8_t SIZES[] = {1, 2, 4, 8, 16};

// Opcodes used by execute_batch: add = 0, sub = 1, mul = 2, div = 3. sub, mul and
// div are confirmed by the Gauss-Jordan and Newton benchmarks; add = 0 follows
// the same order. Verify against FloatMega328P_Host.hpp if the batched adds fail.
static const uint8_t OP_ADD = 0;
static const uint8_t OP_MUL = 2;
static const uint8_t OP_DIV = 3;

static const uint64_t ZERO_POINT_FIVE = 0x3FE0000000000000ULL;

static_assert(MAX_BATCH >= 2 && MAX_BATCH % 2 == 0 && MAX_BATCH <= 32,
              "MAX_BATCH must be even and at most 32");
static_assert(MAX_VALUES * 32 + MAX_BATCH * 28 <= 1000, "buffers do not fit in SRAM");

static uint64_t X[MAX_VALUES];     // current estimates, raw double bits (shared by all paths)
static uint64_t HALF[MAX_VALUES];  // target / 2
static uint64_t T1[MAX_VALUES];    // 0.5 * x
static uint64_t T2[MAX_VALUES];    // (target / 2) / x

// Volatile seed (always 0) so avr-gcc cannot constant-fold the native path.
static volatile int16_t SEED = 0;

static uint32_t fpga_calls = 0;
static bool failed = false;

static inline double load(const uint64_t &bits) {
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline void store(uint64_t &bits, double value) {
    memcpy(&bits, &value, sizeof(bits));
}

// Keep identical to the Python script: target_v = (v % 9) + 2, half = target / 2.
static void init_targets(uint8_t nv) {
    for (uint8_t v = 0; v < nv; ++v) {
        store(HALF[v], (double)((v % 9) + 2 + SEED) * 0.5);
    }
}

static void init_estimates(uint8_t nv) {
    for (uint8_t v = 0; v < nv; ++v) {
        store(X[v], 1.0 + (double)SEED);
    }
}

static void solve_native(uint8_t nv) {
    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        for (uint8_t v = 0; v < nv; ++v) {
            const double x = load(X[v]);
            store(X[v], (0.5 * x) + (load(HALF[v]) / x));
        }
    }
}

static void solve_fpga_sequential(FloatMega328P_Host *fpu, uint8_t nv) {
    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        for (uint8_t v = 0; v < nv; ++v) {
            const uint64_t x = X[v];
            const uint64_t m = fpu->mul(ZERO_POINT_FIVE, x);
            const uint64_t d = fpu->div(HALF[v], x);
            X[v] = fpu->add(m, d);
        }
        fpga_calls += (uint32_t)3 * nv;
    }
}

// Sends one batch and flags any transport or arithmetic error.
static void run_batch(FloatMega328P_Host *fpu, const uint64_t *a, const uint64_t *b,
                      const uint8_t *ops, uint64_t *results, uint8_t count) {
    uint8_t statuses[MAX_BATCH];
    ++fpga_calls;
    if (!fpu->execute_batch(a, b, ops, results, statuses, count)) {
        failed = true;
        return;
    }
    for (uint8_t t = 0; t < count; ++t) {
        if (statuses[t] != 0) {
            failed = true;
        }
    }
}

// Stage 1: 0.5*x and (target/2)/x for every value; mul and div share one batch.
static void batch_mul_div(FloatMega328P_Host *fpu, uint8_t nv) {
    uint64_t a[MAX_BATCH];
    uint64_t b[MAX_BATCH];
    uint64_t r[MAX_BATCH];
    uint8_t ops[MAX_BATCH];
    const uint8_t values_per_batch = MAX_BATCH / 2;

    for (uint8_t first = 0; first < nv; first += values_per_batch) {
        uint8_t count = nv - first;
        if (count > values_per_batch) {
            count = values_per_batch;
        }
        for (uint8_t c = 0; c < count; ++c) {
            a[2 * c] = ZERO_POINT_FIVE;
            b[2 * c] = X[first + c];
            ops[2 * c] = OP_MUL;
            a[2 * c + 1] = HALF[first + c];
            b[2 * c + 1] = X[first + c];
            ops[2 * c + 1] = OP_DIV;
        }
        run_batch(fpu, a, b, ops, r, 2 * count);
        for (uint8_t c = 0; c < count; ++c) {
            T1[first + c] = r[2 * c];
            T2[first + c] = r[2 * c + 1];
        }
    }
}

// Hybrid: batched mul/div, but every add is its own call.
static void solve_fpga_hybrid(FloatMega328P_Host *fpu, uint8_t nv) {
    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        batch_mul_div(fpu, nv);
        for (uint8_t v = 0; v < nv; ++v) {
            X[v] = fpu->add(T1[v], T2[v]);
        }
        fpga_calls += nv;
    }
}

// Fully batched: the adds go out in batches as well.
static void solve_fpga_batched(FloatMega328P_Host *fpu, uint8_t nv) {
    uint64_t a[MAX_BATCH];
    uint64_t b[MAX_BATCH];
    uint64_t r[MAX_BATCH];
    uint8_t ops[MAX_BATCH];

    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        batch_mul_div(fpu, nv);
        for (uint8_t first = 0; first < nv; first += MAX_BATCH) {
            uint8_t count = nv - first;
            if (count > MAX_BATCH) {
                count = MAX_BATCH;
            }
            for (uint8_t c = 0; c < count; ++c) {
                a[c] = T1[first + c];
                b[c] = T2[first + c];
                ops[c] = OP_ADD;
            }
            run_batch(fpu, a, b, ops, r, count);
            for (uint8_t c = 0; c < count; ++c) {
                X[first + c] = r[c];
            }
        }
    }
}

static void print_solution(const char *label, uint8_t nv) {
    UART::print(label);
    for (uint8_t v = 0; v < nv; ++v) {
        FloatMega328P_Host::print_hex64(X[v]);
        UART::print(v + 1 == nv ? "\r\n" : ",");
    }
}

static void print_field(const char *label, uint32_t value) {
    UART::print(label);
    UART::print(value);
    UART::print("\r\n");
}

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();
    _delay_ms(8000);

    UART::print("NEWTON_RAPHSON_BENCHMARK_START\r\n");
    print_field("BATCH_LIMIT: ", MAX_BATCH);
    print_field("ITERATIONS: ", ITERATIONS);
    print_field("REPEATS: ", REPEATS);

    for (uint8_t s = 0; s < sizeof(SIZES); ++s) {
        const uint8_t nv = SIZES[s];
        uint32_t native_us = 0;
        uint32_t sequential_us = 0;
        uint32_t hybrid_us = 0;
        uint32_t offload_us = 0;
        uint32_t hybrid_calls = 0;
        uint32_t offload_calls = 0;
        init_targets(nv);

        // Only the iterations are timed; setup and UART output are outside.
        UART::print("CASE_START: ");
        UART::print((uint32_t)nv);
        UART::print("\r\n");

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_estimates(nv);
            const uint32_t start = Timer::micros();
            solve_native(nv);
            native_us += Timer::micros() - start;
        }
        print_solution("NATIVE_X:", nv);

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_estimates(nv);
            const uint32_t start = Timer::micros();
            solve_fpga_sequential(&fpu, nv);
            sequential_us += Timer::micros() - start;
        }
        failed |= (fpu.get_status() != 0);
        print_solution("SEQUENTIAL_X:", nv);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_estimates(nv);
            const uint32_t start = Timer::micros();
            solve_fpga_hybrid(&fpu, nv);
            hybrid_us += Timer::micros() - start;
        }
        hybrid_calls = fpga_calls / REPEATS;
        failed |= (fpu.get_status() != 0);
        print_solution("HYBRID_X:", nv);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_estimates(nv);
            const uint32_t start = Timer::micros();
            solve_fpga_batched(&fpu, nv);
            offload_us += Timer::micros() - start;
        }
        offload_calls = fpga_calls / REPEATS;
        failed |= (fpu.get_status() != 0);
        print_solution("OFFLOAD_X:", nv);

        print_field("OPS: ", (uint32_t)3 * nv * ITERATIONS);
        print_field("HYBRID_CALLS: ", hybrid_calls);
        print_field("OFFLOAD_CALLS: ", offload_calls);
        print_field("NATIVE_US: ", native_us / REPEATS);
        print_field("SEQUENTIAL_US: ", sequential_us / REPEATS);
        print_field("HYBRID_US: ", hybrid_us / REPEATS);
        print_field("OFFLOAD_US: ", offload_us / REPEATS);
        print_field("CASE_END: ", nv);
    }

    if (failed) {
        UART::print("BENCHMARK_STATUS_ERROR\r\n");
    }
    UART::print("NEWTON_RAPHSON_BENCHMARK_END\r\n");

    while (1) {
    }
}