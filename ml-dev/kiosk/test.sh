#!/usr/bin/env bash
# The kiosk develops as the camera does: on the simulator's card (sim/mkcard.sh), a roll's
# prints at each size, against devtest's with the camera's grain plates (FOS_PLATE=8,
# FOS_PLATE2=257, what the camera's build uses: fos_dev.c, plate_sizes), pixel for pixel;
# and a PNG and a TIFF of the same frame, which must hold the same pixels.
#   bash ml-dev/kiosk/test.sh [BUILD_DIR]      (needs python3 with numpy and Pillow)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SIM="$HERE/../filmos/sim"
B="${1:-$HERE/build-test}"
W="$(mktemp -d)"
trap 'rm -rf "$W"' EXIT

cmake -S "$HERE" -B "$B" -DKIOSK_GUI=OFF -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build "$B" -j > /dev/null
CLI="$B/mfilm-kiosk-cli"
make -s -C "$SIM" out/devtest out/FOSFILMS.BIN > /dev/null
CARD="$W/card" bash "$SIM/mkcard.sh" > /dev/null
mkdir -p "$W/card/ML/DATA" && cp "$SIM/out/FOSFILMS.BIN" "$W/card/ML/DATA/"

"$CLI" "$W/card"
ROLL=011 FILM=gold200 FRAME=IMG_0125
export FOS_FILMS="$W/card/ML/DATA/FOSFILMS.BIN" FOS_LUT_DIR="$W/card/ML/DARKROOM" FOS_PLATE=8 FOS_PLATE2=257
for s in small medium large; do
    "$CLI" "$W/card" "$W/k-$s" --size $s $ROLL | tail -1
    case $s in small) env=();; medium) env=(FOS_SIZE=1);; large) env=(FOS_SIZE=2);; esac
    env "${env[@]}" FOS_JPEG="$W/ref-$s.jpg" "$SIM/out/devtest" -f $FILM "$W/card/DCIM/100CANON/$FRAME.CR2" "$W/ref-$s.FOP" > /dev/null 2>&1
done
"$CLI" "$W/card" "$W/k-png" --size large --type png $ROLL | tail -1
"$CLI" "$W/card" "$W/k-tif" --size large --type tiff $ROLL | tail -1

python3 - "$W" "$FRAME" <<'EOF'
import sys, glob
import numpy as np
from PIL import Image
w, frame = sys.argv[1], sys.argv[2]
def one(pattern):
    found = glob.glob(pattern)
    assert len(found) == 1, f"{pattern}: {found}"
    return np.asarray(Image.open(found[0]).convert("RGB")).astype(int)
bad = 0
for s in ("small", "medium", "large"):
    a, b = one(f"{w}/ref-{s}.jpg"), one(f"{w}/k-{s}/Roll 011 - */{frame}.jpg")
    same = a.shape == b.shape and np.abs(a - b).max() == 0
    print(f"{s:6s} {b.shape[1]} x {b.shape[0]}: {'the camera darkroom' if same else 'NOT the camera darkroom'}")
    bad += not same
p, t = one(f"{w}/k-png/Roll 011 - */{frame}.png"), one(f"{w}/k-tif/Roll 011 - */{frame}.tif")
same = p.shape == t.shape and np.abs(p - t).max() == 0
print(f"png and tiff: {'the same pixels' if same else 'DIFFERENT'}")
bad += not same
sys.exit(1 if bad else 0)
EOF
