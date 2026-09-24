#include "SPI.hpp"
#include <avr/io.h>

#define CS_PIN            PB2  // Active-low chip select
#define MOSI_PIN          PB3  // Master out, slave in
#define MISO_PIN          PB4  // Master in, slave out
#define SCK_PIN           PB5  // SPI clock

void SPI::init() {
    // 1. set the SPI pins as output (MOSI, SCK, CS) and input (MISO)
    DDRB |= (1 << MOSI_PIN) | (1 << SCK_PIN) | (1 << CS_PIN);
    DDRB &= ~(1 << MISO_PIN);

    // 2. Set CS high (inactive) initially
    PORTB |= (1 << CS_PIN);

    // 3. Configure SPCR (SPI Control Register):
    //    SPE  = 1 -> Enable SPI
    //    MSTR = 1 -> Master Mode
    //    SPR0 = 1 -> Prescaler f_osc/16 (1 MHz @ 16MHz clock; safe for prototyping)
    //    CPOL = 0, CPHA = 0 -> SPI Mode 0 (standard default)
    SPCR = (1 << SPE) | (1 << MSTR) | (1 << SPR0); 
}

void SPI::assert_chip_select() {
    PORTB &= ~(1 << CS_PIN); // Set CS low to select the slave
}

void SPI::deassert_chip_select() {
    PORTB |= (1 << CS_PIN); // Set CS high to deselect the slave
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

void SPI::send_64_bit(uint64_t data) {
    for (int8_t byte_index = 7; byte_index >= 0; --byte_index) {
        uint8_t byte_to_send = (data >> (byte_index * 8)) & 0xFF;
        send_8_bit(byte_to_send);
    }
}

uint64_t SPI::receive_64_bit() {
    uint64_t result = 0;
    for (int8_t byte_index = 7; byte_index >= 0; --byte_index) {
        uint8_t received_byte = receive_8_bit();
        result |= (static_cast<uint64_t>(received_byte) << (byte_index * 8));
    }
    return result;
}