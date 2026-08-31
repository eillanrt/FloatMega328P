#ifndef FLOATMEGA328P_HOST_HPP
#define FLOATMEGA328P_HOST_HPP

#include <stdint.h>
#include "SPI/SPI.hpp"
#include "UART/UART.hpp"


class FloatMega328P_Host {
    private:
        enum class FPU_OP_CODE : uint8_t {
            ADD = 0x00,
            SUB = 0x01,
            MUL = 0x02,
            DIV = 0x03
        };

        void send_64(uint64_t data);
        uint64_t receive_64();

        uint64_t execute(uint64_t A, uint64_t B, FPU_OP_CODE op_code);

    public:
        void init();
        void print_fp64_breakdown(uint64_t raw_bits);

        uint64_t add(uint64_t A, uint64_t B);
        uint64_t sub(uint64_t A, uint64_t B);
        uint64_t mul(uint64_t A, uint64_t B);
        uint64_t div(uint64_t A, uint64_t B);
};

#endif