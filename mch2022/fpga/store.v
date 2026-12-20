// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// What the ESP32 sends for each picture: two copies, one is shown while the other is
// written. See common/kite.h: 320 columns of 4 bytes, then 36 bytes of registers.
`default_nettype none
module store (
    input  wire         clk,
    input  wire         rst,
    // from spi.v
    input  wire         spi_first,
    input  wire         spi_strobe,
    input  wire   [7:0] spi_data,
    input  wire         spi_last,
    // to the two big tables in wind.v
    output wire   [1:0] table_write,
    output wire  [13:0] table_addr,
    output wire   [7:0] table_data,
    // for the picture
    input  wire         load,    // take the newest packet, and get column 0 ready
    output reg          loaded,
    input  wire         step,    // the next column: it is there one clock later
    output reg   [31:0] column,  // last and first y of the tail, last and first y of the line
    output reg  [287:0] regs,    // the first byte is the lowest
    output reg          ready,   // there is something to show
    output wire         hungry   // the ESP32 may send a packet
);
    localparam [10:0] REGS = 11'd1280;
    localparam [11:0] PACKET = 12'd1316;

    // ---- In
    reg         head, open, front, fresh, known;
    reg   [1:0] kind;
    reg  [11:0] at;
    reg  [14:0] address;
    wire        more = spi_strobe && !head;
    wire        keep = more && kind == 1 && at < PACKET;
    assign hungry      = known && !fresh;
    assign table_write = {2{more && kind == 2 && at[11:1] != 0}} & {address[14], ~address[14]};
    assign table_addr  = address[13:0];
    assign table_data  = spi_data;
    always @(posedge clk)
        if (rst) begin
            {head, open, front, fresh, ready, known} <= 0;
            kind <= 0;
            at   <= 0;
        end else begin
            if (load && fresh && !open) begin  // never change sides while a packet comes in
                front <= ~front;
                fresh <= 0;
                ready <= 1;
            end
            if (spi_first) begin
                head <= 1;
                kind <= 0;
            end
            if (spi_strobe && head) begin
                head <= 0;
                at   <= 0;
                kind <= spi_data[7:2] == 0 ? spi_data[1:0] : 0;
                open <= spi_data == 1;          // other transactions hold nothing up
                if (spi_data == 1) fresh <= 0;  // the copy that was not shown yet is written over
            end
            if (more && ~&at) at <= at + 1;
            if (spi_last) begin
                open <= 0;
                if (kind == 2) known <= 1;  // somebody speaks our language: the old launcher does not, and would answer an interrupt
                if (kind == 1 && at == PACKET) fresh <= 1;  // only a whole packet counts
            end
        end
    always @(posedge clk)
        if (more && kind == 2) begin
            if (at == 0) address[14:8] <= spi_data[6:0];
            else if (at == 1) address[7:0] <= spi_data;
            else address <= address + 1;
        end

    // ---- The two copies: 8 block RAMs
    reg  [7:0] ram[0:4095];
    reg  [7:0] q;
    reg [10:0] next;
    always @(posedge clk) begin
        if (keep) ram[{~front, at[10:0]}] <= spi_data;
        q <= ram[{front, next}];
    end

    // ---- Out: a few bytes, one each clock, into the registers or into the column after this one
    reg   [1:0] state;
    reg   [5:0] left;
    reg         to_regs, got;
    reg  [31:0] column_next;
    wire        busy = left != 0 || got;
    always @(posedge clk) begin
        loaded <= 0;
        got    <= left != 0;
        if (left != 0) begin
            left <= left - 1;
            next <= next + 1;
        end
        if (got && to_regs) regs <= {q, regs[287:8]};
        if (got && !to_regs) column_next <= {q, column_next[31:8]};
        if (step) begin
            column <= column_next;
            left   <= 4;
        end
        if (load) begin
            state   <= 1;
            next    <= REGS;
            left    <= 36;
            to_regs <= 1;
            got     <= 0;
        end else if (!busy)
            case (state)
                1: begin
                    state   <= 2;
                    next    <= 0;
                    left    <= 4;
                    to_regs <= 0;
                end
                2: begin
                    state  <= 3;
                    column <= column_next;
                    left   <= 4;
                end
                3: begin
                    state  <= 0;
                    loaded <= 1;
                end
                default: ;
            endcase
        if (rst) begin
            state <= 0;
            left  <= 0;
        end
    end
endmodule
