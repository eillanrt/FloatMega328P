#ifndef UART_HPP
#define UART_HPP

#include <stdint.h>
#include <avr/pgmspace.h>

class UART {
    private:
        static void send_char(char c);
        
    public:
        static void init();
        static uint8_t receive_byte();
        static void send_byte(uint8_t byte);
        static void print(const char *str);
        static void print(uint32_t val);
        static void print_P(PGM_P pstr);
};

#endif