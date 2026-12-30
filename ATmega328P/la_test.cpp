// la_test_main.cpp - FloatMega328P logic analyzer test (uses your FloatMega328P_Host library)
//
// Runs 5 known operations, one every 2 seconds, forever.
// Analyzer: trigger on CS falling edge, capture one test at a time.
// UART prints expected vs got so you can fill the sheet.
//
// Use it in place of your normal main for the test, then switch back.
// SPI clock: set FLOATMEGA328P_SPI_KHZ in your build flags (e.g. -DFLOATMEGA328P_SPI_KHZ=1000),
// because floatmega328p.cpp reads it when it is compiled.

#include <avr/io.h>
#include <util/delay.h>

#include "UART/UART.hpp"
#include "FloatMega328P_Host.hpp"

struct TestCase {
    const char* name;
    uint8_t     op;          // 0 ADD, 1 SUB, 2 MUL, 3 DIV
    uint64_t    a;
    uint64_t    b;
    uint64_t    expect;      // expected result bits
    const char* expStatus;   // expected status byte, in binary like print_status_byte()
};

static const TestCase tests[] = {
    { "ADD 1.0 + 2.0 = 3.0",        0, 0x3FF0000000000000ULL, 0x4000000000000000ULL, 0x4008000000000000ULL, "00000000" },
    { "SUB 5.0 - 3.0 = 2.0",        1, 0x4014000000000000ULL, 0x4008000000000000ULL, 0x4000000000000000ULL, "00000000" },
    { "MUL 1.5 x 2.0 = 3.0",        2, 0x3FF8000000000000ULL, 0x4000000000000000ULL, 0x4008000000000000ULL, "00000000" },
    { "DIV 6.0 / 3.0 = 2.0",        3, 0x4018000000000000ULL, 0x4008000000000000ULL, 0x4000000000000000ULL, "00000000" },
    { "DIV 1.0 / 0.0 -> flag 0x0C", 3, 0x3FF0000000000000ULL, 0x0000000000000000ULL, 0x0000000000000000ULL, "00001100" },
};
static const uint8_t NUM_TESTS = sizeof(tests) / sizeof(tests[0]);

int main() {
    FloatMega328P_Host fpu;
    fpu.init();

    UART::print("\r\nFloatMega328P logic analyzer test\r\n");
    UART::print("One test every 2 s. Trigger the analyzer on CS falling.\r\n");

    for (;;) {
        for (uint8_t i = 0; i < NUM_TESTS; ++i) {
            const TestCase& t = tests[i];
            uint64_t r = 0;

            switch (t.op) {
                case 0: r = fpu.add(t.a, t.b); break;
                case 1: r = fpu.sub(t.a, t.b); break;
                case 2: r = fpu.mul(t.a, t.b); break;
                default: r = fpu.div(t.a, t.b); break;
            }

            UART::print("\r\n=== Test ");
            UART::print((uint32_t)(i + 1));
            UART::print(": ");
            UART::print(t.name);
            UART::print("\r\n");

            UART::print("Expected MISO:   00 ");      // status byte first, then 8 result bytes
            for (int8_t k = 7; k >= 0; --k) {
                fpu.print_hex8((uint8_t)(t.expect >> (k * 8)));
                UART::send_byte(' ');
            }
            UART::print("(status ");
            UART::print(t.expStatus);
            UART::print(")\r\n");

            UART::print("Got result:      ");
            fpu.print_hex64(r);
            UART::print("\r\n");
            fpu.print_status_byte();                   // prints "Status: xxxxxxxx" (11111111 = timeout)

            UART::print(r == t.expect ? "Result: PASS\r\n" : "Result: FAIL\r\n");

            _delay_ms(2000);
        }
    }
}