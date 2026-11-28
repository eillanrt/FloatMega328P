// Simple FloatMega328P host-library example.
//
// This program shows the intended application flow:
//   1. Create the host object.
//   2. Initialize the hardware.
//   3. Use add(), sub(), mul(), or div().
//   4. Check the status.
//   5. Print the result when debugging.

#include <stdint.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/UART/UART.hpp"

int main(void) {
    // The host object communicates with the FloatMega328P FPGA.
    FloatMega328P_Host fpu;
    fpu.init();

    if (sizeof(double) != 8) {
        UART::print("ERROR: This example requires 64-bit double precision.\r\n");
        while (1) {
        }
    }

    // Values are passed as IEEE-754 binary64 bit patterns.
    // 2.0 = 0x4000000000000000
    // 3.0 = 0x4008000000000000
    const uint64_t two = 0x4000000000000000ULL;
    const uint64_t three = 0x4008000000000000ULL;

    // Repeat all four operations so a logic analyzer can compare command
    // opcodes, operand frames, and response timing.
    const uint8_t capture_count = 4;
    uint64_t results[4] = {0, 0, 0, 0};
    uint8_t statuses[4] = {0, 0, 0, 0};
    for (uint8_t capture = 0; capture < capture_count; ++capture) {
        results[0] = fpu.add(two, three);
        statuses[0] = fpu.get_status();
        results[1] = fpu.sub(two, three);
        statuses[1] = fpu.get_status();
        results[2] = fpu.mul(two, three);
        statuses[2] = fpu.get_status();
        results[3] = fpu.div(two, three);
        statuses[3] = fpu.get_status();
        _delay_ms(10);
    }

    UART::print("LOGIC_ANALYZER_TRACE\r\n");
    UART::print("OPERATIONS: ADD, SUB, MUL, DIV\r\n");
    UART::print("OPERANDS: 2.0 and 3.0\r\n");
    UART::print("OPERATION_SETS: ");
    UART::print((uint32_t)capture_count);
    UART::print("\r\n");
    for (uint8_t operation = 0; operation < 4; ++operation) {
        UART::print(operation == 0 ? "ADD: 0x" :
                    operation == 1 ? "SUB: 0x" :
                    operation == 2 ? "MUL: 0x" : "DIV: 0x");
        fpu.print_hex64(results[operation]);
        UART::print(" STATUS: ");
        UART::print((uint32_t)statuses[operation]);
        UART::print("\r\n");
    }

    // Keep the application running after the one-time example.
    while (1) {
    }
}
