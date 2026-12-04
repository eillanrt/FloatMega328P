`timescale 1ns/1ps
// Batch execution latency testbench for floatmega328p.
// Measures FPGA execute time only: HS_to_FPGA pulse -> HS_to_MCU rising,
// counted in 50 MHz clock cycles. SPI load/readback is modeled as an ideal
// 8 MHz mode-0 master and is NOT part of the measured window.
module tb_batch_latency;

    localparam real T_HALF      = 62.5;     // 8 MHz SPI -> 125 ns period
    localparam real T_GAP       = 250.0;    // CS-high gap between transactions
    localparam int  NSZ         = 3;
    localparam int  NMODE       = 5;        // ADD, SUB, MUL, DIV, MIX
    localparam int  MAXN        = 50;
    localparam int  TIMEOUT_CYC = 100000;

    logic clk_50mhz = 0;
    always #10 clk_50mhz = ~clk_50mhz;      // 50 MHz

    logic btn_n = 1, spi_cs = 1, spi_sclk = 0, spi_mosi = 0, HS_to_FPGA = 0;
    wire  spi_miso, HS_to_MCU, FPGA_IS_READY;

    floatmega328p dut (
        .clk_50mhz     (clk_50mhz),
        .btn_n         (btn_n),
        .spi_cs        (spi_cs),
        .spi_sclk      (spi_sclk),
        .spi_mosi      (spi_mosi),
        .spi_miso      (spi_miso),
        .HS_to_FPGA    (HS_to_FPGA),
        .HS_to_MCU     (HS_to_MCU),
        .FPGA_IS_READY (FPGA_IS_READY)
    );

    int    sizes     [NSZ]  = '{1, 10, 50};
    string mode_name [NMODE] = '{"ADD", "SUB", "MUL", "DIV", "MIX"};
    int    cyc_tab   [NMODE][NSZ];
    int    mism_tab  [NMODE][NSZ];

    logic [63:0] xa   [MAXN];
    logic [63:0] ya   [MAXN];
    logic [1:0]  opa  [MAXN];
    logic [63:0] expa [MAXN];

    // ---------------------------------------------------------------
    // Helpers
    // ---------------------------------------------------------------
    function automatic logic [63:0] rnd_normal();
        logic [63:0] b;
        b[63]    = $urandom_range(1, 0);
        b[62:52] = 11'd983 + $urandom_range(80, 0);   // about 2^-40 .. 2^+40
        b[51:0]  = {$urandom, $urandom};
        return b;
    endfunction

    // opcode: 00 ADD, 01 SUB, 10 MUL, 11 DIV
    function automatic logic [63:0] expected(input logic [63:0] x,
                                             input logic [63:0] y,
                                             input logic [1:0]  op);
        real r;
        case (op)
            2'b00:   r = $bitstoreal(x) + $bitstoreal(y);
            2'b01:   r = $bitstoreal(x) - $bitstoreal(y);
            2'b10:   r = $bitstoreal(x) * $bitstoreal(y);
            default: r = $bitstoreal(x) / $bitstoreal(y);
        endcase
        return $realtobits(r);
    endfunction

    // ---------------------------------------------------------------
    // SPI master (mode 0, MSB first)
    // ---------------------------------------------------------------
    task automatic spi_write136(input logic [135:0] pkt);
        spi_cs = 0;
        #(T_HALF);
        for (int i = 135; i >= 0; i--) begin
            spi_mosi = pkt[i];
            #(T_HALF);
            spi_sclk = 1;
            #(T_HALF);
            spi_sclk = 0;
        end
        #(T_HALF);
        spi_cs = 1;
        #(T_GAP);
    endtask

    // 72-bit read, 72 dummy zeros on MOSI. MISO sampled just before each rising edge.
    task automatic spi_read72(output logic [71:0] data);
        spi_cs   = 0;
        spi_mosi = 0;
        #(T_HALF);
        for (int i = 71; i >= 0; i--) begin
            #(T_HALF - 0.5);
            data[i] = spi_miso;
            #0.5;
            spi_sclk = 1;
            #(T_HALF);
            spi_sclk = 0;
        end
        #(T_HALF);
        spi_cs = 1;
        #(T_GAP);
    endtask

    // ---------------------------------------------------------------
    // One batch: load N packets, pulse HS_to_FPGA, time until HS_to_MCU,
    // then read back and check all N results.
    // ---------------------------------------------------------------
    task automatic run_batch(input int mode, input int n,
                             output int cycles, output int mism);
        logic [71:0] rd;
        logic [1:0]  op;
        int          cyc;
        bit          timed_out;

        mism = 0;

        for (int i = 0; i < n; i++) begin
            op      = (mode == 4) ? 2'($urandom_range(3, 0)) : 2'(mode);
            xa[i]   = rnd_normal();
            ya[i]   = rnd_normal();
            opa[i]  = op;
            expa[i] = expected(xa[i], ya[i], op);
        end

        // Load: packet = {opcode[135:128], X[127:64], Y[63:0]}
        for (int i = 0; i < n; i++)
            spi_write136({6'b000000, opa[i], xa[i], ya[i]});

        // Execute window
        @(negedge clk_50mhz);
        HS_to_FPGA = 1;
        cyc        = 0;
        timed_out  = 0;
        while ((HS_to_MCU !== 1'b1) && !timed_out) begin
            @(negedge clk_50mhz);
            cyc++;
            if (cyc == 5) HS_to_FPGA = 0;
            if (cyc > TIMEOUT_CYC) timed_out = 1;
        end
        HS_to_FPGA = 0;
        cycles     = cyc;

        if (timed_out) begin
            $display("TIMEOUT: %s N=%0d, HS_to_MCU never rose", mode_name[mode], n);
            $finish;
        end

        // Readback + check (status byte expected 0x00)
        for (int i = 0; i < n; i++) begin
            spi_read72(rd);
            if (rd !== {8'h00, expa[i]}) begin
                mism++;
                if (mism <= 3)
                    $display("  MISMATCH %s N=%0d #%0d: op=%b X=%h Y=%h got=%h exp=%h",
                             mode_name[mode], n, i, opa[i], xa[i], ya[i], rd, {8'h00, expa[i]});
            end
        end

        if (HS_to_MCU !== 1'b0)
            $display("  WARNING: HS_to_MCU did not fall after reading all results (%s N=%0d)",
                     mode_name[mode], n);

        repeat (10) @(negedge clk_50mhz);
    endtask

    // ---------------------------------------------------------------
    // Main
    // ---------------------------------------------------------------
    initial begin : watchdog
        #300_000_000;   // 300 ms
        $display("GLOBAL TIMEOUT");
        $finish;
    end

    real inc, fixed_oh;

    initial begin
        // Reset: hold the button longer than the 20 ms debounce
        btn_n = 1;
        #100;
        btn_n = 0;
        #25_000_000;
        btn_n = 1;
        wait (FPGA_IS_READY === 1'b1);
        repeat (10) @(negedge clk_50mhz);

        for (int m = 0; m < NMODE; m++)
            for (int s = 0; s < NSZ; s++)
                run_batch(m, sizes[s], cyc_tab[m][s], mism_tab[m][s]);

        $display("");
        $display("Batch execution latency at 50 MHz (HS_to_FPGA -> HS_to_MCU, SPI excluded)");
        $display("| Op  |  N | Cycles | Total (ns) | Per-op (ns) | Mops/s | Mismatches |");
        for (int m = 0; m < NMODE; m++)
            for (int s = 0; s < NSZ; s++)
                $display("| %s | %2d | %6d | %10d | %11.1f | %6.2f | %10d |",
                         mode_name[m], sizes[s], cyc_tab[m][s], cyc_tab[m][s] * 20,
                         cyc_tab[m][s] * 20.0 / sizes[s],
                         sizes[s] * 50.0 / cyc_tab[m][s],
                         mism_tab[m][s]);

        $display("");
        $display("Incremental cost per op and fixed overhead (from N=%0d vs N=%0d):",
                 sizes[0], sizes[NSZ-1]);
        for (int m = 0; m < NMODE; m++) begin
            inc      = real'(cyc_tab[m][NSZ-1] - cyc_tab[m][0]) / real'(sizes[NSZ-1] - sizes[0]);
            fixed_oh = cyc_tab[m][0] - inc;
            $display("%s: %0.2f cycles/op (%0.1f ns), fixed overhead %0.1f cycles",
                     mode_name[m], inc, inc * 20.0, fixed_oh);
        end
        $finish;
    end

endmodule
