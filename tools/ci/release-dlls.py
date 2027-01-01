#!/usr/bin/env python3
"""The port's own libraries, taken from its released package (release/installer.exe) into build/win.

Their source is under tools/ (engine, prismdl, d3d11_overlay, hdrpipe, winux, smtc, dts); building them needs toolchains
of their own, so a build of the app alone uses the ones released with the same version. Only the names below are written:
never the program, never its generated headers.
"""
import ctypes as C
import os
import struct
import sys

WANT = {"libsbengine.dll", "libprismdl.dll", "libd3d11_overlay.dll", "libhdrpipe.dll", "libwinux.dll", "libsbsmtc.dll", "libsbprev.dll"}


def main(pkg: str, out: str) -> int:
    b = open(pkg, "rb").read()
    off, n, magic = struct.unpack("<QI4s", b[-16:])
    if magic != b"NVPK":
        sys.exit("not a package")
    cab = C.windll.cabinet
    cab.CreateDecompressor.argtypes = [C.c_uint32, C.c_void_p, C.POINTER(C.c_void_p)]
    cab.Decompress.argtypes = [C.c_void_p, C.c_char_p, C.c_size_t, C.c_void_p, C.c_size_t, C.POINTER(C.c_size_t)]
    h = C.c_void_p()
    if not cab.CreateDecompressor(5, None, C.byref(h)):
        sys.exit("no decompressor")
    os.makedirs(out, exist_ok=True)
    got, p = set(), off
    for _ in range(n):
        (k,) = struct.unpack_from("<H", b, p)
        name = b[p + 2:p + 2 + k].decode()
        p += 2 + k
        raw, comp = struct.unpack_from("<II", b, p)
        p += 8
        if name in WANT:
            o, z = (C.c_ubyte * raw)(), C.c_size_t()
            if not cab.Decompress(h, b[p:p + comp], comp, o, raw, C.byref(z)) or z.value != raw:
                sys.exit(f"{name}: damaged")
            with open(os.path.join(out, name), "wb") as f:
                f.write(bytes(o))
            got.add(name)
            print(name, raw)
        p += comp
    if got != WANT:
        sys.exit(f"missing: {sorted(WANT - got)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1], sys.argv[2]))
