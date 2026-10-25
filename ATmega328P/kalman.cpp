#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#define ITERATIONS 64

struct State {
    double x;
    double v;
    double p00;
    double p01;
    double p10;
    double p11;
};

static const double DT = 0.1;
static const double DT2 = 0.01;
static const double TWO_DT = 0.2;
static const double PROCESS_NOISE = 0.0001;
static const double MEASUREMENT_NOISE = 0.01;

static inline uint64_t to_bits(double value) {
    uint64_t result;
    memcpy(&result, &value, sizeof(result));
    return result;
}

static inline double from_bits(uint64_t value) {
    double result;
    memcpy(&result, &value, sizeof(result));
    return result;
}

static inline uint64_t flush_subnormal_bits(uint64_t raw) {
    if ((raw & 0x7FF0000000000000ULL) == 0 &&
        (raw & 0x000FFFFFFFFFFFFFULL) != 0) {
        return raw & 0x8000000000000000ULL;
    }
    return raw;
}

static inline double flush_subnormal(double value) {
    const uint64_t raw = flush_subnormal_bits(to_bits(value));
    return from_bits(raw);
}

static inline uint64_t execute(
    FloatMega328P_Host *fpu, uint64_t a, uint64_t b, uint8_t operation) {
    uint64_t result;
    a = flush_subnormal_bits(a);
    b = flush_subnormal_bits(b);
    if (operation == 0) result = fpu->add(a, b);
    else if (operation == 1) result = fpu->sub(a, b);
    else if (operation == 2) result = fpu->mul(a, b);
    else result = fpu->div(a, b);
    return flush_subnormal_bits(result);
}

static inline double arithmetic(
    FloatMega328P_Host *fpu, double a, double b, uint8_t operation) {
    return from_bits(execute(fpu, to_bits(a), to_bits(b), operation));
}

static inline double add(FloatMega328P_Host *fpu, double a, double b) {
    return arithmetic(fpu, a, b, 0);
}
static inline double sub(FloatMega328P_Host *fpu, double a, double b) {
    return arithmetic(fpu, a, b, 1);
}
static inline double mul(FloatMega328P_Host *fpu, double a, double b) {
    return arithmetic(fpu, a, b, 2);
}
static inline double divide(FloatMega328P_Host *fpu, double a, double b) {
    return arithmetic(fpu, a, b, 3);
}

struct HybridBatch {
    uint64_t a[4];
    uint64_t b[4];
    uint64_t result[4];
    uint8_t operation[4];
    uint8_t status[4];
};

static bool run_hybrid_batch(
    FloatMega328P_Host *fpu, HybridBatch *batch, uint8_t count) {
    if (!fpu->execute_batch(
            batch->a, batch->b, batch->operation, batch->result,
            batch->status, count)) {
        return false;
    }
    for (uint8_t i = 0; i < count; ++i) {
        if (batch->status[i] != 0) return false;
    }
    return true;
}

static void add_hybrid_multiply(
    HybridBatch *batch, uint8_t index, double a, double b) {
    batch->a[index] = to_bits(flush_subnormal(a));
    batch->b[index] = to_bits(flush_subnormal(b));
    batch->operation[index] = 2;
}

static double hybrid_result(const HybridBatch *batch, uint8_t index) {
    return flush_subnormal(from_bits(batch->result[index]));
}

static void print_state(const char *label, const State &state,
                        FloatMega328P_Host *fpu) {
    UART::print(label);
    fpu->print_hex64(to_bits(state.x)); UART::send_byte(',');
    fpu->print_hex64(to_bits(state.v)); UART::send_byte(',');
    fpu->print_hex64(to_bits(state.p00)); UART::send_byte(',');
    fpu->print_hex64(to_bits(state.p01)); UART::send_byte(',');
    fpu->print_hex64(to_bits(state.p10)); UART::send_byte(',');
    fpu->print_hex64(to_bits(state.p11)); UART::print("\r\n");
}

static inline double measurement(uint8_t index) {
    return 0.75 + (double)((index * 73U) % 100U) / 100.0;
}

static void software_step(State *s, double z) {
    const double xp = s->x + DT * s->v;
    const double pp00 = s->p00 + TWO_DT * s->p01 + DT2 * s->p11
                        + PROCESS_NOISE;
    const double pp01 = s->p01 + DT * s->p11;
    const double pp11 = s->p11 + PROCESS_NOISE;
    const double denominator = pp00 + MEASUREMENT_NOISE;
    const double k0 = pp00 / denominator;
    const double k1 = pp01 / denominator;
    const double error = z - xp;
    const double one_minus_k0 = 1.0 - k0;
    s->x = flush_subnormal(xp + k0 * error);
    s->v = flush_subnormal(s->v + k1 * error);
    s->p00 = flush_subnormal(one_minus_k0 * pp00);
    s->p01 = flush_subnormal(one_minus_k0 * pp01);
    s->p10 = s->p01;
    s->p11 = flush_subnormal(pp11 - k1 * pp01);
}

