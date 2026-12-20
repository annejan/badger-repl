// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The ground of the MCH2022 badge: the iCE40UP5K's pins and clock.
`default_nettype none
module top (
    input  wire       clk_in,
    input  wire       spi_clk,
    input  wire       spi_cs_n,
    input  wire       spi_mosi,
    output wire       spi_miso,
    output wire       irq_n,
    output wire [7:0] lcd_d,
    output wire       lcd_rs,
    output wire       lcd_wr_n,
    output wire       lcd_cs_n,
    output wire       lcd_rst_n,
    input  wire       lcd_mode,
    input  wire       lcd_fmark,
    input  wire [5:0] pmod,       // three rows of it: the Tanmatsu's wire
    output wire [1:0] back,       // and the fourth: our answers
    output wire [2:0] led
);
    // ---- 12 MHz times 80 / 32 is 30 MHz
    wire clk, locked;
    SB_PLL40_PAD #(
        .FEEDBACK_PATH("SIMPLE"),
        .DIVR         (4'd0),
        .DIVF         (7'd79),
        .DIVQ         (3'd5),
        .FILTER_RANGE (3'd1)
    ) pll (
        .PACKAGEPIN   (clk_in),
        .PLLOUTGLOBAL (clk),
        .EXTFEEDBACK  (1'b0),
        .DYNAMICDELAY (8'd0),
        .LOCK         (locked),
        .BYPASS       (1'b0),
        .RESETB       (1'b1),
        .LATCHINPUTVALUE(1'b0),
        .SDI          (1'b0),
        .SCLK         (1'b0)
    );
    reg [4:0] awake;
    initial awake = 0;
    always @(posedge clk or negedge locked)
        if (!locked) awake <= 0;
        else if (!awake[4]) awake <= awake + 1;
    wire rst = !awake[4];
    reg [1:0] mode;
    initial mode = 0;
    always @(posedge clk) mode <= {mode[0], lcd_mode};

    // ---- The parts
    wire miso, first, spi_strobe, last, hungry, load, start, done, strobe;
    wire cs, reset, rs, wr_n;
    wire [7:0] data, d, more;
    wire [10:0] more_addr;
    wire [135:0] heard;
    wire [15:0] pixel;
    wire [23:0] rgb;
    reg loaded;
    always @(posedge clk) loaded <= load;  // nothing to wait for
    spi spi_i (
        .clk(clk), .spi_clk(spi_clk), .spi_cs_n(spi_cs_n), .spi_mosi(spi_mosi), .spi_miso(miso), .answer(heard),
        .more_addr(more_addr), .more(more), .first(first), .strobe(spi_strobe), .data(data), .last(last)
    );
    ear ear_i (.clk(clk), .rst(rst), .pins({2'b11, pmod}), .take(first), .answer(heard));
    wire says;
    mouth mouth_i (.clk(clk), .rst(rst), .first(first), .strobe(spi_strobe), .last(last), .data(data), .low(says));
    ground ground_i (
        .clk(clk), .rst(rst),
        .spi_first(first), .spi_strobe(spi_strobe), .spi_data(data), .spi_last(last),
        .spi_clk(spi_clk), .window_addr(more_addr), .window_q(more),
        .start(start), .done(done), .strobe(strobe), .pixel(pixel), .hungry(hungry), .led(rgb)
    );
    lcd lcd_i (
        .clk(clk), .on(mode[1] && !rst), .fmark(lcd_fmark),
        .load(load), .loaded(loaded), .start(start), .done(done), .strobe(strobe), .pixel(pixel),
        .cs(cs), .reset(reset), .d(d), .rs(rs), .wr_n(wr_n)
    );
    led led_i (.clk(clk), .on(!rst), .rgb(rgb), .pins(led));

    // ---- The pins. Chip select, reset and the interrupt are only ever pulled low: the
    // badge has resistors that pull them up. The bus is ours only while lcd_mode is high.
    wire talks = mode[1] && !rst;
    SB_IO #(.PIN_TYPE(6'b1010_01)) miso_io (
        .PACKAGE_PIN(spi_miso), .OUTPUT_CLK(clk), .OUTPUT_ENABLE(!spi_cs_n), .D_OUT_0(miso)
    );
    SB_IO #(.PIN_TYPE(6'b1101_01)) bus[9:0] (
        .PACKAGE_PIN({lcd_wr_n, lcd_rs, lcd_d}), .OUTPUT_CLK(clk),
        .OUTPUT_ENABLE(mode[1]), .D_OUT_0({wr_n, rs, d})
    );
    SB_IO #(.PIN_TYPE(6'b1101_01)) pull[2:0] (
        .PACKAGE_PIN({irq_n, lcd_rst_n, lcd_cs_n}), .OUTPUT_CLK(clk),
        .OUTPUT_ENABLE({hungry && talks, reset, cs}), .D_OUT_0(3'b000)
    );
    SB_IO #(.PIN_TYPE(6'b1101_01)) answer[1:0] (
        .PACKAGE_PIN(back), .OUTPUT_CLK(clk), .OUTPUT_ENABLE({2{says}}), .D_OUT_0(2'b00)
    );
endmodule
