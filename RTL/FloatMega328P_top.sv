// TOP Module

// Example RTL
// SPI Test, sends op code + opA + opB, the result is opA
// No operation is performed, this is just a test of the SPI interface and the handshake to the MCU.

module FloatMega328P_top(
    input logic i_clk_fpga,
    input logic i_rst_n,
    input logic i_spi_sck,
    input logic i_spi_mosi,
    input logic i_spi_cs_n,
    input logic i_hs_to_fpga,
    output logic o_spi_miso,
    output logic o_hs_to_mcu,
    output logic o_fpga_is_ready
);

    localparam logic [7:0] COMMAND_BITS = 8'd136;
    localparam logic [7:0] RESULT_BITS  = 8'd72;

    logic [1:0] reset_sync;
    logic       hs_sync_1;
    logic       hs_sync_2;
    logic       hs_sync_2_d;
    logic       command_toggle_spi;
    logic       command_toggle_sync_1;
    logic       command_toggle_sync_2;
    logic       command_toggle_sync_d;
    logic       result_done_toggle_spi;
    logic       result_done_sync_1;
    logic       result_done_sync_2;
    logic       result_done_sync_d;
    logic       command_pending_fpga;

    logic [135:0] rx_shift;
    logic [7:0]   rx_bit_count;
    logic [7:0]   op_code_reg;
    logic [63:0]  op_a_reg;
    logic [63:0]  op_b_reg;

    logic [63:0]  result_reg;
    logic [7:0]   status_reg;
    logic         result_pending;

    logic [71:0]  tx_shift;
    logic [7:0]   tx_bit_count;
    logic         tx_started;
    logic         tx_complete;

    assign o_hs_to_mcu = result_pending;

    // The first MISO bit must already be valid when the master raises SCK.
    // Subsequent bits are advanced on falling SCK edges below.
    always_comb begin
        if (i_spi_cs_n) begin
            o_spi_miso = 1'bz;
        end else if (!tx_started) begin
            o_spi_miso = result_reg[63];
        end else begin
            o_spi_miso = tx_shift[71];
        end
    end

    // Keep the ready indication in the FPGA clock domain. Reset assertion is
    // asynchronous; readiness is asserted after two FPGA clock cycles.
    always_ff @(posedge i_clk_fpga or negedge i_rst_n) begin
        if (!i_rst_n) begin
            reset_sync      <= 2'b00;
            o_fpga_is_ready <= 1'b0;
            hs_sync_1       <= 1'b0;
            hs_sync_2       <= 1'b0;
            hs_sync_2_d     <= 1'b0;
            command_toggle_sync_1 <= 1'b0;
            command_toggle_sync_2 <= 1'b0;
            command_toggle_sync_d <= 1'b0;
            result_done_sync_1 <= 1'b0;
            result_done_sync_2 <= 1'b0;
            result_done_sync_d <= 1'b0;
            command_pending_fpga <= 1'b0;
            result_reg      <= 64'b0;
            status_reg      <= 8'b0;
            result_pending  <= 1'b0;
        end else begin
            reset_sync <= {reset_sync[0], 1'b1};
            if (reset_sync == 2'b01) begin
                o_fpga_is_ready <= 1'b1;
            end

            hs_sync_1 <= i_hs_to_fpga;
            hs_sync_2 <= hs_sync_1;
            hs_sync_2_d <= hs_sync_2;
            command_toggle_sync_1 <= command_toggle_spi;
            command_toggle_sync_2 <= command_toggle_sync_1;
            command_toggle_sync_d <= command_toggle_sync_2;
            result_done_sync_1 <= result_done_toggle_spi;
            result_done_sync_2 <= result_done_sync_1;
            result_done_sync_d <= result_done_sync_2;

            if (command_toggle_sync_2 != command_toggle_sync_d) begin
                command_pending_fpga <= 1'b1;
            end

            if (o_fpga_is_ready && hs_sync_2 && !hs_sync_2_d &&
                (command_pending_fpga ||
                 (command_toggle_sync_2 != command_toggle_sync_d))) begin
                // Loopback proof point: return operand A until the FPU exists.
                result_reg     <= op_a_reg;
                status_reg     <= 8'h00;
                result_pending <= 1'b1;
                command_pending_fpga <= 1'b0;
            end

            if (result_done_sync_2 != result_done_sync_d) begin
                result_pending <= 1'b0;
            end
        end
    end

    // SPI Mode 0 receive path: sample MOSI on the rising edge of SCK.
    // CS deassertion resets only the current SPI frame; the command mailbox
    // toggle remains set until it is synchronized by i_clk_fpga.
    always @(posedge i_spi_sck or posedge i_spi_cs_n or negedge i_rst_n) begin
        if (!i_rst_n) begin
            rx_shift     <= 136'b0;
            rx_bit_count <= 8'b0;
            op_code_reg  <= 8'b0;
            op_a_reg     <= 64'b0;
            op_b_reg     <= 64'b0;
            command_toggle_spi <= 1'b0;
        end else if (i_spi_cs_n) begin
            rx_shift     <= 136'b0;
            rx_bit_count <= 8'b0;
        end else if (!i_spi_cs_n) begin
            rx_shift     <= {rx_shift[134:0], i_spi_mosi};
            rx_bit_count <= rx_bit_count + 1'b1;

            if (rx_bit_count == COMMAND_BITS - 1'b1) begin
                op_code_reg <= rx_shift[134:127];
                op_a_reg    <= rx_shift[126:63];
                op_b_reg    <= {rx_shift[62:0], i_spi_mosi};
                command_toggle_spi <= ~command_toggle_spi;
            end
        end
    end

    // SPI Mode 0 transmit path: change MISO on the falling edge of SCK.
    always @(negedge i_spi_sck or posedge i_spi_cs_n or negedge i_rst_n) begin
        if (!i_rst_n) begin
            tx_shift     <= 72'b0;
            tx_bit_count <= 8'b0;
            tx_started   <= 1'b0;
            tx_complete  <= 1'b0;
            result_done_toggle_spi <= 1'b0;
        end else if (i_spi_cs_n) begin
            tx_shift     <= 72'b0;
            tx_bit_count <= 8'b0;
            tx_started   <= 1'b0;
            tx_complete  <= 1'b0;
        end else if (!i_spi_cs_n && result_pending) begin
            if (tx_complete) begin
                // The first falling edge of a new result transaction reloads
                // the response after the previous frame was completed.
                tx_shift     <= {result_reg[62:0], status_reg, 1'b0};
                tx_bit_count <= 8'd1;
                tx_started   <= 1'b1;
                tx_complete  <= 1'b0;
            end else if (!tx_started) begin
                tx_shift     <= {result_reg[62:0], status_reg, 1'b0};
                tx_bit_count <= 8'd1;
                tx_started   <= 1'b1;
            end else begin
                tx_shift <= {tx_shift[70:0], 1'b0};
                tx_bit_count <= tx_bit_count + 1'b1;
                if (tx_bit_count == RESULT_BITS - 1'b1) begin
                    tx_complete <= 1'b1;
                    result_done_toggle_spi <= ~result_done_toggle_spi;
                end
            end
        end
    end

endmodule