// Batch top for the complete FP64 FPU (Add/Sub/Mul/Div).
// Fully integrated with continuous batch flow.
module floatmega328p
(
    input  logic clk_50mhz,
    input  logic btn_n,          // shared reset button (active-low)

    input  logic spi_cs,
    input  logic spi_sclk,
    input  logic spi_mosi,
    output logic spi_miso,

    input  logic HS_to_FPGA,     // Batch Execute Command
    output logic HS_to_MCU,      // Batch Complete & Ready to Read
    output logic FPGA_IS_READY
);

    logic rst_n_sync;

    // --- 1. Reset Controller (debounce + stretch) ---
    reset_ctrl #(
        .CLK_HZ      (50_000_000),
        .DEBOUNCE_MS (20),
        .HOLD_MS     (10)
    ) rst_ctrl_inst (
        .clk         (clk_50mhz),
        .btn_n       (btn_n),
        .rst_n_sync  (rst_n_sync)
    );
    assign FPGA_IS_READY = rst_n_sync;

    // --- HS_to_FPGA Pulse Synchronizer ---
    logic hs_sync_1, hs_sync_2, hs_sync_3;
    always_ff @(posedge clk_50mhz or negedge rst_n_sync) begin
        if (!rst_n_sync) {hs_sync_3, hs_sync_2, hs_sync_1} <= 3'b000;
        else             {hs_sync_3, hs_sync_2, hs_sync_1} <= {hs_sync_2, hs_sync_1, HS_to_FPGA};
    end
    logic hs_to_fpga_pulse;
    assign hs_to_fpga_pulse = hs_sync_2 && !hs_sync_3;

    // --- 2. SPI Receive (Continuous Stream) ---
    logic [135:0] fpu_rx_packet;
    logic         fpu_rx_ready;

    packet_assembler_rx #(
        .DATA_WIDTH(136)
    ) assembler_inst (
        .clk            (clk_50mhz),
        .rst_n          (rst_n_sync),
        .i_CS           (spi_cs),
        .i_SCLK         (spi_sclk),
        .i_MOSI         (spi_mosi),
        .o_packet       (fpu_rx_packet),
        .o_packet_ready (fpu_rx_ready)
    );

    // --- 3. Input FIFO (136-bit) ---
    logic         in_fifo_empty, in_fifo_full;
    logic         in_fifo_rd_en;
    logic [135:0] in_fifo_dout;

    fifo_buffer_64 #(
        .DATA_WIDTH(136),
        .ADDR_WIDTH(6)  // Depth 64 -> max 50 ops per batch
    ) input_fifo (
        .clk        (clk_50mhz),
        .rst_n      (rst_n_sync),
        .wr_en      (fpu_rx_ready),
        .rd_en      (in_fifo_rd_en),
        .din        (fpu_rx_packet),
        .dout       (in_fifo_dout),
        .full       (in_fifo_full),
        .empty      (in_fifo_empty),
        .fifo_count ()
    );

    // --- Current Instruction Register ---
    logic [135:0] current_packet;
    logic [1:0]   opcode;
    assign opcode = current_packet[129:128];

    // --- 4A. FP64 Add/Sub Core (Pipelined - FloPoCo) ---
    logic [63:0] add_res;
    logic        result_add_sub, add_unsup, add_ovf, add_unf;
    logic        start_add_sub;

    fp64_addsub_datapath #(
        .W_EXP(11), .W_FRAC(52), .LATENCY(6)
    ) fpu_add_sub (
        .i_clk         (clk_50mhz),
        .i_rst_n       (rst_n_sync),
        .i_valid       (start_add_sub),
        .i_operandA    (current_packet[127:64]),
        .i_operandB    (current_packet[63:0]),
        .i_opc_sub     (opcode[0]), // 0 = ADD, 1 = SUB
        .o_result      (add_res),
        .o_valid       (result_add_sub),
        .o_unsupported (add_unsup),
        .o_overflow    (add_ovf),
        .o_underflow   (add_unf)
    );

    // --- 4B. FP64 Mul/Div Core (Iterative Shared Datapath) ---
    logic [63:0] md_res;
    logic        result_mul_div, md_unsup, md_ovf, md_unf, md_dbz, md_rdy;
    logic        start_mul_div;

    fp64_muldiv_datapath #(
        .W_EXP(11), .W_FRAC(52)
    ) fpu_mul_div (
        .i_clk         (clk_50mhz),
        .i_rst_n       (rst_n_sync),
        .i_valid       (start_mul_div),
        .i_operandA    (current_packet[127:64]),
        .i_operandB    (current_packet[63:0]),
        .i_opcode      (opcode), // 10 = MUL, 11 = DIV
        .o_result      (md_res),
        .o_valid       (result_mul_div),
        .o_unsupported (md_unsup),
        .o_overflow    (md_ovf),
        .o_underflow   (md_unf),
        .o_div_by_zero (md_dbz),
        .o_ready       (md_rdy)
    );

    // --- 5. Traffic Cop State Machine ---
    typedef enum logic [2:0] {IDLE, FETCH, FETCH_WAIT, DECODE, EXEC_ADD, EXEC_MD} state_t;
    state_t state;

    logic batch_done_pulse;

    // --- 5.1. Decode the Opcode ---
    logic is_add_sub;   //opcode to decode add/sub
    logic is_mul_div;   //opcode to decode mul/div

    assign is_add_sub = (opcode[1] == 1'b0);
    assign is_mul_div = (opcode[1] == 1'b1);

    // --- 5.2. Latched Start Request ---
    // Holds the MCU's execute pulse until the FSM can act on it, so a pulse
    // that arrives while the FIFO is still filling or the FSM is busy is not lost.
    logic start_pending;
    wire  start_fpu = start_pending && (state == IDLE) && !in_fifo_empty;

    always_ff @(posedge clk_50mhz or negedge rst_n_sync) begin
        if (!rst_n_sync)             start_pending <= 1'b0;
        else if (start_fpu)          start_pending <= 1'b0;
        else if (hs_to_fpga_pulse)   start_pending <= 1'b1;
    end

    // --- 5.3. State Machine Triggers ---
    assign in_fifo_rd_en = (state == FETCH)  && !in_fifo_empty;        //reads the transaction from input fifo
    assign start_add_sub = (state == DECODE) && is_add_sub;            //input is either add or sub 
    assign start_mul_div = (state == DECODE) && is_mul_div && md_rdy;  //input is either mul or div

    always_ff @(posedge clk_50mhz or negedge rst_n_sync) begin
        if (!rst_n_sync) begin
            state            <= IDLE;
            batch_done_pulse <= 1'b0;
            current_packet   <= '0;
        end else begin
            batch_done_pulse <= 1'b0;

            case (state)
                IDLE: begin
                    if (start_fpu) state <= FETCH;
                end

                FETCH: begin
                    state <= FETCH_WAIT;
                end

                FETCH_WAIT: begin
                    current_packet <= in_fifo_dout;
                    state <= DECODE;
                end

                DECODE: begin
                    if (is_add_sub) begin
                        state <= EXEC_ADD;
                    end else if (is_mul_div && md_rdy) begin
                        state <= EXEC_MD;
                    end
                end

                EXEC_ADD: begin
                    if (result_add_sub) begin
                        if (!in_fifo_empty) begin
                            state <= FETCH;
                        end else begin
                            batch_done_pulse <= 1'b1;
                            state <= IDLE;
                        end
                    end
                end

                EXEC_MD: begin
                    if (result_mul_div) begin
                        if (!in_fifo_empty) begin
                            state <= FETCH;
                        end else begin
                            batch_done_pulse <= 1'b1;
                            state <= IDLE;
                        end
                    end
                end

                default: state <= IDLE;
            endcase
        end
    end

    // --- 6. Result Multiplexer ---
    logic [63:0] final_res;
    logic        final_vld, final_unsup, final_ovf, final_unf, final_dbz;

    assign final_vld   = result_add_sub | result_mul_div;
    assign final_unsup = result_add_sub ? add_unsup : md_unsup;
    assign final_ovf   = result_add_sub ? add_ovf   : md_ovf;
    assign final_unf   = result_add_sub ? add_unf   : md_unf;
    assign final_dbz   = result_add_sub ? 1'b0      : md_dbz;

    assign final_res   = (final_unsup | final_unf) ? 64'd0 :
                         (result_add_sub ? add_res : md_res);

    // --- 7. Output FIFO (72-bit) ---
    logic         out_fifo_empty, out_fifo_full;
    logic         out_fifo_rd_en;
    logic [71:0]  out_fifo_dout;
    logic [7:0]   fpu_status_byte;

    assign fpu_status_byte = {4'b0000, final_dbz, final_unsup, final_ovf, final_unf};

    fifo_buffer_64 #(
        .DATA_WIDTH(72),
        .ADDR_WIDTH(6) // Depth 64: matches input FIFO so a full batch can never overflow
    ) output_fifo (
        .clk        (clk_50mhz),
        .rst_n      (rst_n_sync),
        .wr_en      (final_vld),
        .rd_en      (out_fifo_rd_en),
        .din        ({fpu_status_byte, final_res}),
        .dout       (out_fifo_dout),
        .full       (out_fifo_full),
        .empty      (out_fifo_empty),
        .fifo_count ()
    );

    // --- 8. SPI Transmit (Batch Popping) ---
    spi_slave_tx #(
        .DATA_WIDTH(72)
    ) handshake_inst (
        .clk          (clk_50mhz),
        .rst_n        (rst_n_sync),
        .i_CS         (spi_cs),
        .i_SCLK       (spi_sclk),
        .o_MISO       (spi_miso),
        .i_fifo_dout  (out_fifo_dout),
        .i_fifo_empty (out_fifo_empty),
        .o_fifo_rd_en (out_fifo_rd_en),
        .i_batch_done (batch_done_pulse),
        .HS_to_MCU    (HS_to_MCU)
    );

endmodule
