#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

// Kalman filter benchmark: a bank of 1, 2 or 4 independent 2-state
// constant-velocity filters (state x, v and covariance p00, p01, p11), ITERATIONS
// steps each, run four ways with an identical operation order:
//   1. native AVR software floating point
//   2. FPGA, one call per operation                          (sequential)
//   3. FPGA, 4+3 multiplies batched per filter, rest single  (hybrid - the old kalman.cpp)
//   4. FPGA, one filter-bank-wide batch per dependency stage (fully batched)
//
// One filter step is 23 operations (9 mul, 9 add, 3 sub, 2 div) arranged in 8
// dependent stages. Every operation inside a stage is independent, so the fully
// batched path needs 8 batch stages per step however many filters run, and the
// stages grow (and fill the batch) as the bank grows.
//
// Measurements are looked up from a table prepared before timing, and the host
// does no subnormal flushing, so the timed regions contain only the filter itself.

#ifndef MAX_BATCH
#define MAX_BATCH 8
#endif
#ifndef REPEATS
#define REPEATS 3   // every case is timed REPEATS times and averaged
#endif

static const uint8_t ITERATIONS = 64;
static const uint8_t MAX_FILTERS = 4;
static const uint8_t Z_TABLE_SIZE = 32;

// Opcodes used by execute_batch: add = 0, sub = 1, mul = 2, div = 3.
static const uint8_t OP_ADD = 0;
static const uint8_t OP_SUB = 1;
static const uint8_t OP_MUL = 2;
static const uint8_t OP_DIV = 3;

// Per-filter storage: 5 state slots, 12 temporaries, 1 measurement slot.
enum {
    SL_X, SL_V, SL_P00, SL_P01, SL_P11,
    SL_T0, SL_T1, SL_T2, SL_T3, SL_T4, SL_T5, SL_T6, SL_T7, SL_T8, SL_T9, SL_T10, SL_T11,
    SL_Z,
    SLOT_COUNT,
    K_DT = SLOT_COUNT, K_2DT, K_DT2, K_Q, K_R, K_ONE
};
enum { KC_DT, KC_2DT, KC_DT2, KC_Q, KC_R, KC_ONE, KC_COUNT };

static const double DT = 0.1;
static const double TWO_DT = 0.2;
static const double DT2 = 0.01;
static const double PROCESS_NOISE = 0.0001;
static const double MEASUREMENT_NOISE = 0.01;

struct OpDesc {
    uint8_t op;
    uint8_t a;
    uint8_t b;
    uint8_t dst;
};

static const uint8_t STAGE_COUNT = 8;
static const uint8_t OPS_PER_STEP = 23;

static_assert(MAX_BATCH >= 4 && MAX_BATCH % 2 == 0 && MAX_BATCH <= 32,
              "MAX_BATCH must be even, at least 4 and at most 32");

static uint64_t POOL[MAX_FILTERS][SLOT_COUNT];  // raw double bits
static uint64_t KONST[KC_COUNT];
static uint64_t ZTAB[Z_TABLE_SIZE];
static_assert(sizeof(POOL) + sizeof(KONST) + sizeof(ZTAB) + MAX_BATCH * 28 <= 1250,
              "buffers do not fit in SRAM");

static volatile int16_t SEED = 0;
static uint32_t fpga_calls = 0;
static bool failed = false;

