#!/usr/bin/env python3
"""The official package with this repository's library in place of its own, unsigned (the installer signs it for the TV).
Only src/ changed here, so the .NET hosts, the torrent engine and the sound converter stay the official ones.
Usage: swap-library.py <official.tpk> <libstremioorigin.so> <out.tpk>"""
import sys, zipfile
src, lib, out = sys.argv[1:4]
NAMES = {"lib/libstremioorigin.so", "res/libstremioorigin.so"}
new = open(lib, "rb").read(); done = set()
with zipfile.ZipFile(src) as a, zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as b:
    for i in a.infolist():
        if i.filename in ("author-signature.xml", "signature1.xml"): continue
        d = a.read(i)
        if i.filename in NAMES: print("%s: %d -> %d bytes" % (i.filename, len(d), len(new))); d = new; done.add(i.filename)
        b.writestr(i, d, zipfile.ZIP_DEFLATED)
if done != NAMES: sys.exit("not in the package: %s" % ", ".join(sorted(NAMES - done)))
