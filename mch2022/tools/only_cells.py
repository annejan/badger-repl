#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""yosys' models of the iCE40's cells, without those that our own sim/cells.v has."""
import re
import sys

theirs, ours = (open(name).read() for name in sys.argv[1:3])
for name in re.findall(r"^module (\w+)", ours, re.M):
    theirs = re.sub(r"(?ms)^module %s\b.*?^endmodule[^\n]*\n" % name, "", theirs)
print(theirs)
