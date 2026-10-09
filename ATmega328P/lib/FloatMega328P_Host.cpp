// The entry point of the FloatMega328P host-side library
#include <stdio.h>
#include <avr/io.h>
#include <util/delay.h>
#include <avr/pgmspace.h>

#include "SPI/SPI.hpp"
#include "UART/UART.hpp"
#include "FloatMega328P_Host.hpp"

#define HS_TO_FPGA_PIN PD7
#define HS_TO_MCU_PIN PB0
#define FPGA_IS_READY_PIN PD4

void FloatMega328P_Host::init() {
    SPI::init();
    UART::init();

    //    HS_TO_FPGA as output, initialize LOW (no request)
    DDRD |= (1 << HS_TO_FPGA_PIN);
    PORTD &= ~(1 << HS_TO_FPGA_PIN);
    
    // HS_TO_MCU as input, internal pull-up disabled (relies on external pull-down)
    DDRB &= ~(1 << HS_TO_MCU_PIN);
    PORTB &= ~(1 << HS_TO_MCU_PIN); // Clear bit to disable pull-up

    // FPGA_IS_READY as input, internal pull-up disabled (relies on external pull-down)
    DDRD &= ~(1 << FPGA_IS_READY_PIN);
    PORTD &= ~(1 << FPGA_IS_READY_PIN); // Clear bit to disable pull-up
}

uint64_t FloatMega328P_Host::execute(uint64_t A, uint64_t B, uint8_t op_code) {
    uint64_t result = 0;

    // Wait for the FPGA to finish initialization before starting a command.
    while (!(PIND & (1 << FPGA_IS_READY_PIN))) {}

    // 1st SPI txn, ATmega328P -> FPGA
    SPI::assert_chip_select();

    SPI::send_8_bit(op_code);
    SPI::send_64_bit(A);
    SPI::send_64_bit(B);

    SPI::deassert_chip_select();
    // 1st txn ends here

    // Tell the FPGA to start computing. Assert hs_to_fpga for 1us, then deassert. This is a handshake signal to the FPGA that the request is ready.
    // Hold the request long enough for the FPGA clock-domain synchronizer.
    PORTD |= (1 << HS_TO_FPGA_PIN);
    _delay_us(1);
    PORTD &= ~(1 << HS_TO_FPGA_PIN);

    // Wait for the FPGA to signal that the result is ready.
    while (!(PINB & (1 << HS_TO_MCU_PIN))) {}

    // 2nd SPI txn, FPGA -> ATmega328P
    SPI::assert_chip_select();
    
    result = SPI::receive_64_bit();
    status = SPI::receive_8_bit();

    SPI::deassert_chip_select();
    // 2nd txn ends here
   
    return result;
}
void FloatMega328P_Host::print_fp64_breakdown(uint64_t raw_bits) const {
    // Extract components
    uint8_t sign = (raw_bits >> 63) & 0x01;
    int16_t exp = (int16_t)((raw_bits >> 52) & 0x7FF) - 1023; // Unbiased exponent
    uint64_t mantissa = raw_bits & 0xFFFFFFFFFFFFFULL;        // 52 bits

    // Split mantissa for 32-bit AVR printf compatibility
    uint32_t mant_high = (uint32_t)(mantissa >> 32);
    uint32_t mant_low  = (uint32_t)(mantissa & 0xFFFFFFFF);

    char buf[64];
    
    // snprintf_P and PSTR keep this long format string in Flash (PROGMEM)
    // rather than eating up your precious 2KB of SRAM.
    snprintf_P(buf, sizeof(buf), 
               PSTR("Sign: %c | Exp: 2^%d | Mantissa: 0x%05lX%08lX\r\n"), 
               sign ? '-' : '+', 
               exp, 
               mant_high, 
               mant_low);

    UART::print(buf);
}

void FloatMega328P_Host::print_status_byte() const {
    UART::print("Status: ");
    for (int8_t bit_index = 7; bit_index >= 0; --bit_index) {
        UART::print((status & (1 << bit_index)) ? "1" : "0");
    }
    UART::print("\r\n");
}

uint64_t FloatMega328P_Host::add(uint64_t A, uint64_t B) {
    return execute(A, B, 0x00);
}

uint64_t FloatMega328P_Host::sub(uint64_t A, uint64_t B) {
    return execute(A, B, 0x01);
}

uint64_t FloatMega328P_Host::mul(uint64_t A, uint64_t B) {
    return execute(A, B, 0x02);
}

uint64_t FloatMega328P_Host::div(uint64_t A, uint64_t B) {
    return execute(A, B, 0x03);
}
