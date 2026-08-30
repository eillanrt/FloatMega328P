#ifndef FLOATMEGA328P_HPP
#define FLOATMEGA328P_HPP

#include <stdint.h>
#include "SPI/SPI.hpp"
#include "UART/UART.hpp"

enum class FPU_OP_CODE : uint8_t {
    ADD = 0x00,
    SUB = 0x01,
    MUL = 0x02,
    DIV = 0x03
};

class FloatMega328P {
    private:
        static void send_64(uint64_t data);
        static uint64_t receive_64();

    public:
        void init();
        uint64_t execute(uint64_t A, uint64_t B, FPU_OP_CODE op_code);
        void print_fp64_breakdown(uint64_t raw_bits);
};

#endif