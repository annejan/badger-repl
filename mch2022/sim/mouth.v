// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// What the mouth says, an ear hears: 200 messages, and between them transactions that are none.
`timescale 1ns / 1ps
`default_nettype none
module test;
    reg clk = 0, rst = 1, first = 0, strobe = 0, last = 0, take = 0;
    reg [7:0] data = 0;
    wire low;
    wire [135:0] answer;
    reg [47:0] told;
    integer i, n, wrong = 0;
    always #16.667 clk = !clk;
    mouth mouth_i (.clk(clk), .rst(rst), .first(first), .strobe(strobe), .last(last), .data(data), .low(low));
    ear ear_i (.clk(clk), .rst(rst), .pins({7'h7f, !low}), .take(take), .answer(answer));
    task one(input [7:0] b); begin @(negedge clk) data = b; strobe = 1; @(negedge clk) strobe = 0; repeat (5) @(negedge clk); end endtask
    task say(input [7:0] word, input [47:0] b); begin
        @(negedge clk) first = 1; @(negedge clk) first = 0;
        one(word);
        for (i = 5; i >= 0; i = i - 1) one(b[i * 8 +: 8]);
        @(negedge clk) last = 1; @(negedge clk) last = 0;
    end endtask
    initial begin
        repeat (9) @(negedge clk);
        rst = 0;
        repeat (3000) @(negedge clk);
        for (n = 1; n <= 200; n = n + 1) begin
            told = {$random, $random};
            say(8'd1, 48'h060606060606);
            say(8'd6, told);
            repeat (60 * 260 + 600) @(negedge clk);
            @(negedge clk) take = 1; @(negedge clk) take = 0;
            @(negedge clk);
            if (answer[47:0] !== told || answer[135:128] !== ((n * 6) & 255)) wrong = wrong + 1;
        end
        if (wrong != 0) begin $display("%0d of 200 messages are WRONG", wrong); $fatal; end
        $display("the mouth: 200 messages, all heard as they were told");
        $finish;
    end
endmodule
