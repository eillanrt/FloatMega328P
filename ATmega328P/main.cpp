#include <avr/io.h>
#include <util/delay.h>
#include "FloatMega328P/FloatMega328P.hpp"

int main(void) {
    FloatMega328P fpu;
    fpu.init();

    _delay_ms(250);

    // Simple transaction: send two 64-bit floating-point operands,
    // wait for the FPGA result, and print its IEEE-754 breakdown.
    const uint64_t opA = 0x3FF0000000000000ULL; // 1.0
    const uint64_t opB = 0x4000000000000000ULL; // 2.0

    while (1) {
        uint64_t result = fpu.execute(opA, opB, FPU_OP_CODE::ADD);
        fpu.print_fp64_breakdown(result);
        _delay_ms(500);
    }

    return 0;
}