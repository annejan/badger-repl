// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The ESP32 sends: bytes, the high bit first, SPI mode 0, while spi_cs_n is low.
// Up to 40 MHz: a byte then lasts 6 clocks of 30 MHz. It answers ID, then `answer`, then what `more` gives.
`default_nettype none
module spi #(
    parameter [7:0] ID = 8'hb2
) (
    input  wire       clk,
    input  wire       spi_clk,
    /* verilator lint_off SYNCASYNCNET */
    input  wire       spi_cs_n,  // resets the bit counter at once, and is read on our clock
    /* verilator lint_on SYNCASYNCNET */
    input  wire       spi_mosi,
    output reg        spi_miso,
    input  wire [135:0] answer,  // must stay as it is from 4 clocks after `first` on
    output wire [10:0] more_addr,  // a memory on spi_clk: more is there one clock later
    input  wire  [7:0] more,
    output wire       first,   // a transaction begins
    output wire       strobe,  // a byte is there
    output reg  [7:0] data,
    output wire       last     // and it is over
);
    // ---- On the clock of the ESP32
    reg [2:0] n;
    reg [6:0] shift;
    reg [7:0] hold;
    reg       flip;  // turns over with each byte
    reg       later;  // the first byte is over
    reg [10:0] count;  // whole bytes
    reg [135:0] rest;
    initial flip = 0;
    always @(posedge spi_clk or posedge spi_cs_n)
        if (spi_cs_n) begin
            n <= 0;
            later <= 0;
            count <= 0;
        end else begin
            n <= n + 1;
            if (n == 7) begin
                later <= 1;
                count <= count + 1;
            end
        end
    localparam [7:0] NEXT = {1'b0, ID[0], ID[1], ID[2], ID[3], ID[4], ID[5], ID[6]};  // no arithmetic: it must be fast
    reg         soon;  // the next bit to answer: chosen half a clock before it goes out
    // `more` comes in behind `answer`. Its byte c is asked for long before and taken with
    // bit 6 of byte c; its first bit goes in with bit 7
    reg [7:0] keep;
    assign more_addr = count;
    always @(posedge spi_clk)
        if (n == 6) keep <= {more[6:0], 1'b0};
        else keep <= {keep[6:0], 1'b0};
    reg       tail;
    always @(posedge spi_clk) tail <= n == 6 ? more[7] : keep[7];
    always @(posedge spi_clk)
        if (later) {soon, rest} <= {rest, tail};
        else if (n == 7) {soon, rest} <= {answer, tail};
        else soon <= NEXT[n];
    always @(posedge spi_clk) begin
        shift <= {shift[5:0], spi_mosi};
        if (n == 7) begin
            hold <= {shift, spi_mosi};
            flip <= ~flip;
        end
    end
    always @(negedge spi_clk or posedge spi_cs_n)
        if (spi_cs_n) spi_miso <= ID[7];
        else spi_miso <= soon;

    // ---- On ours. The end comes one clock later, so never before the last byte.
    reg [3:0] flips;
    reg [4:0] off;
    initial flips = 0;
    initial off = 5'b11111;
    always @(posedge clk) begin
        flips <= {flips[2:0], flip};
        off   <= {off[3:0], spi_cs_n};
        if (flips[2] != flips[1]) data <= hold;
    end
    assign strobe = flips[3] != flips[2];
    assign first  = off[2:1] == 2'b10;
    assign last   = off[4:3] == 2'b01;
endmodule
