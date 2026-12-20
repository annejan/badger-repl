// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// What happens in a block of 2 x 2 grains: rule() in model/fpga.c, bit for bit. Four
// steps, each of them one `go`. cells: upper left (the lowest byte), upper right, lower
// left, lower right, as the grains fall.
`default_nettype none
module rule (
    input  wire        clk,
    input  wire        go,
    input  wire [31:0] cells,
    input  wire  [3:0] held,    // the badger is there
    input  wire [12:0] luck,
    output reg  [31:0] q        // 4 times `go` later
);
    localparam [3:0] AIR = 0, DIRT = 1, SAND = 2, WATER = 3, STONE = 4, FIRE = 5, WOOD = 6, BONE = 7, LETTER = 8;
    function [2:0] heavy(input [3:0] kind);  // 4: it stays where it is
        case (kind)
            AIR: heavy = 1;
            SAND, LETTER: heavy = 3;
            WATER: heavy = 2;
            FIRE: heavy = 0;
            default: heavy = 4;
        endcase
    endfunction
    function lighter(input [2:0] low, input [2:0] up);  // the upper one goes down
        lighter = !up[2] && up[1:0] > low[1:0] && !low[2];
    endfunction
    wire unused = &{DIRT, STONE, BONE};

    // ---- Down. Sand sinks in water at half the speed
    reg  [31:0] c1, c2, c3;
    reg  [11:0] h1, h2, h3;
    reg  [12:2] r1;
    reg  [10:5] r2;
    reg  [12:7] r2_fire, r3;
    wire [11:0] h0 = {held[3] ? 3'd4 : heavy(cells[27:24]), held[2] ? 3'd4 : heavy(cells[19:16]), held[1] ? 3'd4 : heavy(cells[11:8]), held[0] ? 3'd4 : heavy(cells[3:0])};
    wire down0 = lighter(h0[8:6], h0[2:0]) && !(h0[2:0] == 3 && h0[8:6] == 2 && luck[0]);
    wire down1 = lighter(h0[11:9], h0[5:3]) && !(h0[5:3] == 3 && h0[11:9] == 2 && luck[1]);
    always @(posedge clk)
        if (go) begin
            {c1[23:16], c1[7:0]}  <= down0 ? {cells[7:0], cells[23:16]} : {cells[23:16], cells[7:0]};
            {c1[31:24], c1[15:8]} <= down1 ? {cells[15:8], cells[31:24]} : {cells[31:24], cells[15:8]};
            {h1[8:6], h1[2:0]}    <= down0 ? {h0[2:0], h0[8:6]} : {h0[8:6], h0[2:0]};
            {h1[11:9], h1[5:3]}   <= down1 ? {h0[5:3], h0[11:9]} : {h0[11:9], h0[5:3]};
            r1 <= luck[12:2];
        end

    // ---- Down and to the side, past a corner where something can move
    wire loose = !h1[2] && !h1[5];
    wire right = loose && !h1[11] && h1[1:0] > h1[10:9];
    wire left  = loose && !h1[8] && h1[4:3] > h1[7:6];
    wire still = r1[2] && r1[3];
    wire goes_right = right && !still && !(left && r1[4]);
    wire goes_left  = left && !still && !goes_right;
    always @(posedge clk)
        if (go) begin
            {c2[31:24], c2[7:0]}  <= goes_right ? {c1[7:0], c1[31:24]} : {c1[31:24], c1[7:0]};
            {c2[23:16], c2[15:8]} <= goes_left ? {c1[15:8], c1[23:16]} : {c1[23:16], c1[15:8]};
            {h2[11:9], h2[2:0]}   <= goes_right ? {h1[2:0], h1[11:9]} : {h1[11:9], h1[2:0]};
            {h2[8:6], h2[5:3]}    <= goes_left ? {h1[5:3], h1[8:6]} : {h1[8:6], h1[5:3]};
            r2      <= r1[10:5];
            r2_fire <= r1[12:7];
        end

    // ---- To the side: water, air and fire
    function thin(input [2:0] a, input [2:0] b);
        thin = a < 3 && b < 3 && a != b;
    endfunction
    wire side0 = thin(h2[2:0], h2[5:3]) && (r2[5] || r2_fire[11]), side1 = thin(h2[8:6], h2[11:9]) && (r2[6] || r2_fire[12]);
    always @(posedge clk)
        if (go) begin
            c3[15:0]  <= side0 ? {c2[7:0], c2[15:8]} : c2[15:0];
            c3[31:16] <= side1 ? {c2[23:16], c2[31:24]} : c2[31:16];
            h3        <= h2;  // only whether there is one of a kind: the order does not matter
            r3        <= r2_fire;
        end
    wire unused_too = &{r2[10:7], h3[0]};

    // ---- Fire goes out, at once in water; wood beside it begins to burn
    wire hot = h3[2:0] == 0 || h3[5:3] == 0 || h3[8:6] == 0 || h3[11:9] == 0;
    wire wet = h3[2:0] == 2 || h3[5:3] == 2 || h3[8:6] == 2 || h3[11:9] == 2;
    wire less = r3[8:7] == 0, catches = r3[12:9] == 5;
    integer i;
    always @(posedge clk)
        if (go)
            for (i = 0; i < 32; i = i + 8) begin
                q[i+:8] <= c3[i+:8];
                if (c3[i+:4] == FIRE) begin
                    if (wet || (less && c3[i+4+:4] == 0)) q[i+:8] <= {4'd0, AIR};
                    else if (less) q[i+4+:4] <= c3[i+4+:4] - 1;
                end else if (c3[i+:4] == WOOD && hot && catches) q[i+:8] <= {4'd15, FIRE};
            end
endmodule
