#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#ifndef MAX_BATCH
#define MAX_BATCH 16
#endif
#ifndef REPEATS
#define REPEATS 5
#endif

static const uint8_t ITERATIONS = 6;
static const uint8_t MAX_VALUES = 16;
static const uint8_t SIZES[] = {1, 2, 4, 8, 16};

static const uint8_t OP_ADD = 0;
static const uint8_t OP_MUL = 2;
static const uint8_t OP_DIV = 3;

static const uint64_t ZERO_POINT_FIVE = 0x3FE0000000000000ULL;

static uint64_t X[MAX_VALUES];
static uint64_t HALF[MAX_VALUES];
static uint64_t T1[MAX_VALUES];
static uint64_t T2[MAX_VALUES];

static int16_t SEED = 0;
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

static uint32_t median5(uint32_t values[REPEATS]) {
    for (uint8_t i = 1; i < REPEATS; ++i) {
        uint32_t key = values[i];
        int8_t j = i - 1;
        while (j >= 0 && values[j] > key) {
            values[j + 1] = values[j];
            --j;
        }
        values[j + 1] = key;
    }
    return values[REPEATS / 2];
}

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

static void run_batch(FloatMega328P_Host *fpu, const uint64_t *a, const uint64_t *b,
                      const uint8_t *ops, uint64_t *results, uint8_t count) {
    uint8_t statuses[MAX_BATCH];
    ++fpga_calls;
    if (!fpu->execute_batch(a, b, ops, results, statuses, count)) {
        failed = true;
        return;
    }
    for (uint8_t t = 0; t < count; ++t) {
        if (statuses[t] != 0) failed = true;
    }
}

static void batch_mul_div(FloatMega328P_Host *fpu, uint8_t nv) {
    uint64_t a[MAX_BATCH], b[MAX_BATCH], r[MAX_BATCH];
    uint8_t ops[MAX_BATCH];
    const uint8_t values_per_batch = MAX_BATCH / 2;

    for (uint8_t first = 0; first < nv; first += values_per_batch) {
        uint8_t count = nv - first;
        if (count > values_per_batch) count = values_per_batch;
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

static void solve_fpga_hybrid(FloatMega328P_Host *fpu, uint8_t nv) {
    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        batch_mul_div(fpu, nv);
        for (uint8_t v = 0; v < nv; ++v) X[v] = fpu->add(T1[v], T2[v]);
        fpga_calls += nv;
    }
}

static void solve_fpga_batched(FloatMega328P_Host *fpu, uint8_t nv) {
    uint64_t a[MAX_BATCH], b[MAX_BATCH], r[MAX_BATCH];
    uint8_t ops[MAX_BATCH];

    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        batch_mul_div(fpu, nv);
        for (uint8_t first = 0; first < nv; first += MAX_BATCH) {
            uint8_t count = nv - first;
            if (count > MAX_BATCH) count = MAX_BATCH;
            for (uint8_t c = 0; c < count; ++c) {
                a[c] = T1[first + c];
                b[c] = T2[first + c];
                ops[c] = OP_ADD;
            }
            run_batch(fpu, a, b, ops, r, count);
            for (uint8_t c = 0; c < count; ++c) X[first + c] = r[c];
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
    UART::print(label); UART::print(value); UART::print("\r\n");
}

int main(void) {
    uint32_t samples[REPEATS];

    _delay_ms(8000);
    FloatMega328P_Host fpu;
    fpu.init();

    UART::print("NEWTON_RAPHSON_BENCHMARK_START\r\n");
    print_field("BATCH_LIMIT: ", MAX_BATCH);
    print_field("ITERATIONS: ", ITERATIONS);
    print_field("REPEATS: ", REPEATS);

    for (uint8_t s = 0; s < sizeof(SIZES); ++s) {
        const uint8_t nv = SIZES[s];
        init_targets(nv);

        UART::print("CASE_START: "); UART::print((uint32_t)nv); UART::print("\r\n");

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_estimates(nv);
            const uint32_t start = Timer::micros();
            solve_native(nv);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t native_us = median5(samples);
        print_solution("NATIVE_X:", nv);

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_estimates(nv);
            const uint32_t start = Timer::micros();
            solve_fpga_sequential(&fpu, nv);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t sequential_us = median5(samples);
        print_solution("SEQUENTIAL_X:", nv);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_estimates(nv);
            const uint32_t start = Timer::micros();
            solve_fpga_hybrid(&fpu, nv);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t hybrid_us = median5(samples);
        const uint32_t hybrid_calls = fpga_calls / REPEATS;
        print_solution("HYBRID_X:", nv);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_estimates(nv);
            const uint32_t start = Timer::micros();
            solve_fpga_batched(&fpu, nv);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t offload_us = median5(samples);
        const uint32_t offload_calls = fpga_calls / REPEATS;
        print_solution("OFFLOAD_X:", nv);

        print_field("OPS: ", (uint32_t)3 * nv * ITERATIONS);
        print_field("HYBRID_CALLS: ", hybrid_calls);
        print_field("OFFLOAD_CALLS: ", offload_calls);
        print_field("NATIVE_US: ", native_us);
        print_field("SEQUENTIAL_US: ", sequential_us);
        print_field("HYBRID_US: ", hybrid_us);
        print_field("OFFLOAD_US: ", offload_us);
        print_field("CASE_END: ", nv);
    }

    if (failed) UART::print("BENCHMARK_STATUS_ERROR\r\n");
    UART::print("NEWTON_RAPHSON_BENCHMARK_END\r\n");

    while (1) {}
}