static inline double load(const uint64_t &bits) {
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline void store(uint64_t &bits, double value) {
    memcpy(&bits, &value, sizeof(bits));
}

static void init_tables() {
    store(KONST[KC_DT], DT);
    store(KONST[KC_2DT], TWO_DT);
    store(KONST[KC_DT2], DT2);
    store(KONST[KC_Q], PROCESS_NOISE);
    store(KONST[KC_R], MEASUREMENT_NOISE);
    store(KONST[KC_ONE], 1.0 + (double)SEED);
    for (uint8_t k = 0; k < Z_TABLE_SIZE; ++k) {
        store(ZTAB[k], 0.75 + (double)((k * 73 + SEED) % 128) * 0.0078125);
    }
}

static void init_filters(uint8_t nf) {
    for (uint8_t f = 0; f < nf; ++f) {
        const double fd = (double)(f + SEED);
        store(POOL[f][SL_X], fd * 0.5);
        store(POOL[f][SL_V], 1.0 + fd * 0.25);
        store(POOL[f][SL_P00], 1.0 + (double)SEED);
        store(POOL[f][SL_P01], (double)SEED);
        store(POOL[f][SL_P11], 1.0 + (double)SEED);
    }
}

static inline uint8_t z_index(uint8_t iteration, uint8_t filter) {
    return (uint8_t)((iteration + 5 * filter) & (Z_TABLE_SIZE - 1));
}

// 1. Native AVR.
static void native_step(uint8_t f, double z) {
    uint64_t *s = POOL[f];
    const double x = load(s[SL_X]);
    const double v = load(s[SL_V]);
    const double p00 = load(s[SL_P00]);
    const double p01 = load(s[SL_P01]);
    const double p11 = load(s[SL_P11]);

    const double xp = x + DT * v;
    const double pp00 = p00 + TWO_DT * p01 + DT2 * p11 + PROCESS_NOISE;
    const double pp01 = p01 + DT * p11;
    const double pp11 = p11 + PROCESS_NOISE;
    const double den = pp00 + MEASUREMENT_NOISE;
    const double k0 = pp00 / den;
    const double k1 = pp01 / den;
    const double err = z - xp;
    const double one_minus_k0 = 1.0 - k0;

    store(s[SL_X], xp + k0 * err);
    store(s[SL_V], v + k1 * err);
    store(s[SL_P00], one_minus_k0 * pp00);
    store(s[SL_P01], one_minus_k0 * pp01);
    store(s[SL_P11], pp11 - k1 * pp01);
}

static void solve_native(uint8_t nf) {
    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        for (uint8_t f = 0; f < nf; ++f) {
            native_step(f, load(ZTAB[z_index(it, f)]));
        }
    }
}

static void run_batch(FloatMega328P_Host *fpu, const uint64_t *a, const uint64_t *b,
                      const uint8_t *ops, uint64_t *results, uint8_t count) {
    uint8_t statuses[MAX_BATCH];
    ++fpga_calls;
    if (!fpu->execute_batch(a, b, ops, results, statuses, count)) {
        failed = true;
        return;
    }
    for (uint8_t t = 0; t < count; ++t) {
        if (statuses[t] != 0) {
            failed = true;
        }
    }
}

static void mul_group(FloatMega328P_Host *fpu, bool hybrid, const uint64_t *a,
                      const uint64_t *b, uint64_t *r, uint8_t count) {
    // Array relocated to local stack scope to avoid .rodata corruption
    const uint8_t MUL_OPS[4] = {OP_MUL, OP_MUL, OP_MUL, OP_MUL};
    if (hybrid) {
        run_batch(fpu, a, b, MUL_OPS, r, count);
    } else {
        for (uint8_t t = 0; t < count; ++t) {
            r[t] = fpu->mul(a[t], b[t]);
        }
        fpga_calls += count;
    }
}

static void fpga_step_single(FloatMega328P_Host *fpu, uint8_t f, uint64_t z, bool hybrid) {
    uint64_t *s = POOL[f];
    uint64_t a[4];
    uint64_t b[4];
    uint64_t r[4];

    a[0] = KONST[KC_DT];  b[0] = s[SL_V];
    a[1] = KONST[KC_DT];  b[1] = s[SL_P11];
    a[2] = KONST[KC_2DT]; b[2] = s[SL_P01];
    a[3] = KONST[KC_DT2]; b[3] = s[SL_P11];
    mul_group(fpu, hybrid, a, b, r, 4);
    const uint64_t dt_v = r[0];
    const uint64_t dt_p11 = r[1];
    const uint64_t two_dt_p01 = r[2];
    const uint64_t dt2_p11 = r[3];

    const uint64_t xp = fpu->add(s[SL_X], dt_v);
    const uint64_t pp00 = fpu->add(
        fpu->add(fpu->add(s[SL_P00], two_dt_p01), dt2_p11), KONST[KC_Q]);
    const uint64_t pp01 = fpu->add(s[SL_P01], dt_p11);
    const uint64_t pp11 = fpu->add(s[SL_P11], KONST[KC_Q]);
    const uint64_t den = fpu->add(pp00, KONST[KC_R]);
    const uint64_t k0 = fpu->div(pp00, den);
    const uint64_t k1 = fpu->div(pp01, den);
    const uint64_t err = fpu->sub(z, xp);
    const uint64_t one_minus_k0 = fpu->sub(KONST[KC_ONE], k0);
    s[SL_X] = fpu->add(xp, fpu->mul(k0, err));
    s[SL_V] = fpu->add(s[SL_V], fpu->mul(k1, err));

    a[0] = one_minus_k0; b[0] = pp00;
    a[1] = one_minus_k0; b[1] = pp01;
    a[2] = k1;           b[2] = pp01;
    mul_group(fpu, hybrid, a, b, r, 3);
    s[SL_P00] = r[0];
    s[SL_P01] = r[1];
    s[SL_P11] = fpu->sub(pp11, r[2]);
    fpga_calls += 16;  // the single-call operations above
}

