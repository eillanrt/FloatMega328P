#include "UART.hpp"
#include <avr/io.h>
#include <stdlib.h>


void UART::init() {
    // 115200 baud @ 16 MHz with U2X0 (Double Speed)
    // Formula: UBRR = (16000000 / (8 * 115200)) - 1 = 16.36 -> 16 (2.1% error)
    UCSR0A |= (1 << U2X0);
    UBRR0H  = 0;
    UBRR0L  = 16;

    // Enable transmitter
    UCSR0B = (1 << TXEN0);

    // 8 data bits, 1 stop bit
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}

void UART::send_char(char c) {
    while (!(UCSR0A & (1 << UDRE0)));

    UDR0 = c;
}

void UART::print(const char *str){
    while (*str){
        send_char(*str++);
    }
}

void UART::print(uint32_t val) {
    char buf[11];
    ultoa(val, buf, 10);
    UART::print(buf);
}