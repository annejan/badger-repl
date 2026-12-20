#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""The star's app on the firmware's emulator, with the test as the Tanmatsu on the wire (../src/line.h)."""
import os, re, sys, tempfile, time
firmware, app = sys.argv[1:]
version = int(re.search(r"#define HH_API_VERSION (\d+)", open(firmware + "/apps/hhapp.h").read())[1])
if version < 10:
    sys.exit(print("skipped: this firmware gives apps no UART (app API %d, wants 10)" % version))
sys.path.insert(0, firmware + "/tools/emu")
import headless
TURN, ANSWER, TANMATSU, MCH2022, STAR = 4, 5, 1, 2, 4
WAITS, PLAYS, DONE = 0, 1, 2

def message(*m):
    crc = 0xFF
    for b in (0xB5, *m):
        crc ^= b
        for _ in range(8): crc = (crc << 1 ^ 7 if crc & 0x80 else crc << 1) & 0xFF
    return bytes((0xB5, *m, crc))

with tempfile.TemporaryDirectory() as d:
    emu = headless.Emu(d + "/flash")
    try:
        assert emu.store(2, "badger", open(app, "rb").read())[2] == 0
        time.sleep(0.3)
        def ask(turn, number, who=STAR, noise=b""):
            at = len(emu.uart_sent)
            emu.uart(noise + message(TURN, turn | who << 4, number, 1 << STAR))
            time.sleep(0.15)
            got = emu.uart_sent[at:]
            assert not got or (len(got) == 6 and got == message(*got[1:5]) and got[1] == ANSWER and got[2] & 15 == STAR), got
            return got
        assert ask(TANMATSU, 1)[2] >> 4 == WAITS
        assert ask(TANMATSU, 1, MCH2022) == b"", "only who is asked may answer"
        assert ask(TANMATSU, 1, noise=b"\xb5\x04\x00junk"), "noise before a message"
        before = ask(TANMATSU, 1)[3]
        emu.press(headless.BTN_B)
        assert ask(TANMATSU, 1)[3] != before, "a button must come through"
        states, start = [], time.time()
        while DONE not in states and time.time() - start < 15: states.append(ask(STAR, 2)[2] >> 4)
        assert states[0] == PLAYS and states[-1] == DONE, states
        assert ask(TANMATSU, 3)[2] >> 4 == WAITS
        print("ok    the wire: it answers only when asked, tells of a button, and its turn takes %.1f s" % (time.time() - start))
    finally:
        emu.stop()
