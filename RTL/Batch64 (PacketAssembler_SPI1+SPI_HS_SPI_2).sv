module packet_assembler_batch #(
    parameter int DATA_WIDTH = 136
) (
    input  logic                  clk,
    input  logic                  rst_n,
    input  logic                  i_CS,
    input  logic                  i_SCLK,
    input  logic                  i_MOSI,
    output logic [DATA_WIDTH-1:0] o_packet,
    output logic                  o_packet_ready
);
    logic sclk_r1, sclk_r2, sclk_r3;
    logic cs_r1,   cs_r2,   cs_r3;
    logic mosi_r1, mosi_r2;

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            sclk_r1 <= 1'b0; sclk_r2 <= 1'b0; sclk_r3 <= 1'b0;
            cs_r1   <= 1'b1; cs_r2   <= 1'b1; cs_r3   <= 1'b1;
            mosi_r1 <= 1'b0; mosi_r2 <= 1'b0;
        end else begin
            sclk_r1 <= i_SCLK; sclk_r2 <= sclk_r1; sclk_r3 <= sclk_r2;
            cs_r1   <= i_CS;   cs_r2   <= cs_r1;   cs_r3   <= cs_r2;
            mosi_r1 <= i_MOSI; mosi_r2 <= mosi_r1;
        end
    end

    wire sclk_rising = sclk_r2 & ~sclk_r3;
    wire cs_rising   = cs_r2  & ~cs_r3;   // same sync depth as SCLK

    logic [DATA_WIDTH-1:0]           rx_shift;
    logic [$clog2(DATA_WIDTH+2)-1:0] bit_cnt;   // saturates at DATA_WIDTH+1

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            rx_shift       <= '0;
            bit_cnt        <= '0;
            o_packet       <= '0;
            o_packet_ready <= 1'b0;
        end else begin
            o_packet_ready <= 1'b0;

            if (cs_r2) begin
                // Frame ended: push only if exactly DATA_WIDTH bits were clocked
                if (cs_rising && bit_cnt == DATA_WIDTH) begin
                    o_packet       <= rx_shift;
                    o_packet_ready <= 1'b1;
                end
                bit_cnt <= '0;
            end else if (sclk_rising) begin
                rx_shift <= {rx_shift[DATA_WIDTH-2:0], mosi_r2};
                if (bit_cnt != DATA_WIDTH + 1)
                    bit_cnt <= bit_cnt + 1'b1;
            end
        end
    end
endmodule

module spi_hs_batch #(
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

    wire sclk_falling = ~sclk_r2 & sclk_r3;
    wire cs_rising    =  cs_r2   & ~cs_r3;
    wire cs_active    = ~cs_r2;

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n)                                      HS_to_MCU <= 1'b0;
        else if (i_batch_done)                           HS_to_MCU <= 1'b1;
        else if (HS_to_MCU && cs_rising && i_fifo_empty) HS_to_MCU <= 1'b0;
    end

    logic batch_done_d1;
    logic rd_en_d;   // high in the cycle FIFO dout is valid

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            batch_done_d1 <= 1'b0;
            o_fifo_rd_en  <= 1'b0;
            rd_en_d       <= 1'b0;
        end else begin
            batch_done_d1 <= i_batch_done;
            o_fifo_rd_en  <= (batch_done_d1 || (cs_rising && HS_to_MCU)) && !i_fifo_empty;
            rd_en_d       <= o_fifo_rd_en;
        end
    end

    logic [DATA_WIDTH-1:0] tx_shift;

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            tx_shift <= '0;
        end else if (rd_en_d) begin
            tx_shift <= i_fifo_dout;   // load one cycle after pop
        end else if (sclk_falling && cs_active) begin
            tx_shift <= {tx_shift[DATA_WIDTH-2:0], 1'b0};
        end
    end

    assign o_MISO = cs_active ? tx_shift[DATA_WIDTH-1] : 1'b0;

endmodule
