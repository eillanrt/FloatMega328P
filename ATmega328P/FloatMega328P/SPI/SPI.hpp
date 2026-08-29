#ifndef SPI_HPP
#define SPI_HPP

#include <stdint.h>

class SPI {
    public:
        void init_as_master();
        void init_as_slave();
        void transfer_8_bit(uint8_t data);
};

#endif