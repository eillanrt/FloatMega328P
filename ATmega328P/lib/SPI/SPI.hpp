#ifndef SPI_HPP
#define SPI_HPP

#include <stdint.h>

namespace SPI {
        void init();
        uint8_t send_8_bit(uint8_t data);
        uint8_t receive_8_bit();
        void send_64_bit(uint64_t data);
        uint64_t receive_64_bit();
        void assert_chip_select();
        void deassert_chip_select();
};

#endif