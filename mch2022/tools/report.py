#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Reads nextpnr's reports: prints each run on stderr, and the name of the best one on stdout."""
import json
import pathlib
import sys

best = None
for name in sys.argv[1:]:
    report = json.load(open(name))
    clocks = {c: (f["achieved"], f["constraint"]) for c, f in report["fmax"].items()}
    used = {k: "%d/%d" % (v["used"], v["available"]) for k, v in report["utilization"].items() if v["used"]}
    spare = min(a / c for a, c in clocks.values())
    print(name, " ".join("%s %.1f MHz (wants %.0f)" % (c, *f) for c, f in clocks.items()), used, file=sys.stderr)
    if best is None or spare > best[0]:
        best = spare, pathlib.Path(name).stem
if best[0] < 1:
    sys.exit("too slow")
print(best[1])
