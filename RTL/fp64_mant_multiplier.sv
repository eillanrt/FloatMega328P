module fp64_mant_mult #(
    parameter int W   = 53,
    parameter int LAT = 0
)(
    input  logic             clk,
    input  logic [W-1:0]     a,
    input  logic [W-1:0]     b,
    output logic [2*W-1:0]   R
);
    logic [2*W-1:0] p;
    assign p = X * Y;

    generate
        if (LAT == 0) begin : g_comb
            assign R = p;
        end else begin : g_pipe
            logic [2*W-1:0] pipe [LAT];
            always_ff @(posedge clk) begin
                pipe[0] <= p;
                for (int i = 1; i < LAT; i++) pipe[i] <= pipe[i-1];
            end
            assign R = pipe[LAT-1];
        end
    endgenerate
endmodule

