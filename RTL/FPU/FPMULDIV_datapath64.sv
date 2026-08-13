module FPAdd_datapath64 (
    input  logic        i_clk,
    input  logic        i_rst_n,
    input  logic        i_valid,         // High when operands are ready from SPI registers
    input  logic [63:0] i_opX,           // Operand A (IEEE 754 Double Precision)
    input  logic [63:0] i_opY,           // Operand B (IEEE 754 Double Precision)
    input  logic        i_is_div,        // 0 => Mul; 1 => Div
    
    output logic [63:0] o_result,        // Final IEEE 754 Double Precision output
    output logic        o_valid,         // High when output result is valid
    output logic        o_unsupported,   // High if an input has Exponent == 11'h7FF (Inf/NaN)
    output logic        o_overflow,      // FloPoCo core reported overflow
    output logic        o_underflow      // FloPoCo core reported underflow
);

// --- 1. Input Sanitization & FTZ ---
    logic [63:0] x_sanitized, y_sanitized;
    logic        x_unsupported, y_unsupported;
    logic        x_is_zero, y_is_zero;

always_comb begin
        // Operand X FTZ & Zero Check
        if (i_opX[62:52] == 11'b0) begin
            x_sanitized   = {i_opX[63], 63'b0};
            x_unsupported = 1'b0;
            x_is_zero     = 1'b1;
        end else if (i_opX[62:52] == 11'h7FF) begin
            x_sanitized   = i_opX;
            x_unsupported = 1'b1;
            x_is_zero     = 1'b0;
        end else begin
            x_sanitized   = i_opX;
            x_unsupported = 1'b0;
            x_is_zero     = 1'b0;
        end

        // Operand Y FTZ & Zero Check
        if (i_opY[62:52] == 11'b0) begin
            y_sanitized   = {i_opY[63], 63'b0};
            y_unsupported = 1'b0;
            y_is_zero     = 1'b1;
        end else if (i_opY[62:52] == 11'h7FF) begin
            y_sanitized   = i_opY;
            y_unsupported = 1'b1;
            y_is_zero     = 1'b0;
        end else begin
            y_sanitized   = i_opY;
            y_unsupported = 1'b0;
            y_is_zero     = 1'b0;
        end
    end

    assign o_unsupported = x_unsupported | y_unsupported;
    assign o_div_by_zero = i_is_div & y_is_zero;

// --- 2. Multiplier & Iterative Divider Core Routing ---
    logic [63:0] mul_result, div_result;
    logic        mul_done,   div_done;

    // FloPoCo Multiplier Core (Pipelined, fixed latency)
    FPMul_11_52_pipelined u_mul_core (
        .clk(i_clk),
        .X(x_sanitized),
        .Y(y_sanitized),
        .R(mul_result)
    );

    // Custom Iterative Radix-2 Divider (State-Machine Driven, multi-cycle)
    FPDiv_radix2_iterative u_div_core (
        .clk(i_clk),
        .rst_n(i_rst_n),
        .start(i_start & i_is_div),
        .X(x_sanitized),
        .Y(y_sanitized),
        .result(div_result),
        .done(div_done)
    );

    // --- 3. Multiplier Latency Tracker ---
    // Counter / Delay register specifically for the Multiplier
    localparam int MUL_LATENCY = 5;
    logic [MUL_LATENCY-1:0] mul_pipe;

    always_ff @(posedge i_clk or negedge i_rst_n) begin
        if (!i_rst_n) begin
            mul_pipe <= '0;
        end else begin
            mul_pipe <= {mul_pipe[MUL_LATENCY-2:0], (i_start & ~i_is_div)};
        end
    end
    assign mul_done = mul_pipe[MUL_LATENCY-1];

    // --- 4. Output Muxing & Handshaking Selection ---
    assign o_result = i_is_div ? div_result : mul_result;
    assign o_done   = i_is_div ? div_done   : mul_done;

endmodule