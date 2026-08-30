#ifndef UART_HPP
#define UART_HPP

#include <stdint.h>

class UART {
    private:
        static void send_char(char c);
        
    public:
        static void init();
        static void print(const char *str);
        static void print(uint32_t val);
};

#endif