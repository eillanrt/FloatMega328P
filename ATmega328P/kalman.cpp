#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/delay.h>

#include "lib/FloatMega328P_Host.hpp"
#include "lib/Timer/Timer.hpp"
#include "lib/UART/UART.hpp"

#ifndef MAX_BATCH
#define MAX_BATCH 8
#endif
#ifndef REPEATS
#define REPEATS 5
#endif

static const uint8_t ITERATIONS = 64;
static const uint8_t MAX_FILTERS = 4;
static const uint8_t Z_TABLE_SIZE = 32;

static const uint8_t OP_ADD = 0;
static const uint8_t OP_SUB = 1;
static const uint8_t OP_MUL = 2;
static const uint8_t OP_DIV = 3;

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

// Stage tables live in flash. On AVR a plain "const" array is copied into SRAM.
static const OpDesc STAGE_OPS[] PROGMEM = {
    {OP_MUL, K_DT, SL_V, SL_T0},      {OP_MUL, K_DT, SL_P11, SL_T1},
    {OP_MUL, K_2DT, SL_P01, SL_T2},   {OP_MUL, K_DT2, SL_P11, SL_T3},
    {OP_ADD, SL_P11, K_Q, SL_T4},     {OP_ADD, SL_X, SL_T0, SL_T5},
    {OP_ADD, SL_P00, SL_T2, SL_T6},   {OP_ADD, SL_P01, SL_T1, SL_T7},
    {OP_ADD, SL_T6, SL_T3, SL_T8},    {OP_SUB, SL_Z, SL_T5, SL_T9},
    {OP_ADD, SL_T8, K_Q, SL_T10},     {OP_ADD, SL_T10, K_R, SL_T11},
    {OP_DIV, SL_T10, SL_T11, SL_T0},  {OP_DIV, SL_T7, SL_T11, SL_T1},
    {OP_SUB, K_ONE, SL_T0, SL_T2},    {OP_MUL, SL_T0, SL_T9, SL_T3},
    {OP_MUL, SL_T1, SL_T9, SL_T6},    {OP_MUL, SL_T1, SL_T7, SL_T8},
    {OP_ADD, SL_T5, SL_T3, SL_X},     {OP_ADD, SL_V, SL_T6, SL_V},
    {OP_MUL, SL_T2, SL_T10, SL_P00},  {OP_MUL, SL_T2, SL_T7, SL_P01},
    {OP_SUB, SL_T4, SL_T8, SL_P11},
};
static const uint8_t STAGE_FIRST[] PROGMEM = {0, 5, 8, 10, 11, 12, 14, 18, 23};

// Static allocations keep the call stack small.
static uint64_t POOL[MAX_FILTERS][SLOT_COUNT];
static uint64_t KONST[KC_COUNT];

static uint64_t stage_a[MAX_BATCH];
static uint64_t stage_b[MAX_BATCH];
static uint64_t stage_r[MAX_BATCH];
static uint8_t stage_ops[MAX_BATCH];
static uint8_t filter_of[MAX_BATCH];
static uint8_t dest_of[MAX_BATCH];
static uint32_t samples[REPEATS];

static_assert(MAX_BATCH >= 4, "hybrid path batches 4 multiplies");
static_assert(sizeof(POOL) + sizeof(KONST) + MAX_BATCH * 28 <= 900,
              "buffers leave too little SRAM for the stack");

static int16_t SEED = 0;   // must stay >= 0
static uint32_t fpga_calls = 0;
static bool failed = false;

// ---------- SRAM watermark ----------
extern uint8_t __heap_start;

static void paint_free_sram() {
    uint8_t *p = &__heap_start;
    uint8_t *limit = (uint8_t *)(SP - 64);
    while (p < limit) *p++ = 0xAA;
}

static uint16_t untouched_sram() {
    const uint8_t *p = &__heap_start;
    uint16_t n = 0;
    while (p < (const uint8_t *)RAMEND && *p == 0xAA) { ++p; ++n; }
    return n;
}

// ---------- helpers ----------
static inline double load(const uint64_t &bits) {
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline void store(uint64_t &bits, double value) {
    memcpy(&bits, &value, sizeof(bits));
}

static uint32_t median5(uint32_t values[REPEATS]) {
    for (uint8_t i = 1; i < REPEATS; ++i) {
        uint32_t key = values[i];
        int8_t j = i - 1;
        while (j >= 0 && values[j] > key) {
            values[j + 1] = values[j];
            --j;
        }
        values[j + 1] = key;
    }
    return values[REPEATS / 2];
}

// z = 0.75 + n/128 = (96 + n)/128, built directly as IEEE-754 double bits.
// Bit-identical to the Python reference, with no 256-byte table.
static uint64_t z_bits(uint8_t iteration, uint8_t filter) {
    const uint8_t k = (uint8_t)((iteration + 5 * filter) & (Z_TABLE_SIZE - 1));
    const uint8_t n = (uint8_t)((k * 73 + SEED) & 127);
    const uint8_t v = (uint8_t)(96 + n);          // 96..223
    const bool ge1 = v >= 128;
    const uint8_t p = ge1 ? 7 : 6;                // highest set bit of v
    const uint64_t exponent = ge1 ? 1023 : 1022;
    const uint64_t frac = (uint64_t)(uint8_t)(v - (1 << p));
    return (exponent << 52) | (frac << (52 - p));
}

static void init_tables() {
    store(KONST[KC_DT], DT);
    store(KONST[KC_2DT], TWO_DT);
    store(KONST[KC_DT2], DT2);
    store(KONST[KC_Q], PROCESS_NOISE);
    store(KONST[KC_R], MEASUREMENT_NOISE);
    store(KONST[KC_ONE], 1.0 + (double)SEED);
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

// ---------- native ----------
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
            const uint64_t zb = z_bits(it, f);
            native_step(f, load(zb));
        }
    }
}

