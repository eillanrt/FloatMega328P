#include "SPI.hpp"
#include <avr/io.h>

#define CS_PIN   PB2
#define MOSI_PIN PB3
#define MISO_PIN PB4
#define SCK_PIN  PB5


void SPI::init_as_master() {
    // 1. Set MOSI, SCK, and CS as OUTPUT. MISO remains INPUT.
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
}

void SPI::init_as_slave() {}

void SPI::transfer_8_bit(uint8_t data) {
    // Assert CS low (select FPGA)
    PORTB &= ~(1 << CS_PIN);

    // Load data into SPI Data Register (initiates transmission)
    SPDR = data;

    // Wait for transmission complete flag (SPIF) in SPSR
    while (!(SPSR & (1 << SPIF)));

    // De-assert CS high (release FPGA)
    PORTB |= (1 << CS_PIN);
}