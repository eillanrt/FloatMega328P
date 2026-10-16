// Simple FloatMega328P host-library example.
//
// This program shows the intended application flow:
//   1. Create the host object.
//   2. Initialize the hardware.
//   3. Use add(), sub(), mul(), or div().
//   4. Check the status.
//   5. Print the result when debugging.

#include <stdint.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/UART/UART.hpp"

int main(void) {
    // The host object communicates with the FloatMega328P FPGA.
    FloatMega328P_Host fpu;
    fpu.init();

    // Values are passed as IEEE-754 binary64 bit patterns.
    // 2.0 = 0x4000000000000000
    // 3.0 = 0x4008000000000000
    const uint64_t two = 0x4000000000000000ULL;
    const uint64_t three = 0x4008000000000000ULL;

    // Use the named arithmetic functions in normal application code.
    // The result should be 5.0: 0x4014000000000000.
    const uint64_t result = fpu.add(two, three);

    UART::print("2.0 + 3.0 = 0x");
    fpu.print_hex64(result);
    UART::print("\r\n");

    // This prints the sign, exponent, and mantissa fields.
    fpu.print_fp64_breakdown(result);

    // Always inspect the status when the result must be trusted.
    fpu.print_status_byte();
    if (fpu.is_underflowed() ||
        fpu.is_overflowed() ||
        fpu.is_unsupported_operand() ||
        fpu.is_division_by_zero() ||
        fpu.get_status() == 0xFF) {
        UART::print("The operation reported an error.\r\n");
    }

    // Keep the application running after the one-time example.
    while (1) {
    }
}
