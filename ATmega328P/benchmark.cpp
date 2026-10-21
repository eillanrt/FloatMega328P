#include <stdint.h>
#include <string.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#define BENCHMARK_ITERATIONS 100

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

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();

    volatile double native_a = 6.0;
    volatile double native_b = 3.0;
    volatile double native_add_result = 0.0;
    volatile double native_sub_result = 0.0;
    volatile double native_mul_result = 0.0;
    volatile double native_div_result = 0.0;
    const uint64_t offload_a = 0x4018000000000000ULL;
    const uint64_t offload_b = 0x4008000000000000ULL;
    uint64_t offload_add_result = 0;
    uint64_t offload_sub_result = 0;
    uint64_t offload_mul_result = 0;
    uint64_t offload_div_result = 0;
    TimingTotals add_timing_totals = {0, 0, 0, 0};
    TimingTotals sub_timing_totals = {0, 0, 0, 0};
    TimingTotals mul_timing_totals = {0, 0, 0, 0};
    TimingTotals div_timing_totals = {0, 0, 0, 0};

    fpu.add(offload_a, offload_b);
    fpu.sub(offload_a, offload_b);
    fpu.mul(offload_a, offload_b);
    fpu.div(offload_a, offload_b);

    UART::print("BENCHMARK_START\r\n");
    UART::print("ITERATIONS: ");
    UART::print((uint32_t)BENCHMARK_ITERATIONS);
    UART::print("\r\nPRECISION: native double / FPGA binary64\r\n");

    const uint32_t native_start = Timer::micros();
    for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        native_add_result = native_a + native_b;
    }
    const uint32_t native_add_elapsed = Timer::micros() - native_start;

    const uint32_t offload_start = Timer::micros();
    for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        offload_add_result = fpu.add(offload_a, offload_b);
        add_timing(&add_timing_totals, fpu.get_last_timing());
    }
    const uint32_t offload_add_elapsed = Timer::micros() - offload_start;

    const uint32_t native_sub_start = Timer::micros();
    for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        native_sub_result = native_a - native_b;
    }
    const uint32_t native_sub_elapsed = Timer::micros() - native_sub_start;

    const uint32_t offload_sub_start = Timer::micros();
    for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        offload_sub_result = fpu.sub(offload_a, offload_b);
        add_timing(&sub_timing_totals, fpu.get_last_timing());
    }
    const uint32_t offload_sub_elapsed = Timer::micros() - offload_sub_start;

    const uint32_t native_mul_start = Timer::micros();
    for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        native_mul_result = native_a * native_b;
    }
    const uint32_t native_mul_elapsed = Timer::micros() - native_mul_start;

    const uint32_t offload_mul_start = Timer::micros();
    for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        offload_mul_result = fpu.mul(offload_a, offload_b);
        add_timing(&mul_timing_totals, fpu.get_last_timing());
    }
    const uint32_t offload_mul_elapsed = Timer::micros() - offload_mul_start;

    const uint32_t native_div_start = Timer::micros();
    for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        native_div_result = native_a / native_b;
    }
    const uint32_t native_div_elapsed = Timer::micros() - native_div_start;

    const uint32_t offload_div_start = Timer::micros();
    for (uint16_t index = 0; index < BENCHMARK_ITERATIONS; ++index) {
        offload_div_result = fpu.div(offload_a, offload_b);
        add_timing(&div_timing_totals, fpu.get_last_timing());
    }
    const uint32_t offload_div_elapsed = Timer::micros() - offload_div_start;

    print_duration("NATIVE_ADD_US: ", native_add_elapsed);
    print_duration("OFFLOAD_ADD_US: ", offload_add_elapsed);
    print_duration("NATIVE_SUB_US: ", native_sub_elapsed);
    print_duration("OFFLOAD_SUB_US: ", offload_sub_elapsed);
    print_duration("NATIVE_MUL_US: ", native_mul_elapsed);
    print_duration("OFFLOAD_MUL_US: ", offload_mul_elapsed);
    print_duration("NATIVE_DIV_US: ", native_div_elapsed);
    print_duration("OFFLOAD_DIV_US: ", offload_div_elapsed);
    print_timing_breakdown("ADD", add_timing_totals, BENCHMARK_ITERATIONS);
    print_timing_breakdown("SUB", sub_timing_totals, BENCHMARK_ITERATIONS);
    print_timing_breakdown("MUL", mul_timing_totals, BENCHMARK_ITERATIONS);
    print_timing_breakdown("DIV", div_timing_totals, BENCHMARK_ITERATIONS);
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
