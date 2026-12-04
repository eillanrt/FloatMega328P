// Objective 3 Table 3.4: Fault injection and recovery test (>= 20 repetitions per fault).
#include <stdint.h>
#include <avr/io.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/SPI/SPI.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#define REPETITIONS 20

// Valid reference test case used immediately after each fault to verify recovery: 6.0 + 3.0 = 9.0
static const uint64_t VALID_A        = 0x4018000000000000ULL; // 6.0
static const uint64_t VALID_B        = 0x4008000000000000ULL; // 3.0
static const uint64_t VALID_EXPECTED = 0x4022000000000000ULL; // 9.0

static void print_padded(uint32_t value, uint8_t width) {
    char buf[12];
    uint8_t len = 0;
    do {
        buf[len++] = '0' + (value % 10);
        value /= 10;
    } while (value > 0);

    for (uint8_t i = len; i < width; ++i) {
        UART::send_byte(' ');
    }
    while (len > 0) {
        UART::send_byte(buf[--len]);
    }
}

static void print_table_header() {
    UART::print("FAULT INJECTION & RECOVERY TEST | SPI_KHZ: ");
    UART::print((uint32_t)FLOATMEGA328P_SPI_KHZ);
    UART::print(" | REPS: ");
    UART::print((uint32_t)REPETITIONS);
    UART::print("\r\n");
    UART::print("+--------------------+------+---------------+---------------+--------+\r\n");
    UART::print("| Fault Type         | Reps | Fault Handled | Next Op Valid | Status |\r\n");
    UART::print("+--------------------+------+---------------+---------------+--------+\r\n");
}

static void print_table_row(const char* name_18, uint8_t reps, uint8_t handled, uint8_t recovered) {
    UART::print("| ");
    UART::print(name_18); // Must be padded to 18 chars
    UART::print(" | ");
    print_padded(reps, 4);
    UART::print(" | ");
    print_padded(handled, 13);
    UART::print(" | ");
    print_padded(recovered, 13);
    UART::print(" | ");
    if (handled == reps && recovered == reps) {
        UART::print("PASS   |\r\n");
    } else {
        UART::print("FAIL   |\r\n");
    }
    UART::print("+--------------------+------+---------------+---------------+--------+\r\n");
}

static bool verify_next_valid_request(FloatMega328P_Host& fpu) {
    const uint64_t res = fpu.add(VALID_A, VALID_B);
    return (res == VALID_EXPECTED) && (fpu.get_status() == 0x00);
}

// Fault 1: Send unsupported opcode (0x05)
static void test_invalid_opcode(FloatMega328P_Host& fpu) {
    uint8_t handled = 0;
    uint8_t recovered = 0;

    for (uint8_t i = 0; i < REPETITIONS; ++i) {
        (void)fpu._execute(VALID_A, VALID_B, 0x05);
        const uint8_t st = fpu.get_status();
        // Handled if FPGA flags UNSUPPORTED (0x04) or returns without hanging (not 0xFF timeout)
        if (st != 0xFF) {
            ++handled;
        }
        if (verify_next_valid_request(fpu)) {
            ++recovered;
        }
    }
    print_table_row("Invalid Opcode    ", REPETITIONS, handled, recovered);
}

// Fault 2: Deassert CS early after shifting only 72 of 136 bits (opcode + A only, missing B)
static void test_incomplete_packet(FloatMega328P_Host& fpu) {
    uint8_t handled = 0;
    uint8_t recovered = 0;

    for (uint8_t i = 0; i < REPETITIONS; ++i) {
        SPI::assert_chip_select();
        SPI::send_8_bit(0x00);
        SPI::send_64_bit(VALID_A);
        // Deliberately omit send_64_bit(VALID_B) and deassert CS early
        SPI::deassert_chip_select();
        _delay_us(5);

        // Partial frame must not assert HS_TO_MCU or lock the bus
        if (!(PINB & (1 << PB0))) {
            ++handled;
        }
        if (verify_next_valid_request(fpu)) {
            ++recovered;
        }
    }
    print_table_row("Incomplete Packet ", REPETITIONS, handled, recovered);
}

