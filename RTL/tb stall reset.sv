`timescale 1ns/1ps
// Objective 2, stall and reset tests at the datapath interface (both datapaths).
// Inputs are driven and outputs sampled on the falling edge.
// Operation ID = issue order: results must return once each, in order.
// Neither datapath has output back-pressure: a result is "accepted" in its o_valid cycle.
// Plusargs: +SEED=<n> (default 1)
module tb_fp64_stall_reset;
    localparam int N_STALL = 5000;       // operations per datapath in the stall tests
    localparam int AS_LAT  = 6;

    logic clk = 0;
    always #10 clk = ~clk;               // 50 MHz

    // ---------------- add/sub DUT ----------------
    logic        as_rst_n = 0, as_in_valid = 0, as_sub = 0;
    logic [63:0] as_a = '0, as_b = '0, as_r;
    logic        as_valid, as_unsup, as_ovf, as_unf;

    fp64_addsub_datapath #(.W_EXP(11), .W_FRAC(52), .LATENCY(AS_LAT)) as_dut (
        .i_clk(clk), .i_rst_n(as_rst_n), .i_valid(as_in_valid),
        .i_operandA(as_a), .i_operandB(as_b), .i_opc_sub(as_sub),
        .o_result(as_r), .o_valid(as_valid),
        .o_unsupported(as_unsup), .o_overflow(as_ovf), .o_underflow(as_unf));

    // ---------------- mul/div DUT ----------------
    logic        md_rst_n = 0, md_in_valid = 0, md_div = 0;
    logic [63:0] md_a = '0, md_b = '0, md_r;
    logic        md_valid, md_ready, md_unsup, md_ovf, md_unf, md_dbz;

    fp64_muldiv_datapath #(.W_EXP(11), .W_FRAC(52)) md_dut (
        .i_clk(clk), .i_rst_n(md_rst_n), .i_valid(md_in_valid),
        .i_operandA(md_a), .i_operandB(md_b), .i_opcode({1'b1, md_div}),
        .o_result(md_r), .o_valid(md_valid), .o_ready(md_ready),
        .o_unsupported(md_unsup), .o_overflow(md_ovf), .o_underflow(md_unf),
        .o_div_by_zero(md_dbz));

    wire [7:0] as_st = {5'b0, as_unsup, as_ovf, as_unf};
    wire [7:0] md_st = {4'b0, md_dbz, md_unsup, md_ovf, md_unf};

    // ---------------- reference model: returns {status, result} ----------------
    // op: 0 = ADD, 1 = SUB, 2 = MUL, 3 = DIV
    function automatic logic [71:0] ref_model(input int op, input logic [63:0] a, b);
        logic [63:0] x, y, r;
        logic [7:0]  st;
        logic        cancel;
        real         rx, ry, rr;
        x  = (a[62:52] == 11'd0) ? {a[63], 63'd0} : a;
        y  = (b[62:52] == 11'd0) ? {b[63], 63'd0} : b;
        if (op == 1) y[63] = ~y[63];
        st = 8'h00;
        if (x[62:52] == 11'h7FF || y[62:52] == 11'h7FF)
            return {8'h04, (op < 2) ? 64'h7FF8_0000_0000_0000 : 64'd0};
        if (op == 3 && y[62:52] == 11'd0) return {8'h0C, 64'd0};
        cancel = (x[62:0] == y[62:0]) && (x[63] != y[63]);
        rx = $bitstoreal(x);
        ry = $bitstoreal(y);
        if (op < 2)       rr = rx + ry;
        else if (op == 2) rr = rx * ry;
        else              rr = rx / ry;
        r = $realtobits(rr);
        if (r[62:52] == 11'h7FF) st = 8'h02;
        else if (r[62:52] == 11'd0) begin
            if (op < 2) begin
                if (r[62:0] != 63'd0 && !cancel) st = 8'h01;
            end else if (x[62:0] != 63'd0 && y[62:0] != 63'd0) st = 8'h01;
            r = {r[63], 63'd0};
        end
        return {st, r};
    endfunction

    // 70 % mid-range, 10 % wide-range, 20 % special values
    function automatic logic [63:0] rand_operand();
        int          k;
        logic        s;
        logic [51:0] f;
        k = int'($urandom % 10);
        s = 1'($urandom & 1);
        f = {20'($urandom), 32'($urandom)};
        if (k < 7) return {s, 11'(768 + $urandom % 512), f};
        if (k < 8) return {s, 11'(1 + $urandom % 2046), f};
        case ($urandom % 6)
            0:       return {s, 63'd0};                      // zero
            1:       return {s, 11'd0, f | 52'd1};           // subnormal
            2:       return {s, 11'h7FF, 52'd0};             // infinity
            3:       return {s, 11'h7FF, f | 52'd1};         // NaN
            4:       return {s, 11'h7FE, {52{1'b1}}};        // largest finite
            default: return {s, 11'd1, 52'd0};               // smallest normal
        endcase
    endfunction

    // ---------------- result table ----------------
    localparam int NT = 10;
    int runs [NT];
    int fails[NT];
    int n_printed = 0;

    task automatic fail(input int t, input string msg);
        fails[t]++;
        if (n_printed < 30) begin
            n_printed++;
            $display("FAIL [test %0d] at %0d ns: %s", t, $time, msg);
        end
    endtask

    // =====================================================================
    // Test 0: add/sub random input gaps (including back-to-back)
    // =====================================================================
    task automatic as_stall();
        logic [71:0] q_exp[$];
        int          q_cyc[$];
        int          cyc, issued, done_cnt, pct, c0;
        logic [71:0] e;
        cyc = 0; issued = 0; done_cnt = 0; pct = 50;
        while (done_cnt < N_STALL && cyc < 40 * N_STALL) begin
            @(negedge clk);
            cyc++;
            if (as_valid) begin
                if (q_exp.size() == 0) fail(0, "result with no pending operation");
                else begin
                    e = q_exp.pop_front(); c0 = q_cyc.pop_front();
                    done_cnt++; runs[0]++;
                    if ({as_st, as_r} !== e || cyc - c0 != AS_LAT)
                        fail(0, $sformatf("ID %0d exp=%h/%h got=%h/%h latency=%0d",
                             done_cnt, e[63:0], e[71:64], as_r, as_st, cyc - c0));
                end
            end
            if (cyc % 64 == 0) pct = 5 + int'($urandom % 96);   // vary the stall density
            // operands change every cycle, valid or not
            as_a = rand_operand(); as_b = rand_operand(); as_sub = 1'($urandom & 1);
            as_in_valid = (issued < N_STALL) && (int'($urandom % 100) < pct);
            if (as_in_valid) begin
                q_exp.push_back(ref_model(int'(as_sub), as_a, as_b));
                q_cyc.push_back(cyc);
                issued++;
            end
        end
        as_in_valid = 0;
        if (done_cnt != N_STALL) fail(0, "missing results");
        repeat (20) begin @(negedge clk); if (as_valid) fail(0, "extra result"); end
    endtask

    // =====================================================================
    // Test 1: mul/div random input gaps + requests while busy
    // Test 2: mul/div result and level flags hold until the next accept
    // =====================================================================
    task automatic md_stall();
        logic [71:0] q_exp[$];
        int          issued, done_cnt, gap, idle, junk;
        logic        holding;
        logic [66:0] held;
        logic [71:0] e;
        issued = 0; done_cnt = 0; gap = 0; idle = 0; junk = 0; holding = 0;
        while (done_cnt < N_STALL && idle < 1000) begin
            @(negedge clk);
            idle++;
            if (md_valid) begin
                if (q_exp.size() == 0) fail(1, "result with no pending operation");
                else begin
                    e = q_exp.pop_front();
                    done_cnt++; runs[1]++; idle = 0;
                    if ({md_st, md_r} !== e)
                        fail(1, $sformatf("ID %0d exp=%h/%h got=%h/%h",
                             done_cnt, e[63:0], e[71:64], md_r, md_st));
                    held = {md_unsup, md_ovf, md_unf, md_r};
                    holding = 1;
                end
            end else if (holding) begin
                runs[2]++;
                if ({md_unsup, md_ovf, md_unf, md_r} !== held || md_dbz !== 1'b0)
                    fail(2, "output changed before the next operation was accepted");
            end
            md_a = rand_operand(); md_b = rand_operand(); md_div = 1'($urandom & 1);
            md_in_valid = 0;
            if (md_ready) begin
                if (gap > 0) gap--;
                else if (issued < N_STALL) begin
                    md_in_valid = 1;
                    q_exp.push_back(ref_model(md_div ? 3 : 2, md_a, md_b));
                    issued++;
                    holding = 0;
                    gap = ($urandom & 1) ? 0 : int'($urandom % 30);
                end
            end else begin
                md_in_valid = ($urandom % 100) < 30;   // must be ignored while busy
                if (md_in_valid) junk++;
            end
        end
        md_in_valid = 0;
        if (done_cnt != N_STALL) fail(1, "missing results / timeout");
        repeat (100) begin @(negedge clk); if (md_valid) fail(1, "extra result"); end
        $display("Mul/div requests driven while busy (ignored): %0d", junk);
    endtask

    // =====================================================================
    // Reset helpers
    // =====================================================================
    // Issue one mul/div request (holds i_valid until ready) and check its result
    task automatic md_run_one(input int t, input logic [63:0] a, b, input logic div);
        logic [71:0] e;
        int          n;
        e = ref_model(div ? 3 : 2, a, b);
        md_a = a; md_b = b; md_div = div; md_in_valid = 1;
        n = 0;
        while (!md_ready && n < 200) begin @(negedge clk); n++; end
        n = 0;
        do begin @(negedge clk); md_in_valid = 0; n++; end while (!md_valid && n < 200);
        if (!md_valid)                fail(t, "request produced no result (lost)");
        else if ({md_st, md_r} !== e) fail(t, $sformatf("exp=%h/%h got=%h/%h",
                                           e[63:0], e[71:64], md_r, md_st));
        @(negedge clk);
    endtask

    task automatic as_run_one(input int t, input logic [63:0] a, b, input logic sub);
        logic [71:0] e;
        int          n;
        e = ref_model(int'(sub), a, b);
        as_a = a; as_b = b; as_sub = sub; as_in_valid = 1;
        n = 0;
        do begin @(negedge clk); as_in_valid = 0; n++; end while (!as_valid && n < 50);
        if (!as_valid)                fail(t, "request produced no result (lost)");
        else if ({as_st, as_r} !== e) fail(t, $sformatf("exp=%h/%h got=%h/%h",
                                           e[63:0], e[71:64], as_r, as_st));
        @(negedge clk);
    endtask

    // Hold reset, release it, and make sure no result appears
    task automatic md_pulse_reset(input int t);
        md_rst_n = 0; md_in_valid = 0;
        repeat (3)   begin @(negedge clk); if (md_valid) fail(t, "o_valid during reset"); end
        md_rst_n = 1;
        repeat (100) begin @(negedge clk); if (md_valid) fail(t, "canceled request reappeared"); end
    endtask

    task automatic as_pulse_reset(input int t);
        as_rst_n = 0; as_in_valid = 0;
        repeat (3)  begin @(negedge clk); if (as_valid) fail(t, "o_valid during reset"); end
        as_rst_n = 1;
        repeat (30) begin @(negedge clk); if (as_valid) fail(t, "canceled request reappeared"); end
    endtask

    // mul/div FSM states seen at the moment reset was asserted
    int stage_canceled [10];
    function automatic string stage_name(input int s);
        case (s)
            0: return "IDLE";      1: return "WAIT_MULT"; 2: return "MUL_NORM";
            3: return "DIV_SEED";  4: return "DIV_NR_W";  5: return "DIV_NR_R";
            6: return "DIV_QEST";  7: return "DIV_REM";   8: return "DIV_FIX";
            default: return "ROUND_PACK";
        endcase
    endfunction

    // Test 4: reset k cycles after a mul/div request is accepted
    task automatic md_reset_at(input int k, input logic div);
        logic [63:0] a, b;
        logic [71:0] e;
        int          got, s;
        a = {1'b0, 11'(1000 + $urandom % 40), 20'($urandom), 32'($urandom)};
        b = {1'b0, 11'(1000 + $urandom % 40), 20'($urandom), 32'($urandom)};
        e = ref_model(div ? 3 : 2, a, b);
        while (!md_ready) @(negedge clk);
        md_a = a; md_b = b; md_div = div; md_in_valid = 1;
        got = 0;
        for (int j = 0; j <= k; j++) begin
            @(negedge clk);
            md_in_valid = 0;
            if (md_valid) begin
                got++;
                if ({md_st, md_r} !== e) fail(4, "completed result is wrong");
            end
        end
        if (got > 1) fail(4, "duplicate result");
        s = int'(md_dut.u_core.state);
        if (got == 0) stage_canceled[s]++;
        runs[4]++;
        md_pulse_reset(4);
        md_run_one(4, a, b, div);              // restart
    endtask

    // Test 6: reset with up to AS_LAT add/sub requests in flight
    task automatic as_reset_at(input int k);
        logic [71:0] q[$];
        logic [71:0] e;
        q.delete();
        for (int j = 0; j <= k; j++) begin
            as_a = rand_operand(); as_b = rand_operand(); as_sub = 1'($urandom & 1);
            as_in_valid = 1;
            q.push_back(ref_model(int'(as_sub), as_a, as_b));
            @(negedge clk);
            if (as_valid) begin
                e = q.pop_front();
                if ({as_st, as_r} !== e) fail(6, "completed result is wrong");
            end
        end
        runs[6]++;
        as_pulse_reset(6);
        as_run_one(6, 64'h4000000000000000, 64'h4008000000000000, 1'b0);   // restart
    endtask

    // =====================================================================
    int unsigned seed;
    string       names[NT];

    initial begin
        if (!$value$plusargs("SEED=%d", seed)) seed = 1;
        void'($urandom(seed));
        $display("SEED = %0d", seed);

        names[0] = "ADD/SUB random input stalls";
        names[1] = "MUL/DIV stalls + busy requests";
        names[2] = "MUL/DIV output hold (idle cycles)";
        names[3] = "MUL/DIV reset while idle";
        names[4] = "MUL/DIV reset during operation";
        names[5] = "ADD/SUB reset while idle";
        names[6] = "ADD/SUB reset during operation";
        names[7] = "MUL/DIV request at reset release";
        names[8] = "ADD/SUB request at reset release";
        names[9] = "Reserved";

        repeat (5) @(negedge clk);
        as_rst_n = 1; md_rst_n = 1;
        repeat (5) @(negedge clk);

        as_stall();
        md_stall();

        for (int i = 0; i < 10; i++) begin
            runs[3]++; md_pulse_reset(3);
            md_run_one(3, 64'h4018000000000000, 64'h4008000000000000, 1'(i & 1));
            runs[5]++; as_pulse_reset(5);
            as_run_one(5, 64'h4018000000000000, 64'h4008000000000000, 1'(i & 1));
        end

        for (int k = 0; k <= 80; k++) begin
            md_reset_at(k, 1'b0);
            md_reset_at(k, 1'b1);
        end
        for (int r = 0; r < 10; r++)
            for (int k = 0; k <= AS_LAT + 1; k++) as_reset_at(k);

        // request offered d cycles after reset release
        for (int d = 0; d <= 4; d++) begin
            for (int div = 0; div < 2; div++) begin
                md_rst_n = 0; repeat (3) @(negedge clk); md_rst_n = 1;
                repeat (d) @(negedge clk);
                runs[7]++;
                md_run_one(7, 64'h4018000000000000, 64'h4008000000000000, 1'(div));
                as_rst_n = 0; repeat (3) @(negedge clk); as_rst_n = 1;
                repeat (d) @(negedge clk);
                runs[8]++;
                as_run_one(8, 64'h4018000000000000, 64'h4008000000000000, 1'(div));
            end
        end

        $display("");
        $display("TABLE 2.5: STALL AND RESET TESTS, SEED = %0d", seed);
        $display("| Test                              |  Runs | Failures |");
        $display("|-----------------------------------|-------|----------|");
        for (int t = 0; t < NT - 1; t++)
            $display("| %-33s | %5d | %8d |", names[t], runs[t], fails[t]);

        $display("");
        $display("MUL/DIV FSM state when reset canceled an operation");
        for (int s = 0; s < 10; s++)
            if (stage_canceled[s] > 0) $display("  %-10s : %0d", stage_name(s), stage_canceled[s]);

        if (fails.sum() == 0) $display("ALL PASS");
        else                  $display("FAILURES: %0d", fails.sum());
        $stop;
    end
endmodule
