// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The big light: only the FPGA can reach it.
`default_nettype none
module led (
    input  wire        clk,
    input  wire        on,
    input  wire [23:0] rgb,   // red, green, blue
    output wire  [2:0] pins
);
    reg [10:0] n;             // 15 thousand times a second
    reg  [2:0] pwm;           // blue, green, red
    always @(posedge clk) begin
        n   <= n + 1;
        pwm <= {rgb[7:0] > n[10:3], rgb[15:8] > n[10:3], rgb[23:16] > n[10:3]};
    end
    // The badge: RGB0 is green, RGB1 red, RGB2 blue: seen on the badge (2026-12-21), with red, green and
    // blue in turn at the start. The same current looks much brighter in green, so red gets three times as much
    SB_RGBA_DRV #(
        .CURRENT_MODE("0b1"),       // half: each bit is 2 mA
        .RGB0_CURRENT("0b000001"),  // green 2 mA
        .RGB1_CURRENT("0b000111"),  // red 6 mA
        .RGB2_CURRENT("0b000011")   // blue 4 mA
    ) drive (
        .CURREN  (on),
        .RGBLEDEN(on),
        .RGB0PWM (pwm[1]),
        .RGB1PWM (pwm[0]),
        .RGB2PWM (pwm[2]),
        .RGB0    (pins[0]),
        .RGB1    (pins[1]),
        .RGB2    (pins[2])
    );
endmodule
