module packet_assembler_rx #(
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

    // Synchronizer Flip-Flops with ASYNC_REG for Physical Hardware Timing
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

    wire sclk_rising =  sclk_r2 & ~sclk_r3;
    wire cs_falling  = ~cs_r2   &  cs_r3;
    wire cs_rising   =  cs_r2   & ~cs_r3;
    wire cs_active   = ~cs_r2;

    logic [DATA_WIDTH-1:0]           rx_shift;
    logic [$clog2(DATA_WIDTH+2)-1:0] bit_cnt;

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            rx_shift       <= '0;
            bit_cnt        <= '0;
            o_packet       <= '0;
            o_packet_ready <= 1'b0;
        end else begin
            o_packet_ready <= 1'b0;

            // Reset counter at start of frame
            if (cs_falling) begin
                bit_cnt <= '0;
            end 
            // Shift data during active frame on SCLK rising edge
            else if (cs_active && sclk_rising) begin
                rx_shift <= {rx_shift[DATA_WIDTH-2:0], mosi_r2};
                if (bit_cnt < DATA_WIDTH)
                    bit_cnt <= bit_cnt + 1'b1;
            end

            // Push output packet when frame completes and at least DATA_WIDTH bits were received
            if (cs_rising) begin
                if (bit_cnt >= DATA_WIDTH) begin
                    o_packet       <= rx_shift;
                    o_packet_ready <= 1'b1;
                end
                bit_cnt <= '0;
            end
        end
    end
endmodule

