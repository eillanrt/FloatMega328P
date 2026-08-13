module FPAdd_datapath64 (
    input  logic        i_clk,
    input  logic        i_rst_n,
    input  logic        i_valid,         // High when operands are ready from SPI registers
    input  logic [63:0] i_opX,           // Operand A (IEEE 754 Double Precision)
    input  logic [63:0] i_opY,           // Operand B (IEEE 754 Double Precision)
    input  logic        i_is_sub,        // 0 => Add; 1 => Sub
    
    output logic [63:0] o_result,        // Final IEEE 754 Double Precision output
    output logic        o_valid,         // High when output result is valid
    output logic        o_unsupported,   // High if an input has Exponent == 11'h7FF (Inf/NaN)
    output logic        o_overflow,      // FloPoCo core reported overflow
    output logic        o_underflow      // FloPoCo core reported underflow
);

    // --- 1. Input Sanitization & Flush-to-Zero (Combinational) ---
    logic [63:0] x_sanitized, y_sanitized;
    logic        x_unsupported, y_unsupported;

    always_comb begin
        // Operand X FTZ and Exception Flag
        if (i_opX[62:52] == 11'b0) begin
            x_sanitized   = {i_opX[63], 63'b0}; // FTZ subnormal to signed zero
            x_unsupported = 1'b0;
        end else if (i_opX[62:52] == 11'h7FF) begin
            x_sanitized   = i_opX;
            x_unsupported = 1'b1;               // NaN / Infinity
        end else begin
            x_sanitized   = i_opX;
            x_unsupported = 1'b0;
        end

        // Operand Y FTZ and Exception Flag
        if (i_opY[62:52] == 11'b0) begin
            y_sanitized   = {i_opY[63], 63'b0}; // FTZ subnormal to signed zero
            y_unsupported = 1'b0;
        end else if (i_opY[62:52] == 11'h7FF) begin
            y_sanitized   = i_opY;
            y_unsupported = 1'b1;               // NaN / Infinity
        end else begin
            y_sanitized   = i_opY;
            y_unsupported = 1'b0;
        end
    end

    // Subtraction Sign Inversion
    logic [63:0] y_final;
    assign y_final = i_is_sub ? {~y_sanitized[63], y_sanitized[62:0]} : y_sanitized;

    // --- 2. Format Mapping for FloPoCo ---
    logic [65:0] flopoco_x, flopoco_y, flopoco_out;

    // 2-bit FloPoCo Exception Prefix: 2'b00 = Zero, 2'b01 = Normal
    assign flopoco_x = (x_sanitized[62:52] == 11'b0) ? {2'b00, x_sanitized} : {2'b01, x_sanitized};
    assign flopoco_y = (y_final[62:52] == 11'b0)     ? {2'b00, y_final}     : {2'b01, y_final};

    // --- 3. Instantiation of Pipelined FloPoCo Core ---
    // Note: Assuming FloPoCo generated a pipelined core with clk/ce ports
    FPAdd_11_52_pipelined u_flopoco_core (
        .clk(i_clk),
        .X(flopoco_x),
        .Y(flopoco_y),
        .R(flopoco_out)
    );

    // --- 4. Pipeline Latency Tracking ---
    // Match local_param LATENCY to the exact pipeline depth reported by FloPoCo
    localparam int PIPELINE_STAGES = 6;
    logic [PIPELINE_STAGES-1:0] valid_pipe;
    logic [PIPELINE_STAGES-1:0] unsup_pipe;

    always_ff @(posedge i_clk or negedge i_rst_n) begin
        if (!i_rst_n) begin
            valid_pipe    <= '0;
            unsup_pipe    <= '0;
        end else begin
            valid_pipe    <= {valid_pipe[PIPELINE_STAGES-2:0], i_valid};
            unsup_pipe    <= {unsup_pipe[PIPELINE_STAGES-2:0], (x_unsupported | y_unsupported)};
        end
    end

    // --- 5. Output Extraction ---
    assign o_valid       = valid_pipe[PIPELINE_STAGES-1];
    assign o_unsupported = unsup_pipe[PIPELINE_STAGES-1];
    assign o_result      = flopoco_out[63:0];
    assign o_overflow    = (flopoco_out[65:64] == 2'b10);
    assign o_underflow   = (flopoco_out[65:64] == 2'b11);

endmodule
