#!/usr/bin/env python3
"""The official package turned into an app of its own that sits beside it: this repository's library, another package id,
name and launcher tile. Unsigned (the installer signs it for the TV). Only src/, words (assets/i18n) and icons (assets/icons*.json) changed here, so the .NET hosts, the
torrent engine and the sound converter stay the official ones.
Usage: swap-library.py <official.tpk> <libstremioorigin.so> <tile.png> <package id> <name> <out.tpk> <assets>"""
import os, re, sys, zipfile
src, lib, tile, pkg, name, out, assets = sys.argv[1:8]
if not re.fullmatch(r"[A-Za-z0-9]{10}", pkg): sys.exit("a package id is 10 letters and digits")
OLD = "StrOrigTV1"; appid = pkg + "." + name.replace(" ", "")
library = open(lib, "rb").read()
if (appid.encode() + b"\0") not in library: sys.exit("the library was not built for %s (APPID)" % appid)

def once(text, old, new):
    if text.count(old) != 1: sys.exit("not once in the package: %s" % old)
    return text.replace(old, new)
def manifest(d):
    t = d.decode("utf-8")
    t = once(t, 'package="%s"' % OLD, 'package="%s"' % pkg)
    t = once(t, 'appid="%s.StremioOrigin"' % OLD, 'appid="%s"' % appid)
    t = once(t, "<label>Stremio Origin</label>", "<label>%s</label>" % name)
    if OLD in t: sys.exit("the old package id is still in the manifest")
    return t.encode("utf-8")
CHANGE = {
    "lib/libstremioorigin.so": lambda d: library,
    "res/libstremioorigin.so": lambda d: library,
    "shared/res/StremioOriginTile.png": lambda d: open(tile, "rb").read(),
    "res/appinfo.json": lambda d: once(d.decode(), OLD + ".StremioOrigin", appid).encode(),
    "tizen-manifest.xml": manifest,
}
done = set()
OURS = {"i18n/" + f for f in os.listdir(os.path.join(assets, "i18n")) if f.endswith(".json")} | {f for f in os.listdir(assets) if re.fullmatch(r"icons.*\.json", f)}
OURS = {f: open(os.path.join(assets, f), "rb").read() for f in sorted(OURS)}
with zipfile.ZipFile(src) as a, zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as b:
    at = [n for n in a.namelist() if n.endswith("/i18n/it.trplace.json")]
    if len(at) != 1: sys.exit("the app's words: found at %s" % at)
    at = at[0][:-len("i18n/it.trplace.json")]; have = {n[len(at):] for n in a.namelist() if n.startswith(at)}
    for f in OURS:
        if f not in have: b.writestr(at + f, OURS[f], zipfile.ZIP_DEFLATED); print("added: %s%s" % (at, f))
    for i in a.infolist():
        if i.filename in ("author-signature.xml", "signature1.xml"): continue
        d = a.read(i)
        if i.filename in CHANGE: d = CHANGE[i.filename](d); done.add(i.filename)
        elif i.filename.startswith(at) and i.filename[len(at):] in OURS:
            if d != OURS[i.filename[len(at):]]: d = OURS[i.filename[len(at):]]; print("changed: %s" % i.filename)
        elif OLD.encode() in d or OLD.encode("utf-16-le") in d: print("note: the old package id is in %s" % i.filename)
        b.writestr(i, d, zipfile.ZIP_DEFLATED)
if done != set(CHANGE): sys.exit("not in the package: %s" % ", ".join(sorted(set(CHANGE) - done)))
with zipfile.ZipFile(out) as z: # (a page drawn with an icon or a word that is not there shows nothing)
    lost = [f for f in OURS if at + f not in z.namelist() or z.read(at + f) != OURS[f]]
    if lost: sys.exit("left out of the package: %s" % ", ".join(lost))
    print("%d files of words and icons, all in the package" % len(OURS))
