// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The ground of 320 x 256 grains, the overlay of 320 x 240 pixels, the colours and the
// light: model/fpga.c in hardware, bit for bit. What comes in: common/fpga_wire.h.
//
// The trick: the four big memories hold the four corners of any block of 2 x 2 grains,
// wherever it begins: the bank is {y[0], x[0]}. So a block is read in one clock and
// written in one. A word has 2 grains: {x[8:1], y[7:2]} is the address, y[1] the byte.
// Above them, from 0x2800, is the overlay: a word has 4 pixels, one above the other, the
// bank is x[1:0] and the address 0x2800 + {x[8:2], y[7:2]}.
// Who may use the memories: the picture first, then the ESP32, then the grains.
`default_nettype none
module ground (
    input  wire        clk,
    input  wire        rst,
    // from spi.v
    input  wire        spi_first,
    input  wire        spi_strobe,
    input  wire  [7:0] spi_data,
    input  wire        spi_last,
    // the window, read by spi.v on its own clock
    input  wire        spi_clk,
    input  wire [10:0] window_addr,
    output wire  [7:0] window_q,
    // the picture, to lcd.v: a pixel stays for 4 clocks
    input  wire        start,
    output reg         done,
    output reg         strobe,
    output reg  [15:0] pixel,
    output wire        hungry,
    output wire [23:0] led
);
    // ---- What the ESP32 says
    localparam [2:0] GRAINS = 1, OVERLAY = 2, COLOURS = 3, SHAPE = 4, REGISTERS = 5;
    reg   [2:0] what;
    reg         op;          // the next byte says what
    reg   [2:0] head;        // bytes of the run's head that are still to come
    reg   [8:0] left;        // of the run
    reg   [8:0] at_x;
    reg   [7:0] at_y;        // the overlay: y / 4
    reg  [11:0] at_colour;
    reg         low;         // the second byte of a word
    reg   [7:0] high;
    reg   [4:0] at_reg;
    reg   [8:0] at_shape;
    reg         put_shape;   // 8 grains of his shape
    reg   [8:0] put_shape_at;
    reg   [7:0] put_bits;
    reg [239:0] come, regs;  // the first byte is the highest; all of them change at the same time
    reg         known, fed;
    assign hungry = known && !fed;
    reg         put, put_overlay, put_colour;  // put: until the memories are free
    reg   [8:0] put_x;
    reg   [7:0] put_y;
    reg  [15:0] put_data;
    reg  [11:0] put_at;
    wire        put_now;
    wire        word = what != GRAINS;
    always @(posedge clk) begin
        put_colour <= 0;
        put_shape  <= 0;
        if (put_now) put <= 0;
        if (done) fed <= 0;
        if (spi_first) op <= 1;
        if (spi_strobe) begin
            if (op) begin
                op   <= 0;
                what <= spi_data[7:3] == 0 ? spi_data[2:0] : 0;
                head <= spi_data[2:0] == COLOURS ? 3 : 4;
                low  <= 0;
                at_reg <= 0;
                at_shape <= 0;
            end else if (what == SHAPE) begin
                put_shape    <= 1;
                put_shape_at <= at_shape;
                put_bits     <= spi_data;
                at_shape     <= at_shape + 1;
            end else if (what == REGISTERS) begin
                if (at_reg != 30) begin
                    come   <= {come[231:0], spi_data};
                    at_reg <= at_reg + 1;
                end
            end else if (head != 0) begin
                head <= head - 1;
                if (head == 1) left <= {spi_data == 0, spi_data};
                if (what == COLOURS) begin
                    if (head == 3) at_colour[11:8] <= spi_data[3:0];
                    if (head == 2) at_colour[7:0] <= spi_data;
                end else begin
                    if (head == 4) at_x[8] <= spi_data[0];
                    if (head == 3) at_x[7:0] <= spi_data;
                    if (head == 2) at_y <= spi_data;
                end
            end else begin
                high <= spi_data;
                low  <= word && !low;
                if (!word || low) begin
                    left <= left - 1;
                    if (left == 1) head <= what == COLOURS ? 3 : 4;
                    put         <= what == GRAINS || what == OVERLAY;
                    put_overlay <= what == OVERLAY;
                    put_colour  <= what == COLOURS;
                    put_x       <= at_x;
                    put_y       <= at_y;
                    put_at      <= at_colour;
                    put_data    <= word ? {high, spi_data} : {2{spi_data}};
                    if (what == GRAINS) at_x <= at_x + 1;
                    if (what == OVERLAY) at_y <= at_y + 1;
                    at_colour <= at_colour + 1;
                end
            end
        end
        if (spi_last) begin
            if (what == REGISTERS && at_reg == 30) begin
                fed  <= 1;
                regs <= come;
            end
            if (what == COLOURS) known <= 1;  // somebody speaks our language: the old launcher does not, and would answer an interrupt
            what <= 0;
        end
        if (rst) begin
            {op, put, known, fed} <= 0;
            what <= 0;
            regs <= 0;
        end
    end
    wire [7:0] r_top = regs[239-:8], r_base = regs[231-:8], r_passes = regs[223-:8], r_flags = regs[215-:8];
    wire [8:0] r_window_x = regs[200-:9];
    wire [7:0] r_window_y = regs[191-:8];
    assign led = regs[183-:24];

    // ---- Where the picture is. 4 clocks a pixel, column by column, as the panel scans
    reg  [1:0] phase;
    reg  [8:0] x;
    reg  [7:0] y;
    reg        on_a, on_b, on_c;
    wire       tick = phase == 3, bottom = y == 239;
    wire [7:0] ring = y + r_top;
    always @(posedge clk) begin
        done   <= on_c && !on_b && tick;
        strobe <= on_c && phase == 0;
        if (on_a || on_b || on_c) phase <= phase + 1;
        if (tick) begin
            {on_b, on_c} <= {on_a, on_b};
            y <= bottom ? 0 : y + 1;
            if (bottom) x <= x + 1;
            if (bottom && x == 319) on_a <= 0;
        end
        if (start) begin
            on_a  <= 1;
            phase <= 0;
            x     <= 0;
            y     <= 0;
        end
        if (rst) begin
            {on_a, on_b, on_c} <= 0;
            phase <= 0;
        end
    end

    // ---- The memories
    wire        see_grain = on_a && phase == 0, see_overlay = on_a && phase == 1 && y[1:0] == 0;
    wire        free = !see_grain && !see_overlay && !put;
    assign put_now = put && !see_grain && !see_overlay;
    wire        block_write;
    wire [55:0] block_read_addr, block_write_addr;
    wire  [3:0] block_write_low;
    wire [31:0] block_data;  // by bank
    reg  [55:0] addr;
    reg  [63:0] data;
    reg   [7:0] bytes;       // 2 for each bank
    wire [63:0] q;
    wire [13:0] addr_see = see_grain ? {x[8:1], ring[7:2]} : 14'h2800 + {1'b0, x[8:2], y[7:2]};
    wire [13:0] addr_put = put_overlay ? 14'h2800 + {1'b0, put_x[8:2], put_y[5:0]} : {put_x[8:1], put_y[7:2]};
    integer k;
    always @* begin
        for (k = 0; k < 4; k = k + 1) begin
            addr[k*14+:14] = see_grain || see_overlay ? addr_see : put ? addr_put : block_write ? block_write_addr[k*14+:14] : block_read_addr[k*14+:14];
            data[k*16+:16] = put ? put_data : {2{block_data[k*8+:8]}};
            bytes[k*2+:2]  = 0;
            if (put_now) begin
                if (put_overlay) bytes[k*2+:2] = {2{k[1:0] == put_x[1:0]}};
                else if (k[1:0] == {put_y[0], put_x[0]}) bytes[k*2+:2] = {put_y[1], !put_y[1]};
            end else if (free && block_write) bytes[k*2+:2] = {block_write_low[k], !block_write_low[k]};
        end
    end
    genvar b;
    generate
        for (b = 0; b < 4; b = b + 1) begin : bank
            SB_SPRAM256KA spram (
                .CLOCK     (clk),
                .ADDRESS   (addr[b*14+:14]),
                .DATAIN    (data[b*16+:16]),
                .MASKWREN  ({{2{bytes[b*2+1]}}, {2{bytes[b*2]}}}),
                .WREN      (|bytes[b*2+:2]),
                .CHIPSELECT(1'b1),
                .STANDBY   (1'b0),
                .SLEEP     (1'b0),
                .POWEROFF  (1'b1),
                .DATAOUT   (q[b*16+:16])
            );
        end
    endgenerate

    // ---- The grains: a block on every second free clock. 5 blocks are on their way at a time
    reg         runs, turn;                  // turn: read, else write
    reg   [7:0] todo;                        // passes for this picture, with the one that runs
    reg   [1:0] odd;                         // passes since the start, as far as it matters
    reg   [7:0] bx;
    reg   [6:0] by;
    reg  [15:0] luck;
    reg   [4:0] real_;                       // which of those on their way are there; the newest is the lowest
    reg         grabbed;
    reg  [31:0] cells;
    reg   [3:0] held;
    wire  [3:0] shaped;                      // by bank, with q
    reg  [12:0] luck_c;
    wire        px = odd[1] ^ odd[0], py = odd[0];
    reg         px_w, py_w;                  // a pass waits until the last one is written: it has the same for all its blocks
    wire  [6:0] row = r_base[7:1] + by, row_even = row + {6'd0, py};
    wire  [7:0] column_even = bx + {7'd0, px};
    wire        skip = (px && bx == 159) || (py && by == 127);
    wire        unused = &{r_flags[7:2], regs[207:201], r_base[0]};
    assign block_write = !turn && real_[4];
    assign block_read_addr = {{bx, row[6:1]}, {column_even, row[6:1]}, {bx, row_even[6:1]}, {column_even, row_even[6:1]}};
    reg  [59:0] places[0:4];                 // address of each bank, and which byte
    assign {block_write_low, block_write_addr} = places[4];
    wire        go = free;                   // one step of the whole machine
    wire        drained = real_ == 0 && !grabbed;
    // Which bank is the upper left of the block, as the grains fall; and back
    function automatic [1:0] corner(input [1:0] c, input [1:0] way, input p_x, input p_y);  // c: {lower, right}
        case (way)
            0: corner = {c[1] ^ p_y, c[0] ^ p_x};
            1: corner = {!c[1] ^ p_y, c[0] ^ p_x};
            2: corner = {c[0] ^ p_y, c[1] ^ p_x};
            3: corner = {c[0] ^ p_y, !c[1] ^ p_x};
        endcase
    endfunction
    function automatic [1:0] cell_of(input [1:0] c, input [1:0] way);  // c: {down, right} on the screen
        case (way)
            0: cell_of = c;
            1: cell_of = {!c[1], c[0]};
            2: cell_of = {c[0], c[1]};
            3: cell_of = {!c[0], c[1]};
        endcase
    endfunction
    wire [31:0] moved;
    reg  [31:0] seen;                        // the byte of each bank that was read
    integer m;
    always @*
        for (m = 0; m < 4; m = m + 1) seen[m*8+:8] = places[0][56+m] ? q[m*16+8+:8] : q[m*16+:8];
    generate
        for (b = 0; b < 4; b = b + 1) begin : back
            wire [1:0] at = b, from = cell_of({at[1] ^ py_w, at[0] ^ px_w}, r_flags[1:0]);
            assign block_data[b*8+:8] = moved[{from, 3'd0}+:8];
        end
    endgenerate
    integer n;
    always @(posedge clk) begin
        grabbed <= 0;
        if (grabbed)
            for (n = 0; n < 4; n = n + 1) begin
                cells[n*8+:8] <= seen[corner(n[1:0], r_flags[1:0], px_w, py_w)*8+:8];
                held[n]       <= shaped[corner(n[1:0], r_flags[1:0], px_w, py_w)];
            end
        if (go) begin
            turn <= !turn;
            if (turn) begin                  // a block in, and all the others one further
                grabbed   <= 1;
                real_     <= {real_[3:0], runs && !skip};
                places[0] <= {{row[0], row[0], row_even[0], row_even[0]}, block_read_addr};
                places[1] <= places[0];
                places[2] <= places[1];
                places[3] <= places[2];
                places[4] <= places[3];
                luck_c    <= luck[12:0];
                if (runs) begin
                    luck <= {1'b0, luck[15:1]} ^ (luck[0] ? 16'hB400 : 16'h0);
                    by   <= by + 1;
                    if (by == 127) begin
                        bx <= bx + 1;
                        if (bx == 159) begin
                            bx   <= 0;
                            runs <= 0;
                            todo <= todo - 1;
                            odd  <= odd + 1;
                        end
                    end
                end
            end
        end
        if (!runs && drained && todo != 0 && !start) begin
            runs <= 1;
            {px_w, py_w} <= {px, py};
        end
        if (start) todo <= r_passes;
        if (rst) begin
            {runs, turn, grabbed} <= 0;
            real_ <= 0;
            todo  <= 0;
            odd   <= 0;
            bx    <= 0;
            by    <= 0;
            luck  <= 1;
        end
    end
    rule rule_i (.clk(clk), .go(go && turn), .cells(cells), .held(held), .luck(luck_c), .q(moved));

    // ---- The badger's shape: he is as hard as stone. A memory for each corner of a block, as
    // above: 4 grains that are 2 apart in a word
    generate
        for (b = 0; b < 4; b = b + 1) begin : shape_bank
            wire [1:0] at = b;
            wire [8:0] cx = {block_read_addr[b*14+6+:8], at[0]}, fx = cx - r_window_x;
            wire [7:0] cy = {block_read_addr[b*14+:6], at[1] ? row[0] : row_even[0], at[1]}, fy = cy - r_window_y;
            reg  [3:0] ram[0:255];
            reg  [3:0] word_q;
            reg  [1:0] which;
            reg        is_in;
            wire       unused_shape = &{fx[5:0], fy[5:0], cx[8:6], cx[0], cy[7:6], cy[0]};
            always @(posedge clk) begin
                if (put_shape && put_shape_at[3] == at[1])
                    ram[{put_shape_at[8:4], put_shape_at[2:0]}] <= at[0] ? {put_bits[6], put_bits[4], put_bits[2], put_bits[0]} : {put_bits[7], put_bits[5], put_bits[3], put_bits[1]};
                word_q <= ram[{cy[5:1], cx[5:3]}];
                which  <= cx[2:1];
                is_in  <= fx[8:6] == 0 && fy[7:6] == 0;
            end
            assign shaped[b] = is_in && word_q[~which];
        end
    endgenerate

    // ---- The window: every grain that is written near the badger is written here too
    reg  [3:0] near;
    reg  [9:0] near_at[0:3];
    reg [15:0] near_kind;
    generate
        for (b = 0; b < 4; b = b + 1) begin : is_near
            wire [1:0] at = b;
            wire [8:0] nx = {addr[b*14+6+:8], at[0]}, fx = nx - r_window_x;
            wire [7:0] ny = {addr[b*14+:6], bytes[b*2+1], at[1]}, fy = ny - r_window_y;
            wire       unused_near = &{fx[5:0], fy[5:0], nx[8:6], nx[0], ny[7:6], ny[0]};
            always @(posedge clk) begin
                near[b]            <= |bytes[b*2+:2] && !(put_now && put_overlay) && fx[8:6] == 0 && fy[7:6] == 0;
                near_at[b]         <= {ny[5:1], nx[5:1]};
                near_kind[b*4+:4]  <= data[b*16+:4];
            end
        end
    endgenerate
    wire [15:0] window_all;
    generate
        for (b = 0; b < 4; b = b + 1) begin : window_bank
            reg [3:0] ram[0:1023];
            reg [3:0] got;
            always @(posedge clk) if (near[b]) ram[near_at[b]] <= near_kind[b*4+:4];
            always @(posedge spi_clk) got <= ram[{window_addr[10:6], window_addr[4:0]}];
            assign window_all[b*4+:4] = got;
        end
    endgenerate
    reg window_odd;
    always @(posedge spi_clk) window_odd <= window_addr[5];
    assign window_q = window_odd ? {window_all[11:8], window_all[15:12]} : {window_all[3:0], window_all[7:4]};

    // ---- The colours
    reg [15:0] look[0:2047], rows[0:255], palette[0:15];
    reg [15:0] look_q, palette_q, row_q;
    wire [7:0] row_is = row_q[7:0];
    // Phase 0 reads the grain, phase 1 its colour, and the overlay's next word; phase 2 the overlay's colour
    wire [15:0] grain_word = q[{ring[0], x[0], 4'd0}+:16];
    wire  [7:0] grain = ring[1] ? grain_word[15:8] : grain_word[7:0];
    reg  [15:0] over;
    wire [15:0] over_word = y[1:0] == 0 ? q[{x[1:0], 4'd0}+:16] : over;
    wire  [3:0] over_now = over_word[{~y[1:0], 2'd0}+:4];
    wire        unused_too = &row_q[15:8];
    always @(posedge clk) begin
        if (put_colour && !put_at[11]) look[put_at[10:0]] <= put_data;
        if (put_colour && put_at[11:8] == 8) rows[put_at[7:0]] <= put_data;
        if (put_colour && put_at[11:8] == 9) palette[put_at[3:0]] <= put_data;
        look_q    <= look[{row_is[2:0], grain[3:0], grain[7:4]}];
        palette_q <= palette[over_now];
        row_q     <= rows[ring];
    end

    // ---- The light: of the row, and of two lamps. The square of the distance goes along
    // with x and y: no multiplier
    reg   [7:0] lamp[0:1];
    generate
        for (b = 0; b < 2; b = b + 1) begin : lamps
            wire signed [10:0] lx = regs[(1-b)*80+64+:11], ly = regs[(1-b)*80+48+:11];
            wire signed [19:0] shine = regs[(1-b)*80+24+:20], corner_far = regs[(1-b)*80+:20];
            wire signed [19:0] right = {10'd0, x, 1'b1} - {{8{lx[10]}}, lx, 1'b0}, down = {11'd0, y, 1'b1} - {{8{ly[10]}}, ly, 1'b0};
            reg  signed [19:0] far, far_top, on;
            wire               unused_lamp = &{regs[(1-b)*80+75+:5], regs[(1-b)*80+59+:5], regs[(1-b)*80+44+:4], regs[(1-b)*80+20+:4], on[5:0]};
            always @(posedge clk) begin
                if (phase == 0) on <= shine - far;
                if (phase == 1) lamp[b] <= on[19] ? 8'd0 : on[18:14] != 0 ? 8'd255 : on[13:6];
                if (tick) begin
                    far <= bottom ? far_top + right : far + down;
                    if (bottom) far_top <= far_top + right;
                end
                if (start) begin
                    far     <= corner_far;
                    far_top <= corner_far;
                end
            end
        end
    endgenerate
    reg  [8:0] both, light;  // 256 is full light
    wire [9:0] sum = {1'b0, both} + {2'b00, row_is[7:3], 3'b000};

    // ---- Phase 3: all of the pixel is known. Then red, green and blue go through one multiplier
    reg         emits, water, is_over;
    reg   [1:0] dx, dy;
    reg  [15:0] colour;
    reg  [10:0] rest;
    wire [15:0] wet = {1'b0, palette_q[15:12], 1'b0, palette_q[10:6], 1'b0, palette_q[4:1]} + 16'h116B;  // half of 0x22D6
    reg   [3:0] dither;
    always @*
        case ({dy, dx})
            0: dither = 0;
            1: dither = 8;
            2: dither = 2;
            3: dither = 10;
            4: dither = 12;
            5: dither = 4;
            6: dither = 14;
            7: dither = 6;
            8: dither = 3;
            9: dither = 11;
            10: dither = 1;
            11: dither = 9;
            12: dither = 15;
            13: dither = 7;
            14: dither = 13;
            15: dither = 5;
        endcase
    reg   [5:0] part;
    reg  [13:0] product;
    reg   [4:0] red;
    reg   [5:0] green;
    wire        unused_low = &product[7:0];
    always @(posedge clk) begin
        product <= part * light + {6'd0, dither, 4'd0};
        case (phase)
            0: begin
                part  <= {1'b0, colour[15:11]};
                rest  <= colour[10:0];
                pixel <= {red, green, product[12:8]};
            end
            1: begin
                part  <= rest[10:5];
                emits <= grain[3:0] == 5 || grain[3:0] == 8 || grain[3:0] == 9 || grain[3:0] == 10;
                water <= grain[3:0] == 3;
            end
            2: begin
                part    <= {1'b0, rest[4:0]};
                red     <= product[12:8];
                both    <= {1'b0, lamp[0]} + {1'b0, lamp[1]};
                over    <= over_word;
                is_over <= over_now != 0;
                colour  <= look_q;
            end
            3: begin
                green <= product[13:8];
                if (is_over) colour <= water ? wet : palette_q;
                light    <= is_over || emits ? (row_is[7:3] != 0 ? 9'd256 : 9'd0) : sum > 255 ? 9'd256 : {1'b0, sum[7:0]} + {8'd0, sum[7]};
                {dx, dy} <= {x[1:0], y[1:0]};
            end
        endcase
    end
endmodule