// ---------- FPGA, batch plumbing ----------
static void run_batch(FloatMega328P_Host *fpu, const uint64_t *a, const uint64_t *b,
                      const uint8_t *ops, uint64_t *results, uint8_t count) {
    uint8_t statuses[MAX_BATCH];
    memset(statuses, 0, sizeof(statuses));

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
    static const uint8_t MUL_OPS[4] = {OP_MUL, OP_MUL, OP_MUL, OP_MUL};  // must be in SRAM
    if (hybrid) {
        run_batch(fpu, a, b, MUL_OPS, r, count);
    } else {
        for (uint8_t t = 0; t < count; ++t) {
            r[t] = fpu->mul(a[t], b[t]);
        }
        fpga_calls += count;
    }
}

// ---------- FPGA, per-filter paths (sequential / hybrid) ----------
// Temporaries live in static storage (stage buffers + POOL temp slots), so this
// function uses almost no stack. Operation order is identical to the reference.
static void fpga_step_single(FloatMega328P_Host *fpu, uint8_t f, uint64_t z, bool hybrid) {
    uint64_t *s = POOL[f];
    uint64_t *a = stage_a, *b = stage_b, *r = stage_r;

    a[0] = KONST[KC_DT];  b[0] = s[SL_V];
    a[1] = KONST[KC_DT];  b[1] = s[SL_P11];
    a[2] = KONST[KC_2DT]; b[2] = s[SL_P01];
    a[3] = KONST[KC_DT2]; b[3] = s[SL_P11];
    mul_group(fpu, hybrid, a, b, r, 4);   // r0=dt*v r1=dt*p11 r2=2dt*p01 r3=dt2*p11

    s[SL_T5]  = fpu->add(s[SL_X], r[0]);                     // xp
    s[SL_T6]  = fpu->add(s[SL_P00], r[2]);
    s[SL_T6]  = fpu->add(s[SL_T6], r[3]);
    s[SL_T10] = fpu->add(s[SL_T6], KONST[KC_Q]);             // pp00
    s[SL_T7]  = fpu->add(s[SL_P01], r[1]);                   // pp01
    s[SL_T4]  = fpu->add(s[SL_P11], KONST[KC_Q]);            // pp11
    s[SL_T11] = fpu->add(s[SL_T10], KONST[KC_R]);            // den
    s[SL_T0]  = fpu->div(s[SL_T10], s[SL_T11]);              // k0
    s[SL_T1]  = fpu->div(s[SL_T7], s[SL_T11]);               // k1
    s[SL_T9]  = fpu->sub(z, s[SL_T5]);                       // err
    s[SL_T2]  = fpu->sub(KONST[KC_ONE], s[SL_T0]);           // 1-k0
    s[SL_X]   = fpu->add(s[SL_T5], fpu->mul(s[SL_T0], s[SL_T9]));
    s[SL_V]   = fpu->add(s[SL_V],  fpu->mul(s[SL_T1], s[SL_T9]));

    a[0] = s[SL_T2]; b[0] = s[SL_T10];
    a[1] = s[SL_T2]; b[1] = s[SL_T7];
    a[2] = s[SL_T1]; b[2] = s[SL_T7];
    mul_group(fpu, hybrid, a, b, r, 3);
    s[SL_P00] = r[0];
    s[SL_P01] = r[1];
    s[SL_P11] = fpu->sub(s[SL_T4], r[2]);
    fpga_calls += 16;
}

static void solve_fpga_single(FloatMega328P_Host *fpu, uint8_t nf, bool hybrid) {
    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        for (uint8_t f = 0; f < nf; ++f) {
            fpga_step_single(fpu, f, z_bits(it, f), hybrid);
        }
    }
}

// ---------- FPGA, fully batched ----------
static inline uint64_t fetch(uint8_t f, uint8_t index) {
    return index < SLOT_COUNT ? POOL[f][index] : KONST[index - SLOT_COUNT];
}

