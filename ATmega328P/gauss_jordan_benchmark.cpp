#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#ifndef MAX_BATCH
#define MAX_BATCH 20
#endif
#ifndef REPEATS
#define REPEATS 5
#endif

static const uint8_t MAX_N = 10;
static const uint8_t OP_SUB = 1;
static const uint8_t OP_MUL = 2;
static const uint8_t OP_DIV = 3;

// BSS memory allocations (Static to prevent Call Stack Overflow)
static uint64_t M[MAX_N][MAX_N + 1];
static uint64_t batch_a[MAX_BATCH];
static uint64_t batch_b[MAX_BATCH];
static uint64_t batch_r[MAX_BATCH];
static uint8_t batch_ops[MAX_BATCH];
static uint8_t cell_i[MAX_BATCH];
static uint8_t cell_j[MAX_BATCH];

static_assert((uint16_t)MAX_N * (MAX_N + 1) * 8 + MAX_BATCH * 28 <= 1500,
              "matrix and batch buffers do not fit in SRAM");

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

static int16_t matrix_value(uint8_t n, uint8_t i, uint8_t j) {
    if (j == n) {
        int16_t sum = 0;
        for (uint8_t c = 0; c < n; ++c) sum += matrix_value(n, i, c) * (int16_t)(c + 1);
        return sum;
    }
    if (i == j) return (int16_t)(3 * n + 2 + (i % 3));
    return (int16_t)(((i * 5 + j * 3 + SEED) % 7) - 3);
}

static void fill_matrix(uint8_t n) {
    for (uint8_t i = 0; i < n; ++i) {
        for (uint8_t j = 0; j <= n; ++j) store(M[i][j], (double)matrix_value(n, i, j));
    }
}

static void solve_native(uint8_t n) {
    for (uint8_t k = 0; k < n; ++k) {
        const double pivot = load(M[k][k]);
        for (uint8_t j = k + 1; j <= n; ++j) store(M[k][j], load(M[k][j]) / pivot);
        for (uint8_t i = 0; i < n; ++i) {
            if (i == k) continue;
            const double factor = load(M[i][k]);
            for (uint8_t j = k + 1; j <= n; ++j) store(M[i][j], load(M[i][j]) - factor * load(M[k][j]));
        }
    }
}

static void solve_fpga_sequential(FloatMega328P_Host *fpu, uint8_t n) {
    for (uint8_t k = 0; k < n; ++k) {
        const uint64_t pivot = M[k][k];
        for (uint8_t j = k + 1; j <= n; ++j) M[k][j] = fpu->div(M[k][j], pivot);
        for (uint8_t i = 0; i < n; ++i) {
            if (i == k) continue;
            const uint64_t factor = M[i][k];
            for (uint8_t j = k + 1; j <= n; ++j) M[i][j] = fpu->sub(M[i][j], fpu->mul(factor, M[k][j]));
        }
    }
}

static void run_batch(FloatMega328P_Host *fpu, const uint64_t *a, const uint64_t *b,
                      const uint8_t *ops, uint64_t *results, uint8_t count) {
    uint8_t statuses[MAX_BATCH];
    ++fpga_calls;
    if (!fpu->execute_batch(a, b, ops, results, statuses, count)) { failed = true; return; }
    for (uint8_t t = 0; t < count; ++t) { if (statuses[t] != 0) failed = true; }
}

static void solve_fpga_hybrid(FloatMega328P_Host *fpu, uint8_t n) {
    for (uint8_t i = 0; i < MAX_BATCH; ++i) batch_ops[i] = OP_MUL;

    for (uint8_t k = 0; k < n; ++k) {
        const uint64_t pivot = M[k][k];
        for (uint8_t j = k + 1; j <= n; ++j) { M[k][j] = fpu->div(M[k][j], pivot); fpga_calls++; }
        for (uint8_t i = 0; i < n; ++i) {
            if (i == k) continue;
            const uint64_t factor = M[i][k];
            uint8_t j = k + 1;
            while (j <= n) {
                uint8_t count = 0;
                while (count < MAX_BATCH && (j + count) <= n) {
                    batch_a[count] = factor; batch_b[count] = M[k][j + count]; ++count;
                }
                run_batch(fpu, batch_a, batch_b, batch_ops, batch_r, count);
                for (uint8_t t = 0; t < count; ++t) { M[i][j + t] = fpu->sub(M[i][j + t], batch_r[t]); fpga_calls++; }
                j += count;
            }
        }
    }
}

