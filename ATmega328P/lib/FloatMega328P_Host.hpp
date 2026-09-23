#ifndef FLOATMEGA328P_HOST_HPP
#define FLOATMEGA328P_HOST_HPP

#include <stdint.h>
#include "SPI/SPI.hpp"
#include "UART/UART.hpp"

#define UNDERFLOWED_FLAG_MASK 0x01
#define OVERFLOWED_FLAG_MASK 0x02
#define UNSUPPORTED_OPERAND_FLAG_MASK 0x04
#define DIVISION_BY_ZERO_FLAG_MASK 0x08
#define TIMEOUT_FLAG_MASK 0x10

class FloatMega328P_Host {
    private:
        uint8_t status = 0;
        uint64_t execute(uint64_t A, uint64_t B, uint8_t op_code);

    public:
        void init();
        void print_fp64_breakdown(uint64_t raw_bits) const;
        void print_status_byte() const;

        uint64_t add(uint64_t A, uint64_t B);
        uint64_t sub(uint64_t A, uint64_t B);
        uint64_t mul(uint64_t A, uint64_t B);
        uint64_t div(uint64_t A, uint64_t B);

        uint8_t get_status() const { return status; }

        bool is_underflowed() const { return status & UNDERFLOWED_FLAG_MASK; };
        bool is_overflowed() const { return status & OVERFLOWED_FLAG_MASK; };
        bool is_unsupported_operand() const { return status & UNSUPPORTED_OPERAND_FLAG_MASK; };
        bool is_division_by_zero() const { return status & DIVISION_BY_ZERO_FLAG_MASK; };
        bool fpga_timed_out() const { return status & TIMEOUT_FLAG_MASK; };
};

#endif