// Fault 3: Attempt execute_batch while HS_TO_MCU is still high (unread result in output FIFO)
static void test_unread_stale_batch(FloatMega328P_Host& fpu) {
    uint8_t handled = 0;
    uint8_t recovered = 0;

    uint64_t b_a[1] = {VALID_A};
    uint64_t b_b[1] = {VALID_B};
    uint8_t  b_op[1] = {0x00};
    uint64_t b_r[1] = {0};
    uint8_t  b_st[1] = {0};

    for (uint8_t i = 0; i < REPETITIONS; ++i) {
        // 1. Send 1 valid packet and pulse start, but do NOT read the result yet
        SPI::assert_chip_select();
        SPI::send_8_bit(0x00);
        SPI::send_64_bit(VALID_A);
        SPI::send_64_bit(VALID_B);
        SPI::deassert_chip_select();

        PORTD |= (1 << PD7);
        _delay_us(1);
        PORTD &= ~(1 << PD7);

        // Wait for FPGA to finish and assert HS_TO_MCU (PB0)
        uint32_t wait_n = 100000UL;
        while (!(PINB & (1 << PB0)) && --wait_n) {}

        // 2. Inject fault: attempt new execute_batch while unread result is pending
        const bool rejected = !fpu.execute_batch(b_a, b_b, b_op, b_r, b_st, 1);
        if (rejected && fpu.get_status() == 0xFF) {
            ++handled;
        }

        // 3. Drain the pending 72-bit result cleanly
        SPI::assert_chip_select();
        const uint8_t drained_st = SPI::receive_8_bit();
        const uint64_t drained_res = SPI::receive_64_bit();
        SPI::deassert_chip_select();

        // 4. Verify drained result was uncorrupted AND next valid request succeeds
        if (drained_st == 0x00 && drained_res == VALID_EXPECTED && verify_next_valid_request(fpu)) {
            ++recovered;
        }
    }
    print_table_row("Unread Stale Batch", REPETITIONS, handled, recovered);
}

// Fault 4: Unpulsed packet / aborted start followed by clean next transaction
static void test_aborted_start_timeout(FloatMega328P_Host& fpu) {
    uint8_t handled = 0;
    uint8_t recovered = 0;

    for (uint8_t i = 0; i < REPETITIONS; ++i) {
        // Shift a full 136-bit packet into the input FIFO, then wait without pulsing HS_TO_FPGA
        SPI::assert_chip_select();
        SPI::send_8_bit(0x00);
        SPI::send_64_bit(VALID_A);
        SPI::send_64_bit(VALID_B);
        SPI::deassert_chip_select();

        _delay_ms(5); // Simulate host stall before start pulse

        // FPGA must remain idle (HS_TO_MCU stays low) until HS_TO_FPGA is pulsed
        if (!(PINB & (1 << PB0))) {
            ++handled;
        }

        // Now pulse start to flush/complete the pending packet, then verify the next fresh request
        PORTD |= (1 << PD7);
        _delay_us(1);
        PORTD &= ~(1 << PD7);

        uint32_t wait_n = 100000UL;
        while (!(PINB & (1 << PB0)) && --wait_n) {}

        SPI::assert_chip_select();
        (void)SPI::receive_8_bit();
        (void)SPI::receive_64_bit();
        SPI::deassert_chip_select();

        if (verify_next_valid_request(fpu)) {
            ++recovered;
        }
    }
    print_table_row("Start Stall/Delay ", REPETITIONS, handled, recovered);
}

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();
    print_table_header();

    test_invalid_opcode(fpu);
    test_incomplete_packet(fpu);
    test_unread_stale_batch(fpu);
    test_aborted_start_timeout(fpu);

    while (1) {
    }
}