static void solve_fpga_batched(FloatMega328P_Host *fpu, uint8_t n) {
    for (uint8_t k = 0; k < n; ++k) {
        const uint64_t pivot = M[k][k];
        uint8_t j = k + 1;
        while (j <= n) {
            uint8_t count = 0;
            while (count < MAX_BATCH && j <= n) {
                batch_a[count] = M[k][j]; batch_b[count] = pivot; batch_ops[count] = OP_DIV; cell_j[count] = j; ++count; ++j;
            }
            run_batch(fpu, batch_a, batch_b, batch_ops, batch_r, count);
            for (uint8_t t = 0; t < count; ++t) M[k][cell_j[t]] = batch_r[t];
        }

        uint8_t i = (k == 0) ? 1 : 0;
        j = k + 1;
        uint16_t remaining = (uint16_t)(n - 1) * (n - k);
        while (remaining > 0) {
            uint8_t count = 0;
            while (count < MAX_BATCH && remaining > 0) {
                cell_i[count] = i; cell_j[count] = j; batch_a[count] = M[i][k]; batch_b[count] = M[k][j]; batch_ops[count] = OP_MUL;
                ++count; --remaining;
                if (++j > n) { j = k + 1; ++i; if (i == k) ++i; }
            }
            run_batch(fpu, batch_a, batch_b, batch_ops, batch_r, count);
            for (uint8_t t = 0; t < count; ++t) { batch_a[t] = M[cell_i[t]][cell_j[t]]; batch_b[t] = batch_r[t]; batch_ops[t] = OP_SUB; }
            run_batch(fpu, batch_a, batch_b, batch_ops, batch_r, count);
            for (uint8_t t = 0; t < count; ++t) M[cell_i[t]][cell_j[t]] = batch_r[t];
        }
    }
}

static void print_solution(const char *label, uint8_t n) {
    UART::print(label);
    if (n == 0) {
        UART::print("\r\n");
        return;
    }
    for (uint8_t i = 0; i < n; ++i) {
        FloatMega328P_Host::print_hex64(M[i][n]);
        UART::print(i + 1 == n ? "\r\n" : ",");
    }
}

static void print_field(const char *label, uint32_t value) {
    UART::print(label); UART::print(value); UART::print("\r\n");
}

int main(void) {
    const uint8_t SIZES[] = {2, 3, 4, 6, 8, 10};
    uint32_t samples[REPEATS];

    _delay_ms(8000);
    FloatMega328P_Host fpu;
    fpu.init();

    UART::print("GAUSS_JORDAN_BENCHMARK_START\r\n");
    print_field("BATCH_LIMIT: ", MAX_BATCH);
    print_field("REPEATS: ", REPEATS);

    for (uint8_t s = 0; s < sizeof(SIZES); ++s) {
        const uint8_t n = SIZES[s];
        const uint32_t ops_per_solve = (uint32_t)n * (n + 1) / 2 * (2 * n - 1);

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            fill_matrix(n);
            const uint32_t start = Timer::micros();
            solve_native(n);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t native_us = median5(samples);

        UART::print("CASE_START: "); UART::print((uint32_t)n); UART::print("\r\n");
        print_solution("NATIVE_X:", n);

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            fill_matrix(n);
            const uint32_t start = Timer::micros();
            solve_fpga_sequential(&fpu, n);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t sequential_us = median5(samples);
        print_solution("SEQUENTIAL_X:", n);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            fill_matrix(n);
            const uint32_t start = Timer::micros();
            solve_fpga_hybrid(&fpu, n);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t hybrid_us = median5(samples);
        const uint32_t hybrid_calls = fpga_calls / REPEATS;
        print_solution("HYBRID_X:", n);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            fill_matrix(n);
            const uint32_t start = Timer::micros();
            solve_fpga_batched(&fpu, n);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t offload_us = median5(samples);
        const uint32_t offload_calls = fpga_calls / REPEATS;
        print_solution("OFFLOAD_X:", n);

        print_field("OPS: ", ops_per_solve);
        print_field("HYBRID_CALLS: ", hybrid_calls);
        print_field("OFFLOAD_CALLS: ", offload_calls);
        print_field("NATIVE_US: ", native_us);
        print_field("SEQUENTIAL_US: ", sequential_us);
        print_field("HYBRID_US: ", hybrid_us);
        print_field("OFFLOAD_US: ", offload_us);
        print_field("CASE_END: ", n);
    }

    if (failed) UART::print("BENCHMARK_STATUS_ERROR\r\n");
    UART::print("GAUSS_JORDAN_BENCHMARK_END\r\n");

    while (1) {}
}