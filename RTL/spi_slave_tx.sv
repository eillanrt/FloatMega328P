module spi_slave_tx #(
    parameter int DATA_WIDTH = 72
) (
    input  logic                  clk,
    input  logic                  rst_n,
    input  logic                  i_CS,
    input  logic                  i_SCLK,
    output logic                  o_MISO,

    input  logic [DATA_WIDTH-1:0] i_fifo_dout,
    input  logic                  i_fifo_empty,
    output logic                  o_fifo_rd_en,

    input  logic                  i_batch_done,
    output logic                  HS_to_MCU
);

    // Synchronizer Flip-Flops with ASYNC_REG for Physical Hardware Timing
    logic sclk_r1, sclk_r2, sclk_r3;
    logic cs_r1,   cs_r2,   cs_r3;

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            sclk_r1 <= 1'b0; sclk_r2 <= 1'b0; sclk_r3 <= 1'b0;
            cs_r1   <= 1'b1; cs_r2   <= 1'b1; cs_r3   <= 1'b1;
        end else begin
            sclk_r1 <= i_SCLK; sclk_r2 <= sclk_r1; sclk_r3 <= sclk_r2;
            cs_r1   <= i_CS;   cs_r2   <= cs_r1;   cs_r3   <= cs_r2;
        end
    end

    wire sclk_rising = sclk_r2 & ~sclk_r3;
    wire cs_falling  = ~cs_r2   &  cs_r3;
    wire cs_rising   =  cs_r2   & ~cs_r3;
    wire cs_active   = ~cs_r2;

    // Handshake logic to MCU
    logic batch_active;

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            batch_active <= 1'b0;
            HS_to_MCU    <= 1'b0;
        end else begin
            if (i_batch_done) begin
                batch_active <= 1'b1;
                HS_to_MCU    <= 1'b1;
            end else if (batch_active && cs_rising && i_fifo_empty) begin
                batch_active <= 1'b0;
                HS_to_MCU    <= 1'b0;
            end
        end
    end

    // FIFO Read & Load Logic
    logic load_tx;

    assign o_fifo_rd_en = cs_falling && !i_fifo_empty;

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            load_tx <= 1'b0;
        end else begin
            load_tx <= o_fifo_rd_en; // 1-cycle delay to accommodate standard hardware FIFO latency
        end
    end

    logic [DATA_WIDTH-1:0] tx_shift;

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            tx_shift <= '0;
        end else if (o_fifo_rd_en || load_tx) begin
            tx_shift <= i_fifo_dout; // Latch FIFO data cleanly
        end else if (cs_active && sclk_rising) begin
            tx_shift <= {tx_shift[DATA_WIDTH-2:0], 1'b0};
        end
    end

    assign o_MISO = cs_active ? tx_shift[DATA_WIDTH-1] : 1'b0;

endmodule
