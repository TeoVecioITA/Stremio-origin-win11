#!/usr/bin/env python3
"""Every library the staged files ask for is beside them or Windows' own: imports.py <dir> <objdump>"""
import os
import subprocess
import sys

d, objdump = sys.argv[1:3]
here = {f.lower() for f in os.listdir(d)}
sysd = os.path.join(os.environ["SystemRoot"], "System32")
bad = 0
for f in sorted(os.listdir(d)):
    if not f.lower().endswith((".dll", ".exe")):
        continue
    t = subprocess.run([objdump, "-p", os.path.join(d, f)], capture_output=True, text=True).stdout
    for line in t.splitlines():
        if "DLL Name:" in line:
            n = line.split(":", 1)[1].strip()
            if n.lower() not in here and not n.lower().startswith(("api-ms-", "ext-ms-")) and not os.path.exists(os.path.join(sysd, n)):
                print(f"{f}: {n} is missing")
                bad += 1
print(f"{len(here)} files, {bad} missing")
raise SystemExit(1 if bad else 0)
