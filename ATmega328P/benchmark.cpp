#include <stdint.h>
#include <string.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#define BENCHMARK_ITERATIONS 100
#define MEASUREMENT_ROUNDS 5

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

static uint32_t median5(uint32_t values[MEASUREMENT_ROUNDS]) {
    for (uint8_t i = 1; i < MEASUREMENT_ROUNDS; ++i) {
        uint32_t value = values[i];
        uint8_t j = i;
        while (j > 0 && values[j - 1] > value) {
            values[j] = values[j - 1];
            --j;
        }
        values[j] = value;
    }
    return values[MEASUREMENT_ROUNDS / 2];
}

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
    volatile double native_a = 6.0;
    volatile double native_b = 3.0;
    const uint64_t offload_a = 0x4018000000000000ULL;
    const uint64_t offload_b = 0x4008000000000000ULL;
    uint64_t offload_add_result = 0;
    uint64_t offload_sub_result = 0;
    uint64_t offload_mul_result = 0;
    uint64_t offload_div_result = 0;
    uint32_t native_add_samples[MEASUREMENT_ROUNDS];
    uint32_t offload_add_samples[MEASUREMENT_ROUNDS];
    uint32_t native_sub_samples[MEASUREMENT_ROUNDS];
    uint32_t offload_sub_samples[MEASUREMENT_ROUNDS];
    uint32_t native_mul_samples[MEASUREMENT_ROUNDS];
    uint32_t offload_mul_samples[MEASUREMENT_ROUNDS];
    uint32_t native_div_samples[MEASUREMENT_ROUNDS];
    uint32_t offload_div_samples[MEASUREMENT_ROUNDS];
#if ENABLE_PROFILING
    TimingTotals add_timing_totals = {0, 0, 0, 0};
    TimingTotals sub_timing_totals = {0, 0, 0, 0};
    TimingTotals mul_timing_totals = {0, 0, 0, 0};
    TimingTotals div_timing_totals = {0, 0, 0, 0};
#endif

    UART::print("BENCHMARK_START\r\n");
    UART::print("ITERATIONS: ");
    UART::print((uint32_t)BENCHMARK_ITERATIONS);
    UART::print("\r\nPRECISION: native double / FPGA binary64\r\n");
    UART::print("MEASUREMENT_ROUNDS: ");
    UART::print((uint32_t)MEASUREMENT_ROUNDS);
    UART::print("\r\n");

    native_add_result = native_a + native_b;
    offload_add_result = fpu.add(offload_a, offload_b);
    for (uint8_t round = 0; round < MEASUREMENT_ROUNDS; ++round) {
        const uint32_t native_start = Timer::micros();
        for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
            native_add_result = native_a + native_b;
        }
        native_add_samples[round] = Timer::micros() - native_start;

        const uint32_t offload_start = Timer::micros();
        for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
            offload_add_result = fpu.add(offload_a, offload_b);
#if ENABLE_PROFILING
            add_timing(&add_timing_totals, fpu.get_last_timing());
#endif
        }
        offload_add_samples[round] = Timer::micros() - offload_start;
    }
    native_sub_result = native_a - native_b;
    offload_sub_result = fpu.sub(offload_a, offload_b);
    for (uint8_t round = 0; round < MEASUREMENT_ROUNDS; ++round) {
        const uint32_t native_start = Timer::micros();
        for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
            native_sub_result = native_a - native_b;
        }
        native_sub_samples[round] = Timer::micros() - native_start;

        const uint32_t offload_start = Timer::micros();
        for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
            offload_sub_result = fpu.sub(offload_a, offload_b);
#if ENABLE_PROFILING
            add_timing(&sub_timing_totals, fpu.get_last_timing());
#endif
        }
        offload_sub_samples[round] = Timer::micros() - offload_start;
    }
    native_mul_result = native_a * native_b;
    offload_mul_result = fpu.mul(offload_a, offload_b);
    for (uint8_t round = 0; round < MEASUREMENT_ROUNDS; ++round) {
        const uint32_t native_start = Timer::micros();
        for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
            native_mul_result = native_a * native_b;
        }
        native_mul_samples[round] = Timer::micros() - native_start;

        const uint32_t offload_start = Timer::micros();
        for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
            offload_mul_result = fpu.mul(offload_a, offload_b);
#if ENABLE_PROFILING
            add_timing(&mul_timing_totals, fpu.get_last_timing());
#endif
        }
        offload_mul_samples[round] = Timer::micros() - offload_start;
    }
    native_div_result = native_a / native_b;
    offload_div_result = fpu.div(offload_a, offload_b);
    for (uint8_t round = 0; round < MEASUREMENT_ROUNDS; ++round) {
        const uint32_t native_start = Timer::micros();
        for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
            native_div_result = native_a / native_b;
        }
        native_div_samples[round] = Timer::micros() - native_start;

        const uint32_t offload_start = Timer::micros();
        for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
            offload_div_result = fpu.div(offload_a, offload_b);
#if ENABLE_PROFILING
            add_timing(&div_timing_totals, fpu.get_last_timing());
#endif
        }
        offload_div_samples[round] = Timer::micros() - offload_start;
    }

    print_duration("NATIVE_ADD_US: ", median5(native_add_samples));
    print_duration("OFFLOAD_ADD_US: ", median5(offload_add_samples));
    print_duration("NATIVE_SUB_US: ", median5(native_sub_samples));
    print_duration("OFFLOAD_SUB_US: ", median5(offload_sub_samples));
    print_duration("NATIVE_MUL_US: ", median5(native_mul_samples));
    print_duration("OFFLOAD_MUL_US: ", median5(offload_mul_samples));
    print_duration("NATIVE_DIV_US: ", median5(native_div_samples));
    print_duration("OFFLOAD_DIV_US: ", median5(offload_div_samples));
#if ENABLE_PROFILING
    print_timing_breakdown(
        "ADD", add_timing_totals, BENCHMARK_ITERATIONS * MEASUREMENT_ROUNDS);
    print_timing_breakdown(
        "SUB", sub_timing_totals, BENCHMARK_ITERATIONS * MEASUREMENT_ROUNDS);
    print_timing_breakdown(
        "MUL", mul_timing_totals, BENCHMARK_ITERATIONS * MEASUREMENT_ROUNDS);
    print_timing_breakdown(
        "DIV", div_timing_totals, BENCHMARK_ITERATIONS * MEASUREMENT_ROUNDS);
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
