// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The ESP32 sends: bytes, the high bit first, SPI mode 0, while spi_cs_n is low.
// Up to 40 MHz: a byte then lasts 6 clocks of 30 MHz. It answers ID, again and again.
`default_nettype none
module spi #(
    parameter [7:0] ID = 8'h6b
) (
    input  wire       clk,
    input  wire       spi_clk,
    /* verilator lint_off SYNCASYNCNET */
    input  wire       spi_cs_n,  // resets the bit counter at once, and is read on our clock
    /* verilator lint_on SYNCASYNCNET */
    input  wire       spi_mosi,
    output reg        spi_miso,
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
    initial flip = 0;
    always @(posedge spi_clk or posedge spi_cs_n)
        if (spi_cs_n) n <= 0;
        else n <= n + 1;
    always @(posedge spi_clk) begin
        shift <= {shift[5:0], spi_mosi};
        if (n == 7) begin
            hold <= {shift, spi_mosi};
            flip <= ~flip;
        end
    end
    always @(negedge spi_clk or posedge spi_cs_n)
        if (spi_cs_n) spi_miso <= ID[7];
        else spi_miso <= ID[~n];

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
