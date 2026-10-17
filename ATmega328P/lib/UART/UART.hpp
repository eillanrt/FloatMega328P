#ifndef UART_HPP
#define UART_HPP

#include <stdint.h>
#include <avr/pgmspace.h>

namespace UART {
        void init();
        void send_char(char c);
        uint8_t receive_byte();
        void send_byte(uint8_t byte);
        void print(const char *str);
        void print(uint32_t val);
        void print_P(PGM_P pstr);
};

#endif