static void solve_fpga_single(FloatMega328P_Host *fpu, uint8_t nf, bool hybrid) {
    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        for (uint8_t f = 0; f < nf; ++f) {
            fpga_step_single(fpu, f, ZTAB[z_index(it, f)], hybrid);
        }
    }
}

static inline uint64_t fetch(uint8_t f, uint8_t index) {
    return index < SLOT_COUNT ? POOL[f][index] : KONST[index - SLOT_COUNT];
}

static void run_stage(FloatMega328P_Host *fpu, uint8_t nf, uint8_t stage) {
    // Arrays relocated to local stack scope to avoid .rodata corruption
    const OpDesc STAGE_OPS[] = {
        // stage 1
        {OP_MUL, K_DT, SL_V, SL_T0},      
        {OP_MUL, K_DT, SL_P11, SL_T1},    
        {OP_MUL, K_2DT, SL_P01, SL_T2},   
        {OP_MUL, K_DT2, SL_P11, SL_T3},   
        {OP_ADD, SL_P11, K_Q, SL_T4},     
        // stage 2
        {OP_ADD, SL_X, SL_T0, SL_T5},     
        {OP_ADD, SL_P00, SL_T2, SL_T6},   
        {OP_ADD, SL_P01, SL_T1, SL_T7},   
        // stage 3
        {OP_ADD, SL_T6, SL_T3, SL_T8},    
        {OP_SUB, SL_Z, SL_T5, SL_T9},     
        // stage 4
        {OP_ADD, SL_T8, K_Q, SL_T10},     
        // stage 5
        {OP_ADD, SL_T10, K_R, SL_T11},    
        // stage 6
        {OP_DIV, SL_T10, SL_T11, SL_T0},  
        {OP_DIV, SL_T7, SL_T11, SL_T1},   
        // stage 7
        {OP_SUB, K_ONE, SL_T0, SL_T2},    
        {OP_MUL, SL_T0, SL_T9, SL_T3},    
        {OP_MUL, SL_T1, SL_T9, SL_T6},    
        {OP_MUL, SL_T1, SL_T7, SL_T8},    
        // stage 8
        {OP_ADD, SL_T5, SL_T3, SL_X},     
        {OP_ADD, SL_V, SL_T6, SL_V},      
        {OP_MUL, SL_T2, SL_T10, SL_P00},  
        {OP_MUL, SL_T2, SL_T7, SL_P01},   
        {OP_SUB, SL_T4, SL_T8, SL_P11},   
    };
    const uint8_t STAGE_FIRST[] = {0, 5, 8, 10, 11, 12, 14, 18, 23};

    const uint8_t first = STAGE_FIRST[stage];
    const uint8_t per_filter = STAGE_FIRST[stage + 1] - first;
    uint64_t a[MAX_BATCH];
    uint64_t b[MAX_BATCH];
    uint64_t r[MAX_BATCH];
    uint8_t ops[MAX_BATCH];
    uint8_t filter_of[MAX_BATCH];
    uint8_t dest_of[MAX_BATCH];
    uint8_t f = 0;
    uint8_t j = 0;

    while (f < nf) {
        uint8_t count = 0;
        while (count < MAX_BATCH && f < nf) {
            const OpDesc &d = STAGE_OPS[first + j];
            a[count] = fetch(f, d.a);
            b[count] = fetch(f, d.b);
            ops[count] = d.op;
            filter_of[count] = f;
            dest_of[count] = d.dst;
            ++count;
            if (++j == per_filter) {
                j = 0;
                ++f;
            }
        }
        run_batch(fpu, a, b, ops, r, count);
        for (uint8_t t = 0; t < count; ++t) {
            POOL[filter_of[t]][dest_of[t]] = r[t];
        }
    }
}

