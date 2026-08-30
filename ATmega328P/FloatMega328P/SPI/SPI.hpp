#ifndef SPI_HPP
#define SPI_HPP

#include <stdint.h>

class SPI {
    public:
        static void init();
        static uint8_t transfer_8_bit(uint8_t data);
};

#endif