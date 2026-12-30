// la_test_main.cpp - FloatMega328P Signal Tap
// Single multiplication test
//
// Test: 2.5 x 2.0 = 5.0
// SPI clock: -DFLOATMEGA328P_SPI_KHZ=8000

#include <avr/io.h>
#include <util/delay.h>

#include "SPI/SPI.hpp"
#include "UART/UART.hpp"
#include "FloatMega328P_Host.hpp"

// ---------------- Test operands ----------------

static const uint64_t OPERAND_A = 0x4004000000000000ULL; // 2.5
static const uint64_t OPERAND_B = 0x4000000000000000ULL; // 2.0
static const uint64_t EXPECTED  = 0x4014000000000000ULL; // 5.0

// ---------------- MUL test ----------------

static void run_test(FloatMega328P_Host& fpu) {

    UART::print("\r\n=== MUL 2.5 x 2.0 = 5.0 ===\r\n");

    // Execute multiplication exactly once
    uint64_t r = fpu.mul(OPERAND_A, OPERAND_B);

    // Print expected result
    UART::print("Expected MISO:   00 ");

    for (int8_t k = 7; k >= 0; --k) {
        fpu.print_hex8((uint8_t)(EXPECTED >> (k * 8)));
        UART::send_byte(' ');
    }

    UART::print("(status 00000000)\r\n");

    // Print actual result
    UART::print("Got result:      ");
    fpu.print_hex64(r);
    UART::print("\r\n");

    // Print actual status byte
    fpu.print_status_byte();

    // Verify result payload
    UART::print(
        r == EXPECTED
            ? "Result: PASS\r\n"
            : "Result: FAIL\r\n"
    );
}

// ---------------- Main ----------------

int main() {
    FloatMega328P_Host fpu;

    // Initialize SPI, UART, timer, and GPIO
    fpu.init();

    UART::print("\r\nFloatMega328P Signal Tap MUL-only test\r\n");

    // Allow time before executing the test
    _delay_ms(2000);

    // Run multiplication ONLY ONCE
    run_test(fpu);

    UART::print("\r\nTest completed. MCU idle.\r\n");

    // Remain idle indefinitely
    for (;;) {}
}