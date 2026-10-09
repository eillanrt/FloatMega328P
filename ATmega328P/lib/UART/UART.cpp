#include "UART.hpp"
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdlib.h>

void UART::init() {
    // 115200 baud @ 16 MHz with U2X0 (Double Speed)
    // Formula: UBRR = (16000000 / (8 * 115200)) - 1 = 16.36 -> 16 (2.1% error)
    UCSR0A = (1 << U2X0);
    UBRR0H = 0;
    UBRR0L = 16;
    

    // Enable receiver and transmitter
    UCSR0B = (1 << RXEN0) | (1 << TXEN0);

    // 8 data bits, 1 stop bit, no parity
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}

uint8_t UART::receive_byte() {
    while (!(UCSR0A & (1 << RXC0)));
    return UDR0;
}

void UART::send_byte(uint8_t byte) {
    send_char(static_cast<char>(byte));
}

void UART::send_char(char c) {
    // Wait until transmit buffer is ready for new data
    while (!(UCSR0A & (1 << UDRE0)));
    UDR0 = c;
}

void UART::print(const char *str) {
    while (*str) {
        send_char(*str++);
    }
}

void UART::print_P(PGM_P pstr) {
    char c;
    while ((c = pgm_read_byte(pstr++))) {
        send_char(c);
    }
}

void UART::print(uint32_t val) {
    char buf[12];
    ultoa(val, buf, 10);
    UART::print(buf);
}