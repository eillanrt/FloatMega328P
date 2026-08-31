// The entry point of the FloatMega328P host-side library
#include <stdio.h>
#include <avr/io.h>
#include <util/delay.h>

#include "FloatMega328P_Host.hpp"

#define CS_PIN PB2

void FloatMega328P_Host::init() {
    SPI::init();
    UART::init();
}

void FloatMega328P_Host::send_64(uint64_t data) {
    uint8_t *byte_ptr = reinterpret_cast<uint8_t *>(&data);

    // Send MSB first (Big-Endian) down to LSB
    for (int8_t i = 7; i >= 0; i--) {
        SPI::send_8_bit(byte_ptr[i]);
    }
}

uint64_t FloatMega328P_Host::receive_64() {
    uint64_t result = 0;
    uint8_t *byte_ptr = reinterpret_cast<uint8_t *>(&result);

    // Receive MSB first (Big-Endian) from FPGA
    for (int8_t i = 7; i >= 0; i--) {
        byte_ptr[i] = SPI::receive_8_bit();
    }

    return result;
}

uint64_t FloatMega328P_Host::execute(uint64_t A, uint64_t B, FloatMega328P_Host::FPU_OP_CODE op_code) {
    uint64_t result = 0;

    // *** Handshake Step 1: Assert request-valid signal ***
    // Per spec section 6.1: indicate that a new operation is ready to be processed
    SPI::set_request_valid();

    // *** SPI Transaction: Send command and operands ***
    // Select the FPGA for the full transaction (pull CS LOW)
    PORTB &= ~(1 << CS_PIN);

    // Send operation code first.
    SPI::send_8_bit(static_cast<uint8_t>(op_code));

    // Send the two 64-bit operands.
    send_64(A);
    send_64(B);

    // Release the FPGA (pull CS HIGH)
    PORTB |= (1 << CS_PIN);

    // *** Handshake Step 2: Wait for result-ready signal ***
    // Per spec section 6.2 & 6.3: wait until FPGA indicates result is ready
    // This implements event-driven operation (no continuous polling in user code)
    SPI::wait_for_result_ready();

    // *** SPI Transaction: Read result back ***
    // Re-select the FPGA to read the result
    PORTB &= ~(1 << CS_PIN);

    // Read back the computed 64-bit result.
    result = receive_64();

    // Release the FPGA
    PORTB |= (1 << CS_PIN);

    // *** Handshake Step 3: Clear request-valid signal ***
    // Deassert i_hs_to_fpga to indicate transaction complete
    SPI::clear_request_valid();

    return result;
}

void FloatMega328P_Host::print_fp64_breakdown(uint64_t raw_bits) {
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

uint64_t FloatMega328P_Host::add(uint64_t A, uint64_t B) {
    return execute(A, B, FloatMega328P_Host::FPU_OP_CODE::ADD);
}

uint64_t FloatMega328P_Host::sub(uint64_t A, uint64_t B) {
    return execute(A, B, FloatMega328P_Host::FPU_OP_CODE::SUB);
}

uint64_t FloatMega328P_Host::mul(uint64_t A, uint64_t B) {
    return execute(A, B, FloatMega328P_Host::FPU_OP_CODE::MUL);
}

uint64_t FloatMega328P_Host::div(uint64_t A, uint64_t B) {
    return execute(A, B, FloatMega328P_Host::FPU_OP_CODE::DIV);
}