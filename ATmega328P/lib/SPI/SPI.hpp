#ifndef SPI_HPP
#define SPI_HPP

#include <stdint.h>

class SPI {
    public:
        static void init();
        static uint8_t send_8_bit(uint8_t data);
        static uint8_t receive_8_bit();
        static void send_64_bit(uint64_t data); 
        static uint64_t receive_64_bit();
        static void assert_chip_select();
        static void deassert_chip_select();
        
    private:
        // Allow the host-side library to access private handshake methods
        friend class FloatMega328P_Host;
};

#endif