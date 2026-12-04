// Objective 3 Table 3.8: Input FIFO, output buffer, and handshake pressure test.
#include <stdint.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/SPI/SPI.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#define MAX_BURST 50
#define SHORT_BATCH 32
#define WRAP_BURSTS 100   // 100 * 50 = 5,000 ops (forces multiple circular FIFO pointer wraps)

static const uint64_t VEC_A[8] PROGMEM = {
    0x4018000000000000ULL, 0xC029000000000000ULL, 0x3FF0000000000000ULL, 0x40C81CD6C8B43958ULL,
    0x2B2BFF2EE48E0530ULL, 0x54B249AD2594C37DULL, 0x3FD5555555555555ULL, 0x16687E92154EF7ACULL
};

static const uint64_t VEC_B[8] PROGMEM = {
    0x4008000000000000ULL, 0x4004000000000000ULL, 0x4008000000000000ULL, 0x3FC0000000000000ULL,
    0x3F847AE147AE147BULL, 0x3F847AE147AE147BULL, 0x4000000000000000ULL, 0x4000000000000000ULL
};

static const uint64_t EXPECTED[8][4] PROGMEM = {
    {0x4022000000000000ULL, 0x4008000000000000ULL, 0x4032000000000000ULL, 0x4000000000000000ULL},
    {0xC024000000000000ULL, 0xC02E000000000000ULL, 0xC03F400000000000ULL, 0xC014000000000000ULL},
    {0x4010000000000000ULL, 0xC000000000000000ULL, 0x4008000000000000ULL, 0x3FD5555555555555ULL},
    {0x40C81CE6C8B43958ULL, 0x40C81CC6C8B43958ULL, 0x40981CD6C8B43958ULL, 0x40F81CD6C8B43958ULL},
    {0x3F847AE147AE147BULL, 0xBF847AE147AE147BULL, 0x2AC1EAFF4A98553EULL, 0x2B95DF5CA28EF40DULL},
    {0x54B249AD2594C37DULL, 0x54B249AD2594C37DULL, 0x5447688BB5394C25ULL, 0x551C931E8AB87173ULL},
    {0x4002AAAAAAAAAAABULL, 0xBFFAAAAAAAAAAAABULL, 0x3FE5555555555555ULL, 0x3FC5555555555555ULL},
    {0x4000000000000000ULL, 0xC000000000000000ULL, 0x16787E92154EF7ACULL, 0x16587E92154EF7ACULL},
};

// Expected values are read from flash during checking (no RAM copy)
static uint64_t a[MAX_BURST], b[MAX_BURST], r[MAX_BURST];
static uint8_t  op[MAX_BURST], st[MAX_BURST];
static uint32_t batch_base;

// Print a string stored in flash
static void print_P(PGM_P s) {
    char c;
    while ((c = pgm_read_byte(s++))) {
        UART::send_byte(c);
    }
}
#define PRINT(s) print_P(PSTR(s))

static uint8_t vector_of(uint32_t k) { return (uint8_t)((k + k / 4) & 7); }

static void fill_batch(uint32_t base_k, uint8_t count) {
    batch_base = base_k;
    for (uint8_t i = 0; i < count; ++i) {
        const uint32_t k = base_k + i;
        op[i] = k & 3;
        memcpy_P(&a[i], &VEC_A[vector_of(k)], 8);
        memcpy_P(&b[i], &VEC_B[vector_of(k)], 8);
    }
}

static uint16_t count_errors(uint8_t count) {
    uint16_t errs = 0;
    for (uint8_t i = 0; i < count; ++i) {
        const uint32_t k = batch_base + i;
        uint64_t expected;
        memcpy_P(&expected, &EXPECTED[vector_of(k)][k & 3], 8);
        if (r[i] != expected || st[i] != 0) {
            ++errs;
        }
    }
    return errs;
}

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
    PRINT("FIFO & HANDSHAKE PRESSURE TEST | SPI_KHZ: ");
    UART::print((uint32_t)FLOATMEGA328P_SPI_KHZ);
    PRINT("\r\n");
    PRINT("+------------------------+------+----------+--------+------------+\r\n");
    PRINT("| Test Condition         | Peak | TotalOps | Errors | Status     |\r\n");
    PRINT("+------------------------+------+----------+--------+------------+\r\n");
}

static void print_table_row(PGM_P name_22, uint8_t peak, uint32_t total_ops, uint32_t errors, bool ok) {
    PRINT("| ");
    print_P(name_22); // Must be 22 chars
    PRINT(" | ");
    print_padded(peak, 4);
    PRINT(" | ");
    print_padded(total_ops, 8);
    PRINT(" | ");
    print_padded(errors, 6);
    PRINT(" | ");
    print_P(ok ? PSTR("PASS       |\r\n") : PSTR("FAIL       |\r\n"));
    PRINT("+------------------------+------+----------+--------+------------+\r\n");
}

