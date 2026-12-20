// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The ILI9341 on its bus of 8 bits. lcd.hex is the little program that it runs:
// the panel's setup, and then a loop of one picture for each refresh.
`default_nettype none
module lcd #(
    parameter integer MS = 30000  // clocks in a millisecond
) (
    input  wire        clk,
    input  wire        on,      // the ESP32 gave us the screen
    input  wire        fmark,   // high when the panel has shown its last column
    // one picture
    output reg         load,
    input  wire        loaded,
    output reg         start,
    input  wire        done,
    input  wire        strobe,
    input  wire [15:0] pixel,
    // the panel
    output reg         cs,
    output reg         reset,
    output reg   [7:0] d,
    output reg         rs,
    output reg         wr_n
);
    localparam [3:0] COMMAND = 0, DATA = 1, WAIT = 2, RESET = 3, FMARK = 4, LOAD = 5, PIXELS = 6, JUMP = 7;
    reg  [11:0] rom[0:255];
    initial $readmemh("lcd.hex", rom);
    reg  [11:0] q;
    reg   [7:0] at;
    always @(posedge clk) q <= rom[at];
    wire  [3:0] op = q[11:8];

    localparam [1:0] FETCH = 0, RUN = 1, BUSY = 2, NEXT = 3;
    reg   [1:0] state;
    reg  [14:0] clocks;
    reg   [7:0] ms;
    reg   [2:0] marks;
    reg   [2:0] low;  // the pixel's second byte is on its way
    wire        late = ms == q[7:0];
    always @(posedge clk) begin
        marks <= {marks[1:0], fmark};
        load  <= 0;
        start <= 0;
        low   <= {low[1:0], strobe};
        if (state == FETCH) {clocks, ms} <= 0;
        else if (clocks == MS[14:0] - 15'd1) begin
            clocks <= 0;
            ms     <= ms + 1;
        end else clocks <= clocks + 1;

        case (state)
            FETCH: state <= RUN;
            RUN:
            case (op)
                COMMAND, DATA: begin
                    d     <= q[7:0];
                    rs    <= op[0];
                    wr_n  <= 0;
                    state <= NEXT;
                end
                WAIT: if (late) state <= NEXT;
                RESET: begin
                    cs    <= 1;
                    reset <= q[0];
                    state <= NEXT;
                end
                FMARK: if (marks[2:1] == 2'b01 || late) state <= NEXT;  // late: then without it
                LOAD: begin
                    load  <= 1;
                    state <= BUSY;
                end
                PIXELS: begin
                    start <= 1;
                    state <= BUSY;
                end
                JUMP: begin
                    at    <= q[7:0];
                    state <= FETCH;
                end
                default: state <= NEXT;
            endcase
            BUSY: begin  // 4 clocks a pixel: 67 ns a byte, and the panel wants 66
                if (strobe || low[1]) begin
                    d    <= strobe ? pixel[15:8] : pixel[7:0];
                    rs   <= 1;
                    wr_n <= 0;
                end else wr_n <= 1;
                if (loaded || done) state <= NEXT;
            end
            NEXT: begin
                wr_n  <= 1;
                at    <= at + 1;
                state <= FETCH;
            end
        endcase
        if (!on) begin
            state <= FETCH;
            at    <= 0;
            cs    <= 0;
            reset <= 0;
            wr_n  <= 1;
        end
    end
    wire unused = low[2];
endmodule
