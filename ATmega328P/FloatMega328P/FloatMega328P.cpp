// The entry point of the FloatMega328P library
#include <stdio.h>
#include <avr/io.h>
#include <util/delay.h>

#include "FloatMega328P.hpp"

#define CS_PIN PB2

void FloatMega328P::init() {
    SPI::init();
    UART::init();
}

void FloatMega328P::send_64(uint64_t data) {
    uint8_t *byte_ptr = reinterpret_cast<uint8_t *>(&data);

    // Send MSB first (Big-Endian) down to LSB
    for (int8_t i = 7; i >= 0; i--) {
        SPI::transfer_8_bit(byte_ptr[i]);
    }
}

uint64_t FloatMega328P::receive_64() {
    uint64_t result = 0;
    uint8_t *byte_ptr = reinterpret_cast<uint8_t *>(&result);

    // Receive MSB first (Big-Endian) from FPGA
    for (int8_t i = 7; i >= 0; i--) {
        byte_ptr[i] = SPI::transfer_8_bit(0x00);
    }

    return result;
}

uint64_t FloatMega328P::execute(uint64_t A, uint64_t B, FPU_OP_CODE op_code) {
    uint64_t result = 0;

    // Select the FPGA for the full transaction.
    PORTB &= ~(1 << CS_PIN);

    // Send operation code first.
    SPI::transfer_8_bit(static_cast<uint8_t>(op_code));

    // Send the two 64-bit operands.
    send_64(A);
    send_64(B);

    // Read back the computed 64-bit result.
    result = receive_64();

    // Release the FPGA.
    PORTB |= (1 << CS_PIN);

    return result;
}

void FloatMega328P::print_fp64_breakdown(uint64_t raw_bits) {
    uint8_t sign = (raw_bits >> 63) & 0x01;
    int16_t exp = (int16_t)((raw_bits >> 52) & 0x7FF) - 1023; // Unbiased exponent
    uint64_t mantissa = raw_bits & 0x000FFFFFFFFFFFFFULL;

    char buf[64];
    // Print sign
    UART::print(sign ? "Sign: - | " : "Sign: + | ");

    // Print unbiased exponent
    snprintf(buf, sizeof(buf), "Exp: 2^%d | ", exp);
    UART::print(buf);

    // Print mantissa in hex
    uint32_t mant_high = (uint32_t)(mantissa >> 32);
    uint32_t mant_low  = (uint32_t)(mantissa & 0xFFFFFFFF);
    snprintf(buf, sizeof(buf), "Mantissa: 0x%05lX%08lX\r\n", mant_high, mant_low);
    UART::print(buf);
}