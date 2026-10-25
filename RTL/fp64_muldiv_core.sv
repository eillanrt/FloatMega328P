// fp64_muldiv_core
// FSM-based floating-point multiply / divide using ONE shared multiplier.
//
// Operand format (2-bit tag + sign + exponent + fraction):
//   tag: 00 = zero, 01 = normal, 10 = inf, 11 = NaN
//
// Multiply: Ma * Mb, normalize, round.
// Divide  : Newton-Raphson reciprocal r ~ 1/Mb, q ~ Ma*r,
//           then fix q by +/-1 using the exact remainder, round.
module fp64_muldiv_core #(
    parameter int WE       = 11,   // exponent width
    parameter int WF       = 52,   // fraction width
    parameter int MULT_LAT = 4,    // multiplier pipeline depth
    parameter int NR_ITERS = 0     // Newton-Raphson steps (0 = auto)
)(
    input  logic                clk,
    input  logic                rst,          // synchronous reset
    input  logic                start,        // pulse while ready=1
    input  logic                is_div,       // 0 = multiply, 1 = divide
    input  logic [WE+WF+2:0]    A,
    input  logic [WE+WF+2:0]    B,
    output logic                ready,        // high in IDLE
    output logic                done,         // 1-cycle pulse, R valid
    output logic [WE+WF+2:0]    R,
    output logic                div_by_zero
);
    // ---------------- sizes ----------------
    localparam int FP_W   = WE + WF + 3;       // full packed word
    localparam int MANT_W = WF + 1;            // mantissa with hidden 1
    localparam int PROD_W = 2 * MANT_W;        // product width
    localparam int BIAS   = (1 << (WE-1)) - 1; // exponent bias
    localparam int EMAX   = (1 << WE) - 1;     // all-ones exponent (overflow)
 
    // Number of Newton-Raphson steps needed for MANT_W bits (precision doubles per step)
    function automatic int calc_nr_iters(input int mant_w);
        int k;
        int bits;
        k = 0; bits = 4;
        while (bits < mant_w + 2) begin bits = bits * 2; k++; end
        return k;
    endfunction
    localparam int NR_STEPS = (NR_ITERS == 0) ? calc_nr_iters(MANT_W) : NR_ITERS;
 
    // Seed r0 = C0 - C1*Mb, with C0 = 24/17 and C1 = 8/17 (scaled by 2^MANT_W, rounded)
    localparam logic [127:0]      C0_FULL = ((128'd24 << MANT_W) + 128'd8) / 128'd17;
    localparam logic [127:0]      C1_FULL = ((128'd8  << MANT_W) + 128'd8) / 128'd17;
    localparam logic [MANT_W+1:0] SEED_C0 = C0_FULL[MANT_W+1:0];
    localparam logic [MANT_W-1:0] SEED_C1 = C1_FULL[MANT_W-1:0];
 
    // synthesis translate_off
    initial begin
        if (WF < 4)
            $error("fp64_muldiv_core: WF too small");
        if (NR_STEPS < 1)
            $error("fp64_muldiv_core: need at least one NR step");
        if (MULT_LAT > 255)
            $error("fp64_muldiv_core: MULT_LAT too large");
    end
    // synthesis translate_on
 
    localparam logic [7:0] MULT_LAT_8 = 8'(MULT_LAT);
 
    // Canonical quiet NaN
    localparam logic [FP_W-1:0] NAN_RESULT = {2'b11, 1'b0, {WE{1'b1}}, 1'b1, {(WF-1){1'b0}}};
 
    // ---------------- unpack inputs ----------------
    logic [1:0]        tag_a, tag_b;
    logic              sign_a, sign_b;
    logic [WE-1:0]     exp_a, exp_b;
    logic [MANT_W-1:0] mant_a, mant_b;      // with hidden 1
    assign tag_a  = A[FP_W-1:FP_W-2];
    assign tag_b  = B[FP_W-1:FP_W-2];
    assign sign_a = A[WE+WF];
    assign sign_b = B[WE+WF];
    assign exp_a  = A[WE+WF-1:WF];
    assign exp_b  = B[WE+WF-1:WF];
    assign mant_a = {1'b1, A[WF-1:0]};
    assign mant_b = {1'b1, B[WF-1:0]};
 
    // ---------------- shared multiplier ----------------
    logic [MANT_W-1:0] mult_a, mult_b;      // operands (set by FSM)
    logic [PROD_W-1:0] mult_out;            // multiplier output (after MULT_LAT)
 
    fp64_mant_multiplier #(.W(MANT_W), .LAT(MULT_LAT)) u_mant_mult (
        .clk(clk), .a(mult_a), .b(mult_b), .result(mult_out)
    );
 
    // ---------------- FSM ----------------
    typedef enum logic [3:0] {
        ST_IDLE,        // wait for start, handle special cases, launch 1st multiply
        ST_WAIT_MULT,   // wait MULT_LAT cycles, latch product, go to return_state
        ST_MUL_NORM,    // mul: normalize product, get round bit
        ST_DIV_SEED,    // div: r0 = 24/17 - 8/17*Mb
        ST_DIV_NR_W,    // div: w = 2 - Mb*r, launch r*w
        ST_DIV_NR_R,    // div: r = r*w, repeat NR_STEPS times
        ST_DIV_QEST,    // div: q = Ma*r (clamped), launch q*Mb
        ST_DIV_REM,     // div: remainder = N - q*Mb
        ST_DIV_FIX,     // div: fix q by +/-1 until 0 <= rem < Mb, get round bit
        ST_ROUND_PACK   // add round bit, overflow/underflow check, pack R
    } state_t;
 
    state_t state, return_state;            // return_state: where ST_WAIT_MULT goes next
 
    // ---------------- registers ----------------
    logic [7:0]            lat_cnt;         // multiplier wait counter
    logic [7:0]            nr_iter;         // Newton-Raphson step counter
    logic [PROD_W-1:0]     mult_prod;       // latched multiplier result
    logic                  sign_res;        // result sign
    logic [MANT_W-1:0]     mant_a_reg;      // Ma held during divide
    logic [MANT_W-1:0]     mant_b_reg;      // Mb held during divide
    logic                  a_ge_b;          // Ma >= Mb (decides quotient scaling)
    logic [MANT_W-1:0]     recip;           // reciprocal estimate ~ 1/Mb
    logic [MANT_W-1:0]     quot;            // quotient (estimate, then corrected)
    logic [PROD_W-1:0]     numer;           // Ma << (MANT_W-1) or Ma << MANT_W
    logic signed [PROD_W+1:0] remainder;    // numer - quot*Mb (signed)
    logic [MANT_W-1:0]     sig_trunc;       // result mantissa before rounding
    logic                  round_up;        // round-to-nearest-even decision
    logic signed [WE+1:0]  exp_raw;         // result exponent before rounding
 
    assign ready = (state == ST_IDLE);
 
    // ---------------- combinational helpers ----------------
    // Newton-Raphson
    logic [MANT_W+1:0] recip_seed;          // r0 from seed product
    logic [MANT_W-1:0] mb_r_hi;             // Mb*r / 2^MANT_W (~1.0)
    logic [MANT_W:0]   nr_w;                // w = 2 - Mb*r
    logic [MANT_W-1:0] recip_next;          // r*w, clamped
 
    assign recip_seed = SEED_C0 - {1'b0, mult_prod[PROD_W-1:MANT_W-1]};
    assign mb_r_hi    = mult_prod[PROD_W-1:MANT_W];
    assign nr_w       = {1'b1, {MANT_W{1'b0}}} - {1'b0, mb_r_hi};
    assign recip_next = mult_prod[PROD_W-1] ? {MANT_W{1'b1}} : mult_prod[PROD_W-2:MANT_W-1];
 
    // Quotient estimate: scale depends on Ma >= Mb, clamp to [1.0, 2.0)
    logic [PROD_W-1:0] quot_raw;
    logic [MANT_W-1:0] quot_clamped;
    assign quot_raw = a_ge_b ? (mult_prod >> MANT_W) : (mult_prod >> (MANT_W-1));
    assign quot_clamped = (quot_raw > {{(PROD_W-MANT_W){1'b0}}, {MANT_W{1'b1}}}) ? {MANT_W{1'b1}} :
                          (quot_raw < {{(PROD_W-MANT_W){1'b0}}, 1'b1, {(MANT_W-1){1'b0}}}) ? {1'b1, {(MANT_W-1){1'b0}}} :
                          quot_raw[MANT_W-1:0];
 
    // Remainder correction (ST_DIV_FIX)
    logic signed [PROD_W+1:0] mb_ext, rem_minus_mb, rem_plus_mb;
    assign mb_ext       = $signed({{(PROD_W+2-MANT_W){1'b0}}, mant_b_reg});
    assign rem_minus_mb = remainder - mb_ext;   // used when q is too small
    assign rem_plus_mb  = remainder + mb_ext;   // used when q is too big
 
    // Round-to-nearest-even for divide: compare 2*rem against Mb
    logic [MANT_W:0] twice_rem;
    logic            div_round_up;
    assign twice_rem    = {remainder[MANT_W-1:0], 1'b0};
    assign div_round_up = (twice_rem > {1'b0, mant_b_reg}) ||
                          ((twice_rem == {1'b0, mant_b_reg}) && quot[0]);
 
    // Final rounding and exponent adjust (ST_ROUND_PACK)
    logic [MANT_W:0]      sig_sum;
    logic                 round_carry;      // rounding overflowed mantissa to 2.0
    logic signed [WE+1:0] exp_final;
    assign sig_sum     = {1'b0, sig_trunc} + {{MANT_W{1'b0}}, round_up};
    assign round_carry = sig_sum[MANT_W];
    assign exp_final   = exp_raw + $signed({{(WE+1){1'b0}}, round_carry});
 
    // synthesis translate_off
    // Simulation-only: count how many +/-1 fixes ST_DIV_FIX needs (should be small)
    int fix_cnt = 0;
    int fix_max = 0;
    always_ff @(posedge clk) begin
        if (rst || state == ST_IDLE) begin
            fix_cnt <= 0;
        end else if (state == ST_DIV_FIX && (remainder[PROD_W+1] || !rem_minus_mb[PROD_W+1])) begin
            fix_cnt <= fix_cnt + 1;
            if (fix_cnt + 1 > fix_max) fix_max <= fix_cnt + 1;
            if (fix_cnt + 1 > 8)
                $warning("fp64_muldiv_core: %0d corrections in ST_DIV_FIX, estimate is off", fix_cnt + 1);
        end
    end
    // synthesis translate_on
 
    // ---------------- main FSM ----------------
    always_ff @(posedge clk) begin
        if (rst) begin
            state        <= ST_IDLE;
            return_state <= ST_IDLE;
            done         <= 1'b0;
            div_by_zero  <= 1'b0;
            R            <= '0;
            lat_cnt      <= '0;
            nr_iter      <= '0;
        end else begin
            done        <= 1'b0;            // default: pulses are 1 cycle
            div_by_zero <= 1'b0;
 
            case (state)
            // ---- IDLE: capture operands, handle special cases, start 1st multiply ----
            ST_IDLE: if (start) begin
                sign_res   <= sign_a ^ sign_b;
                mant_a_reg <= mant_a;
                mant_b_reg <= mant_b;
                a_ge_b     <= (mant_a >= mant_b);
                numer      <= (mant_a >= mant_b) ? {1'b0, mant_a, {(MANT_W-1){1'b0}}}
                                                 : {mant_a, {MANT_W{1'b0}}};
                nr_iter    <= '0;
 
                if (tag_a[1] | tag_b[1]) begin                     // NaN / Inf input -> NaN
                    R    <= NAN_RESULT;
                    done <= 1'b1;
                end else if (is_div && tag_b == 2'b00) begin       // x/0 -> Inf, 0/0 -> NaN
                    div_by_zero <= 1'b1;
                    done        <= 1'b1;
                    R <= (tag_a == 2'b00) ? NAN_RESULT
                                          : {2'b10, sign_a ^ sign_b, {WE{1'b1}}, {WF{1'b0}}};
                end else if (tag_a == 2'b00 || tag_b == 2'b00) begin // 0*x, 0/x -> 0
                    R    <= {2'b00, sign_a ^ sign_b, {(WE+WF){1'b0}}};
                    done <= 1'b1;
                end else begin                                     // normal operands
                    lat_cnt <= MULT_LAT_8;
                    state   <= ST_WAIT_MULT;
                    if (is_div) begin
                        // exp = Ea - Eb + bias (-1 if Ma < Mb, since quotient < 1.0)
                        exp_raw <= $signed({2'b00, exp_a}) - $signed({2'b00, exp_b})
                                   + BIAS - ((mant_a >= mant_b) ? 0 : 1);
                        mult_a       <= mant_b;
                        mult_b       <= SEED_C1;                   // C1*Mb for the seed
                        return_state <= ST_DIV_SEED;
                    end else begin
                        exp_raw      <= $signed({2'b00, exp_a}) + $signed({2'b00, exp_b}) - BIAS;
                        mult_a       <= mant_a;
                        mult_b       <= mant_b;
                        return_state <= ST_MUL_NORM;
                    end
                end
            end
 
            // ---- WAIT_MULT: let the multiplier pipeline finish, latch product ----
            ST_WAIT_MULT: begin
                if (lat_cnt == 8'd0) begin
                    mult_prod <= mult_out;
                    state     <= return_state;
                end else
                    lat_cnt <= lat_cnt - 8'd1;
            end
 
            // ---- MUL_NORM: product is in [1,4); shift to [1,2) and compute round bit ----
            ST_MUL_NORM: begin
                if (mult_prod[PROD_W-1]) begin                     // product >= 2.0
                    sig_trunc <= mult_prod[PROD_W-1:MANT_W];
                    round_up  <= mult_prod[MANT_W-1] & ((|mult_prod[MANT_W-2:0]) | mult_prod[MANT_W]);
                    exp_raw   <= exp_raw + 1;
                end else begin                                     // product in [1.0, 2.0)
                    sig_trunc <= mult_prod[PROD_W-2:MANT_W-1];
                    round_up  <= mult_prod[MANT_W-2] & ((|mult_prod[MANT_W-3:0]) | mult_prod[MANT_W-1]);
                end
                state <= ST_ROUND_PACK;
            end
 
            // ---- DIV_SEED: r0 from C0 - C1*Mb, then launch Mb*r0 ----
            ST_DIV_SEED: begin
                recip    <= recip_seed[MANT_W-1:0];
                mult_a   <= mant_b_reg;
                mult_b   <= recip_seed[MANT_W-1:0];
                lat_cnt  <= MULT_LAT_8;
                return_state <= ST_DIV_NR_W;
                state    <= ST_WAIT_MULT;
            end
 
            // ---- DIV_NR_W: w = 2 - Mb*r, launch r*w ----
            ST_DIV_NR_W: begin
                mult_a   <= recip;
                mult_b   <= nr_w[MANT_W-1:0];
                lat_cnt  <= MULT_LAT_8;
                return_state <= ST_DIV_NR_R;
                state    <= ST_WAIT_MULT;
            end
 
            // ---- DIV_NR_R: r = r*w; loop again or move on to quotient ----
            ST_DIV_NR_R: begin
                recip    <= recip_next;
                nr_iter  <= nr_iter + 8'd1;
                mult_b   <= recip_next;
                lat_cnt  <= MULT_LAT_8;
                state    <= ST_WAIT_MULT;
                if ((nr_iter + 1) < NR_STEPS) begin
                    mult_a       <= mant_b_reg;                    // next step: Mb*r
                    return_state <= ST_DIV_NR_W;
                end else begin
                    mult_a       <= mant_a_reg;                    // done: Ma*r
                    return_state <= ST_DIV_QEST;
                end
            end
 
            // ---- DIV_QEST: q = Ma*r (clamped), launch q*Mb ----
            ST_DIV_QEST: begin
                quot     <= quot_clamped;
                mult_a   <= quot_clamped;
                mult_b   <= mant_b_reg;
                lat_cnt  <= MULT_LAT_8;
                return_state <= ST_DIV_REM;
                state    <= ST_WAIT_MULT;
            end
 
            // ---- DIV_REM: remainder = N - q*Mb ----
            ST_DIV_REM: begin
                remainder <= $signed({2'b00, numer}) - $signed({2'b00, mult_prod});
                state     <= ST_DIV_FIX;
            end
 
            // ---- DIV_FIX: nudge q by +/-1 until 0 <= remainder < Mb ----
            ST_DIV_FIX: begin
                if (remainder[PROD_W+1]) begin                     // rem < 0: q too big
                    quot      <= quot - 1'b1;
                    remainder <= rem_plus_mb;
                end else if (!rem_minus_mb[PROD_W+1]) begin        // rem >= Mb: q too small
                    quot      <= quot + 1'b1;
                    remainder <= rem_minus_mb;
                end else begin                                     // exact: q is final
                    sig_trunc <= quot;
                    round_up  <= div_round_up;
                    state     <= ST_ROUND_PACK;
                end
            end
 
            // ---- ROUND_PACK: round, check overflow/underflow, build result ----
            ST_ROUND_PACK: begin
                state <= ST_IDLE;
                done  <= 1'b1;
                if (exp_final >= EMAX)                             // overflow -> Inf
                    R <= {2'b10, sign_res, {WE{1'b1}}, {WF{1'b0}}};
                else if (exp_final <= 0)                           // underflow -> zero (flush-to-zero)
                    R <= {2'b00, sign_res, {(WE+WF){1'b0}}};
                else                                               // normal result
                    R <= {2'b01, sign_res, exp_final[WE-1:0],
                          (round_carry ? {WF{1'b0}} : sig_sum[WF-1:0])};
            end
 
            default: state <= ST_IDLE;
            endcase
        end
    end
endmodule