// Send `count` packets and pulse HS_to_FPGA without reading any result
static void push_and_start(uint8_t count) {
    for (uint8_t i = 0; i < count; ++i) {
        SPI::assert_chip_select();
        SPI::send_8_bit(op[i]);
        SPI::send_64_bit(a[i]);
        SPI::send_64_bit(b[i]);
        SPI::deassert_chip_select();
    }
    PORTD |= (1 << PD7);
    _delay_us(1);
    PORTD &= ~(1 << PD7);
}

static bool hs_to_mcu_high() { return PINB & (1 << PB0); }

static bool wait_hs_to_mcu() {
    uint32_t n = 200000UL;
    while (!hs_to_mcu_high() && --n) {}
    return hs_to_mcu_high();
}

static void drain_results(uint8_t count) {
    for (uint8_t i = 0; i < count; ++i) {
        SPI::assert_chip_select();
        st[i] = SPI::receive_8_bit();
        r[i]  = SPI::receive_64_bit();
        SPI::deassert_chip_select();
    }
}

// Row 1: 100 consecutive max-depth bursts (50 ops) forcing repeated FIFO pointer wraps
static void test_input_fifo_pressure(FloatMega328P_Host& fpu) {
    uint32_t errors = 0;
    bool ok = true;

    for (uint16_t burst = 0; burst < WRAP_BURSTS; ++burst) {
        fill_batch((uint32_t)burst * MAX_BURST, MAX_BURST);
        if (!fpu.execute_batch(a, b, op, r, st, MAX_BURST)) {
            ok = false;
            break;
        }
        errors += count_errors(MAX_BURST);
    }

    // Verify immediate resumption on next valid batch
    fill_batch(0, SHORT_BATCH);
    if (!fpu.execute_batch(a, b, op, r, st, SHORT_BATCH) || count_errors(SHORT_BATCH) != 0) {
        ok = false;
    }

    print_table_row(PSTR("Input FIFO (100x50)   "), MAX_BURST,
                    (uint32_t)WRAP_BURSTS * MAX_BURST, errors, ok && (errors == 0));
}

// Row 2: Short read delay (10 ms) after HS_TO_MCU asserts on a 32-op batch
static void test_output_short_delay(FloatMega328P_Host& fpu) {
    fill_batch(0, SHORT_BATCH);
    bool ok = fpu.execute_batch(a, b, op, r, st, SHORT_BATCH);
    uint32_t errors = count_errors(SHORT_BATCH);

    // Repeat with manual push + 10 ms read delay before draining output FIFO
    push_and_start(SHORT_BATCH);
    if (!wait_hs_to_mcu()) ok = false;

    _delay_ms(10); // Hold output FIFO unread for 10 ms
    if (!hs_to_mcu_high()) ok = false; // HS_TO_MCU must remain latched high

    drain_results(SHORT_BATCH);
    if (hs_to_mcu_high()) ok = false; // HS_TO_MCU must clear after final read
    errors += count_errors(SHORT_BATCH);

    print_table_row(PSTR("Output IRQ (10ms Hold)"), SHORT_BATCH, SHORT_BATCH, errors, ok && (errors == 0));
}

// Row 3: Full 50-op output buffer held unread for 50 ms + overlapping batch rejection check
static void test_output_buffer_full(FloatMega328P_Host& fpu) {
    fill_batch(0, MAX_BURST);
    bool ok = true;

    // 1. Push full 50-op batch and trigger compute
    push_and_start(MAX_BURST);
    if (!wait_hs_to_mcu()) ok = false;

    // 2. Hold output buffer full for 50 ms and attempt an overlapping execute_batch()
    _delay_ms(50);
    if (fpu.execute_batch(a, b, op, r, st, 1) || fpu.get_status() != 0xFF) {
        ok = false; // Must reject overlapping call while output FIFO is full/unread
    }

    // 3. Drain all 50 results and verify zero corruption/overwrite
    drain_results(MAX_BURST);
    if (hs_to_mcu_high()) ok = false;
    const uint32_t errors = count_errors(MAX_BURST);

    // 4. Verify clean resumption on next batch
    fill_batch(8, SHORT_BATCH);
    if (!fpu.execute_batch(a, b, op, r, st, SHORT_BATCH) || count_errors(SHORT_BATCH) != 0) {
        ok = false;
    }

    print_table_row(PSTR("Output Full (50msHold)"), MAX_BURST, MAX_BURST, errors, ok && (errors == 0));
}

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();
    print_table_header();

    test_input_fifo_pressure(fpu);
    test_output_short_delay(fpu);
    test_output_buffer_full(fpu);

    while (1) {
    }
}