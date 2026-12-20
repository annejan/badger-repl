// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The wire from the Tanmatsu, who conducts: 115200 baud, 8N1. It keeps the last 16 bytes
// and counts them. The wire may be on any of the eight signal pins of the PMOD: the
// others are pulled up, so together they are the line.
`default_nettype none
module ear #(
    parameter [8:0] BIT = 9'd260  // clocks of 30 MHz
) (
    input  wire         clk,
    input  wire         rst,
    input  wire [7:0]   pins,
    input  wire         take,    // keep all of it as it is now, to be sent away
    output reg  [135:0] answer   // how many bytes came, modulo 256; then the bytes, the oldest first
);
    reg [2:0] line;
    initial line = 3'b111;
    always @(posedge clk) line <= {line[1:0], &pins};
    wire high = line[2];

    localparam [1:0] IDLE = 0, BITS = 1, LOST = 2;
    reg [1:0]   state;
    reg [8:0]   wait_for;
    reg [3:0]   n;       // 0: the start bit, 1 to 8, 9: the stop bit
    reg [7:0]   byte_in;
    reg [7:0]   count;
    reg [127:0] bytes;
    always @(posedge clk) begin
        if (take) answer <= {count, bytes};
        case (state)
            IDLE: begin
                n <= 0;
                wait_for <= BIT / 2 - 1;
                if (!high) state <= BITS;
            end
            BITS:
                if (wait_for != 0) wait_for <= wait_for - 1;
                else begin
                    wait_for <= BIT - 1;
                    n <= n + 1;
                    if (n == 0) begin
                        if (high) state <= IDLE;  // too short for a start
                    end else if (n == 9) begin
                        state <= high ? IDLE : LOST;
                        if (high) begin
                            bytes <= {bytes[119:0], byte_in};
                            count <= count + 1;
                        end
                    end else byte_in <= {high, byte_in[7:1]};
                end
            default: if (high) state <= IDLE;  // LOST: low for too long, as when nobody is there
        endcase
        if (rst) begin
            state <= LOST;
            count <= 0;
            bytes <= 0;
        end
    end
endmodule
