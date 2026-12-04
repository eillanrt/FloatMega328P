// Objective 3 batched stress test: Identity Transport (A + 0.0) + Mixed Arithmetic.
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include <avr/io.h>
#include "lib/SPI/SPI.hpp"
#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#ifndef TOTAL_OPS
#define TOTAL_OPS 100000UL   // Pass -DTOTAL_OPS=10000UL for the SCK sweep (rounds up to 10,016 ops at BATCH_SIZE 32)
#endif
#ifndef RUNS
#define RUNS 3               // Pass -DRUNS=1 for the SCK sweep
#endif
#ifndef ENABLE_TRANSPORT_PHASE
#define ENABLE_TRANSPORT_PHASE 0  // Set to 0 for Table 3.6 (3 x 100k Mixed Arithmetic endurance runs)
#endif

#define BATCH_SIZE 32

static const uint64_t VEC_A[8] PROGMEM = {
    0x4018000000000000ULL, 0xC029000000000000ULL, 0x3FF0000000000000ULL, 0x40C81CD6C8B43958ULL,
    0x2B2BFF2EE48E0530ULL, 0x54B249AD2594C37DULL, 0x3FD5555555555555ULL, 0x16687E92154EF7ACULL
};

static const uint64_t VEC_B[8] PROGMEM = {
    0x4008000000000000ULL, 0x4004000000000000ULL, 0x4008000000000000ULL, 0x3FC0000000000000ULL,
    0x3F847AE147AE147BULL, 0x3F847AE147AE147BULL, 0x4000000000000000ULL, 0x4000000000000000ULL
};

// Computed in Python: {ADD, SUB, MUL, DIV}
static const uint64_t EXPECTED[8][4] PROGMEM = {
    {0x4022000000000000ULL, 0x4008000000000000ULL, 0x4032000000000000ULL, 0x4000000000000000ULL},  // 6.0 3.0
    {0xC024000000000000ULL, 0xC02E000000000000ULL, 0xC03F400000000000ULL, 0xC014000000000000ULL},  // -12.5 2.5
    {0x4010000000000000ULL, 0xC000000000000000ULL, 0x4008000000000000ULL, 0x3FD5555555555555ULL},  // 1.0 3.0
    {0x40C81CE6C8B43958ULL, 0x40C81CC6C8B43958ULL, 0x40981CD6C8B43958ULL, 0x40F81CD6C8B43958ULL},  // 12345.678 0.125
    {0x3F847AE147AE147BULL, 0xBF847AE147AE147BULL, 0x2AC1EAFF4A98553EULL, 0x2B95DF5CA28EF40DULL},  // 1e-100 0.01
    {0x54B249AD2594C37DULL, 0x54B249AD2594C37DULL, 0x5447688BB5394C25ULL, 0x551C931E8AB87173ULL},  // 1e+100 0.01
    {0x4002AAAAAAAAAAABULL, 0xBFFAAAAAAAAAAAABULL, 0x3FE5555555555555ULL, 0x3FC5555555555555ULL},  // 0.3333333333333333 2.0
    {0x4000000000000000ULL, 0xC000000000000000ULL, 0x16787E92154EF7ACULL, 0x16587E92154EF7ACULL},  // 1e-200 2.0
};

static uint64_t a[BATCH_SIZE], b[BATCH_SIZE], r[BATCH_SIZE];
static uint8_t  op[BATCH_SIZE], st[BATCH_SIZE];

static uint8_t vector_of(uint32_t k) { return (uint8_t)((k + k / 4) & 7); }

static void print_padded(uint32_t value, uint8_t width) {
    char buf[12];
    uint8_t len = 0;
    do {
        buf[len++] = '0' + (value % 10);
        value /= 10;
    } while (value > 0);

    for (uint8_t i = len; i < width; ++i) {
        UART::send_byte(' ');
    }
    while (len > 0) {
        UART::send_byte(buf[--len]);
    }
}

static void print_table_header() {
    UART::print("SPI_KHZ: ");
    UART::print((uint32_t)FLOATMEGA328P_SPI_KHZ);
    UART::print(" | BATCH_SIZE: ");
    UART::print((uint32_t)BATCH_SIZE);
    UART::print("\r\n");
    UART::print("+-----+--------------------+---------+----------+---------+----------+------------+--------------+------------+------------+\r\n");
    UART::print("| Run | Workload Phase     | Offered | Returned | Correct | Mismatch | Bad Status | Duration(us) | Throughput | Status     |\r\n");
    UART::print("+-----+--------------------+---------+----------+---------+----------+------------+--------------+------------+------------+\r\n");
}

