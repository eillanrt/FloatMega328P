#include <stdint.h>
#include <string.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#define BENCHMARK_ITERATIONS 100000
#define STRESS_VECTOR_COUNT 8

static void print_duration(const char *label, uint32_t value) {
    UART::print(label);
    UART::print(value);
    UART::print(" us\r\n");
}

static uint64_t double_to_bits(double value) {
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static double bits_to_double(uint64_t bits) {
    double value = 0.0;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static const uint64_t STRESS_A[STRESS_VECTOR_COUNT] = {
    0x4018000000000000ULL,  // 6.0
    0xC029000000000000ULL,  // -12.5
    0x3FF0000000000000ULL,  // 1.0
    0x40C81CD6C8B43958ULL,  // 12345.678
    0x2B2BFF2EE48E0530ULL,  // 1e-100
    0x54B249AD2594C37DULL,  // 1e100
    0x3FD5555555555555ULL,  // 1/3
    0x16687E92154EF7ACULL   // 1e-200
};

static const uint64_t STRESS_B[STRESS_VECTOR_COUNT] = {
    0x4008000000000000ULL,  // 3.0
    0x4004000000000000ULL,  // 2.5
    0x4008000000000000ULL,  // 3.0
    0x3FC0000000000000ULL,  // 0.125
    0x3F847AE147AE147BULL,  // 0.01
    0x3F847AE147AE147BULL,  // 0.01
    0x4000000000000000ULL,  // 2.0
    0x4000000000000000ULL   // 2.0
};

#if ENABLE_PROFILING
struct TimingTotals {
    uint32_t ready_wait_us;
    uint32_t send_us;
    uint32_t compute_wait_us;
    uint32_t receive_us;
};

static void add_timing(
    TimingTotals *total,
    const FloatMega328P_TransactionTiming &timing) {
    total->ready_wait_us += timing.ready_wait_us;
    total->send_us += timing.send_us;
    total->compute_wait_us += timing.compute_wait_us;
    total->receive_us += timing.receive_us;
}

static void print_timing_breakdown(
    const char *operation,
    const TimingTotals &timing,
    uint32_t iterations) {
    UART::print(operation);
    UART::print("_READY_US: ");
    UART::print(timing.ready_wait_us / iterations);
    UART::print(" us\r\n");
    UART::print(operation);
    UART::print("_SEND_US: ");
    UART::print(timing.send_us / iterations);
    UART::print(" us\r\n");
    UART::print(operation);
    UART::print("_WAIT_US: ");
    UART::print(timing.compute_wait_us / iterations);
    UART::print(" us\r\n");
    UART::print(operation);
    UART::print("_RECEIVE_US: ");
    UART::print(timing.receive_us / iterations);
    UART::print(" us\r\n");
}
#endif

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();

    volatile double native_add_result = 0.0;
    volatile double native_sub_result = 0.0;
    volatile double native_mul_result = 0.0;
    volatile double native_div_result = 0.0;
    volatile double native_a = 0.0;
    volatile double native_b = 0.0;
    uint64_t offload_add_result = 0;
    uint64_t offload_sub_result = 0;
    uint64_t offload_mul_result = 0;
    uint64_t offload_div_result = 0;
    uint64_t expected_add[STRESS_VECTOR_COUNT];
    uint64_t expected_sub[STRESS_VECTOR_COUNT];
    uint64_t expected_mul[STRESS_VECTOR_COUNT];
    uint64_t expected_div[STRESS_VECTOR_COUNT];
    uint32_t add_mismatches = 0;
    uint32_t sub_mismatches = 0;
    uint32_t mul_mismatches = 0;
    uint32_t div_mismatches = 0;
#if ENABLE_PROFILING
    TimingTotals add_timing_totals = {0, 0, 0, 0};
    TimingTotals sub_timing_totals = {0, 0, 0, 0};
    TimingTotals mul_timing_totals = {0, 0, 0, 0};
    TimingTotals div_timing_totals = {0, 0, 0, 0};
#endif

    for (uint8_t vector = 0; vector < STRESS_VECTOR_COUNT; ++vector) {
        native_a = bits_to_double(STRESS_A[vector]);
        native_b = bits_to_double(STRESS_B[vector]);
        expected_add[vector] = double_to_bits(native_a + native_b);
        expected_sub[vector] = double_to_bits(native_a - native_b);
        expected_mul[vector] = double_to_bits(native_a * native_b);
        expected_div[vector] = double_to_bits(native_a / native_b);
    }

    UART::print("BENCHMARK_START\r\n");
    UART::print("ITERATIONS: ");
    UART::print((uint32_t)BENCHMARK_ITERATIONS);
    UART::print("\r\nPRECISION: native double / FPGA binary64\r\n");
    UART::print("MODE: single-operation stress\r\n");
    UART::print("OPERAND_VECTORS: ");
    UART::print((uint32_t)STRESS_VECTOR_COUNT);
    UART::print("\r\n");

    const uint32_t native_start = Timer::micros();
    for (uint32_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        const uint8_t vector = index % STRESS_VECTOR_COUNT;
        native_a = bits_to_double(STRESS_A[vector]);
        native_b = bits_to_double(STRESS_B[vector]);
        native_add_result = native_a + native_b;
    }
    const uint32_t native_add_elapsed = Timer::elapsed_micros(native_start, Timer::micros());

    const uint32_t offload_start = Timer::micros();
    for (uint32_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        const uint8_t vector = index % STRESS_VECTOR_COUNT;
        offload_add_result = fpu.add(STRESS_A[vector], STRESS_B[vector]);
        if (offload_add_result != expected_add[vector]) {
            ++add_mismatches;
        }
#if ENABLE_PROFILING
        add_timing(&add_timing_totals, fpu.get_last_timing());
#endif
    }
    const uint32_t offload_add_elapsed = Timer::elapsed_micros(offload_start, Timer::micros());

    const uint32_t native_sub_start = Timer::micros();
    for (uint32_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        const uint8_t vector = index % STRESS_VECTOR_COUNT;
        native_a = bits_to_double(STRESS_A[vector]);
        native_b = bits_to_double(STRESS_B[vector]);
        native_sub_result = native_a - native_b;
    }
    const uint32_t native_sub_elapsed = Timer::elapsed_micros(native_sub_start, Timer::micros());

    const uint32_t offload_sub_start = Timer::micros();
    for (uint32_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        const uint8_t vector = index % STRESS_VECTOR_COUNT;
        offload_sub_result = fpu.sub(STRESS_A[vector], STRESS_B[vector]);
        if (offload_sub_result != expected_sub[vector]) {
            ++sub_mismatches;
        }
#if ENABLE_PROFILING
        add_timing(&sub_timing_totals, fpu.get_last_timing());
#endif
    }
    const uint32_t offload_sub_elapsed = Timer::elapsed_micros(offload_sub_start, Timer::micros());

    const uint32_t native_mul_start = Timer::micros();
    for (uint32_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        const uint8_t vector = index % STRESS_VECTOR_COUNT;
        native_a = bits_to_double(STRESS_A[vector]);
        native_b = bits_to_double(STRESS_B[vector]);
        native_mul_result = native_a * native_b;
    }
    const uint32_t native_mul_elapsed = Timer::elapsed_micros(native_mul_start, Timer::micros());

    const uint32_t offload_mul_start = Timer::micros();
    for (uint32_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        const uint8_t vector = index % STRESS_VECTOR_COUNT;
        offload_mul_result = fpu.mul(STRESS_A[vector], STRESS_B[vector]);
        if (offload_mul_result != expected_mul[vector]) {
            ++mul_mismatches;
        }
#if ENABLE_PROFILING
        add_timing(&mul_timing_totals, fpu.get_last_timing());
#endif
    }
    const uint32_t offload_mul_elapsed = Timer::elapsed_micros(offload_mul_start, Timer::micros());

    const uint32_t native_div_start = Timer::micros();
    for (uint32_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        const uint8_t vector = index % STRESS_VECTOR_COUNT;
        native_a = bits_to_double(STRESS_A[vector]);
        native_b = bits_to_double(STRESS_B[vector]);
        native_div_result = native_a / native_b;
    }
    const uint32_t native_div_elapsed = Timer::elapsed_micros(native_div_start, Timer::micros());

    const uint32_t offload_div_start = Timer::micros();
    for (uint32_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        const uint8_t vector = index % STRESS_VECTOR_COUNT;
        offload_div_result = fpu.div(STRESS_A[vector], STRESS_B[vector]);
        if (offload_div_result != expected_div[vector]) {
            ++div_mismatches;
        }
#if ENABLE_PROFILING
        add_timing(&div_timing_totals, fpu.get_last_timing());
#endif
    }
    const uint32_t offload_div_elapsed = Timer::elapsed_micros(offload_div_start, Timer::micros());

    print_duration("NATIVE_ADD_US: ", native_add_elapsed);
    print_duration("OFFLOAD_ADD_US: ", offload_add_elapsed);
    print_duration("NATIVE_SUB_US: ", native_sub_elapsed);
    print_duration("OFFLOAD_SUB_US: ", offload_sub_elapsed);
    print_duration("NATIVE_MUL_US: ", native_mul_elapsed);
    print_duration("OFFLOAD_MUL_US: ", offload_mul_elapsed);
    print_duration("NATIVE_DIV_US: ", native_div_elapsed);
    print_duration("OFFLOAD_DIV_US: ", offload_div_elapsed);
    UART::print("MISMATCH_ADD: "); UART::print(add_mismatches); UART::print("\r\n");
    UART::print("MISMATCH_SUB: "); UART::print(sub_mismatches); UART::print("\r\n");
    UART::print("MISMATCH_MUL: "); UART::print(mul_mismatches); UART::print("\r\n");
    UART::print("MISMATCH_DIV: "); UART::print(div_mismatches); UART::print("\r\n");
#if ENABLE_PROFILING
    print_timing_breakdown("ADD", add_timing_totals, BENCHMARK_ITERATIONS);
    print_timing_breakdown("SUB", sub_timing_totals, BENCHMARK_ITERATIONS);
    print_timing_breakdown("MUL", mul_timing_totals, BENCHMARK_ITERATIONS);
    print_timing_breakdown("DIV", div_timing_totals, BENCHMARK_ITERATIONS);
#endif
    UART::print("NATIVE_RESULTS: ");
    UART::print("0x");
    fpu.print_hex64(double_to_bits(native_add_result));
    UART::print(", 0x");
    fpu.print_hex64(double_to_bits(native_sub_result));
    UART::print(", 0x");
    fpu.print_hex64(double_to_bits(native_mul_result));
    UART::print(", 0x");
    fpu.print_hex64(double_to_bits(native_div_result));
    UART::print("\r\nOFFLOAD_RESULTS: 0x");
    fpu.print_hex64(offload_add_result);
    UART::print(", 0x");
    fpu.print_hex64(offload_sub_result);
    UART::print(", 0x");
    fpu.print_hex64(offload_mul_result);
    UART::print(", 0x");
    fpu.print_hex64(offload_div_result);
    UART::print("\r\nBENCHMARK_END\r\n");

    while (1) {
    }
}
