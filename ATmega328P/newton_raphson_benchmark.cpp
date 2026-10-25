#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

static const uint8_t VALUE_COUNT = 4;
static const uint8_t ITERATIONS = 6;
static const uint64_t HALF_BITS = 0x3FE0000000000000ULL;
static const uint64_t ONE_BITS = 0x3FF0000000000000ULL;
static const uint64_t INITIAL_BITS = 0x3FF0000000000000ULL;
static const uint64_t TARGETS[VALUE_COUNT] = {
    0x3FF0000000000000ULL, // 2 / 2
    0x3FF8000000000000ULL, // 3 / 2
    0x4004000000000000ULL, // 5 / 2
    0x4014000000000000ULL  // 10 / 2
};

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();
    _delay_ms(8000);

    double native[VALUE_COUNT] = {1.0, 1.0, 1.0, 1.0};
    uint64_t offload[VALUE_COUNT] = {
        INITIAL_BITS, INITIAL_BITS, INITIAL_BITS, INITIAL_BITS};
    uint64_t native_bits[VALUE_COUNT];
    bool benchmark_failed = false;
    const uint32_t native_start = Timer::micros();
    for (uint8_t iteration = 0; iteration < ITERATIONS; ++iteration) {
        for (uint8_t value = 0; value < VALUE_COUNT; ++value) {
            const double target_half = value == 0 ? 1.0 :
                value == 1 ? 1.5 : value == 2 ? 2.5 : 5.0;
            native[value] = (0.5 * native[value]) +
                (target_half / native[value]);
        }
    }
    const uint32_t native_us = Timer::micros() - native_start;

    const uint32_t offload_start = Timer::micros();
    for (uint8_t iteration = 0; iteration < ITERATIONS; ++iteration) {
        uint64_t operands_a[VALUE_COUNT * 2];
        uint64_t operands_b[VALUE_COUNT * 2];
        uint8_t operations[VALUE_COUNT * 2];
        uint64_t results[VALUE_COUNT * 2];
        uint8_t statuses[VALUE_COUNT * 2];
        for (uint8_t value = 0; value < VALUE_COUNT; ++value) {
            const uint8_t index = value * 2;
            operands_a[index] = HALF_BITS;
            operands_b[index] = offload[value];
            operations[index] = 2;
            operands_a[index + 1] = TARGETS[value];
            operands_b[index + 1] = offload[value];
            operations[index + 1] = 3;
        }
        if (!fpu.execute_batch(
                operands_a, operands_b, operations, results, statuses,
                VALUE_COUNT * 2)) {
            UART::print("BENCHMARK_STATUS_ERROR\r\n");
            benchmark_failed = true;
            break;
        }
        for (uint8_t value = 0; value < VALUE_COUNT; ++value) {
            const uint8_t index = value * 2;
            if (statuses[index] != 0 || statuses[index + 1] != 0) {
                benchmark_failed = true;
            }
            offload[value] = fpu.add(results[index], results[index + 1]);
            if (fpu.get_status() != 0) {
                benchmark_failed = true;
            }
        }
    }
    const uint32_t offload_us = Timer::micros() - offload_start;

    UART::print("NEWTON_RAPHSON_BENCHMARK_START\r\n");
    if (benchmark_failed) {
        UART::print("BENCHMARK_STATUS_ERROR\r\n");
    }
    UART::print("VALUES: 4\r\nITERATIONS: 6\r\nBATCH_OPERATIONS_PER_ITERATION: 8\r\n");
    UART::print("NATIVE_US: ");
    UART::print(native_us);
    UART::print("\r\nOFFLOAD_US: ");
    UART::print(offload_us);
    UART::print("\r\nNATIVE_RESULTS:");
    for (uint8_t value = 0; value < VALUE_COUNT; ++value) {
        memcpy(&native_bits[value], &native[value], sizeof(uint64_t));
        FloatMega328P_Host::print_hex64(native_bits[value]);
        UART::print(value + 1 == VALUE_COUNT ? "\r\n" : ",");
    }
    UART::print("OFFLOAD_RESULTS:");
    for (uint8_t value = 0; value < VALUE_COUNT; ++value) {
        FloatMega328P_Host::print_hex64(offload[value]);
        UART::print(value + 1 == VALUE_COUNT ? "\r\n" : ",");
    }
    UART::print("NEWTON_RAPHSON_BENCHMARK_END\r\n");

    while (1) {
    }
}