static void print_table_row(
    uint8_t run, const char* phase_18, uint32_t offered, uint32_t returned, uint32_t correct,
    uint32_t mismatch, uint32_t bad_status, uint32_t elapsed, bool failed, bool batch_failed) {
    const uint32_t throughput = (elapsed > 0) ? (uint32_t)(((uint64_t)offered * 1000000ULL) / elapsed) : 0;

    UART::print("| ");
    print_padded(run, 3);
    UART::print(" | ");
    UART::print(phase_18); // Must be exactly 18 chars
    UART::print(" | ");
    print_padded(offered, 7);
    UART::print(" | ");
    print_padded(returned, 8);
    UART::print(" | ");
    print_padded(correct, 7);
    UART::print(" | ");
    print_padded(mismatch, 8);
    UART::print(" | ");
    print_padded(bad_status, 10);
    UART::print(" | ");
    print_padded(elapsed, 12);
    UART::print(" | ");
    print_padded(throughput, 10);
    UART::print(" | ");
    if (batch_failed) {
        UART::print("BATCH_FAIL |\r\n");
    } else if (failed) {
        UART::print("MISMATCH   |\r\n");
    } else {
        UART::print("PASS       |\r\n");
    }
    UART::print("+-----+--------------------+---------+----------+---------+----------+------------+--------------+------------+------------+\r\n");
}

static bool execute_phase(FloatMega328P_Host& fpu, uint8_t run, bool is_transport) {
    uint32_t offered = 0, returned = 0, correct = 0;
    uint32_t mismatch = 0, bad_status = 0, first_fail = 0;
    bool failed = false, batch_failed = false;
    const uint32_t start = Timer::micros();

    while (offered < TOTAL_OPS) {
        const uint32_t base = offered;

        for (uint8_t i = 0; i < BATCH_SIZE; ++i) {
            const uint32_t k = base + i;
            op[i] = is_transport ? 0x00 : (k & 3);
            memcpy_P(&a[i], &VEC_A[vector_of(k)], 8);
            if (is_transport) {
                b[i] = 0x0000000000000000ULL; // Identity transport check: A + 0.0 == A
            } else {
                memcpy_P(&b[i], &VEC_B[vector_of(k)], 8);
            }
        }
        offered += BATCH_SIZE;

        if (!fpu.execute_batch(a, b, op, r, st, BATCH_SIZE)) {
            batch_failed = true;
            break;
        }

        for (uint8_t i = 0; i < BATCH_SIZE; ++i) {
            const uint32_t k = base + i;
            uint64_t expected;
            if (is_transport) {
                expected = a[i];
            } else {
                memcpy_P(&expected, &EXPECTED[vector_of(k)][k & 3], 8);
            }

            const bool wrong_result = (r[i] != expected);
            const bool wrong_status = (st[i] != 0);
            ++returned;
            if (wrong_result) ++mismatch;
            if (wrong_status) ++bad_status;
            if (!wrong_result && !wrong_status) {
                ++correct;
            } else if (!failed) {
                failed = true;
                first_fail = k;
            }
        }
    }

    const uint32_t elapsed = Timer::elapsed_micros(start, Timer::micros());
    print_table_row(
        run,
        is_transport ? "Transport (A+0.0) " : "Mixed Arithmetic  ",
        offered, returned, correct, mismatch, bad_status, elapsed, failed, batch_failed
    );

    if (failed) {
        UART::print("FIRST_FAIL_INDEX: ");
        UART::print(first_fail);
        UART::print("\r\n");
    }
    if (batch_failed) {
        UART::print("BATCH_FAILED: reset the FPGA before retesting\r\n");
        return false;
    }
    return true;
}

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();
    print_table_header();

    for (uint8_t run = 1; run <= RUNS; ++run) {
#if ENABLE_TRANSPORT_PHASE
        if (!execute_phase(fpu, run, true)) {
            break;
        }
#endif
        if (!execute_phase(fpu, run, false)) {
            break;
        }
    }

    while (1) {
    }
}