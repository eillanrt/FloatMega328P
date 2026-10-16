// FP64 Iterative Multiplier/Divider Wrapper
// Handles both MUL (Opcode 10) and DIV (Opcode 11) using the shared DSP core.
// Flush-to-zero, exponent all-0s -> zero, all-1s -> unsupported, RNE.
// Variable latency (MULT_LAT=4, NR_ITERS=4): MUL ~8 cycles, DIV ~70 cycles. Confirm in sim.
// Handshake: i_valid is accepted when o_ready=1. o_valid is a one-cycle pulse.
// o_unsupported / o_overflow / o_underflow are LEVELS: read them when o_valid pulses.
// They hold until the next accepted op. o_div_by_zero is a one-cycle pulse with o_valid.

module FP64_MulDiv #(
    parameter int W_EXP   = 11,
    parameter int W_FRAC  = 52
) (
    input  logic                     i_clk,
    input  logic                     i_rst_n,        // async assert, sync deassert (synchronized inside)
    input  logic                     i_valid,
    input  logic [1+W_EXP+W_FRAC-1:0] i_operandX,
    input  logic [1+W_EXP+W_FRAC-1:0] i_operandY,
    input  logic [1:0]               i_opcode,  
    
    output logic [1+W_EXP+W_FRAC-1:0] o_result,
    output logic                     o_valid,
    output logic                     o_unsupported,
    output logic                     o_overflow,
    output logic                     o_underflow,
    output logic                     o_div_by_zero,
    output logic                     o_ready
);
    localparam int FP_Width    = 1 + W_EXP + W_FRAC; 
    localparam int FP_Int_Bits = FP_Width + 2;       

    // --- 0. Reset synchronizer (async assert, sync deassert) ---
    logic [1:0] rst_sync;
    logic       rst_n_s;
    always_ff @(posedge i_clk or negedge i_rst_n) begin
        if (!i_rst_n) rst_sync <= 2'b00;
        else          rst_sync <= {rst_sync[0], 1'b1};
    end
    assign rst_n_s = rst_sync[1];

    logic [FP_Width-1:0] x_sanitized, y_sanitized;
    logic                x_unsupported, y_unsupported;
    logic                x_is_zero, y_is_zero;

    // --- 1. Input Sanitization (Combinational) ---
    always_comb begin
        if (i_operandX[FP_Width-2 : W_FRAC] == {W_EXP{1'b0}}) begin
            x_sanitized   = {i_operandX[FP_Width-1], {(FP_Width-1){1'b0}}};
            x_unsupported = 1'b0; x_is_zero = 1'b1;
        end else if (i_operandX[FP_Width-2 : W_FRAC] == {W_EXP{1'b1}}) begin
            x_sanitized   = i_operandX;
            x_unsupported = 1'b1; x_is_zero = 1'b0;
        end else begin
            x_sanitized   = i_operandX;
            x_unsupported = 1'b0; x_is_zero = 1'b0;
        end

        if (i_operandY[FP_Width-2 : W_FRAC] == {W_EXP{1'b0}}) begin
            y_sanitized   = {i_operandY[FP_Width-1], {(FP_Width-1){1'b0}}};
            y_unsupported = 1'b0; y_is_zero = 1'b1;
        end else if (i_operandY[FP_Width-2 : W_FRAC] == {W_EXP{1'b1}}) begin
            y_sanitized   = i_operandY;
            y_unsupported = 1'b1; y_is_zero = 1'b0;
        end else begin
            y_sanitized   = i_operandY;
            y_unsupported = 1'b0; y_is_zero = 1'b0;
        end
    end

    // --- 2. Internal Tagged Format ---
    // 2-bit status tags: 00 = Zero, 01 = Normal, 10 = Infinity, 11 = NaN/Unsupported
    logic [FP_Int_Bits-1:0] floatOperand_x, floatOperand_y, floatMulDiv_out;
    assign floatOperand_x = x_is_zero ? {2'b00, x_sanitized} : x_unsupported ? {2'b11, x_sanitized} : {2'b01, x_sanitized};
    assign floatOperand_y = y_is_zero ? {2'b00, y_sanitized} : y_unsupported ? {2'b11, y_sanitized} : {2'b01, y_sanitized};

    // --- 3. Flag Latching for Variable Latency ---
    logic active_unsup;
    logic active_underflow_mask;
    logic active_dbz;
    always_ff @(posedge i_clk or negedge i_rst_n) begin
        if (!i_rst_n) begin
            active_unsup          <= 1'b0;
            active_underflow_mask <= 1'b0;
            active_dbz            <= 1'b0;
        end else if (i_valid && o_ready) begin
            active_unsup          <= x_unsupported | y_unsupported;
            active_underflow_mask <= (!x_is_zero && !y_is_zero);
            active_dbz            <= i_opcode[0] && y_is_zero && !x_is_zero && !x_unsupported;
        end
    end

    // --- 4. Custom FPU Core Instantiation ---
    fpu_mul_div_core_gen #(
        .WE(11), 
        .WF(52), 
        .MULT_LAT(4),
        .NR_ITERS(0)
    ) u_core (
        .clk         (i_clk),
        .rst         (~rst_n_s),
        .start       (i_valid),
        .is_div      (i_opcode[0]),
        .A           (floatOperand_x),
        .B           (floatOperand_y),
        .ready       (o_ready),
        .done        (o_valid),
        .R           (floatMulDiv_out),
        .div_by_zero (o_div_by_zero)
    );

    // --- 5. Output Parsing ---
    logic [1:0] out_tag;
    logic       out_sign, exp_all_ones, exp_all_zeros;
    logic       res_is_inf, res_is_zero;

    assign out_tag       = floatMulDiv_out[FP_Int_Bits-1 : FP_Int_Bits-2];
    assign out_sign      = floatMulDiv_out[FP_Width-1];
    assign exp_all_ones  = (floatMulDiv_out[FP_Width-2 : W_FRAC] == {W_EXP{1'b1}});
    assign exp_all_zeros = (floatMulDiv_out[FP_Width-2 : W_FRAC] == {W_EXP{1'b0}});

    assign res_is_inf  = (out_tag == 2'b10) || (out_tag == 2'b01 && exp_all_ones);
    assign res_is_zero = (out_tag == 2'b00) || (out_tag == 2'b01 && exp_all_zeros);

    always_comb begin
        if (out_tag == 2'b11)      
            o_result = {1'b0, {W_EXP{1'b1}}, 1'b1, {(W_FRAC-1){1'b0}}}; // NaN
        else if (res_is_inf)       
            o_result = {out_sign, {W_EXP{1'b1}}, {W_FRAC{1'b0}}};       // Inf
        else if (res_is_zero)      
            o_result = {out_sign, {(FP_Width-1){1'b0}}};                // Zero
        else                       
            o_result = floatMulDiv_out[FP_Width-1:0];                   // Normal
    end

    assign o_unsupported = active_unsup;
    assign o_overflow    = res_is_inf & ~active_dbz;
    assign o_underflow   = res_is_zero & active_underflow_mask;

endmodule


// Shared multiplier module.
module fp_shared_mult #(
    parameter int W   = 53,
    parameter int LAT = 0
)(
    input  logic             clk,
    input  logic [W-1:0]     X,
    input  logic [W-1:0]     Y,
    output logic [2*W-1:0]   R
);
    logic [2*W-1:0] p;
    assign p = X * Y;

    generate
        if (LAT == 0) begin : g_comb
            assign R = p;
        end else begin : g_pipe
            logic [2*W-1:0] pipe [LAT];
            always_ff @(posedge clk) begin
                pipe[0] <= p;
                for (int i = 1; i < LAT; i++) pipe[i] <= pipe[i-1];
            end
            assign R = pipe[LAT-1];
        end
    endgenerate
endmodule


// Core arithmetic generator module using 2-bit status tags (00=zero, 01=normal, 10=inf, 11=NaN)
module fpu_mul_div_core_gen #(
    parameter int WE       = 11,
    parameter int WF       = 52,
    parameter int MULT_LAT = 4,    // multiplier pipeline depth
    parameter int NR_ITERS = 0     // 0 = auto
)(
    input  logic                clk,
    input  logic                rst,
    input  logic                start,
    input  logic                is_div,
    input  logic [WE+WF+2:0]    A,
    input  logic [WE+WF+2:0]    B,
    output logic                ready,
    output logic                done,
    output logic [WE+WF+2:0]    R,
    output logic                div_by_zero
);
    localparam int W    = WE + WF + 3;
    localparam int MW   = WF + 1;          // mantissa with hidden 1
    localparam int PW   = 2 * MW;          // product width
    localparam int BIAS = (1 << (WE-1)) - 1;
    localparam int EMAX = (1 << WE) - 1;

    function automatic int auto_iters(input int mw);
        int k;
        int bits;
        k = 0; bits = 4;
        while (bits < mw + 2) begin bits = bits * 2; k++; end
        return k;
    endfunction
    localparam int NR_N = (NR_ITERS == 0) ? auto_iters(MW) : NR_ITERS;

    // seed constants: c0 = 24/17 and c1 = 8/17, scaled by 2^MW, rounded
    localparam logic [127:0] C0_FULL = ((128'd24 << MW) + 128'd8) / 128'd17;
    localparam logic [127:0] C1_FULL = ((128'd8  << MW) + 128'd8) / 128'd17;
    localparam logic [MW+1:0] C0_V = C0_FULL[MW+1:0];
    localparam logic [MW-1:0] C1_V = C1_FULL[MW-1:0];

    // synthesis translate_off
    initial begin
        if (WF < 4)
            $error("fpu_mul_div_core_gen: WF too small");
        if (NR_N < 1)
            $error("fpu_mul_div_core_gen: need at least one NR step");
        if (MULT_LAT > 255)
            $error("fpu_mul_div_core_gen: MULT_LAT too large");
    end
    // synthesis translate_on

    localparam logic [7:0] LAT8 = 8'(MULT_LAT);

    // ---------------- input fields ----------------
    logic [1:0]    ta, tb;
    logic          sa, sb;
    logic [WE-1:0] ea, eb;
    logic [MW-1:0] ma, mb;
    assign ta = A[W-1:W-2];
    assign tb = B[W-1:W-2];
    assign sa = A[WE+WF];
    assign sb = B[WE+WF];
    assign ea = A[WE+WF-1:WF];
    assign eb = B[WE+WF-1:WF];
    assign ma = {1'b1, A[WF-1:0]};
    assign mb = {1'b1, B[WF-1:0]};

    localparam logic [W-1:0] NAN_R = {2'b11, 1'b0, {WE{1'b1}}, 1'b1, {(WF-1){1'b0}}};

    // ---------------- shared multiplier ----------------
    logic [MW-1:0] mx, my;
    logic [PW-1:0] mult_r;

    fp_shared_mult #(.W(MW), .LAT(MULT_LAT)) u_mult (
        .clk(clk), .X(mx), .Y(my), .R(mult_r)
    );

    // ---------------- FSM ----------------
    typedef enum logic [3:0] {
        S_IDLE  = 4'd0,
        S_WAIT  = 4'd1,   
        S_MUL   = 4'd2,
        S_NR1   = 4'd3,   
        S_NR2   = 4'd4,   
        S_QEST  = 4'd5,   
        S_REM   = 4'd6,   
        S_CORR  = 4'd7,   
        S_ROUND = 4'd8,
        S_SEED  = 4'd9    
    } state_t;

    state_t state, ret;

    logic [7:0]    wait_cnt;
    logic [7:0]    iter;
    logic [PW-1:0] prod;
    logic          sgn_q;
    logic [MW-1:0] ma_q, mb_q;
    logic          ge_q;                 // Ma >= Mb
    logic [MW-1:0] r_q;                  // reciprocal estimate ~ 2^(PW-1)/Mb
    logic [MW-1:0] qe_q;
    logic [PW-1:0] n_q;                  // Ma << (MW-1) or Ma << MW
    logic signed [PW+1:0] rem_q;
    logic [MW-1:0] sig_pre;
    logic          rnd_up;
    logic signed [WE+1:0] exp_pre;

    assign ready = (state == S_IDLE);

    // --- combinational helpers ---
    logic [MW+1:0] r0_full;
    logic [MW-1:0] t_hi;
    logic [MW:0]   w_nr;
    logic [MW-1:0] r_nr;
    logic [PW-1:0] q_raw;
    logic [MW-1:0] q_clamped;
    logic [MW:0]   twice_rem;
    logic          round_up_div;

    assign r0_full = C0_V - {1'b0, prod[PW-1:MW-1]};
    assign t_hi    = prod[PW-1:MW];                                   // Mb*r / 2^MW  (~2^(MW-1))
    assign w_nr    = {1'b1, {MW{1'b0}}} - {1'b0, t_hi};               // 2 - Mb*r, scale 2^(MW-1)
    assign r_nr    = prod[PW-1] ? {MW{1'b1}} : prod[PW-2:MW-1];       // r*W / 2^(MW-1), clamped

    assign q_raw = ge_q ? (prod >> MW) : (prod >> (MW-1));
    assign q_clamped = (q_raw > {{(PW-MW){1'b0}}, {MW{1'b1}}}) ? {MW{1'b1}} :
                       (q_raw < {{(PW-MW){1'b0}}, 1'b1, {(MW-1){1'b0}}}) ? {1'b1, {(MW-1){1'b0}}} :
                       q_raw[MW-1:0];

    // S_CORR logic
    logic signed [PW+1:0] mb_ext, rem_sub, rem_add;
    assign mb_ext  = $signed({{(PW+2-MW){1'b0}}, mb_q});
    assign rem_sub = rem_q - mb_ext;
    assign rem_add = rem_q + mb_ext;

    assign twice_rem    = {rem_q[MW-1:0], 1'b0};
    assign round_up_div = (twice_rem > {1'b0, mb_q}) ||
                          ((twice_rem == {1'b0, mb_q}) && qe_q[0]);

    // --- final pack ---
    logic [MW:0]          sig_sum;
    logic                 carry;
    logic signed [WE+1:0] e_fin;
    assign sig_sum = {1'b0, sig_pre} + {{MW{1'b0}}, rnd_up};
    assign carry   = sig_sum[MW];
    assign e_fin   = exp_pre + $signed({{(WE+1){1'b0}}, carry});

    // synthesis translate_off
    int corr_cnt = 0;
    int corr_max = 0;
    always_ff @(posedge clk) begin
        if (rst || state == S_IDLE) begin
            corr_cnt <= 0;
        end else if (state == S_CORR && (rem_q[PW+1] || !rem_sub[PW+1])) begin
            corr_cnt <= corr_cnt + 1;
            if (corr_cnt + 1 > corr_max) corr_max <= corr_cnt + 1;
            if (corr_cnt + 1 > 8)
                $warning("fpu_mul_div_core_gen: %0d corrections in S_CORR, estimate is off", corr_cnt + 1);
        end
    end
    // synthesis translate_on

    always_ff @(posedge clk) begin
        if (rst) begin
            state       <= S_IDLE;
            ret         <= S_IDLE;
            done        <= 1'b0;
            div_by_zero <= 1'b0;
            R           <= '0;
            wait_cnt    <= '0;
            iter        <= '0;
        end else begin
            done        <= 1'b0;
            div_by_zero <= 1'b0;

            case (state)
            S_IDLE: if (start) begin
                sgn_q <= sa ^ sb;
                ma_q  <= ma;
                mb_q  <= mb;
                ge_q  <= (ma >= mb);
                n_q   <= (ma >= mb) ? {1'b0, ma, {(MW-1){1'b0}}} : {ma, {MW{1'b0}}};
                iter  <= '0;

                if (ta[1] | tb[1]) begin                       // NaN / Inf in
                    R    <= NAN_R;
                    done <= 1'b1;
                end else if (is_div && tb == 2'b00) begin      // x/0, 0/0
                    div_by_zero <= 1'b1;
                    done        <= 1'b1;
                    R <= (ta == 2'b00) ? NAN_R
                                       : {2'b10, sa ^ sb, {WE{1'b1}}, {WF{1'b0}}};
                end else if (ta == 2'b00 || tb == 2'b00) begin // 0*x, 0/x
                    R    <= {2'b00, sa ^ sb, {(WE+WF){1'b0}}};
                    done <= 1'b1;
                end else begin
                    wait_cnt <= LAT8;
                    state    <= S_WAIT;
                    if (is_div) begin
                        exp_pre <= $signed({2'b00, ea}) - $signed({2'b00, eb})
                                   + BIAS - ((ma >= mb) ? 0 : 1);
                        mx  <= mb;
                        my  <= C1_V;
                        ret <= S_SEED;
                    end else begin
                        exp_pre <= $signed({2'b00, ea}) + $signed({2'b00, eb}) - BIAS;
                        mx  <= ma;
                        my  <= mb;
                        ret <= S_MUL;
                    end
                end
            end

            S_WAIT: begin
                if (wait_cnt == 8'd0) begin
                    prod  <= mult_r;
                    state <= ret;
                end else
                    wait_cnt <= wait_cnt - 8'd1;
            end

            S_MUL: begin
                if (prod[PW-1]) begin
                    sig_pre <= prod[PW-1:MW];
                    rnd_up  <= prod[MW-1] & ((|prod[MW-2:0]) | prod[MW]);
                    exp_pre <= exp_pre + 1;
                end else begin
                    sig_pre <= prod[PW-2:MW-1];
                    rnd_up  <= prod[MW-2] & ((|prod[MW-3:0]) | prod[MW-1]);
                end
                state <= S_ROUND;
            end

            S_SEED: begin
                r_q      <= r0_full[MW-1:0];
                mx       <= mb_q;
                my       <= r0_full[MW-1:0];
                wait_cnt <= LAT8;
                ret      <= S_NR1;
                state    <= S_WAIT;
            end

            S_NR1: begin
                mx       <= r_q;
                my       <= w_nr[MW-1:0];
                wait_cnt <= LAT8;
                ret      <= S_NR2;
                state    <= S_WAIT;
            end

            S_NR2: begin
                r_q      <= r_nr;
                iter     <= iter + 8'd1;
                my       <= r_nr;
                wait_cnt <= LAT8;
                state    <= S_WAIT;
                if ((iter + 1) < NR_N) begin
                    mx  <= mb_q;
                    ret <= S_NR1;
                end else begin
                    mx  <= ma_q;
                    ret <= S_QEST;
                end
            end

            S_QEST: begin
                qe_q     <= q_clamped;
                mx       <= q_clamped;
                my       <= mb_q;
                wait_cnt <= LAT8;
                ret      <= S_REM;
                state    <= S_WAIT;
            end

            S_REM: begin
                rem_q <= $signed({2'b00, n_q}) - $signed({2'b00, prod});
                state <= S_CORR;
            end

            S_CORR: begin
                if (rem_q[PW+1]) begin                 // rem < 0  : Q too big
                    qe_q  <= qe_q - 1'b1;
                    rem_q <= rem_add;
                end else if (!rem_sub[PW+1]) begin     // rem >= Mb : Q too small
                    qe_q  <= qe_q + 1'b1;
                    rem_q <= rem_sub;
                end else begin                         // 0 <= rem < Mb : exact
                    sig_pre <= qe_q;
                    rnd_up  <= round_up_div;
                    state   <= S_ROUND;
                end
            end

            S_ROUND: begin
                state <= S_IDLE;
                done  <= 1'b1;
                if (e_fin >= EMAX)
                    R <= {2'b10, sgn_q, {WE{1'b1}}, {WF{1'b0}}};          // overflow -> Inf
                else if (e_fin <= 0)
                    R <= {2'b00, sgn_q, {(WE+WF){1'b0}}};                 // underflow -> FTZ
                else
                    R <= {2'b01, sgn_q, e_fin[WE-1:0],
                          (carry ? {WF{1'b0}} : sig_sum[WF-1:0])};
            end

            default: state <= S_IDLE;
            endcase
        end
    end
endmodule