#include "SPI.hpp"
#include <avr/io.h>
#include <util/delay.h>

#define CS_PIN            PB2  // Active-low chip select
#define MOSI_PIN          PB3  // Master out, slave in
#define MISO_PIN          PB4  // Master in, slave out
#define SCK_PIN           PB5  // SPI clock

// Handshake pins (per spec section 6)
#define HS_TO_FPGA_PIN    PD4  // Output: Request/command ready signal (i_hs_to_fpga)
#define HS_TO_MCU_PIN     PD5  // Input:  Result-ready signal (o_hs_to_mcu)

void SPI::init() {
    // 1. Set MOSI, SCK, and CS as output. MISO remains input.
    DDRB |= (1 << MOSI_PIN) | (1 << SCK_PIN) | (1 << CS_PIN);
    DDRB &= ~(1 << MISO_PIN);

    // 2. Default CS to HIGH (inactive)
    PORTB |= (1 << CS_PIN);

    // 3. Configure SPCR (SPI Control Register):
    //    SPE  = 1 -> Enable SPI
    //    MSTR = 1 -> Master Mode
    //    SPR0 = 1 -> Prescaler f_osc/16 (1 MHz @ 16MHz clock; safe for prototyping)
    //    CPOL = 0, CPHA = 0 -> SPI Mode 0 (standard default)
    SPCR = (1 << SPE) | (1 << MSTR) | (1 << SPR0);
    
    // 4. Initialize handshake pins (per spec section 6)
    //    HS_TO_FPGA as output, initialize LOW (no request)
    DDRD |= (1 << HS_TO_FPGA_PIN);
    PORTD &= ~(1 << HS_TO_FPGA_PIN);
    
    //    HS_TO_MCU as input, pull-up enabled (wait for FPGA result)
    DDRD &= ~(1 << HS_TO_MCU_PIN);
    PORTD |= (1 << HS_TO_MCU_PIN);
}

uint8_t SPI::send_8_bit(uint8_t data) {
    // Load data into SPI Data Register (initiates transmission)
    SPDR = data;

    // Wait for transmission complete flag (SPIF) in SPSR
    while (!(SPSR & (1 << SPIF)));

    // SPI is full duplex: return the byte clocked in from the FPGA.
    return SPDR;
}

uint8_t SPI::receive_8_bit() {
    // Clock in a dummy byte while the slave is driving data back.
    SPDR = 0x00;

    while (!(SPSR & (1 << SPIF)));

    return SPDR;
}

// Handshake methods (per spec section 6)

void SPI::set_request_valid() {
    // Assert i_hs_to_fpga: pull HIGH to indicate command is ready
    PORTD |= (1 << HS_TO_FPGA_PIN);
}

void SPI::clear_request_valid() {
    // Deassert i_hs_to_fpga: pull LOW after transaction
    PORTD &= ~(1 << HS_TO_FPGA_PIN);
}

uint8_t SPI::is_result_ready() {
    // Read o_hs_to_mcu: returns 1 if HIGH (result ready), 0 if LOW (not ready)
    return (PIND >> HS_TO_MCU_PIN) & 0x1;
}

void SPI::wait_for_result_ready() {
    // Poll until o_hs_to_mcu is HIGH (result-ready signal from FPGA)
    // This implements the event-driven handshake per spec section 6.3
    while (!SPI::is_result_ready()) {
        _delay_us(10);  // Small delay to avoid busy-waiting
    }
}