#ifndef FLOATMEGA328P_HOST_HPP
#define FLOATMEGA328P_HOST_HPP

#include <stdint.h>

#define UNDERFLOWED_FLAG_MASK 0x01
#define OVERFLOWED_FLAG_MASK 0x02
#define UNSUPPORTED_OPERAND_FLAG_MASK 0x04
#define DIVISION_BY_ZERO_FLAG_MASK 0x08
// #define TIMEOUT_FLAG_MASK 0x10

struct FloatMega328P_TransactionTiming {
    uint32_t ready_wait_us;
    uint32_t send_us;
    uint32_t compute_wait_us;
    uint32_t receive_us;
};

class FloatMega328P_Host {
    private:
        uint8_t status = 0;
        FloatMega328P_TransactionTiming last_timing = {0, 0, 0, 0};

        static void print_hex_nibble(uint8_t value);
        static void print_hex32(uint32_t value);
        static void print_signed16(int16_t value);
       

    public:
        void init();
        static void print_hex8(uint8_t value);
        static void print_hex64(uint64_t value);
        static void print_operation(uint8_t op_code);
        void print_fp64_breakdown(uint64_t raw_bits) const;
        void print_status_byte() const;

        uint64_t _execute(uint64_t A, uint64_t B, uint8_t op_code);
        uint64_t add(uint64_t A, uint64_t B);
        uint64_t sub(uint64_t A, uint64_t B);
        uint64_t mul(uint64_t A, uint64_t B);
        uint64_t div(uint64_t A, uint64_t B);

        uint8_t get_status() const { return status; }
        FloatMega328P_TransactionTiming get_last_timing() const { return last_timing; }

        bool is_underflowed() const { return status & UNDERFLOWED_FLAG_MASK; };
        bool is_overflowed() const { return status & OVERFLOWED_FLAG_MASK; };
        bool is_unsupported_operand() const { return status & UNSUPPORTED_OPERAND_FLAG_MASK; };
        bool is_division_by_zero() const { return status & DIVISION_BY_ZERO_FLAG_MASK; };
    //    bool fpga_timed_out() const { return status & TIMEOUT_FLAG_MASK; };
};

#endif