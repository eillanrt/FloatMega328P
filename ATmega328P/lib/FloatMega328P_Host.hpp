
// floatmega328p.hpp

#ifndef FLOATMEGA328P_HOST_HPP
#define FLOATMEGA328P_HOST_HPP
#include <stdint.h>

#define UNDERFLOWED_FLAG_MASK 0x01
#define OVERFLOWED_FLAG_MASK 0x02
#define UNSUPPORTED_OPERAND_FLAG_MASK 0x04
#define DIVISION_BY_ZERO_FLAG_MASK 0x08

// Set to 1 for per-transaction timing; the benchmark enables this explicitly.
#ifndef ENABLE_PROFILING
#define ENABLE_PROFILING 0
#endif

// Hardware SPI clock on a 16 MHz AVR (supports 250, 500, 1000, 2000, 4000, or 8000 kHz via FLOATMEGA328P_SPI_KHZ)
#ifndef FLOATMEGA328P_SPI_MHZ
#define FLOATMEGA328P_SPI_MHZ 8
#endif

#ifndef FLOATMEGA328P_SPI_KHZ
#define FLOATMEGA328P_SPI_KHZ (FLOATMEGA328P_SPI_MHZ * 1000UL)
#endif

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
        
        // Single operations pass by reference
        uint64_t _execute(const uint64_t& A, const uint64_t& B, uint8_t op_code);
        uint64_t add(const uint64_t& A, const uint64_t& B);
        uint64_t sub(const uint64_t& A, const uint64_t& B);
        uint64_t mul(const uint64_t& A, const uint64_t& B);
        uint64_t div(const uint64_t& A, const uint64_t& B);

        // Batched operation: returns false on bad size (> 50), unread prior results, or handshake timeout (status = 0xFF).
        // status_array[i] receives the per-operation status byte.
        // batch_size must not exceed MAX_BATCH (50) or the FPGA input FIFO depth.
        bool execute_batch(const uint64_t* A_array, const uint64_t* B_array, const uint8_t* op_array, uint64_t* result_array, uint8_t* status_array, uint16_t batch_size);
        
        uint8_t get_status() const { return status; }
        FloatMega328P_TransactionTiming get_last_timing() const { return last_timing; }
        bool is_underflowed() const { return status & UNDERFLOWED_FLAG_MASK; };
        bool is_overflowed() const { return status & OVERFLOWED_FLAG_MASK; };
        bool is_unsupported_operand() const { return status & UNSUPPORTED_OPERAND_FLAG_MASK; };
        bool is_division_by_zero() const { return status & DIVISION_BY_ZERO_FLAG_MASK; };
};
#endif