// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The badge around the FPGA: the resistors on the wires that nobody drives.
`default_nettype none
/* verilator lint_off SYNCASYNCNET */  // spi_cs_n: see spi.v
module board (
    input  wire       clk,
    input  wire       spi_clk, spi_cs_n, spi_mosi, lcd_mode, lcd_fmark,
    input  wire [7:0] pmod,
    output wire       miso, irq_n, rs, wr_n, cs_n, rst_n,
    output wire [7:0] d,
    output wire [2:0] led
);
    tri1 w_irq, w_cs, w_rst, w_rs, w_wr;
    tri0 w_miso;
    tri1 [1:0] w_back;
    wire [3:0] unused = {w_back, pmod[7:6]};
    tri0 [7:0] w_d;
    top top_i (
        .clk_in(clk), .spi_clk(spi_clk), .spi_cs_n(spi_cs_n), .spi_mosi(spi_mosi), .spi_miso(w_miso), .irq_n(w_irq),
        .lcd_d(w_d), .lcd_rs(w_rs), .lcd_wr_n(w_wr), .lcd_cs_n(w_cs), .lcd_rst_n(w_rst),
        .lcd_mode(lcd_mode), .lcd_fmark(lcd_fmark), .pmod(pmod[5:0]), .back(w_back), .led(led)
    );
    assign {miso, irq_n, rs, wr_n, cs_n, rst_n, d} = {w_miso, w_irq, w_rs, w_wr, w_cs, w_rst, w_d};
endmodule