static void run_stage(FloatMega328P_Host *fpu, uint8_t nf, uint8_t stage) {
    const uint8_t first = pgm_read_byte(&STAGE_FIRST[stage]);
    const uint8_t per_filter = pgm_read_byte(&STAGE_FIRST[stage + 1]) - first;
    uint8_t f = 0, j = 0;

    while (f < nf) {
        uint8_t count = 0;
        while (count < MAX_BATCH && f < nf) {
            OpDesc d;
            memcpy_P(&d, &STAGE_OPS[first + j], sizeof(d));
            stage_a[count] = fetch(f, d.a);
            stage_b[count] = fetch(f, d.b);
            stage_ops[count] = d.op;
            filter_of[count] = f;
            dest_of[count] = d.dst;
            ++count;
            if (++j == per_filter) { j = 0; ++f; }
        }
        run_batch(fpu, stage_a, stage_b, stage_ops, stage_r, count);
        for (uint8_t t = 0; t < count; ++t) {
            POOL[filter_of[t]][dest_of[t]] = stage_r[t];
        }
    }
}

static void solve_fpga_batched(FloatMega328P_Host *fpu, uint8_t nf) {
    for (uint8_t it = 0; it < ITERATIONS; ++it) {
        for (uint8_t f = 0; f < nf; ++f) {
            POOL[f][SL_Z] = z_bits(it, f);
        }
        for (uint8_t stage = 0; stage < STAGE_COUNT; ++stage) {
            run_stage(fpu, nf, stage);
        }
    }
}

// ---------- output (all labels in flash) ----------
static void print_state(PGM_P label, uint8_t nf) {
    UART::print_P(label);
    for (uint8_t f = 0; f < nf; ++f) {
        for (uint8_t field = 0; field < 5; ++field) {
            FloatMega328P_Host::print_hex64(POOL[f][field]);
            if (f + 1 == nf && field == 4) {
                UART::send_byte('\r');
                UART::send_byte('\n');
            } else {
                UART::send_byte(',');
            }
        }
    }
}

static void print_field(PGM_P label, uint32_t value) {
    UART::print_P(label);
    UART::print(value);
    UART::send_byte('\r');
    UART::send_byte('\n');
}

int main(void) {
    paint_free_sram();

    const uint8_t SIZES[] = {1, 2, 4};

    _delay_ms(8000);
    FloatMega328P_Host fpu;
    fpu.init();
    init_tables();

    UART::print_P(PSTR("KALMAN_BENCHMARK_START\r\n"));
    print_field(PSTR("BATCH_LIMIT: "), MAX_BATCH);
    print_field(PSTR("ITERATIONS: "), ITERATIONS);
    print_field(PSTR("REPEATS: "), REPEATS);

    for (uint8_t s = 0; s < sizeof(SIZES); ++s) {
        const uint8_t nf = SIZES[s];
        UART::print_P(PSTR("CASE_START: "));
        UART::print((uint32_t)nf);
        UART::print_P(PSTR("\r\n"));

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_filters(nf);
            const uint32_t start = Timer::micros();
            solve_native(nf);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t native_us = median5(samples);
        print_state(PSTR("NATIVE_STATE:"), nf);

        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_filters(nf);
            const uint32_t start = Timer::micros();
            solve_fpga_single(&fpu, nf, false);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t sequential_us = median5(samples);
        print_state(PSTR("SEQUENTIAL_STATE:"), nf);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_filters(nf);
            const uint32_t start = Timer::micros();
            solve_fpga_single(&fpu, nf, true);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t hybrid_us = median5(samples);
        const uint32_t hybrid_calls = fpga_calls / REPEATS;
        print_state(PSTR("HYBRID_STATE:"), nf);

        fpga_calls = 0;
        for (uint8_t rep = 0; rep < REPEATS; ++rep) {
            init_filters(nf);
            const uint32_t start = Timer::micros();
            solve_fpga_batched(&fpu, nf);
            samples[rep] = Timer::elapsed_micros(start, Timer::micros());
        }
        const uint32_t offload_us = median5(samples);
        const uint32_t offload_calls = fpga_calls / REPEATS;
        print_state(PSTR("OFFLOAD_STATE:"), nf);

        print_field(PSTR("OPS: "), (uint32_t)OPS_PER_STEP * nf * ITERATIONS);
        print_field(PSTR("HYBRID_CALLS: "), hybrid_calls);
        print_field(PSTR("OFFLOAD_CALLS: "), offload_calls);
        print_field(PSTR("NATIVE_US: "), native_us);
        print_field(PSTR("SEQUENTIAL_US: "), sequential_us);
        print_field(PSTR("HYBRID_US: "), hybrid_us);
        print_field(PSTR("OFFLOAD_US: "), offload_us);
        print_field(PSTR("CASE_END: "), nf);
    }

    print_field(PSTR("MIN_FREE_SRAM: "), untouched_sram());

    if (failed) {
        UART::print_P(PSTR("BENCHMARK_STATUS_ERROR\r\n"));
    }
    UART::print_P(PSTR("KALMAN_BENCHMARK_END\r\n"));

    while (1) {}
}