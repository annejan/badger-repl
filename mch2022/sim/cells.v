// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The parts of the iCE40 that top.v names, as far as we use them: for the simulation.
`default_nettype none
/* verilator lint_off DECLFILENAME */
/* verilator lint_off UNUSEDPARAM */
/* verilator lint_off UNUSEDSIGNAL */
module SB_PLL40_PAD #(
    parameter FEEDBACK_PATH = "",
    parameter [3:0] DIVR = 0,
    parameter [6:0] DIVF = 0,
    parameter [2:0] DIVQ = 0,
    parameter [2:0] FILTER_RANGE = 0
) (
    input wire PACKAGEPIN, EXTFEEDBACK, BYPASS, RESETB, LATCHINPUTVALUE, SDI, SCLK,
    input wire [7:0] DYNAMICDELAY,
    output wire PLLOUTGLOBAL, LOCK
);
    // The bench gives 30 MHz here
    assign PLLOUTGLOBAL = PACKAGEPIN;
    reg [7:0] n;
    /* verilator lint_off SYNCASYNCNET */
    reg good;
    initial n = 0;
    initial good = 0;
    always @(posedge PACKAGEPIN) begin
        n    <= n + 1;
        good <= good || &n;
    end
    assign LOCK = good;
endmodule

module SB_IO #(
    parameter [5:0] PIN_TYPE = 0
) (
    inout  wire PACKAGE_PIN,
    input  wire OUTPUT_CLK, OUTPUT_ENABLE, D_OUT_0
);
    reg q, on;
    initial {q, on} = 0;
    always @(posedge OUTPUT_CLK) {q, on} <= {D_OUT_0, OUTPUT_ENABLE};
    generate
        if (PIN_TYPE == 6'b1101_01) begin : registered
            assign PACKAGE_PIN = on ? q : 1'bz;
        end else begin : direct  // 1010_01
            assign PACKAGE_PIN = OUTPUT_ENABLE ? D_OUT_0 : 1'bz;
        end
    endgenerate
endmodule

module SB_SPRAM256KA (
    input  wire CLOCK, CHIPSELECT, WREN, STANDBY, SLEEP, POWEROFF,
    input  wire [13:0] ADDRESS,
    input  wire [15:0] DATAIN,
    input  wire [3:0] MASKWREN,
    output reg [15:0] DATAOUT
);
    reg [15:0] ram[0:16383];
    always @(posedge CLOCK)
        if (CHIPSELECT && POWEROFF && !STANDBY && !SLEEP) begin
            if (WREN) begin
                if (MASKWREN[0]) ram[ADDRESS][3:0] <= DATAIN[3:0];
                if (MASKWREN[1]) ram[ADDRESS][7:4] <= DATAIN[7:4];
                if (MASKWREN[2]) ram[ADDRESS][11:8] <= DATAIN[11:8];
                if (MASKWREN[3]) ram[ADDRESS][15:12] <= DATAIN[15:12];
                DATAOUT <= 16'hxxxx;
            end else DATAOUT <= ram[ADDRESS];
        end
endmodule

module SB_RGBA_DRV #(
    parameter CURRENT_MODE = "", RGB0_CURRENT = "", RGB1_CURRENT = "", RGB2_CURRENT = ""
) (
    input  wire CURREN, RGBLEDEN, RGB0PWM, RGB1PWM, RGB2PWM,
    output wire RGB0, RGB1, RGB2
);
    assign {RGB2, RGB1, RGB0} = {RGB2PWM, RGB1PWM, RGB0PWM} & {3{CURREN && RGBLEDEN}};  // here 1 is light
endmodule
