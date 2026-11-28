#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

enum : uint8_t { OP_DIV = 3, OP_COUNT = 4 };

struct TestVector {
    uint8_t op;
    uint64_t a;
    uint64_t b;
    uint64_t expected;
    uint8_t status;
};

static const TestVector VECTORS[] PROGMEM = {
    {OP_DIV, 0x4018000000000000ULL, 0x4000000000000000ULL, 0x4008000000000000ULL, 0x00},
    {OP_DIV, 0x3FF0000000000000ULL, 0x0000000000000000ULL, 0x0000000000000000ULL, 0x0C},
};

static const uint8_t NUM_VECTORS = sizeof(VECTORS) / sizeof(VECTORS[0]);

struct Score {
    uint16_t pass;
    uint16_t fail;
    uint16_t timeout;
    uint16_t samples;
    uint32_t total_us;
    uint32_t min_us;
    uint32_t max_us;
};

static Score scores[OP_COUNT];

static uint64_t run_one(
    FloatMega328P_Host& fpu,
    uint8_t op,
    uint64_t a,
    uint64_t b,
    uint8_t& status,
    uint32_t& latency_us
) {
    const uint32_t start_us = Timer::micros();
    const uint64_t result = fpu._execute(a, b, op);
    latency_us = Timer::elapsed_micros(start_us, Timer::micros());
    status = fpu.get_status();
    return result;
}

static void record_latency(Score& score, uint32_t latency_us) {
    if (score.samples == 0 || latency_us < score.min_us) {
        score.min_us = latency_us;
    }
    if (score.samples == 0 || latency_us > score.max_us) {
        score.max_us = latency_us;
    }
    score.total_us += latency_us;
    ++score.samples;
}

static void print_vector_result(
    FloatMega328P_Host& fpu,
    uint16_t index,
    const TestVector& test,
    uint64_t result,
    uint8_t status,
    uint32_t latency_us,
    const char* outcome
) {
    UART::print("#");
    UART::print(index);
    UART::print(" ");
    fpu.print_operation(test.op);
    UART::print(" A=0x");
    fpu.print_hex64(test.a);
    UART::print(" B=0x");
    fpu.print_hex64(test.b);
    UART::print("\r\n  result=0x");
    fpu.print_hex64(result);
    UART::print("/");
    fpu.print_hex8(status);
    UART::print(" expected=0x");
    fpu.print_hex64(test.expected);
    UART::print("/");
    fpu.print_hex8(test.status);
    UART::print(" latency=");
    UART::print(latency_us);
    UART::print(" us | ");
    UART::print(outcome);
    UART::print("\r\n");
}

static void run_latency_test(FloatMega328P_Host& fpu) {
    memset(scores, 0, sizeof(scores));
    UART::print("FloatMega328P DIV latency test\r\n");
    UART::print("Latency includes MCU-side SPI and handshake overhead.\r\n");

    for (uint16_t index = 0; index < NUM_VECTORS; ++index) {
        TestVector test;
        memcpy_P(&test, &VECTORS[index], sizeof(test));

        uint8_t status = 0;
        uint32_t latency_us = 0;
        const uint64_t result = run_one(
            fpu, test.op, test.a, test.b, status, latency_us
        );
        Score& score = scores[test.op];
        record_latency(score, latency_us);

        if (status == 0xFF) {
            ++score.timeout;
            print_vector_result(
                fpu, index + 1, test, result, status, latency_us, "TIMEOUT"
            );
        } else if (result == test.expected && status == test.status) {
            ++score.pass;
            print_vector_result(
                fpu, index + 1, test, result, status, latency_us, "PASS"
            );
        } else {
            ++score.fail;
            print_vector_result(
                fpu, index + 1, test, result, status, latency_us, "FAIL"
            );
        }
    }

    UART::print("\r\nOP  PASS FAIL TIMEOUT  MIN(us) MAX(us) AVG(us)\r\n");
    for (uint8_t op = OP_DIV; op < OP_COUNT; ++op) {
        fpu.print_operation(op);
        UART::print("  ");
        UART::print((uint32_t)scores[op].pass);
        UART::print("    ");
        UART::print((uint32_t)scores[op].fail);
        UART::print("    ");
        UART::print((uint32_t)scores[op].timeout);
        UART::print("      ");
        if (scores[op].samples == 0) {
            UART::print("-       -       -\r\n");
        } else {
            UART::print(scores[op].min_us);
            UART::print("      ");
            UART::print(scores[op].max_us);
            UART::print("      ");
            UART::print(scores[op].total_us / scores[op].samples);
            UART::print("\r\n");
        }
    }
}

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();
    run_latency_test(fpu);

    while (1) {}
}
