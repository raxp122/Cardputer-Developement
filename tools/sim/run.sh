#!/bin/sh
# Simulator: builds the interface code for the PC with fake hardware and writes every scene
# of sim_main.c as a PNG in tools/sim/out/ (plus contact.png with all of them). Needs Pillow.
set -e
cd "$(dirname "$0")/../.."
OUT=tools/sim/out
SD=tools/sim/sd/tessera/apps
mkdir -p "$OUT" "$SD/snake" "$SD/notes" "$SD/weather"
# a few fake apps on the fake microSD
echo '{"name": "Snake", "description": "Il classico serpente"}' > "$SD/snake/app.json"
echo '{"name": "Note", "description": "Appunti veloci sulla microSD"}' > "$SD/notes/app.json"
echo '{"name": "Meteo", "description": "Oggi e domani"}' > "$SD/weather/app.json"
${CC:-cc} -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -Wno-format-truncation -O1 -g \
    -DSD_ROOT='"tools/sim/sd"' -Imain -Imain/apps -Itools/sim \
    tools/sim/sim_main.c tools/sim/stubs.c main/core.c main/gfx.c main/ui.c main/i18n.c \
    main/apps/*.c main/fonts/assets.c -lm -o tools/sim/sim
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