static void solve_fpga_batched(FloatMega328P_Host *fpu, uint8_t nf) {
    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        for (uint8_t f = 0; f < nf; ++f) {
            POOL[f][SL_Z] = ZTAB[z_index(it, f)];
        }
        for (uint8_t stage = 0; stage < STAGE_COUNT; ++stage) {
            run_stage(fpu, nf, stage);
        }
    }
}

static void print_state(const char *label, uint8_t nf) {
    UART::print(label);
    if (nf == 0) {
        UART::print("\r\n");
        return;
    }
    for (uint8_t f = 0; f < nf; ++f) {
        for (uint8_t field = 0; field < 5; ++field) {
            FloatMega328P_Host::print_hex64(POOL[f][field]);
            UART::print(f + 1 == nf && field == 4 ? "\r\n" : ",");
        }
    }
}

static void print_field(const char *label, uint32_t value) {
    UART::print(label);
    UART::print(value);
    UART::print("\r\n");
}

int main(void) {
    const uint8_t SIZES[] = {1, 2, 4};
    
    /*
     * flash-kalman flashes first and starts Python second. Wait 8 seconds
     * BEFORE calling fpu.init() to ensure the FPGA coprocessor has fully 
     * booted and won't drive the AVR SPI peripheral into a slave fault.
     */
    _delay_ms(8000);

    FloatMega328P_Host fpu;
    fpu.init();

    init_tables();

    UART::print("KALMAN_BENCHMARK_START\r\n");
    UART::print("MODEL: 2-state constant-velocity\r\n");
    print_field("BATCH_LIMIT: ", MAX_BATCH);
    print_field("ITERATIONS: ", ITERATIONS);
    print_field("REPEATS: ", REPEATS);

    for (uint8_t s = 0; s < sizeof(SIZES); ++s) {
        const uint8_t nf = SIZES[s];
        uint32_t native_us = 0;
        uint32_t sequential_us = 0;
        uint32_t hybrid_us = 0;
        uint32_t offload_us = 0;
        uint32_t hybrid_calls = 0;
        uint32_t offload_calls = 0;

        UART::print("CASE_START: ");
        UART::print((uint32_t)nf);
        UART::print("\r\n");

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_filters(nf);
            const uint32_t start = Timer::micros();
            solve_native(nf);
            native_us += Timer::micros() - start;
        }
        print_state("NATIVE_STATE:", nf);

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_filters(nf);
            const uint32_t start = Timer::micros();
            solve_fpga_single(&fpu, nf, false);
            sequential_us += Timer::micros() - start;
        }
        failed |= (fpu.get_status() != 0);
        print_state("SEQUENTIAL_STATE:", nf);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_filters(nf);
            const uint32_t start = Timer::micros();
            solve_fpga_single(&fpu, nf, true);
            hybrid_us += Timer::micros() - start;
        }
        hybrid_calls = fpga_calls / REPEATS;
        failed |= (fpu.get_status() != 0);
        print_state("HYBRID_STATE:", nf);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_filters(nf);
            const uint32_t start = Timer::micros();
            solve_fpga_batched(&fpu, nf);
            offload_us += Timer::micros() - start;
        }
        offload_calls = fpga_calls / REPEATS;
        failed |= (fpu.get_status() != 0);
        print_state("OFFLOAD_STATE:", nf);

        print_field("OPS: ", (uint32_t)OPS_PER_STEP * nf * ITERATIONS);
        print_field("HYBRID_CALLS: ", hybrid_calls);
        print_field("OFFLOAD_CALLS: ", offload_calls);
        print_field("NATIVE_US: ", native_us / REPEATS);
        print_field("SEQUENTIAL_US: ", sequential_us / REPEATS);
        print_field("HYBRID_US: ", hybrid_us / REPEATS);
        print_field("OFFLOAD_US: ", offload_us / REPEATS);
        print_field("CASE_END: ", nf);
    }

    if (failed) {
        UART::print("BENCHMARK_STATUS_ERROR\r\n");
    }
    UART::print("KALMAN_BENCHMARK_END\r\n");

    while (1) {
    }
}