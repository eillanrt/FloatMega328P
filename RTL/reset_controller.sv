module reset_ctrl #(
    parameter int CLK_HZ      = 50_000_000,
    parameter int DEBOUNCE_MS = 20,
    parameter int HOLD_MS     = 10
)(
    input  logic clk,
    input  logic btn_n,        // shared reset button (active-low)
    output logic rst_n_sync    // FPGA internal reset (active-low)
);
    localparam int DB_MAX   = CLK_HZ/1000*DEBOUNCE_MS;
    localparam int HOLD_MAX = CLK_HZ/1000*HOLD_MS;

    // 1) 2-FF sync for the raw button
    logic [1:0] btn_sync = 2'b11;
    always_ff @(posedge clk) btn_sync <= {btn_sync[0], btn_n};

    // 2) Debounce
    logic btn_clean = 1'b1;
    logic [$clog2(DB_MAX+1)-1:0] db_cnt = '0;
    always_ff @(posedge clk) begin
        if (btn_sync[1] == btn_clean) db_cnt <= '0;
        else if (db_cnt == DB_MAX) begin
            btn_clean <= btn_sync[1];
            db_cnt    <= '0;
        end else db_cnt <= db_cnt + 1'b1;
    end

    // 3) Pulse stretch (starts loaded -> reset at power-up)
    logic [$clog2(HOLD_MAX+1)-1:0] hold_cnt = HOLD_MAX;
    always_ff @(posedge clk) begin
        if (!btn_clean)         hold_cnt <= HOLD_MAX;
        else if (hold_cnt != 0) hold_cnt <= hold_cnt - 1'b1;
    end

        // 4) Registered reset output (glitch-free, starts asserted)
    logic rst_n_q = 1'b0;
    always_ff @(posedge clk) rst_n_q <= (hold_cnt == 0);
    assign rst_n_sync = rst_n_q;

endmodule