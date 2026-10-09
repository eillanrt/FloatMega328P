#include <avr/io.h>
#include <util/delay.h>

#include "lib/UART/UART.hpp"
#include "lib/FloatMega328P_Host.hpp"

static uint64_t receive_uint64() {
    uint64_t value = 0;

    for (uint8_t byte_index = 0; byte_index < 8; ++byte_index) {
        value = (value << 8) | UART::receive_byte();
    }

    return value;
}

static void send_uint64(uint64_t value) {
    for (int8_t byte_index = 7; byte_index >= 0; --byte_index) {
        UART::send_byte((value >> (byte_index * 8)) & 0xFF);
    }
}

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();

    while (1) {
        const uint8_t op_code = UART::receive_byte();
        const uint64_t operand_a = receive_uint64();
        const uint64_t operand_b = receive_uint64();
        const uint64_t result = fpu.execute(operand_a, operand_b, op_code);

        send_uint64(result);
        UART::send_byte(fpu.get_status());

    }
    return 0;
}