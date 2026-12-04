`timescale 1ns/1ps
// Directed + 100-row sample table + randomized RNE check of fp64_addsub_datapath
// against a host-double reference: $realtobits($bitstoreal(a) +/- $bitstoreal(b)) = IEEE 754 RNE.
// Mirrors the wrapper's DAZ (denormal inputs -> signed zero), FTZ (denormal results -> signed zero),
// and Unsupported handling (Inf/NaN input -> quiet NaN 7FF8_0000_0000_0000).
// Status: [2]=Unsupported, [1]=Overflow, [0]=Underflow(FTZ); result bits AND status must match.
// Plusargs: +SEED=<n> (default 1), +VEC=<file> (optional Objective 1 vectors)

module tb_fp64_addsub_rne_rand;
    localparam int WE      = 11;
    localparam int WF      = 52;
    localparam int LATENCY = 6;
    localparam int N_RAND  = 20000;      // each iteration runs one ADD and one SUB
    localparam int N_SAMPLE_PAIRS = 50;  // 50 pairs -> 100 table rows (# 0..99)
    localparam logic [63:0] QNAN = 64'h7FF8_0000_0000_0000;

    logic        clk = 0, rst = 1, start = 0, is_sub = 0;
    logic [63:0] A = '0, B = '0, R;
    logic        done;
    logic        unsupported, overflow, underflow;

    fp64_addsub_datapath #(
        .W_EXP(WE),
        .W_FRAC(WF),
        .LATENCY(LATENCY)
    ) dut (
        .i_clk(clk),
        .i_rst_n(~rst),
        .i_valid(start),
        .i_operandA(A),
        .i_operandB(B),
        .i_opc_sub(is_sub),

        .o_result(R),
        .o_valid(done),
        .o_unsupported(unsupported),
        .o_overflow(overflow),
        .o_underflow(underflow)
    );

    always #10 clk = ~clk;   // 50 MHz

    // index 0 = ADD, 1 = SUB
    int n_gen  [2] = '{0, 0};
    int n_pass [2] = '{0, 0};
    int n_fail [2] = '{0, 0};
    int n_tout [2] = '{0, 0};
    int n_vec  [2] = '{0, 0};          // vectors taken from the +VEC file
    int n_printed_fail = 0;

    // mismatch classes
    localparam int C_RND = 0, C_NORM = 1, C_POL = 2, C_STAT = 3, C_CTRL = 4;
    int  n_cls [2][5];                  // int arrays start at 0
    time t_start;                       // launch time of the current operation

    function automatic string cls_name(input int c);
        case (c)
            C_RND:   return "rounding";
            C_NORM:  return "normalization";
            C_POL:   return "policy";
            C_STAT:  return "status";
            default: return "control";
        endcase
    endfunction

    function automatic bit is_subnormal(input logic [63:0] x);
        return (x[62:52] == 11'd0) && (x[51:0] != 52'd0);
    endfunction

    // Heuristic triage: confirm the root cause on the waveform.
    function automatic int classify(input logic to, input logic [63:0] got, exp_bits, input bit special);
        if (to)                                                    return C_CTRL;
        if (got === exp_bits)                                      return C_STAT;
        if (special)                                               return C_POL;
        if (got - exp_bits == 64'd1 || exp_bits - got == 64'd1)    return C_RND;
        return C_NORM;
    endfunction

    task automatic log_fail(input int u, c, input string op, input logic [63:0] a, b, exp_bits, got,
                            input logic [7:0] exp_st, obs_st);
        n_cls[u][c]++;
        if (n_cls[u][c] == 1)
            $display("FIRST FAIL [%s, %s] start=%0d ns end=%0d ns A=%h B=%h exp=%h/%h got=%h/%h",
                     op, cls_name(c), t_start, $time, a, b, exp_bits, exp_st, got, obs_st);
    endtask

    task automatic run_op(input logic [63:0] a, b, input logic sub,
                          output logic [63:0] got, output logic [2:0] obs_flags, output logic to);
        int cnt;
        @(posedge clk);
        A <= a; B <= b; is_sub <= sub; start <= 1'b1;
        t_start = $time;
        @(posedge clk);
        start <= 1'b0;
        #1;
        cnt = 0;
        while (!done && cnt < 100) begin
            @(posedge clk); #1; cnt++;
        end
        to        = !done;
        got       = R;
        obs_flags = {unsupported, overflow, underflow};
    endtask

    // idx >= 0 : print a numbered table row for this case
    // idx <  0 : silent unless it fails (first 20 failures printed)
    task automatic check(input logic [63:0] a, b, input logic sub,
                         input string name, input int idx);
        logic [63:0] got, exp_bits, a_clean, b_clean, b_eff;
        logic [2:0]  obs_flags, exp_flags;
        logic        to, a_unsup, b_unsup, cancel;
        real         ra, rb, rr;
        int          u, c;
        bit          special;
        string       st;

        u = sub ? 1 : 0;
        n_gen[u]++;

        // 1. Emulate Hardware DAZ (Denormals-Are-Zero) for inputs
        a_clean = (a[62:52] == 11'd0) ? {a[63], 63'd0} : a;
        b_clean = (b[62:52] == 11'd0) ? {b[63], 63'd0} : b;
        b_eff   = sub ? {~b_clean[63], b_clean[62:0]} : b_clean;

        a_unsup = (a_clean[62:52] == 11'h7FF);
        b_unsup = (b_clean[62:52] == 11'h7FF);
        cancel  = (a_clean[62:0] == b_eff[62:0]) && (a_clean[63] != b_eff[63]);

        // 2. Reference math model
        exp_flags = 3'b000;
        if (a_unsup || b_unsup) begin
            exp_bits  = QNAN;
            exp_flags = 3'b100;
        end else begin
            ra = $bitstoreal(a_clean);
            rb = $bitstoreal(b_eff);
            rr = ra + rb;
            exp_bits = $realtobits(rr);

            // 3. Emulate Hardware FTZ (Flush-to-Zero) for outputs
            if (exp_bits[62:52] == 11'd0 && exp_bits[62:0] != 63'd0) begin
                exp_bits = {exp_bits[63], 63'd0};
                if (!cancel) exp_flags[0] = 1'b1;
            end
            if (exp_bits[62:52] == 11'h7FF) exp_flags[1] = 1'b1;
        end

        run_op(a, b, sub, got, obs_flags, to);

        if (to) begin
            n_tout[u]++; n_fail[u]++; st = "TIMEOUT";
        end else if (got === exp_bits && obs_flags === exp_flags) begin
            n_pass[u]++; st = "PASS";
        end else begin
            n_fail[u]++; st = "FAIL";
        end

        if (st != "PASS") begin
            special = is_subnormal(a) || is_subnormal(b) || a_unsup || b_unsup || (exp_flags != 3'b000);
            c = classify(to, got, exp_bits, special);
            log_fail(u, c, sub ? "SUB" : "ADD", a, b, exp_bits, got, 8'(exp_flags), 8'(obs_flags));
        end

        if (idx >= 0 || (st != "PASS" && n_printed_fail < 20)) begin
            if (idx < 0) n_printed_fail++;
            $display("| %3d | %-3s | %-14s | %h | %h | %h | %h | %h | %h | %-7s |",
                     idx, sub ? "SUB" : "ADD", name, a, b, exp_bits, got, 8'(exp_flags), 8'(obs_flags), st);
        end
        // a timed-out operation must not leak into the next one
        if (to) begin
            rst <= 1'b1; repeat (5) @(posedge clk);
            rst <= 1'b0; repeat (2) @(posedge clk);
        end
    endtask

    function automatic logic [51:0] gen_frac(input int mode);
        logic [51:0] f;
        f = {20'($urandom), 32'($urandom)};
        case (mode)
            1: f = {52{1'b1}} - 52'(32'($urandom) % 256);  // near all-ones (carry-out cases)
            2: f = 52'(32'($urandom) % 256);               // near 1.0
            default: ;                                     // fully random
        endcase
        return f;
    endfunction

    function automatic logic [10:0] gen_exp();
        if ($urandom % 10 == 0) return 11'(1 + 32'($urandom) % 2046);   // full range (ovf/unf)
        else                    return 11'(512 + 32'($urandom) % 1024); // mostly in range
    endfunction

    function automatic logic [10:0] gen_exp_mid();                      // never over/underflows
        return 11'(768 + 32'($urandom) % 512);
    endfunction

    function automatic string mode_name(input int mode);
        case (mode)
            1: return "cancellation";
            2: return "close exps";
            3: return "far exps (stky)";
            default: return "random";
        endcase
    endfunction

    // mode 0: random | 1: same exp, near-equal fracs (cancellation / renorm shift)
    // mode 2: exp diff -3..+3, near all-ones / near 1.0 fracs | 3: exp diff ~50..57 (guard/round/sticky/ties)
    task automatic gen_pair(input int mode, input bit full, output logic [63:0] a, b);
        int          ea, eb, d;
        logic        sa, sb;
        logic [51:0] fa, fb;

        sa = 1'($urandom & 1);
        sb = 1'($urandom & 1);
        ea = full ? int'(gen_exp()) : int'(gen_exp_mid());
        eb = full ? int'(gen_exp()) : int'(gen_exp_mid());
        fa = gen_frac(0);
        fb = gen_frac(0);

        case (mode)
            1: begin
                eb = ea;
                fb = fa + 52'(32'($urandom) % 16);
            end
            2: begin
                d  = int'($urandom % 7) - 3;
                eb = ea + d;
                fa = gen_frac(1 + int'($urandom % 2));
                fb = gen_frac(1 + int'($urandom % 2));
            end
            3: begin
                d = 50 + int'($urandom % 8);
                if ($urandom % 2) d = -d;
                eb = ea - d;
                if ($urandom % 2) fb = '0;   // power of two -> exact half-ulp ties at d=53
            end
            default: ;
        endcase

        if (eb < 1)    eb = 1;
        if (eb > 2046) eb = 2046;
        a = {sa, 11'(ea), fa};
        b = {sb, 11'(eb), fb};
    endtask

    // Vector file: one "<OP> <A hex> <B hex>" per line, OP = ADD/SUB/MUL/DIV, '#' = comment.
    // Lines for the other datapath are skipped.
    task automatic run_vector_file(input string path);
        int          fd, n;
        string       line, op;
        logic [63:0] va, vb;
        fd = $fopen(path, "r");
        if (fd == 0) $fatal(1, "Cannot open vector file %s", path);
        while ($fgets(line, fd) > 0) begin
            n = $sscanf(line, "%s %h %h", op, va, vb);
            if (n < 1 || op.getc(0) == "#") continue;
            if (n != 3 || !(op == "ADD" || op == "SUB" || op == "MUL" || op == "DIV"))
                $fatal(1, "Bad vector line: %s", line);
            if (op == "ADD")      begin n_vec[0]++; check(va, vb, 1'b0, "vector file", -1); end
            else if (op == "SUB") begin n_vec[1]++; check(va, vb, 1'b1, "vector file", -1); end
        end
        $fclose(fd);
    endtask

    logic [63:0] a, b;
    int          mode;
    int unsigned seed;
    string       vec_path;

    initial begin
        if (!$value$plusargs("SEED=%d", seed)) seed = 1;
        void'($urandom(seed));
        $display("SEED = %0d", seed);

        repeat (5) @(posedge clk);
        rst <= 1'b0;
        repeat (2) @(posedge clk);

        // ---- directed ----
        $display("");
        $display("TABLE 1: DIRECTED VECTORS");
        $display("|   # | Op  | Test case      | Operand A        | Operand B        | Expected         | Observed         | ExSt | ObSt | Status  |");
        $display("|-----|-----|----------------|------------------|------------------|------------------|------------------|------|------|---------|");
        check(64'h3FF0000000000000, 64'h3CA0000000000000, 0, "tie, even (dn)",  0);
        check(64'h3FF0000000000001, 64'h3CA0000000000000, 0, "tie, odd (up)",   1);
        check(64'h3FF0000000000000, 64'h3CA0000000000001, 0, "above tie (up)",  2);
        check(64'h3FF0000000000000, 64'h3C90000000000000, 1, "sub tie (even)",  3);
        check(64'h3FF0000000000000, 64'h3CA0000000000000, 1, "sub exact 1-2^-53", 4);
        check(64'h3FFFFFFFFFFFFFFF, 64'h3FFFFFFFFFFFFFFF, 0, "sum>=2, carry",   5);
        check(64'h3FF0000000000000, 64'hBFF0000000000000, 0, "add exact cancel",6);
        check(64'h3FF0000000000000, 64'h3FF0000000000000, 1, "sub exact cancel",7);
        check(64'h3FF0000000000001, 64'h3FF0000000000000, 1, "massive cancel",  8);
        check(64'h3FF0000000000000, 64'h0010000000000000, 0, "1.0 + min normal",9);

        // Explicit Exception Tests
        check(64'h0010000000000001, 64'h8010000000000000, 0, "ADD Underflow",  10);
        check(64'h0010000000000001, 64'h0010000000000000, 1, "SUB Underflow",  11);
        check(64'h7FEFFFFFFFFFFFFF, 64'h7FEFFFFFFFFFFFFF, 0, "ADD Overflow",   12);
        check(64'hFFEFFFFFFFFFFFFF, 64'h7FEFFFFFFFFFFFFF, 1, "SUB Overflow",   13);
        check(64'h7FF8000000000000, 64'h3FF0000000000000, 0, "ADD NaN + 1.0",  14);
        check(64'h7FF0000000000000, 64'h3FF0000000000000, 1, "SUB Inf - 1.0",  15);
        check(64'h7FF0000000000000, 64'hFFF0000000000000, 0, "ADD Inf + -Inf", 16);
        check(64'h0000000000000001, 64'h0000000000000000, 0, "DAZ in A",       17);
        check(64'h0000000000000000, 64'h8000000000000001, 1, "DAZ in B",       18);
        check(64'h4000000000000000, 64'h0000000000000000, 0, "x + 0",          19);
        check(64'h0000000000000000, 64'h4000000000000000, 1, "0 - x",          20);
        check(64'h0000000000000001, 64'h3FF0000000000000, 0, "DAZ sub + 1.0",  21);
        check(64'h3FF0000000000000, 64'h000FFFFFFFFFFFFF, 1, "DAZ 1.0 - sub",  22);
	check(64'h8000000000000000, 64'h8000000000000000, 0, "(-0.0) + (-0.0)", 23);  
	check(64'h8000000000000000, 64'h0000000000000000, 1, "(-0.0) - (+0.0)", 24);  
	check(64'h0010000000000000, 64'h800FFFFFFFFFFFFF, 1, "min norm - sub", 25);  


        // ---- Objective 1 vectors ----
        if ($value$plusargs("VEC=%s", vec_path)) run_vector_file(vec_path);
        else $display("No +VEC file given; vector-file cases skipped.");

        // ---- 100-row sample table (50 operand pairs, each as ADD then SUB) ----
        $display("");
        $display("TABLE 2: SAMPLE RUN (100 TESTS, MID-RANGE EXPONENTS)");
        $display("|   # | Op  | Operand mode   | Operand A        | Operand B        | Expected         | Observed         | ExSt | ObSt | Status  |");
        $display("|-----|-----|----------------|------------------|------------------|------------------|------------------|------|------|---------|");
        for (int i = 0; i < N_SAMPLE_PAIRS; i++) begin
            mode = $urandom % 4;
            gen_pair(mode, 1'b0, a, b);
            check(a, b, 1'b0, mode_name(mode), 2*i);
            check(a, b, 1'b1, mode_name(mode), 2*i + 1);
        end

        // ---- randomized (silent unless failing) ----
        for (int i = 0; i < N_RAND; i++) begin
            mode = $urandom % 4;
            gen_pair(mode, 1'b1, a, b);
            check(a, b, 1'b0, "random", -1);
            check(a, b, 1'b1, "random", -1);
        end

        $display("");
        $display("TABLE 3: SUMMARY (directed + vector file + sample + random), SEED = %0d", seed);
        $display("| Unit | Generated | Compared | Pass  | Fail | Timeout | From VEC |");
        $display("|------|-----------|----------|-------|------|---------|----------|");
        $display("| ADD  | %9d | %8d | %5d | %4d | %7d | %7d |",
                 n_gen[0], n_pass[0] + n_fail[0], n_pass[0], n_fail[0], n_tout[0], n_vec[0]);
        $display("| SUB  | %9d | %8d | %5d | %4d | %7d | %7d |",
                 n_gen[1], n_pass[1] + n_fail[1], n_pass[1], n_fail[1], n_tout[1], n_vec[1]);

        $display("");
        $display("TABLE 4: MISMATCHES BY CLASS");
        $display("| Unit | Rounding | Normalization | Policy | Status | Control |");
        $display("|------|----------|---------------|--------|--------|---------|");
        $display("| ADD  | %8d | %13d | %6d | %6d | %7d |",
                 n_cls[0][C_RND], n_cls[0][C_NORM], n_cls[0][C_POL], n_cls[0][C_STAT], n_cls[0][C_CTRL]);
        $display("| SUB  | %8d | %13d | %6d | %6d | %7d |",
                 n_cls[1][C_RND], n_cls[1][C_NORM], n_cls[1][C_POL], n_cls[1][C_STAT], n_cls[1][C_CTRL]);
        if ((n_fail[0] + n_fail[1]) == 0) $display("ALL PASS");
        $stop;
    end
endmodule

`timescale 1ns/1ps
// Directed + 100-row sample table + randomized RNE check of fp64_muldiv_datapath
// against a host-double reference: $realtobits($bitstoreal(a) * / $bitstoreal(b)) = IEEE 754 RNE.
// Completely mirrors FTZ/DAZ and custom DBZ/Unsupported handling of the hardware wrapper.
// Status: [3]=DivByZero, [2]=Unsupported, [1]=Overflow, [0]=Underflow(FTZ); result bits AND status must match.
// Plusargs: +SEED=<n> (default 1), +VEC=<file> (optional Objective 1 vectors)

