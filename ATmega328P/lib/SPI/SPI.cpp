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

    // 3. Configure SPI mode 0 at f_osc/4 (4 MHz at 16 MHz CPU clock).
    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR &= ~(1 << SPI2X);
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

// FIX: avoid variable 64-bit shifts (slow on AVR); read the bytes through a pointer instead.
// AVR is little-endian, so the MSB is at +7 and we send MSB first as before.
void SPI::send_64_bit(uint64_t data) {
    const uint8_t *p = reinterpret_cast<const uint8_t *>(&data) + 7;
    for (uint8_t i = 0; i < 8; ++i) {
        send_8_bit(*p--);
    }
}

// FIX: same idea, write each received byte straight into the result (MSB first), no shifts.
uint64_t SPI::receive_64_bit() {
    uint64_t result;
    uint8_t *p = reinterpret_cast<uint8_t *>(&result) + 7;
    for (uint8_t i = 0; i < 8; ++i) {
        *p-- = receive_8_bit();
    }
    return result;
}
