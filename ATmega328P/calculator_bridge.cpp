// UART bridge for the FloatMega328P calculator demonstration.
//
// The PC sends one binary command at a time:
//   [opcode: 1 byte][operand A: 8 bytes][operand B: 8 bytes]
//
// The bridge forwards the operation to the FPGA through the host library and
// returns:
//   [result: 8 bytes][status: 1 byte]

#include <stdint.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/UART/UART.hpp"

static uint64_t receive_uint64() {
    uint64_t value = 0;

    for (uint8_t index = 0; index < 8; ++index) {
        value = (value << 8) | UART::receive_byte();
    }

    return value;
}

static void send_uint64(uint64_t value) {
    for (int8_t index = 7; index >= 0; --index) {
        UART::send_byte((uint8_t)(value >> (index * 8)));
    }
}

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();

    while (1) {
        const uint8_t op_code = UART::receive_byte();
        const uint64_t operand_a = receive_uint64();
        const uint64_t operand_b = receive_uint64();
        const uint64_t result = fpu._execute(operand_a, operand_b, op_code);

        send_uint64(result);
        UART::send_byte(fpu.get_status());
    }
}
