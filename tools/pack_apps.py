#!/usr/bin/env python3
"""Packs the apps of apps/<id>/ for the catalogue of TesseraOS (main/store.c).

    python3 tools/pack_apps.py apps dist

writes in dist/:
    <id>.tpk   one package per app (format in main/core.h: "TPK1", then name, size, data per file)
    apps.txt   the catalogue, one line per app, fields separated by tabs:
               id  version  size  name  name_it  description  description_it

Every folder needs app.json (name, version; name_it, description, description_it optional) and
main.lua. Files are flat: letters, digits, . _ - only (the Cardputer checks the same).
"""
import json
import os
import re
import struct
import sys

ID_RE = re.compile(r"^[a-z0-9_-]{1,24}$")
FILE_RE = re.compile(r"^[A-Za-z0-9_.-]{1,40}$")
MAX_TOTAL = 512 * 1024


def clean(s):
    return str(s or "").replace("\t", " ").replace("\n", " ").strip()


def pack(app_dir, app_id):
    files = sorted(f for f in os.listdir(app_dir) if not f.startswith("."))
    for f in files:
        if not os.path.isfile(os.path.join(app_dir, f)):
            sys.exit(f"{app_id}: only files, no folders ({f})")
        if not FILE_RE.match(f):
            sys.exit(f"{app_id}: file name not allowed: {f}")
    if "main.lua" not in files or "app.json" not in files:
        sys.exit(f"{app_id}: app.json and main.lua are needed")
    out = bytearray(b"TPK1")
    total = 0
    for f in files:
        data = open(os.path.join(app_dir, f), "rb").read()
        total += len(data)
        name = f.encode()
        out += bytes([len(name)]) + name + struct.pack("<I", len(data)) + data
    out += b"\0"
    if total > MAX_TOTAL:
        sys.exit(f"{app_id}: more than {MAX_TOTAL} bytes")
    return bytes(out)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    os.makedirs(dst, exist_ok=True)
    lines = ["# TesseraOS app catalogue: id version size name name_it description description_it"]
    for app_id in sorted(os.listdir(src)):
        d = os.path.join(src, app_id)
        if not os.path.isdir(d) or app_id.startswith("."):
            continue
        if not ID_RE.match(app_id):
            sys.exit(f"{app_id}: folder name not allowed (a-z 0-9 _ -, at most 24)")
        meta = json.load(open(os.path.join(d, "app.json"), encoding="utf-8"))
        if not meta.get("name") or not meta.get("version"):
            sys.exit(f"{app_id}: app.json needs name and version")
        tpk = pack(d, app_id)
        with open(os.path.join(dst, app_id + ".tpk"), "wb") as fh:
            fh.write(tpk)
        fields = [app_id, clean(meta["version"]), str(len(tpk)), clean(meta["name"]),
                  clean(meta.get("name_it")), clean(meta.get("description")),
                  clean(meta.get("description_it"))]
        lines.append("\t".join(fields))
        print(f"  {app_id} {meta['version']}: {len(tpk)} bytes")
    with open(os.path.join(dst, "apps.txt"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
    print(f"{len(lines) - 1} apps in {dst}")


if __name__ == "__main__":
    main()
