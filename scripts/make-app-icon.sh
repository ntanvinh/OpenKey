#!/bin/bash
# Make the app icon the way macOS expects it (Apple macOS App Icon Grid):
# an 824 × 824 px continuous-corner "squircle" centred on a 1024 × 1024 transparent canvas
# (100 px / 9.8% margin on every side) with a subtle drop shadow behind it.
# Without the 100 px inset, macOS flags the icon as non-standard and frames or trims it awkwardly.
#
#   scripts/make-app-icon.sh [source.png]     default source: Resources/AppIconSource/OpenKey-1024-source.png (square, 1024 px)
#
# Writes the one file the app uses: Assets.xcassets/AppIcon.appiconset/AppIcon.png (1024 px). Xcode makes the other sizes at build time.
# Needs ImageMagick (brew install imagemagick) and python3.
set -euo pipefail

MODERN="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/Sources/OpenKey/macOS/ModernKey"
SOURCE="${1:-$MODERN/Resources/AppIconSource/OpenKey-1024-source.png}"
ICONSET="$MODERN/Assets.xcassets/AppIcon.appiconset"
MASTER="$ICONSET/AppIcon.png"
command -v magick >/dev/null || { echo "error: ImageMagick (magick) not found" >&2; exit 1; }
[ -f "$SOURCE" ] || { echo "error: $SOURCE not found" >&2; exit 1; }
[ -d "$ICONSET" ] || { echo "error: $ICONSET not found" >&2; exit 1; }

WORK="$(mktemp -d)"; trap 'rm -rf "$WORK"' EXIT
SHAPE=824      # Apple's macOS icon grid: 824 px body centred on the 1024 px canvas
OFFSET=100     # 100 px (9.8%) transparent margin on all four sides

# Mask: a superellipse |x/a|^5 + |y/a|^5 = 1 matches Apple's continuous-corner rounded square
python3 -I - "$SHAPE" "$OFFSET" > "$WORK/points.txt" <<'EOF'
import math, sys
size, off = int(sys.argv[1]), int(sys.argv[2])
n, half, c = 5.0, size / 2.0, off + size / 2.0
pts = []
steps = 720
for i in range(steps):
    t = 2 * math.pi * i / steps
    cs, sn = math.cos(t), math.sin(t)
    x = math.copysign(abs(cs) ** (2 / n), cs) * half + c
    y = math.copysign(abs(sn) ** (2 / n), sn) * half + c
    pts.append(f"{x:.2f},{y:.2f}")
print(" ".join(pts))
EOF
magick -size 1024x1024 xc:black -fill white -draw "polygon $(cat "$WORK/points.txt")" -blur 0x0.6 "$WORK/mask.png"

# Body: the artwork scaled to 824x824, centred on 1024x1024, and clipped to the squircle
magick "$SOURCE" -resize ${SHAPE}x${SHAPE}! -background none -gravity center -extent 1024x1024 "$WORK/art.png"
magick "$WORK/art.png" "$WORK/mask.png" -alpha off -compose CopyOpacity -composite "$WORK/body.png"

# Soft macOS drop shadow (black at 30% opacity, shifted +10 px down, ~12 px blur) behind the body
magick "$WORK/body.png" -background black -shadow 30x12+0+10 -background none -gravity center -extent 1024x1024 -colorspace sRGB -type TrueColorAlpha "$WORK/shadow.png"
magick "$WORK/shadow.png" "$WORK/body.png" -colorspace sRGB -compose Over -composite \
    -colorspace sRGB -define png:color-type=6 "$MASTER"

echo "icon written: $MASTER"
