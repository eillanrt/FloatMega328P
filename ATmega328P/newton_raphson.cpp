#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

static const uint8_t ITERATIONS = 6;
static const uint64_t TARGET_BITS = 0x4000000000000000ULL; // 2.0
static const uint64_t HALF_BITS = 0x3FE0000000000000ULL;   // 0.5
static const uint64_t ONE_BITS = 0x3FF0000000000000ULL;    // 1.0
static const uint64_t INITIAL_BITS = 0x3FF0000000000000ULL; // 1.0

static uint64_t double_to_bits(double value) {
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static void print_bits(const char *label, uint64_t bits) {
    UART::print(label);
    UART::print("0x");
    FloatMega328P_Host::print_hex64(bits);
    UART::print("\r\n");
}

static void print_iteration(const char *label, uint8_t iteration, uint64_t bits) {
    UART::print(label);
    UART::print((uint32_t)iteration);
    UART::print(": 0x");
    FloatMega328P_Host::print_hex64(bits);
    UART::print("\r\n");
}

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();
    _delay_ms(8000);

    UART::print("NEWTON_RAPHSON_START\r\n");
    UART::print("METHOD: x_next = (0.5 * x) + (1 / x) for sqrt(2)\r\n");
    UART::print("TARGET_BITS: 0x4000000000000000\r\n");
    UART::print("ITERATIONS: 6\r\n");
    UART::print("NATIVE_ITER_0: 0x3FF0000000000000\r\n");
    UART::print("OFFLOAD_ITER_0: 0x3FF0000000000000\r\n");

    double native_x = 1.0;
    uint64_t offload_x = INITIAL_BITS;
    const uint32_t native_start = Timer::micros();
    for (uint8_t iteration = 1; iteration <= ITERATIONS; ++iteration) {
        native_x = (0.5 * native_x) + (1.0 / native_x);
    }
    const uint32_t native_us = Timer::elapsed_micros(native_start, Timer::micros());

    const uint32_t offload_start = Timer::micros();
    for (uint8_t iteration = 1; iteration <= ITERATIONS; ++iteration) {
        const uint64_t operands_a[2] = {HALF_BITS, ONE_BITS};
        const uint64_t operands_b[2] = {offload_x, offload_x};
        const uint8_t operations[2] = {2, 3};
        uint64_t results[2] = {0, 0};
        uint8_t statuses[2] = {0, 0};
        if (!fpu.execute_batch(
                operands_a, operands_b, operations, results, statuses, 2)) {
            UART::print("FPGA_STATUS_ERROR: ");
            UART::print((uint32_t)fpu.get_status());
            UART::print("\r\n");
        } else {
            offload_x = fpu.add(results[0], results[1]);
            if (fpu.get_status() != 0 || statuses[0] != 0 || statuses[1] != 0) {
                UART::print("FPGA_STATUS_ERROR: ");
                UART::print((uint32_t)fpu.get_status());
                UART::print("\r\n");
            }
        }
        print_iteration("OFFLOAD_ITER_", iteration, offload_x);
    }
    const uint32_t offload_us = Timer::elapsed_micros(offload_start, Timer::micros());

    for (uint8_t iteration = 1; iteration <= ITERATIONS; ++iteration) {
        double value = 1.0;
        for (uint8_t step = 0; step < iteration; ++step) {
            value = (0.5 * value) + (1.0 / value);
        }
        print_iteration("NATIVE_ITER_", iteration, double_to_bits(value));
    }

    print_bits("NATIVE_FINAL: ", double_to_bits(native_x));
    print_bits("OFFLOAD_FINAL: ", offload_x);
    UART::print("NATIVE_US: ");
    UART::print(native_us);
    UART::print("\r\nOFFLOAD_US: ");
    UART::print(offload_us);
    UART::print("\r\nNEWTON_RAPHSON_END\r\n");

    while (1) {
    }
}
