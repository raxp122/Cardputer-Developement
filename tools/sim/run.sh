#!/bin/sh
# Simulator: builds the interface code for the PC with fake hardware and writes every scene
# of sim_main.c as a PNG in tools/sim/out/ (plus contact.png with all of them). Needs Pillow.
# The apps of apps/ are packed (tools/pack_apps.py), installed on a fake microSD (tools/sim/sd)
# through the catalogue and run by the real Lua engine.
set -e
cd "$(dirname "$0")/../.."
OUT=tools/sim/out
OBJ=tools/sim/build
# a fresh fake microSD every time, so the scenes do not depend on the last run
python3 -c 'import shutil; shutil.rmtree("tools/sim/sd", ignore_errors=True)'
mkdir -p "$OUT" "$OBJ" tools/sim/sd/tessera/apps
python3 tools/pack_apps.py apps tools/sim/pkg
# Lua, once (third-party code: its warnings are not ours)
if [ ! -f "$OBJ/liblua.a" ] || [ -n "$(find components/lua/src -newer "$OBJ/liblua.a" 2>/dev/null)" ]; then
    for f in components/lua/src/*.c; do
        ${CC:-cc} -std=gnu11 -O2 -w -DLUAI_MAXCCALLS=64 -c "$f" -o "$OBJ/$(basename "$f" .c).o"
    done
    ar rcs "$OBJ/liblua.a" "$OBJ"/l*.o
fi
${CC:-cc} -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -Wno-format-truncation -O1 -g \
    -DSD_ROOT='"tools/sim/sd"' -DLUAI_MAXCCALLS=64 -Imain -Imain/apps -Itools/sim -Icomponents/lua/src \
    tools/sim/sim_main.c tools/sim/stubs.c main/core.c main/gfx.c main/ui.c main/i18n.c \
    main/appfs.c main/lapp.c main/launcher.c main/apps/*.c main/fonts/assets.c "$OBJ/liblua.a" -lm -o tools/sim/sim
./tools/sim/sim "$OUT"
python3 - "$OUT" <<'PY'
import glob, os, sys
from PIL import Image
out = sys.argv[1]
shots = []
for f in sorted(glob.glob(os.path.join(out, "*.ppm"))):
    im = Image.open(f).convert("RGB")
    im.resize((im.width * 2, im.height * 2), Image.NEAREST).save(f[:-4] + ".png")
    os.remove(f)
    shots.append(im)
cols = 4
rows = (len(shots) + cols - 1) // cols
sheet = Image.new("RGB", (cols * 248, rows * 143), (60, 60, 60))
for i, im in enumerate(shots):
    sheet.paste(im, ((i % cols) * 248 + 4, (i // cols) * 143 + 4))
sheet.save(os.path.join(out, "contact.png"))
print(f"{len(shots)} screens in {out}")
PY
