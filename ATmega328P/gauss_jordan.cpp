#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

// System: 3x + y = 7
//          x + 2y = 4      (solution x = 2, y = 1)
//
// Gauss-Jordan on the augmented matrix [A | b]:
//   R1: a01 = A01 / A00,  b0 = B0 / A00            (normalize row 1)
//   R2: a11 = A11 - A10 * a01,  b1 = B1 - A10 * b0 (eliminate below pivot)
//   y  = b1 / a11                                   (normalize row 2)
//   x  = b0 - a01 * y                               (eliminate above pivot)
//
// Coefficients are volatile so avr-gcc cannot constant-fold the native
// path at compile time (that would make NATIVE_US ~ 0).
enum { A00, A01, B0, A10, A11, B1, COEF_COUNT };
static volatile uint64_t COEF[COEF_COUNT] = {
    0x4008000000000000ULL, // 3
    0x3FF0000000000000ULL, // 1
    0x401C000000000000ULL, // 7
    0x3FF0000000000000ULL, // 1
    0x4000000000000000ULL, // 2
    0x4010000000000000ULL  // 4
};

// Intermediate values recorded for both paths so the demo can show every step.
enum { S_A01, S_B0, S_A11, S_B1, S_Y, S_X, STEP_COUNT };

static double bits_to_double(uint64_t bits) {
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static uint64_t double_to_bits(double value) {
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static void solve_native(volatile double *steps) {
    const double a00 = bits_to_double(COEF[A00]);
    const double a01 = bits_to_double(COEF[A01]);
    const double b0 = bits_to_double(COEF[B0]);
    const double a10 = bits_to_double(COEF[A10]);
    const double a11 = bits_to_double(COEF[A11]);
    const double b1 = bits_to_double(COEF[B1]);

    const double n_a01 = a01 / a00;
    const double n_b0 = b0 / a00;
    const double e_a11 = a11 - a10 * n_a01;
    const double e_b1 = b1 - a10 * n_b0;
    const double y = e_b1 / e_a11;
    const double x = n_b0 - n_a01 * y;

    steps[S_A01] = n_a01;
    steps[S_B0] = n_b0;
    steps[S_A11] = e_a11;
    steps[S_B1] = e_b1;
    steps[S_Y] = y;
    steps[S_X] = x;
}

// Returns accumulated FPGA status (0 = no error).
static uint8_t solve_fpga(FloatMega328P_Host *fpu, uint64_t *steps) {
    uint8_t status = 0;
    const uint64_t a00 = COEF[A00];
    const uint64_t a01 = COEF[A01];
    const uint64_t b0 = COEF[B0];
    const uint64_t a10 = COEF[A10];
    const uint64_t a11 = COEF[A11];
    const uint64_t b1 = COEF[B1];

    const uint64_t n_a01 = fpu->div(a01, a00);
    status |= (uint8_t)fpu->get_status();
    const uint64_t n_b0 = fpu->div(b0, a00);
    status |= (uint8_t)fpu->get_status();

    const uint64_t t1 = fpu->mul(a10, n_a01);
    status |= (uint8_t)fpu->get_status();
    const uint64_t e_a11 = fpu->sub(a11, t1);
    status |= (uint8_t)fpu->get_status();

    const uint64_t t2 = fpu->mul(a10, n_b0);
    status |= (uint8_t)fpu->get_status();
    const uint64_t e_b1 = fpu->sub(b1, t2);
    status |= (uint8_t)fpu->get_status();

    const uint64_t y = fpu->div(e_b1, e_a11);
    status |= (uint8_t)fpu->get_status();

    const uint64_t t3 = fpu->mul(n_a01, y);
    status |= (uint8_t)fpu->get_status();
    const uint64_t x = fpu->sub(n_b0, t3);
    status |= (uint8_t)fpu->get_status();

    steps[S_A01] = n_a01;
    steps[S_B0] = n_b0;
    steps[S_A11] = e_a11;
    steps[S_B1] = e_b1;
    steps[S_Y] = y;
    steps[S_X] = x;
    return status;
}

static void print_step(const char *label, const char *name, uint64_t bits) {
    UART::print(label);
    UART::print(name);
    UART::print(": 0x");
    FloatMega328P_Host::print_hex64(bits);
    UART::print("\r\n");
}

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();
    _delay_ms(8000);

    volatile double native_steps[STEP_COUNT];
    uint64_t fpga_steps[STEP_COUNT];

    // Timed regions contain only arithmetic; all printing happens afterwards.
    const uint32_t native_start = Timer::micros();
    solve_native(native_steps);
    const uint32_t native_us = Timer::elapsed_micros(native_start, Timer::micros());

    const uint32_t offload_start = Timer::micros();
    const uint8_t status = solve_fpga(&fpu, fpga_steps);
    const uint32_t offload_us = Timer::elapsed_micros(offload_start, Timer::micros());

    static const char *const NAMES[STEP_COUNT] = {"A01", "B0", "A11", "B1", "Y", "X"};

    UART::print("GAUSS_JORDAN_START\r\n");
    UART::print("METHOD: 2x2 Gauss-Jordan elimination\r\n");
    UART::print("SYSTEM: 3x + y = 7, x + 2y = 4\r\n");
    UART::print("EXPECTED: x=2, y=1\r\n");
    for (uint8_t i = 0; i < STEP_COUNT; ++i) {
        const double value = native_steps[i];
        print_step("NATIVE_", NAMES[i], double_to_bits(value));
    }
    for (uint8_t i = 0; i < STEP_COUNT; ++i) {
        print_step("OFFLOAD_", NAMES[i], fpga_steps[i]);
    }
    UART::print("NATIVE_US: ");
    UART::print(native_us);
    UART::print("\r\nOFFLOAD_US: ");
    UART::print(offload_us);
    UART::print("\r\nSTATUS: ");
    UART::print((uint32_t)status);
    UART::print("\r\nGAUSS_JORDAN_END\r\n");

    while (1) {
    }
}