static bool fpga_step(State *s, double z, FloatMega328P_Host *fpu) {
    HybridBatch batch;
    add_hybrid_multiply(&batch, 0, DT, s->v);
    add_hybrid_multiply(&batch, 1, DT, s->p11);
    add_hybrid_multiply(&batch, 2, TWO_DT, s->p01);
    add_hybrid_multiply(&batch, 3, DT2, s->p11);
    if (!run_hybrid_batch(fpu, &batch, 4)) return false;
    const double dt_v = hybrid_result(&batch, 0);
    const double dt_p11 = hybrid_result(&batch, 1);
    const double two_dt_p01 = hybrid_result(&batch, 2);
    const double dt2_p11 = hybrid_result(&batch, 3);
    const double xp = add(fpu, s->x, dt_v);
    const double pp00 = add(fpu, add(fpu, add(fpu, s->p00, two_dt_p01),
                                     dt2_p11), PROCESS_NOISE);
    const double pp01 = add(fpu, s->p01, dt_p11);
    const double pp11 = add(fpu, s->p11, PROCESS_NOISE);
    const double denominator = add(fpu, pp00, MEASUREMENT_NOISE);
    const double k0 = divide(fpu, pp00, denominator);
    const double k1 = divide(fpu, pp01, denominator);
    const double error = sub(fpu, z, xp);
    const double one_minus_k0 = sub(fpu, 1.0, k0);
    s->x = add(fpu, xp, mul(fpu, k0, error));
    s->v = add(fpu, s->v, mul(fpu, k1, error));
    add_hybrid_multiply(&batch, 0, one_minus_k0, pp00);
    add_hybrid_multiply(&batch, 1, one_minus_k0, pp01);
    add_hybrid_multiply(&batch, 2, k1, pp01);
    if (!run_hybrid_batch(fpu, &batch, 3)) return false;
    const double updated_p00 = hybrid_result(&batch, 0);
    const double updated_p01 = hybrid_result(&batch, 1);
    const double k1_p01 = hybrid_result(&batch, 2);
    s->p00 = updated_p00;
    s->p01 = updated_p01;
    s->p10 = s->p01;
    s->p11 = sub(fpu, pp11, k1_p01);
    return fpu->get_status() == 0;
}

int main(void) {
    FloatMega328P_Host fpu;
    fpu.init();
    /*
     * flash-kalman flashes first and starts Python second. Leave enough time
     * for avrdude to close the port and for pyserial to open it.
     */
    _delay_ms(8000);
    
    State software = {0.0, 1.0, 1.0, 0.0, 0.0, 1.0};
    State fpga = software;
    double software_sink = 0.0;

    UART::print("KALMAN_START\r\nITERATIONS: ");
    UART::print((uint32_t)ITERATIONS);
    UART::print("\r\nMODEL: 2-state constant-velocity\r\n");

    const uint32_t software_start = Timer::micros();
    for (uint8_t i = 0; i < ITERATIONS; ++i) {
        software_step(&software, measurement(i));
        software_sink += software.x;
    }
    const uint32_t software_time = Timer::micros() - software_start;

    const uint32_t fpga_start = Timer::micros();
    for (uint8_t i = 0; i < ITERATIONS; ++i) {
        if (!fpga_step(&fpga, measurement(i), &fpu)) {
            UART::print("KALMAN_ERROR: FPGA operation failed\r\n");
            return 1;
        }
    }
    const uint32_t fpga_time = Timer::micros() - fpga_start;

    uint32_t mismatches = 0;
    if (to_bits(software.x) != to_bits(fpga.x)) ++mismatches;
    if (to_bits(software.v) != to_bits(fpga.v)) ++mismatches;
    if (to_bits(software.p00) != to_bits(fpga.p00)) ++mismatches;
    if (to_bits(software.p01) != to_bits(fpga.p01)) ++mismatches;
    if (to_bits(software.p10) != to_bits(fpga.p10)) ++mismatches;
    if (to_bits(software.p11) != to_bits(fpga.p11)) ++mismatches;

    UART::print("NATIVE_US: "); UART::print(software_time); UART::print("\r\n");
    UART::print("OFFLOAD_US: "); UART::print(fpga_time); UART::print("\r\n");
    UART::print("NATIVE_SINK_BITS: "); fpu.print_hex64(to_bits(software_sink));
    UART::print("\r\nBIT_MISMATCHES: "); UART::print(mismatches);
    print_state("NATIVE_FINAL: ", software, &fpu);
    print_state("OFFLOAD_FINAL: ", fpga, &fpu);
    UART::print("KALMAN_END\r\n");
    return 0;
}
