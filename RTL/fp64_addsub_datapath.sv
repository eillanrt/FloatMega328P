module fp64_addsub_datapath #(
    parameter int W_EXP   = 11,
    parameter int W_FRAC  = 52,
    parameter int LATENCY = 0  
) 
(
    input  logic                        i_clk,
    input  logic                        i_rst_n,
    input  logic                        i_valid,

    input  logic [1+W_EXP+W_FRAC-1:0] i_operandX,
    input  logic [1+W_EXP+W_FRAC-1:0] i_operandY,
    input  logic                        i_opc_sub,   //sub

    output logic [1+W_EXP+W_FRAC-1:0] o_result,
    output logic                        o_valid,
    output logic                        o_unsupported,
    output logic                        o_overflow,
    output logic                        o_underflow
);
    localparam int FP_Width    = 1 + W_EXP + W_FRAC; // 1 sign bit + 11 exp + 52 frac = 64
    localparam int FP_Int_Bits = FP_Width + 2;        // +2 bits for FloPoCo tags = 66

    logic [FP_Width-1:0] x_sanitized, y_sanitized;
    logic                x_unsupported, y_unsupported;
    logic                x_is_zero, y_is_zero;

    // --- 1. Input Sanitization (Combinational) ---
    always_comb begin
        if (i_operandX[FP_Width-2 : W_FRAC] == {W_EXP{1'b0}}) begin
            x_sanitized   = {i_operandX[FP_Width-1], {(FP_Width-1){1'b0}}};
            x_unsupported = 1'b0;
            x_is_zero     = 1'b1;
        end else if (i_operandX[FP_Width-2 : W_FRAC] == {W_EXP{1'b1}}) begin
            x_sanitized   = i_operandX;
            x_unsupported = 1'b1;
            x_is_zero     = 1'b0;
        end else begin
            x_sanitized   = i_operandX;
            x_unsupported = 1'b0;
            x_is_zero     = 1'b0;
        end

        if (i_operandY[FP_Width-2 : W_FRAC] == {W_EXP{1'b0}}) begin
            y_sanitized   = {i_operandY[FP_Width-1], {(FP_Width-1){1'b0}}};
            y_unsupported = 1'b0;
            y_is_zero     = 1'b1;
        end else if (i_operandY[FP_Width-2 : W_FRAC] == {W_EXP{1'b1}}) begin
            y_sanitized   = i_operandY;
            y_unsupported = 1'b1;
            y_is_zero     = 1'b0;
        end else begin
            y_sanitized   = i_operandY;
            y_unsupported = 1'b0;
            y_is_zero     = 1'b0;
        end
    end

    // --- 2. Opcode Handling ---
    logic [FP_Width-1:0] y_final;
    assign y_final = i_opc_sub ? {~y_sanitized[FP_Width-1], y_sanitized[FP_Width-2:0]} : y_sanitized;

    logic [FP_Int_Bits-1:0] flopoco_x, flopoco_y, flopoco_out;

    assign flopoco_x = x_is_zero     ? {2'b00, x_sanitized} :
                       x_unsupported ? {2'b11, x_sanitized} :
                                       {2'b01, x_sanitized};

    assign flopoco_y = y_is_zero     ? {2'b00, y_final} :
                       y_unsupported ? {2'b11, y_final} :
                                       {2'b01, y_final};

    // --- 3. FloPoCo Core Instantiation (100 MHz, 1-cycle pipeline) ---
    FPAdd_11_52_Freq100_uid2 u_flopoco_core (
        .clk(i_clk),
        .X(flopoco_x),
        .Y(flopoco_y),
        .R(flopoco_out)
    );

    // --- 4. Pipeline Synchronization ---
    logic is_exact_cancellation;
    assign is_exact_cancellation = (x_sanitized[FP_Width-2:0] == y_final[FP_Width-2:0]) &&
                                   (x_sanitized[FP_Width-1] != y_final[FP_Width-1]);

    logic underflow_mask_in;
    assign underflow_mask_in = (!x_is_zero && !y_is_zero) && !is_exact_cancellation;

    logic [LATENCY-1:0] valid_pipe;
    logic [LATENCY-1:0] unsup_pipe;
    logic [LATENCY-1:0] underflow_mask_pipe;

    always_ff @(posedge i_clk or negedge i_rst_n) begin
        if (!i_rst_n) begin
            valid_pipe          <= '0;
            unsup_pipe          <= '0;
            underflow_mask_pipe <= '0;
        end else begin
            if (LATENCY == 1) begin
                valid_pipe          <= i_valid;
                unsup_pipe          <= (x_unsupported | y_unsupported);
                underflow_mask_pipe <= underflow_mask_in;
            end else begin
                valid_pipe          <= {valid_pipe[LATENCY-2:0], i_valid};
                unsup_pipe          <= {unsup_pipe[LATENCY-2:0], (x_unsupported | y_unsupported)};
                underflow_mask_pipe <= {underflow_mask_pipe[LATENCY-2:0], underflow_mask_in}; 
            end
        end
    end

    // --- 5. Output Assignments ---
    logic [1:0]          out_tag;
    logic                out_sign;
    logic                exp_all_ones, exp_all_zeros;
    logic                res_is_inf, res_is_zero;
    logic [FP_Width-1:0] result_fixed;

    assign out_tag       = flopoco_out[FP_Int_Bits-1 : FP_Int_Bits-2];
    assign out_sign      = flopoco_out[FP_Width-1];
    assign exp_all_ones  = (flopoco_out[FP_Width-2 : W_FRAC] == {W_EXP{1'b1}});
    assign exp_all_zeros = (flopoco_out[FP_Width-2 : W_FRAC] == {W_EXP{1'b0}});

    assign res_is_inf    = (out_tag == 2'b10) || (out_tag == 2'b01 && exp_all_ones);
    assign res_is_zero   = (out_tag == 2'b00) || (out_tag == 2'b01 && exp_all_zeros);

    always_comb begin
        if (out_tag == 2'b11)      result_fixed = {1'b0, {W_EXP{1'b1}}, 1'b1, {(W_FRAC-1){1'b0}}}; // NaN
        else if (res_is_inf)       result_fixed = {out_sign, {W_EXP{1'b1}}, {W_FRAC{1'b0}}};        // Inf
        else if (res_is_zero)      result_fixed = {out_sign, {(FP_Width-1){1'b0}}};                // Zero
        else                       result_fixed = flopoco_out[FP_Width-1:0];                       // Normal
    end

    assign o_valid       = valid_pipe[LATENCY-1];
    assign o_result      = result_fixed;
    assign o_unsupported = o_valid & unsup_pipe[LATENCY-1];
    assign o_overflow    = o_valid & ~unsup_pipe[LATENCY-1] & res_is_inf;
    assign o_underflow   = o_valid & ~unsup_pipe[LATENCY-1] & res_is_zero & underflow_mask_pipe[LATENCY-1];

endmodule

