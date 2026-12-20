// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The picture, computed while it is sent: model/pixel.c in hardware, bit for bit.
// Column by column, as the panel scans, 4 clocks a pixel. Three steps of 4 clocks
// after each other (a, b, c), so three pixels are on their way at a time.
`default_nettype none
module wind (
    input  wire         clk,
    input  wire         rst,
    input  wire         start,
    output reg          done,
    // from store.v
    input  wire [287:0] regs,
    input  wire  [31:0] column,
    output wire         step,
    input  wire         ready,
    input  wire   [1:0] table_write,
    input  wire  [13:0] table_addr,
    input  wire   [7:0] table_data,
    // to lcd.v: pixel stays for 4 clocks
    output reg          strobe,
    output reg   [15:0] pixel
);
    // ---- The registers: see kite_picture() in common/kite.c
    wire  [7:0] sky_x = regs[0+:8], sky_y = regs[8+:8], turn = regs[16+:8], wave_y = regs[24+:8], wave_x = regs[32+:8];
    wire [19:0] u_right = {{4{regs[55]}}, regs[40+:16]}, u_down = {{4{regs[71]}}, regs[56+:16]};
    wire [19:0] v_right = {{4{regs[87]}}, regs[72+:16]}, v_down = {{4{regs[103]}}, regs[88+:16]};
    wire [19:0] u_corner = regs[104+:20], v_corner = regs[128+:20];
    wire [79:0] lights = regs[152+:80];
    wire [15:0] cloth = regs[232+:16], between = regs[248+:16];
    wire  [4:0] edge_blue = regs[264+:5];
    wire  [7:0] sky_red = regs[272+:8], sky_blue = regs[280+:8];
    wire        unused = &{regs[127:124], regs[151:148], regs[271:269]};

    // ---- Where we are
    reg  [1:0] phase;
    reg  [8:0] x;
    reg  [7:0] y;
    reg        on_a, on_b, on_c, on_d;
    reg [19:0] u, v, u_top, v_top;  // in the kite's picture, 8 bits after the point; at the top of the column
    wire       tick = phase == 3;
    // There are 4 clocks for this, so it goes in two steps: ready long before the tick
    reg        bottom;
    reg [19:0] u_next, v_next;
    always @(posedge clk) begin
        bottom <= y == 239;
        u_next <= (bottom ? u_top : u) + (bottom ? u_right : u_down);
        v_next <= (bottom ? v_top : v) + (bottom ? v_right : v_down);
    end
    assign step = on_a && tick && bottom;
    always @(posedge clk) begin
        done <= on_d && !on_c && tick;
        if (on_a || on_b || on_c || on_d) phase <= phase + 1;
        if (tick) begin
            {on_b, on_c, on_d} <= {on_a, on_b, on_c};
            y <= bottom ? 0 : y + 1;
            u <= u_next;
            v <= v_next;
            if (bottom) begin
                x     <= x + 1;
                u_top <= u_next;
                v_top <= v_next;
                if (x == 319) on_a <= 0;
            end
        end
        if (start) begin
            on_a  <= 1;
            phase <= 0;
            x     <= 0;
            y     <= 0;
            {u, u_top} <= {2{u_corner}};
            {v, v_top} <= {2{v_corner}};
        end
        if (rst) begin
            {on_a, on_b, on_c, on_d} <= 0;
            phase <= 0;
        end
    end

    // ---- a: bend the wind, and look up the kite
    reg  [15:0] waves[0:255];
    reg  [15:0] bend;
    initial $readmemh("wave.hex", waves);
    wire [7:0] waves_addr = phase[0] ? x[7:0] + wave_x : y + wave_y;
    always @(posedge clk) bend <= waves[waves_addr];

    reg  [7:0] px, py;
    reg  [2:0] kite_b, kite_c, hatch_b, hatch_c;
    reg  [1:0] string_b, string_c;
    reg  [8:0] x_b, x_c;
    reg  [7:0] y_b, y_c;
    wire [2:0] kite_q;
    wire       in_kite = u[19:15] == 0 && v[19:15] == 0;
    always @(posedge clk) begin
        if (phase == 1) px <= x[7:0] + sky_x + bend[7:0];
        if (phase == 2) py <= y + sky_y + bend[15:8];
        if (tick) begin
            kite_b   <= in_kite ? kite_q : 0;
            string_b <= {y >= column[16+:8] && y <= column[24+:8], y >= column[0+:8] && y <= column[8+:8]};
            hatch_b  <= x[2:0] + {y[1:0], 1'b0};
            {x_b, y_b} <= {x, y};
            {kite_c, string_c, hatch_c, x_c, y_c} <= {kite_b, string_b, hatch_b, x_b, y_b};
        end
    end

    // ---- b: three neighbours in the table of the spirals, mixed
    wire [7:0] swirl_q;
    reg  [13:0] swirl_addr;
    always @*
        case (phase)
            0: swirl_addr = {py[7:1], px[7:1] + 7'd1};
            1: swirl_addr = {py[7:1] + 7'd1, px[7:1]};
            default: swirl_addr = {py[7:1], px[7:1]};
        endcase
    reg  [7:0] here, place;
    reg  py_low;  // py is already the next pixel's
    reg  signed [8:0] mix;
    wire [7:0] slope = swirl_q - here;
    always @(posedge clk)
        case (phase)
            0: here <= swirl_q;
            1: begin
                mix    <= px[0] ? {slope[7], slope} : 0;
                py_low <= py[0];
            end
            2: mix <= mix + (py_low ? {slope[7], slope} : 0);
            3: place <= here + mix[8:1] + turn;
        endcase

    table16k swirl_i (
        .clk  (clk),
        .write(table_write[0]),
        .addr (table_write[0] ? table_addr : swirl_addr),
        .data (table_data),
        .q    (swirl_q)
    );
    wire [7:0] kite_byte;
    assign kite_q = kite_byte[2:0];
    wire unused_too = &kite_byte[7:3];
    table16k kite_i (
        .clk  (clk),
        .write(table_write[1]),
        .addr (table_write[1] ? table_addr : {v[14:8], u[14:8]}),
        .data (table_data),
        .q    (kite_byte)
    );

    // ---- c: the colour, red 5, green 6 and blue 5 bits
    reg  [2:0] kind;
    reg  [5:0] edge_green;
    reg  [4:0] red, blue;
    localparam SKY = 3'd0, EDGE = 3'd1, DARK = 3'd2, HATCH = 3'd3, BETWEEN = 3'd4, THIN = 3'd5, THIN2 = 3'd6;
    wire [7:0] glow = 8'd214 + {4'd0, place[3:0]};
    wire [7:0] low_red = sky_red + {3'd0, y_c[7:3]}, low_blue = sky_blue + {2'd0, y_c[7:2]};
    wire       unused_low = &{glow[1:0], low_red[2:0], low_blue[2:0]};
    wire [2:0] stripe = hatch_c + place[2:0];
    always @(posedge clk) begin
        if (phase == 0) begin
            edge_green <= glow[7:2];
            red        <= low_red[7:3];
            blue       <= low_blue[7:3];
            if (place < 22 || (place > 56 && place < 62)) kind <= EDGE;
            else if (place < 27) kind <= DARK;
            else if (place < 62) kind <= stripe < (place > 42 ? 2 : 3) ? HATCH : BETWEEN;
            else if (place > 82 && place < 88) kind <= THIN;
            else if (place > 150 && place < 153) kind <= THIN2;
            else kind <= SKY;
        end
        strobe <= phase == 1 && on_c;
        if (phase == 1)
            if (!ready) pixel <= x_c < 16 && y_c < 16 ? 16'hffff : {x_c[7:3], y_c[7:2], ~x_c[7:3]};
            else
                case (kite_c)
                    0:
                    if (string_c[0]) pixel <= {5'd29, 6'd55, 5'd30};
                    else if (string_c[1]) pixel <= {5'd31, 6'd20, 5'd18};
                    else
                        case (kind)
                            EDGE:    pixel <= {5'd31, edge_green, edge_blue};
                            DARK:    pixel <= {5'd7, 6'd0, 5'd8};
                            HATCH:   pixel <= {5'd31, 6'd53, 5'd11};
                            BETWEEN: pixel <= between;
                            THIN:    pixel <= {5'd26, 6'd40, 5'd10};
                            THIN2:   pixel <= {5'd18, 6'd21, 5'd13};
                            default: pixel <= {red, 6'd0, blue};
                        endcase
                    1: pixel <= cloth;
                    2: pixel <= {5'd29, 6'd56, 5'd30};
                    3: pixel <= lights[0+:16];
                    4: pixel <= lights[16+:16];
                    5: pixel <= lights[32+:16];
                    6: pixel <= lights[48+:16];
                    7: pixel <= lights[64+:16];
                endcase
    end
endmodule
