// The entry point of the FloatMega328P host-side library
#include <stdio.h>
#include <avr/io.h>
#include <util/delay.h>
#include <avr/pgmspace.h>

#include "SPI/SPI.hpp"
#include "UART/UART.hpp"
#include "Timer/Timer.hpp"
#include "FloatMega328P_Host.hpp"

#define HS_TO_FPGA_PIN PD7
#define HS_TO_MCU_PIN PB0
#define FPGA_IS_READY_PIN PD4

void FloatMega328P_Host::init() {
    SPI::init();
    UART::init();
    Timer::init();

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

uint64_t FloatMega328P_Host::_execute(uint64_t A, uint64_t B, uint8_t op_code) {
    uint64_t result = 0;
    last_timing.ready_wait_us = 0;
    last_timing.send_us = 0;
    last_timing.compute_wait_us = 0;
    last_timing.receive_us = 0;

    // Wait for the FPGA to finish initialization before starting a command.
    const uint32_t ready_start_us = Timer::micros();
    const uint32_t ready_start_ms = Timer::millis();
    while (!(PIND & (1 << FPGA_IS_READY_PIN)) &&
           (uint32_t)(Timer::millis() - ready_start_ms) < 1000) {}
    last_timing.ready_wait_us = Timer::micros() - ready_start_us;

    if (!(PIND & (1 << FPGA_IS_READY_PIN))) {
        status = 0xFF;
        return 0;
    }

    // 1st SPI txn, ATmega328P -> FPGA
    const uint32_t send_start_us = Timer::micros();
    SPI::assert_chip_select();

    SPI::send_8_bit(op_code);
    SPI::send_64_bit(A);
    SPI::send_64_bit(B);

    SPI::deassert_chip_select();
    last_timing.send_us = Timer::micros() - send_start_us;
    // 1st txn ends here

    // Tell the FPGA to start computing. Assert hs_to_fpga for 5us, then deassert.
    // Hold the request long enough for the FPGA clock-domain synchronizer.
    const uint32_t compute_start_us = Timer::micros();
    PORTD |= (1 << HS_TO_FPGA_PIN);
    _delay_us(5);
    PORTD &= ~(1 << HS_TO_FPGA_PIN);

    // Wait for the FPGA to signal that the result is ready. Match the
    // Arduino host's one-second timeout behavior.
    const uint32_t start_ms = Timer::millis();
    while (!(PINB & (1 << HS_TO_MCU_PIN)) &&
           (uint32_t)(Timer::millis() - start_ms) < 1000) {}
    last_timing.compute_wait_us = Timer::micros() - compute_start_us;

    if (!(PINB & (1 << HS_TO_MCU_PIN))) {
        status = 0xFF;
        return 0;
    }

    // 2nd SPI txn, FPGA -> ATmega328P
    const uint32_t receive_start_us = Timer::micros();
    SPI::assert_chip_select();
    
    status = SPI::receive_8_bit();
    result = SPI::receive_64_bit();

    SPI::deassert_chip_select();
    last_timing.receive_us = Timer::micros() - receive_start_us;
    // 2nd txn ends here
   
    return result;
}

void FloatMega328P_Host::print_hex8(uint8_t value) {
    static const char digits[] = "0123456789ABCDEF";
    UART::send_byte(digits[value >> 4]);
    UART::send_byte(digits[value & 0x0F]);
}

void FloatMega328P_Host::print_hex_nibble(uint8_t value) {
    static const char digits[] = "0123456789ABCDEF";
    UART::send_byte(digits[value & 0x0F]);
}

void FloatMega328P_Host::print_hex64(uint64_t value) {
    for (int8_t byte_index = 7; byte_index >= 0; --byte_index) {
        print_hex8((uint8_t)(value >> (byte_index * 8)));
    }
}

void FloatMega328P_Host::print_hex32(uint32_t value) {
    for (int8_t byte_index = 3; byte_index >= 0; --byte_index) {
        print_hex8((uint8_t)(value >> (byte_index * 8)));
    }
}

void FloatMega328P_Host::print_signed16(int16_t value) {
    if (value < 0) {
        UART::send_byte('-');
        value = -value;
    }
    UART::print((uint32_t)value);
}

void FloatMega328P_Host::print_operation(uint8_t op_code) {
    static const char names[][4] = {"ADD", "SUB", "MUL", "DIV"};
    if (op_code < 4) {
        UART::print(names[op_code]);
    } else {
        UART::print("???");
    }
}

void FloatMega328P_Host::print_fp64_breakdown(uint64_t raw_bits) const {
    const uint8_t sign = (uint8_t)(raw_bits >> 63);
    const int16_t exponent = (int16_t)((raw_bits >> 52) & 0x7FF) - 1023;
    const uint64_t mantissa = raw_bits & 0x000FFFFFFFFFFFFFULL;
    const uint32_t mantissa_high = (uint32_t)(mantissa >> 32);
    const uint32_t mantissa_low = (uint32_t)mantissa;

    UART::print("Sign: ");
    UART::send_byte(sign ? '-' : '+');
    UART::print(" | Exp: 2^");
    print_signed16(exponent);
    UART::print(" | Mantissa: 0x");
    print_hex_nibble((uint8_t)(mantissa_high >> 16));
    print_hex8((uint8_t)(mantissa_high >> 8));
    print_hex8((uint8_t)mantissa_high);
    print_hex32(mantissa_low);
    UART::print("\r\n");
}

void FloatMega328P_Host::print_status_byte() const {
    UART::print("Status: ");
    for (int8_t bit_index = 7; bit_index >= 0; --bit_index) {
        UART::print((status & (1 << bit_index)) ? "1" : "0");
    }
    UART::print("\r\n");
}

uint64_t FloatMega328P_Host::add(uint64_t A, uint64_t B) {
    return _execute(A, B, 0x00);
}

uint64_t FloatMega328P_Host::sub(uint64_t A, uint64_t B) {
    return _execute(A, B, 0x01);
}

uint64_t FloatMega328P_Host::mul(uint64_t A, uint64_t B) {
    return _execute(A, B, 0x02);
}

uint64_t FloatMega328P_Host::div(uint64_t A, uint64_t B) {
    return _execute(A, B, 0x03);
}