module tb_fp64_muldiv_rne_rand;
    localparam int WE      = 11;
    localparam int WF      = 52;
    localparam int N_RAND  = 20000;      // each iteration runs one MUL and one DIV
    localparam int N_SAMPLE_PAIRS = 50;  // 50 pairs -> 100 table rows (# 0..99)

    // Expected status for exception cases (edit if the documented policy differs)
    localparam logic [7:0] ST_UNF = 8'h01, ST_OVF = 8'h02, ST_UNSUP = 8'h04, ST_DBZ = 8'h0C;

    logic        clk = 0, rst = 1, start = 0, is_div = 0;
    logic [63:0] A = '0, B = '0, R;
    logic        ready, done;
    
    // Status flags from the wrapper
    logic        unsupported, overflow, underflow, div_by_zero;

    // Instantiate the wrapper instead of the internal core
    fp64_muldiv_datapath #(
        .W_EXP(WE),
        .W_FRAC(WF)
    ) dut (
        .i_clk(clk),
        .i_rst_n(~rst),            // Wrapper expects active-low reset
        .i_valid(start),
        .i_operandA(A),            // Wrapper takes raw 64-bit IEEE-754
        .i_operandB(B),
        .i_opcode({1'b1, is_div}), // 2'b10 = MUL, 2'b11 = DIV
        
        .o_result(R),
        .o_valid(done),
        .o_ready(ready),
        .o_unsupported(unsupported),
        .o_overflow(overflow),
        .o_underflow(underflow),
        .o_div_by_zero(div_by_zero)
    );

    always #10 clk = ~clk;   // 50 MHz

    // index 0 = MUL, 1 = DIV
    int n_gen  [2] = '{0, 0};
    int n_pass [2] = '{0, 0};
    int n_fail [2] = '{0, 0};
    int n_tout [2] = '{0, 0};
    int n_vec  [2] = '{0, 0};          // vectors taken from the +VEC file
    int n_printed_fail = 0;

    // mismatch classes
    localparam int C_RND = 0, C_NORM = 1, C_POL = 2, C_STAT = 3, C_CTRL = 4;
    int  n_cls [2][5];                  // int arrays start at 0
    time t_start;                       // launch time of the current operation

    function automatic string cls_name(input int c);
        case (c)
            C_RND:   return "rounding";
            C_NORM:  return "normalization";
            C_POL:   return "policy";
            C_STAT:  return "status";
            default: return "control";
        endcase
    endfunction

    function automatic bit is_subnormal(input logic [63:0] x);
        return (x[62:52] == 11'd0) && (x[51:0] != 52'd0);
    endfunction

    // Heuristic triage: confirm the root cause on the waveform.
    function automatic int classify(input logic to, input logic [63:0] got, exp_bits, input bit special);
        if (to)                                                    return C_CTRL;
        if (got === exp_bits)                                      return C_STAT;
        if (special)                                               return C_POL;
        if (got - exp_bits == 64'd1 || exp_bits - got == 64'd1)    return C_RND;
        return C_NORM;
    endfunction

    task automatic log_fail(input int u, c, input string op, input logic [63:0] a, b, exp_bits, got,
                            input logic [7:0] exp_st, obs_st);
        n_cls[u][c]++;
        if (n_cls[u][c] == 1)
            $display("FIRST FAIL [%s, %s] start=%0d ns end=%0d ns A=%h B=%h exp=%h/%h got=%h/%h",
                     op, cls_name(c), t_start, $time, a, b, exp_bits, exp_st, got, obs_st);
    endtask

    task automatic run_op(input logic [63:0] a, b, input logic div,
                          output logic [63:0] got, output logic [3:0] obs_flags, output logic to);
        int cnt;
        cnt = 0;
        t_start = $time;
        while (!ready && cnt < 1000) begin @(posedge clk); cnt++; end
        if (!ready) begin
            to = 1'b1; got = 'x; obs_flags = 'x;
            return;
        end
        @(posedge clk);
        A <= a; B <= b; is_div <= div; start <= 1'b1;
        t_start = $time;
        @(posedge clk);
        start <= 1'b0;
        #1;
        cnt = 0;
        while (!done && cnt < 1000) begin
            @(posedge clk); #1; cnt++;
        end
        to        = !done;
        got       = R;
        obs_flags = {div_by_zero, unsupported, overflow, underflow};   // status byte [3:0]
    endtask

    // idx >= 0 : print a numbered table row for this case
    // idx <  0 : silent unless it fails (first 20 failures printed)
    task automatic check(input logic [63:0] a, b, input logic div,
                         input string name, input int idx);
        logic [63:0] got, exp_bits;
        logic [3:0]  obs_flags;
        logic [7:0]  exp_st, obs_st;
        logic        to;
        real         ra, rb, rr;
        int          u, c;
        bit          special;
        string       st;
        
        logic [63:0] a_clean, b_clean;
        logic        a_unsup, b_unsup, b_is_zero;
        
        u = div ? 1 : 0;
        n_gen[u]++;
        
        // 1. Emulate Hardware DAZ (Denormals-Are-Zero) for Inputs
        a_clean = (a[62:52] == 11'd0) ? {a[63], 63'd0} : a;
        b_clean = (b[62:52] == 11'd0) ? {b[63], 63'd0} : b;
        
        a_unsup   = (a_clean[62:52] == 11'h7FF);
        b_unsup   = (b_clean[62:52] == 11'h7FF);
        b_is_zero = (b_clean[62:52] == 11'd0);
        
        // 2. Reference Math Model
        exp_st = 8'h00;
        if (a_unsup || b_unsup) begin
            exp_bits = 64'd0;                       // wrapper forces +0
            exp_st   = ST_UNSUP;
        end else if (div && b_is_zero) begin
            exp_bits = 64'd0;                       // wrapper forces +0
            exp_st   = ST_DBZ;
        end else begin
            ra = $bitstoreal(a_clean);
            rb = $bitstoreal(b_clean);
            rr = div ? (ra / rb) : (ra * rb);
            exp_bits = $realtobits(rr);

            if (exp_bits[62:52] == 11'h7FF) begin
                exp_st = ST_OVF;
            end else if (exp_bits[62:52] == 11'd0) begin
                // 3. Emulate Hardware FTZ; also covers results that underflow all the way to zero
                exp_bits = {exp_bits[63], 63'd0};
                if (a_clean[62:0] != 63'd0 && b_clean[62:0] != 63'd0) exp_st = ST_UNF;
            end
        end

        run_op(a, b, div, got, obs_flags, to);
        obs_st = {4'b0, obs_flags};

        if (to) begin
            n_tout[u]++; n_fail[u]++; st = "TIMEOUT";
        end else if (got === exp_bits && obs_st === exp_st) begin
            n_pass[u]++; st = "PASS";
        end else begin
            n_fail[u]++; st = "FAIL";
        end

        if (st != "PASS") begin
            special = is_subnormal(a) || is_subnormal(b) || (exp_st != 8'h00);
            c = classify(to, got, exp_bits, special);
            log_fail(u, c, div ? "DIV" : "MUL", a, b, exp_bits, got, exp_st, obs_st);
        end

        if (idx >= 0 || (st != "PASS" && n_printed_fail < 20)) begin
            if (idx < 0) n_printed_fail++;
            $display("| %3d | %-3s | %-14s | %h | %h | %h | %h | %h | %h | %-7s |",
                     idx, div ? "DIV" : "MUL", name, a, b, exp_bits, got, exp_st, obs_st, st);
        end
        // a timed-out operation must not leak into the next one
        if (to) begin
            rst <= 1'b1; repeat (5) @(posedge clk);
            rst <= 1'b0; repeat (2) @(posedge clk);
        end
    endtask

    function automatic logic [51:0] gen_frac(input int mode);
        logic [51:0] f;
        // Strictly sized to 52 bits to prevent ModelSim truncation warnings
        f = {20'($urandom), 32'($urandom)}; 
        case (mode)
            1: f = {52{1'b1}} - 52'(32'($urandom) % 256);  // near all-ones (carry-out cases)
            2: f = 52'(32'($urandom) % 256);               // near 1.0
            3: f = {f[51:26], 26'b0};                      // 27-bit mantissas -> MUL ties
            default: ;                                     // fully random
        endcase
        return f;
    endfunction

    function automatic string mode_name(input int mode);
        case (mode)
            1: return "near all-ones";
            2: return "near 1.0";
            3: return "27-bit mant";
            default: return "random";
        endcase
    endfunction

    function automatic logic [10:0] gen_exp();
        if ($urandom % 10 == 0) return 11'(1 + 32'($urandom) % 2046);   // full range (ovf/unf)
        else                    return 11'(512 + 32'($urandom) % 1024); // mostly in range
    endfunction

    function automatic logic [10:0] gen_exp_mid();                      // never over/underflows
        return 11'(768 + 32'($urandom) % 512);
    endfunction

    // Vector file: one "<OP> <A hex> <B hex>" per line, OP = ADD/SUB/MUL/DIV, '#' = comment.
    // Lines for the other datapath are skipped.
    task automatic run_vector_file(input string path);
        int          fd, n;
        string       line, op;
        logic [63:0] va, vb;
        fd = $fopen(path, "r");
        if (fd == 0) $fatal(1, "Cannot open vector file %s", path);
        while ($fgets(line, fd) > 0) begin
            n = $sscanf(line, "%s %h %h", op, va, vb);
            if (n < 1 || op.getc(0) == "#") continue;
            if (n != 3 || !(op == "ADD" || op == "SUB" || op == "MUL" || op == "DIV"))
                $fatal(1, "Bad vector line: %s", line);
            if (op == "MUL")      begin n_vec[0]++; check(va, vb, 1'b0, "vector file", -1); end
            else if (op == "DIV") begin n_vec[1]++; check(va, vb, 1'b1, "vector file", -1); end
        end
        $fclose(fd);
    endtask

    logic [63:0] a, b;
    int          mode;
    int unsigned seed;
    string       vec_path;

    initial begin
        if (!$value$plusargs("SEED=%d", seed)) seed = 1;
        void'($urandom(seed));
        $display("SEED = %0d", seed);

        repeat (5) @(posedge clk);
        rst <= 1'b0;
        repeat (2) @(posedge clk);

        // ---- directed ----
        $display("");
        $display("TABLE 1: DIRECTED VECTORS");
        $display("|   # | Op  | Test case      | Operand A        | Operand B        | Expected         | Observed         | ExSt | ObSt | Status  |");
        $display("|-----|-----|----------------|------------------|------------------|------------------|------------------|------|------|---------|");
        check(64'h3FF0000004000000, 64'h3FF0000002000000, 0, "tie, even (dn)",  0);
        check(64'h3FF0000004000001, 64'h3FF0000002000000, 0, "above tie (up)",  1);
        check(64'h3FFFFFFFFFFFFFFF, 64'h3FF0000000000001, 0, "prod>=2, carry",  2);
        check(64'h3FFFFFFFFFFFFFFF, 64'h3FFFFFFFFFFFFFFF, 0, "ones x ones",     3);
        check(64'h4018000000000000, 64'h4008000000000000, 1, "exact 6/3",       4);
        check(64'h3FF0000000000000, 64'h4008000000000000, 1, "1/3 (dn)",        5);
        check(64'h3FF0000000000000, 64'h4024000000000000, 1, "1/10 (up)",       6);
        check(64'h3FFFFFFFFFFFFFFF, 64'h3FFFFFFFFFFFFFFF, 1, "x/x",             7);
        check(64'h3FFFFFFFFFFFFFFF, 64'h3FF0000000000001, 1, "large/small",     8);
        check(64'h3FF0000000000000, 64'h3FFFFFFFFFFFFFFF, 1, "Ma<Mb shift",     9);
        
        // Explicit Exception Tests
        check(64'h7FEFFFFFFFFFFFFF, 64'h4000000000000000, 0, "MUL Overflow",   10);
        check(64'h7FEFFFFFFFFFFFFF, 64'h3FE0000000000000, 1, "DIV Overflow",   11);
        check(64'h0010000000000000, 64'h3FE0000000000000, 0, "MUL Underflow",  12);
        check(64'h0010000000000000, 64'h4000000000000000, 1, "DIV Underflow",  13);
        check(64'h3FF0000000000000, 64'h0000000000000000, 1, "DIV by Zero",    14);
        check(64'h7FF0000000000000, 64'h3FF0000000000000, 0, "MUL Inf * 1.0",  15);
        check(64'h7FF8000000000000, 64'h3FF0000000000000, 1, "DIV NaN / 1.0",  16);
        check(64'h0000000000000000, 64'h0000000000000000, 1, "DIV 0 / 0",      17);
        check(64'h3FF0000000000000, 64'h0000000000000001, 0, "DAZ 1.0 * sub",  18);
        check(64'h3FF0000000000000, 64'h0000000000000001, 1, "DAZ 1.0 / sub",  19);
        check(64'h000FFFFFFFFFFFFF, 64'h3FF0000000000000, 1, "DAZ sub / 1.0",  20);
        check(64'h1000000000000000, 64'h1000000000000000, 0, "MUL deep unf",   21);
        check(64'hBFF0000000000000, 64'h0000000000000000, 2, "MUL neg zero sign", 22);  
	check(64'hBFF0000000000000, 64'h0010000000000000, 2, "MUL neg underflow", 23);  
	check(64'h3FF0000000000001, 64'h4000000000000000, 3, "DIV tie, odd (up)", 24);  
	check(64'h3FF0000000000002, 64'h4000000000000000, 3, "DIV tie, even (dn)",25);   
	check(64'h4008000000000000, 64'h4010000000000000, 2, "MUL 3*4",        26);  
	check(64'h4036000000000000, 64'h4008000000000000, 3, "DIV 22/3",       27);  

        // ---- Objective 1 vectors ----
        if ($value$plusargs("VEC=%s", vec_path)) run_vector_file(vec_path);
        else $display("No +VEC file given; vector-file cases skipped.");

        // ---- 100-row sample table (50 operand pairs, each as MUL then DIV) ----
        $display("");
        $display("TABLE 2: SAMPLE RUN (100 TESTS, MID-RANGE EXPONENTS)");
        $display("|   # | Op  | Mantissa mode  | Operand A        | Operand B        | Expected         | Observed         | ExSt | ObSt | Status  |");
        $display("|-----|-----|----------------|------------------|------------------|------------------|------------------|------|------|---------|");
        for (int i = 0; i < N_SAMPLE_PAIRS; i++) begin
            mode = $urandom % 4;
            // Using bitwise AND for strictly sized 1-bit logic
            a = {1'($urandom & 1'b1), gen_exp_mid(), gen_frac(mode)};
            b = {1'($urandom & 1'b1), gen_exp_mid(), gen_frac(mode)};
            check(a, b, 1'b0, mode_name(mode), 2*i);
            check(a, b, 1'b1, mode_name(mode), 2*i + 1);
        end

        // ---- randomized (silent unless failing) ----
        for (int i = 0; i < N_RAND; i++) begin
            mode = $urandom % 4;
            a = {1'($urandom & 1'b1), gen_exp(), gen_frac(mode)};
            b = {1'($urandom & 1'b1), gen_exp(), gen_frac(mode)};
            check(a, b, 1'b0, "random", -1);
            check(a, b, 1'b1, "random", -1);
        end

        $display("");
        $display("TABLE 3: SUMMARY (directed + vector file + sample + random), SEED = %0d", seed);
        $display("| Unit | Generated | Compared | Pass  | Fail | Timeout | From VEC |");
        $display("|------|-----------|----------|-------|------|---------|----------|");
        $display("| MUL  | %9d | %8d | %5d | %4d | %7d | %7d |",
                 n_gen[0], n_pass[0] + n_fail[0], n_pass[0], n_fail[0], n_tout[0], n_vec[0]);
        $display("| DIV  | %9d | %8d | %5d | %4d | %7d | %7d |",
                 n_gen[1], n_pass[1] + n_fail[1], n_pass[1], n_fail[1], n_tout[1], n_vec[1]);

        $display("");
        $display("TABLE 4: MISMATCHES BY CLASS");
        $display("| Unit | Rounding | Normalization | Policy | Status | Control |");
        $display("|------|----------|---------------|--------|--------|---------|");
        $display("| MUL  | %8d | %13d | %6d | %6d | %7d |",
                 n_cls[0][C_RND], n_cls[0][C_NORM], n_cls[0][C_POL], n_cls[0][C_STAT], n_cls[0][C_CTRL]);
        $display("| DIV  | %8d | %13d | %6d | %6d | %7d |",
                 n_cls[1][C_RND], n_cls[1][C_NORM], n_cls[1][C_POL], n_cls[1][C_STAT], n_cls[1][C_CTRL]);
        if ((n_fail[0] + n_fail[1]) == 0) $display("ALL PASS");
        $stop;
    end
endmodule