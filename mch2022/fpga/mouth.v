// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The wire back to the Tanmatsu: 115200 baud, 8N1. A transaction of WORD and six bytes: those
// go out, the first one first. All badges share that wire, so it is only ever pulled low.
`default_nettype none
module mouth #(
    parameter [8:0] BIT = 9'd260,  // clocks of 30 MHz
    parameter [7:0] WORD = 8'd6
) (
    input  wire       clk,
    input  wire       rst,
    input  wire       first, strobe, last,  // from spi.v
    input  wire [7:0] data,
    output wire       low
);
    reg        op, mine;
    reg  [2:0] came;
    reg [47:0] bytes;
    reg [59:0] line;  // what is still to go out, the next bit first
    reg  [5:0] left;
    reg  [8:0] wait_for;
    always @(posedge clk) begin
        if (first) op <= 1;
        if (strobe) begin
            op <= 0;
            if (op) begin
                mine <= data == WORD;
                came <= 0;
            end else if (mine && came != 6) begin
                bytes <= {data, bytes[47:8]};
                came  <= came + 1;
            end
        end
        if (wait_for != 0) wait_for <= wait_for - 1;
        else if (left != 0) begin
            line     <= {1'b1, line[59:1]};
            left     <= left - 1;
            wait_for <= BIT - 1;
        end
        if (last && mine && came == 6) begin  // the conductor asks again only when this is long over
            mine     <= 0;
            line     <= {1'b1, bytes[47:40], 1'b0, 1'b1, bytes[39:32], 1'b0, 1'b1, bytes[31:24], 1'b0,
                         1'b1, bytes[23:16], 1'b0, 1'b1, bytes[15:8], 1'b0, 1'b1, bytes[7:0], 1'b0};
            left     <= 60;
            wait_for <= BIT - 1;
        end
        if (rst) begin
            mine <= 0;
            left <= 0;
            wait_for <= 0;
        end
    end
    assign low = left != 0 && !line[0];
endmodule
