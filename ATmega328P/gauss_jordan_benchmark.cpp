#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

// Scaling benchmark: Gauss-Jordan elimination on dense NxN systems for
// N = 2 ... 10, solved four ways with identical operation order:
//   1. native AVR software floating point
//   2. FPGA, one call per operation
//   3. FPGA, hybrid batching (batch eliminations inline)
//   4. FPGA, batched with execute_batch globally
//
// For pivot k, every operation inside a stage is independent, so batches fill up:
//   divide : row k / pivot                      (n-k operations)
//   eliminate: M[i][j] -= M[i][k] * M[k][j]     ((n-1)*(n-k) mul + same number of sub)
// Eliminations are processed in chunks of MAX_BATCH (mul batch, then sub batch).
//
// The matrices are strictly diagonally dominant (no pivoting needed) and are
// built so the exact solution is x_i = i + 1.

// Largest batch sent to the FPGA. 8 is known to work (Newton-Raphson benchmark).
#ifndef MAX_BATCH
#define MAX_BATCH 20
#endif
#ifndef REPEATS
#define REPEATS 100   // every solve is timed REPEATS times and averaged
#endif

static const uint8_t MAX_N = 10;

// Opcodes used by execute_batch. mul = 2 and div = 3 match the Newton-Raphson
// benchmark; sub = 1 follows the add = 0 / sub = 1 / mul = 2 / div = 3 order.
static const uint8_t OP_SUB = 1;
static const uint8_t OP_MUL = 2;
static const uint8_t OP_DIV = 3;

// Keep everything inside the ATmega328P's 2 KB of SRAM.
static_assert(MAX_BATCH >= 1 && MAX_BATCH <= 32, "MAX_BATCH out of range");
static_assert((uint16_t)MAX_N * (MAX_N + 1) * 8 + MAX_BATCH * 28 <= 1500,
              "matrix and batch buffers do not fit in SRAM");

// Augmented matrix [A | b] stored as raw double bits. Shared by all three paths.
static uint64_t M[MAX_N][MAX_N + 1];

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

// A[i][j] for j < n, and b[i] = sum_j A[i][j] * (j + 1) for j == n.
// Keep this formula identical to the Python script.
static int16_t matrix_value(uint8_t n, uint8_t i, uint8_t j) {
    if (j == n) {
        int16_t sum = 0;
        for (uint8_t c = 0; c < n; ++c) {
            sum += matrix_value(n, i, c) * (int16_t)(c + 1);
        }
        return sum;
    }
    if (i == j) {
        return (int16_t)(3 * n + 2 + (i % 3));
    }
    return (int16_t)(((i * 5 + j * 3 + SEED) % 7) - 3);
}

static void fill_matrix(uint8_t n) {
    for (uint8_t i = 0; i < n; ++i) {
        for (uint8_t j = 0; j <= n; ++j) {
            store(M[i][j], (double)matrix_value(n, i, j));
        }
    }
}

static void solve_native(uint8_t n) {
    for (uint8_t k = 0; k < n; ++k) {
        const double pivot = load(M[k][k]);
        for (uint8_t j = k + 1; j <= n; ++j) {
            store(M[k][j], load(M[k][j]) / pivot);
        }
        for (uint8_t i = 0; i < n; ++i) {
            if (i == k) {
                continue;
            }
            const double factor = load(M[i][k]);
            for (uint8_t j = k + 1; j <= n; ++j) {
                store(M[i][j], load(M[i][j]) - factor * load(M[k][j]));
            }
        }
    }
}

