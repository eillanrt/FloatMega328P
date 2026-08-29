#ifndef UART_HPP
#define UART_HPP

#include <stdint.h>

class UART {
    private:
        void send_char(char c);
        
    public:
        void init();
        void print(const char *str);
        void print(uint32_t val);
};

#endif