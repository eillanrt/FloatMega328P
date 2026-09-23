#include <avr/io.h>
#include <util/delay.h>
#include "lib/FloatMega328P_Host.hpp"

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();

    _delay_ms(250);

    // Simple transaction: send two 64-bit floating-point operands,
    // wait for the FPGA result, and print its IEEE-754 breakdown.
    const uint64_t opA = 0x3FF0000000000000ULL; // 1.0
    const uint64_t opB = 0x0000000000000000ULL; // 2.0
    uint8_t status = 0;

    while (1) {
        uint64_t result = fpu.div(opA, opB); // 2 SPI txn
        
        if (fpu.is_division_by_zero()){
            UART::print("Division by zero error.\r\n");
        }

        fpu.div(0x3FF0000000000000ULL, 0x0400000000000000ULL); // 1.0 / 2.0
       
        fpu.is_division_by_zero();

        status = fpu.get_status();
        
        _delay_ms(500);
    }

    return 0;
}