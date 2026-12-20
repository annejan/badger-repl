// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// 16 KB in one SPRAM: its 16 bits are used for 8. It is empty at the start: the ESP32 fills it.
`default_nettype none
module table16k (
    input  wire        clk,
    input  wire        write,
    input  wire [13:0] addr,
    input  wire  [7:0] data,
    output wire  [7:0] q
);
    wire [7:0] unused;
    SB_SPRAM256KA spram (
        .CLOCK     (clk),
        .ADDRESS   (addr),
        .DATAIN    ({8'd0, data}),
        .MASKWREN  (4'b1111),
        .WREN      (write),
        .CHIPSELECT(1'b1),
        .STANDBY   (1'b0),
        .SLEEP     (1'b0),
        .POWEROFF  (1'b1),
        .DATAOUT   ({unused, q})
    );
endmodule
