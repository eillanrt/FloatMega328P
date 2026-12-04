// floatmega328p.cpp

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

// ~0.75 s worst case at 16 MHz (tight poll loop, no per-iteration delay)
#define POLL_LIMIT 2000000UL

static inline bool wait_fpga_ready() {
    uint32_t n = POLL_LIMIT;
    while (!(PIND & (1 << FPGA_IS_READY_PIN)) && --n) {}
    return (PIND & (1 << FPGA_IS_READY_PIN));
}

static inline bool wait_result_ready() {
    uint32_t n = POLL_LIMIT;
    while (!(PINB & (1 << HS_TO_MCU_PIN)) && --n) {}
    return (PINB & (1 << HS_TO_MCU_PIN));
}

// FPGA samples HS_to_FPGA through a 2-FF sync at 50 MHz, 1 us is plenty
static inline void pulse_start() {
    PORTD |= (1 << HS_TO_FPGA_PIN);
    _delay_us(1);
    PORTD &= ~(1 << HS_TO_FPGA_PIN);
}

void FloatMega328P_Host::init() {
    SPI::init();
    UART::init();
    Timer::init();

    // Hardware SPI clock (SPI mode 0 stays as configured by SPI::init)
#ifndef FLOATMEGA328P_SPI_KHZ
#define FLOATMEGA328P_SPI_KHZ (FLOATMEGA328P_SPI_MHZ * 1000UL)
#endif

#if   FLOATMEGA328P_SPI_KHZ == 8000
    const uint8_t spr = 0, x2 = 1;
#elif FLOATMEGA328P_SPI_KHZ == 4000
    const uint8_t spr = 0, x2 = 0;
#elif FLOATMEGA328P_SPI_KHZ == 2000
    const uint8_t spr = 1, x2 = 1;
#elif FLOATMEGA328P_SPI_KHZ == 1000
    const uint8_t spr = 1, x2 = 0;
#elif FLOATMEGA328P_SPI_KHZ == 500
    const uint8_t spr = 2, x2 = 1;
#elif FLOATMEGA328P_SPI_KHZ == 250
    const uint8_t spr = 2, x2 = 0;
#else
    #error "Unsupported SPI rate"
#endif
    SPCR = (SPCR & ~((1 << SPR1) | (1 << SPR0))) | (spr << SPR0);
    SPSR = x2 ? (1 << SPI2X) : 0;

    // Set HS_to_FPGA as output, set to LOW by default
    DDRD |= (1 << HS_TO_FPGA_PIN);
    PORTD &= ~(1 << HS_TO_FPGA_PIN);

    // Set HS_to_MCU as input, pull-down by default
    DDRB &= ~(1 << HS_TO_MCU_PIN);
    PORTB &= ~(1 << HS_TO_MCU_PIN);

    // Set FPGA_IS_READY as input, pull-down by default
    DDRD &= ~(1 << FPGA_IS_READY_PIN);
    PORTD &= ~(1 << FPGA_IS_READY_PIN);
}

uint64_t FloatMega328P_Host::_execute(const uint64_t& A, const uint64_t& B, uint8_t op_code) {
    uint64_t result = 0;

#if ENABLE_PROFILING
    last_timing.ready_wait_us = 0;
    last_timing.send_us = 0;
    last_timing.compute_wait_us = 0;
    last_timing.receive_us = 0;
    const uint32_t ready_start_us = Timer::micros();
#endif

    const bool ready = wait_fpga_ready();

#if ENABLE_PROFILING
    last_timing.ready_wait_us = Timer::elapsed_micros(ready_start_us, Timer::micros());
#endif

    if (!ready) {
        status = 0xFF;
        return 0;
    }

#if ENABLE_PROFILING
    const uint32_t send_start_us = Timer::micros();
#endif

    SPI::assert_chip_select();
    SPI::send_8_bit(op_code);
    SPI::send_64_bit(A);
    SPI::send_64_bit(B);
    SPI::deassert_chip_select();

#if ENABLE_PROFILING
    last_timing.send_us = Timer::elapsed_micros(send_start_us, Timer::micros());
    const uint32_t compute_start_us = Timer::micros();
#endif

    pulse_start();
    const bool done = wait_result_ready();

#if ENABLE_PROFILING
    last_timing.compute_wait_us = Timer::elapsed_micros(compute_start_us, Timer::micros());
#endif

    if (!done) {
        status = 0xFF;
        return 0;
    }

#if ENABLE_PROFILING
    const uint32_t receive_start_us = Timer::micros();
#endif

    SPI::assert_chip_select();
    status = SPI::receive_8_bit();
    result = SPI::receive_64_bit();
    SPI::deassert_chip_select();

#if ENABLE_PROFILING
    last_timing.receive_us = Timer::elapsed_micros(receive_start_us, Timer::micros());
#endif

    return result;
}

// Batch: N packets in (CS toggled per packet), one start pulse, N results out (CS toggled per result).
#define MAX_BATCH 50

bool FloatMega328P_Host::execute_batch(const uint64_t* A_array, const uint64_t* B_array, const uint8_t* op_array, uint64_t* result_array, uint8_t* status_array, uint16_t batch_size) {
    if (batch_size == 0 || batch_size > MAX_BATCH || !wait_fpga_ready() ||
        (PINB & (1 << HS_TO_MCU_PIN))) {    // unread results from an earlier batch
        status = 0xFF;
        return false;
    }

    // CS toggles per 136-bit packet: FPGA latches each packet on cs_rising
    for (uint16_t i = 0; i < batch_size; ++i) {
        SPI::assert_chip_select();
        SPI::send_8_bit(op_array[i]);
        SPI::send_64_bit(A_array[i]);
        SPI::send_64_bit(B_array[i]);
        SPI::deassert_chip_select();
    }

    pulse_start();

    if (!wait_result_ready()) {
        status = 0xFF;
        return false;
    }

    // CS toggles per 72-bit result: FPGA pops the output FIFO on cs_falling
    for (uint16_t i = 0; i < batch_size; ++i) {
        SPI::assert_chip_select();
        status_array[i] = SPI::receive_8_bit();
        result_array[i] = SPI::receive_64_bit();
        SPI::deassert_chip_select();
    }

    status = 0;
    return true;
}

uint64_t FloatMega328P_Host::add(const uint64_t& A, const uint64_t& B) { return _execute(A, B, 0x00); }
uint64_t FloatMega328P_Host::sub(const uint64_t& A, const uint64_t& B) { return _execute(A, B, 0x01); }
uint64_t FloatMega328P_Host::mul(const uint64_t& A, const uint64_t& B) { return _execute(A, B, 0x02); }
uint64_t FloatMega328P_Host::div(const uint64_t& A, const uint64_t& B) { return _execute(A, B, 0x03); }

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