static void solve_fpga_sequential(FloatMega328P_Host *fpu, uint8_t n) {
    for (uint8_t k = 0; k < n; ++k) {
        const uint64_t pivot = M[k][k];
        for (uint8_t j = k + 1; j <= n; ++j) {
            M[k][j] = fpu->div(M[k][j], pivot);
        }
        for (uint8_t i = 0; i < n; ++i) {
            if (i == k) {
                continue;
            }
            const uint64_t factor = M[i][k];
            for (uint8_t j = k + 1; j <= n; ++j) {
                M[i][j] = fpu->sub(M[i][j], fpu->mul(factor, M[k][j]));
            }
        }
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

static void solve_fpga_hybrid(FloatMega328P_Host *fpu, uint8_t n) {
    // Array relocated to local stack scope to avoid .rodata corruption
    uint8_t MUL_OPS[MAX_BATCH];
    for (uint8_t i = 0; i < MAX_BATCH; ++i) MUL_OPS[i] = OP_MUL;

    uint64_t a[MAX_BATCH];
    uint64_t b[MAX_BATCH];
    uint64_t r[MAX_BATCH];

    for (uint8_t k = 0; k < n; ++k) {
        const uint64_t pivot = M[k][k];
        for (uint8_t j = k + 1; j <= n; ++j) {
            M[k][j] = fpu->div(M[k][j], pivot);
            fpga_calls++;
        }
        for (uint8_t i = 0; i < n; ++i) {
            if (i == k) continue;
            const uint64_t factor = M[i][k];
            uint8_t j = k + 1;
            while (j <= n) {
                uint8_t count = 0;
                while (count < MAX_BATCH && (j + count) <= n) {
                    a[count] = factor;
                    b[count] = M[k][j + count];
                    ++count;
                }
                // Batch the multiplications to bypass heavy pointer tracking
                run_batch(fpu, a, b, MUL_OPS, r, count);
                for (uint8_t t = 0; t < count; ++t) {
                    M[i][j + t] = fpu->sub(M[i][j + t], r[t]);
                    fpga_calls++;
                }
                j += count;
            }
        }
    }
}

static void solve_fpga_batched(FloatMega328P_Host *fpu, uint8_t n) {
    uint64_t a[MAX_BATCH];
    uint64_t b[MAX_BATCH];
    uint64_t r[MAX_BATCH];
    uint8_t ops[MAX_BATCH];
    uint8_t cell_i[MAX_BATCH];
    uint8_t cell_j[MAX_BATCH];

    for (uint8_t k = 0; k < n; ++k) {
        // Stage 1: normalize row k (independent divisions).
        const uint64_t pivot = M[k][k];
        uint8_t j = k + 1;
        while (j <= n) {
            uint8_t count = 0;
            while (count < MAX_BATCH && j <= n) {
                a[count] = M[k][j];
                b[count] = pivot;
                ops[count] = OP_DIV;
                cell_j[count] = j;
                ++count;
                ++j;
            }
            run_batch(fpu, a, b, ops, r, count);
            for (uint8_t t = 0; t < count; ++t) {
                M[k][cell_j[t]] = r[t];
            }
        }

        // Stage 2: eliminate column k from every other row. Cells are visited
        // row by row and cut into chunks of MAX_BATCH: one mul batch, then one sub batch.
        uint8_t i = (k == 0) ? 1 : 0;
        j = k + 1;
        uint16_t remaining = (uint16_t)(n - 1) * (n - k);
        while (remaining > 0) {
            uint8_t count = 0;
            while (count < MAX_BATCH && remaining > 0) {
                cell_i[count] = i;
                cell_j[count] = j;
                a[count] = M[i][k];
                b[count] = M[k][j];
                ops[count] = OP_MUL;
                ++count;
                --remaining;
                if (++j > n) {
                    j = k + 1;
                    ++i;
                    if (i == k) {
                        ++i;
                    }
                }
            }
            run_batch(fpu, a, b, ops, r, count);
            for (uint8_t t = 0; t < count; ++t) {
                a[t] = M[cell_i[t]][cell_j[t]];
                b[t] = r[t];
                ops[t] = OP_SUB;
            }
            run_batch(fpu, a, b, ops, r, count);
            for (uint8_t t = 0; t < count; ++t) {
                M[cell_i[t]][cell_j[t]] = r[t];
            }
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
    UART::print(label);
    UART::print(value);
    UART::print("\r\n");
}

int main(void) {
    // Array relocated to local stack scope to avoid .rodata corruption
    const uint8_t SIZES[] = {2, 3, 4, 6, 8, 10};

    // FPGA boot wait before SPI hardware configuration
    _delay_ms(8000);

    FloatMega328P_Host fpu;
    fpu.init();

    UART::print("GAUSS_JORDAN_BENCHMARK_START\r\n");
    print_field("BATCH_LIMIT: ", MAX_BATCH);
    print_field("REPEATS: ", REPEATS);

    for (uint8_t s = 0; s < sizeof(SIZES); ++s) {
        const uint8_t n = SIZES[s];
        const uint32_t ops_per_solve = (uint32_t)n * (n + 1) / 2 * (2 * n - 1);
        uint32_t native_us = 0;
        uint32_t sequential_us = 0;
        uint32_t hybrid_us = 0;
        uint32_t offload_us = 0;
        uint32_t hybrid_calls = 0;
        uint32_t offload_calls = 0;

        // Only the elimination itself is timed; matrix generation and UART
        // output are outside the timed regions.
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            fill_matrix(n);
            const uint32_t start = Timer::micros();
            solve_native(n);
            native_us += Timer::micros() - start;
        }
        // The native result stays in M until printed, then the FPGA paths reuse it.
        UART::print("CASE_START: ");
        UART::print((uint32_t)n);
        UART::print("\r\n");
        print_solution("NATIVE_X:", n);

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            fill_matrix(n);
            const uint32_t start = Timer::micros();
            solve_fpga_sequential(&fpu, n);
            sequential_us += Timer::micros() - start;
        }
        print_solution("SEQUENTIAL_X:", n);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            fill_matrix(n);
            const uint32_t start = Timer::micros();
            solve_fpga_hybrid(&fpu, n);
            hybrid_us += Timer::micros() - start;
        }
        hybrid_calls = fpga_calls / REPEATS;
        print_solution("HYBRID_X:", n);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            fill_matrix(n);
            const uint32_t start = Timer::micros();
            solve_fpga_batched(&fpu, n);
            offload_us += Timer::micros() - start;
        }
        offload_calls = fpga_calls / REPEATS;
        print_solution("OFFLOAD_X:", n);

        print_field("OPS: ", ops_per_solve);
        print_field("HYBRID_CALLS: ", hybrid_calls);
        print_field("OFFLOAD_CALLS: ", offload_calls);
        print_field("NATIVE_US: ", native_us / REPEATS);
        print_field("SEQUENTIAL_US: ", sequential_us / REPEATS);
        print_field("HYBRID_US: ", hybrid_us / REPEATS);
        print_field("OFFLOAD_US: ", offload_us / REPEATS);
        print_field("CASE_END: ", n);
    }

    if (failed) {
        UART::print("BENCHMARK_STATUS_ERROR\r\n");
    }
    UART::print("GAUSS_JORDAN_BENCHMARK_END\r\n");

    while (1) {
    }
}