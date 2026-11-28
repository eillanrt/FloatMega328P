#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#define MAX_BATCH 46
#define BENCHMARK_ITERATIONS 230
#define MEASUREMENT_ROUNDS 5

static uint64_t a_arr[MAX_BATCH];
static uint64_t b_arr[MAX_BATCH];
static uint64_t r_arr[MAX_BATCH];
static uint8_t op_arr[MAX_BATCH];
static uint8_t st_arr[MAX_BATCH];

static uint32_t native_samples[4][MEASUREMENT_ROUNDS];
static uint32_t seq_samples[4][MEASUREMENT_ROUNDS];
static uint32_t batch_samples[4][MEASUREMENT_ROUNDS];

static uint64_t double_to_bits(double value) {
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static uint32_t median5(uint32_t values[MEASUREMENT_ROUNDS]) {
    for (uint8_t i = 1; i < MEASUREMENT_ROUNDS; ++i) {
        uint32_t key = values[i];
        int8_t j = i - 1;
        while (j >= 0 && values[j] > key) {
            values[j + 1] = values[j];
            --j;
        }
        values[j + 1] = key;
    }
    return values[MEASUREMENT_ROUNDS / 2];
}

int main(void) {
    _delay_ms(8000);
    
    FloatMega328P_Host fpu;
    fpu.init();

    double native_result[4] = {0};
    uint64_t seq_result[4] = {0};
    uint64_t batch_result[4] = {0};

    // Keep the operands in registers where possible. The loop below has a
    // loop-carried dependency so every floating-point operation is required.
    double native_a = 6.0;
    volatile double native_b = 3.0;

    const uint64_t offload_a = 0x4018000000000000ULL;
    const uint64_t offload_b = 0x4008000000000000ULL;

    UART::print("BENCHMARK_START\r\n");
    UART::print("ITERATIONS: ");
    UART::print((uint32_t)BENCHMARK_ITERATIONS);
    UART::print("\r\nPRECISION: native double / FPGA binary64\r\n");
    UART::print("MEASUREMENT_ROUNDS: ");
    UART::print((uint32_t)MEASUREMENT_ROUNDS);
    UART::print("\r\n");

    for (uint8_t i = 0; i < MAX_BATCH; ++i) {
        a_arr[i] = offload_a;
        b_arr[i] = offload_b;
    }

    for (uint8_t op = 0; op < 4; ++op) {
        for (uint8_t i = 0; i < MAX_BATCH; ++i) op_arr[i] = op;

        // 1. Native AVR execution
        for (uint8_t round = 0; round < MEASUREMENT_ROUNDS; ++round) {
            const uint32_t start = Timer::micros();
            double native_accumulator = native_a;
            if (op == 0) {
                for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) native_accumulator = native_accumulator + native_b;
            } else if (op == 1) {
                for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) native_accumulator = native_accumulator - native_b;
            } else if (op == 2) {
                for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) native_accumulator = native_accumulator * native_b;
            } else if (op == 3) {
                for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) native_accumulator = native_accumulator / native_b;
            }
            // Make the final accumulator an observable output of the timed
            // region; otherwise the compiler could discard the dependency
            // chain because only the final accuracy result is printed.
            asm volatile("" : "+r"(native_accumulator));
            native_samples[op][round] = Timer::elapsed_micros(start, Timer::micros());
        }

        // Keep the accuracy comparison independent from the dependency-chain
        // workload used to measure native arithmetic.
        if (op == 0) native_result[0] = native_a + native_b;
        else if (op == 1) native_result[1] = native_a - native_b;
        else if (op == 2) native_result[2] = native_a * native_b;
        else native_result[3] = native_a / native_b;

        // 2. Sequential FPGA execution
        for (uint8_t round = 0; round < MEASUREMENT_ROUNDS; ++round) {
            const uint32_t start = Timer::micros();
            if (op == 0) {
                for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) seq_result[0] = fpu.add(offload_a, offload_b);
            } else if (op == 1) {
                for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) seq_result[1] = fpu.sub(offload_a, offload_b);
            } else if (op == 2) {
                for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) seq_result[2] = fpu.mul(offload_a, offload_b);
            } else if (op == 3) {
                for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) seq_result[3] = fpu.div(offload_a, offload_b);
            }
            seq_samples[op][round] = Timer::elapsed_micros(start, Timer::micros());
        }

        // 3. Batched FPGA execution
        for (uint8_t round = 0; round < MEASUREMENT_ROUNDS; ++round) {
            const uint32_t start = Timer::micros();
            for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; index += MAX_BATCH) {
                fpu.execute_batch(a_arr, b_arr, op_arr, r_arr, st_arr, MAX_BATCH);
                batch_result[op] = r_arr[0];
            }
            batch_samples[op][round] = Timer::elapsed_micros(start, Timer::micros());
        }
    }

    const char* op_names[] = {"ADD", "SUB", "MUL", "DIV"};
    for (uint8_t op = 0; op < 4; ++op) {
        UART::print("NATIVE_"); UART::print(op_names[op]); UART::print("_US: ");
        UART::print(median5(native_samples[op])); UART::print(" us\r\n");

        UART::print("SEQUENTIAL_"); UART::print(op_names[op]); UART::print("_US: ");
        UART::print(median5(seq_samples[op])); UART::print(" us\r\n");

        UART::print("BATCH_"); UART::print(op_names[op]); UART::print("_US: ");
        UART::print(median5(batch_samples[op])); UART::print(" us\r\n");
    }

    UART::print("NATIVE_RESULTS: ");
    for (uint8_t op = 0; op < 4; ++op) {
        UART::print("0x"); fpu.print_hex64(double_to_bits(native_result[op]));
        if (op < 3) UART::print(", ");
    }
    UART::print("\r\nSEQUENTIAL_RESULTS: ");
    for (uint8_t op = 0; op < 4; ++op) {
        UART::print("0x"); fpu.print_hex64(seq_result[op]);
        if (op < 3) UART::print(", ");
    }
    UART::print("\r\nBATCH_RESULTS: ");
    for (uint8_t op = 0; op < 4; ++op) {
        UART::print("0x"); fpu.print_hex64(batch_result[op]);
        if (op < 3) UART::print(", ");
    }
    UART::print("\r\nBENCHMARK_END\r\n");

    while (1) {}
}