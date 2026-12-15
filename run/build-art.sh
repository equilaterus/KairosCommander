#!/bin/sh
# Rebuilds the Kairos Commander space-art atlases from the accepted raw
# image-generation outputs. Requires ImageMagick 7 (the `magick` command).
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SPACE_DIR="$ROOT_DIR/assets/space"
RAW_DIR="$SPACE_DIR/raw"
PREVIEW_DIR="$SPACE_DIR/preview"
TMP_DIR=$(mktemp -d "${TMPDIR:-/tmp}/kairos-art.XXXXXX")
trap 'rm -rf "$TMP_DIR"' EXIT HUP INT TERM

command -v magick >/dev/null 2>&1 || {
    echo "ImageMagick 7 (magick) is required." >&2
    exit 1
}

mkdir -p "$PREVIEW_DIR"

for source in space earth ships thrust cockpit buttons lights cursor; do
    [ -f "$RAW_DIR/$source.png" ] || {
        echo "Missing raw source: $RAW_DIR/$source.png" >&2
        exit 1
    }
    [ -f "$RAW_DIR/$source.prompt.txt" ] || {
        echo "Missing generation prompt: $RAW_DIR/$source.prompt.txt" >&2
        exit 1
    }
done

# Normalize the two full-frame illustrations at the logical resolution. Point
# sampling preserves the source's deliberately hard painted pixel clusters.
magick "$RAW_DIR/space.png" -filter point -resize 640x480\! \
    "$TMP_DIR/space-pre.png"
magick "$RAW_DIR/cockpit.png" -filter point -resize 640x480\! \
    "$TMP_DIR/cockpit-color.png"

# The generated cockpit reserves the windshield in chroma green. Generate
# binary alpha from color dominance instead of a fuzzy edge, retaining the
# frame and both structural struts as fully opaque pixels.
magick "$TMP_DIR/cockpit-color.png" -alpha set -channel A \
    -fx 'g > 0.40 && g > r*1.35 && g > b*1.35 ? 0 : 1' \
    +channel -channel A -threshold 50% +channel \
    "$TMP_DIR/cockpit-pre.png"

# Flatten only the usable screen interiors and socket recesses. These exact
# colors are added to the shared palette after palette generation so the
# layout scanner can measure the finished pixels without accidental matches.
SCREEN_COLOR='#031719'
SOCKET_COLOR='#120b17'
LAMP_COLOR='#17120b'
magick "$TMP_DIR/cockpit-pre.png" \
    -fill "$SCREEN_COLOR" \
    -draw 'rectangle 189,197 449,369' \
    -draw 'rectangle 18,272 146,369' \
    -draw 'rectangle 492,272 620,369' \
    -fill "$SOCKET_COLOR" \
    -draw 'rectangle 81,437 128,458' \
    -draw 'rectangle 142,437 189,458' \
    -draw 'rectangle 204,437 251,458' \
    -draw 'rectangle 265,437 312,458' \
    -draw 'rectangle 327,437 374,458' \
    -draw 'rectangle 389,437 436,458' \
    -draw 'rectangle 451,437 498,458' \
    -draw 'rectangle 511,437 558,458' \
    -fill "$LAMP_COLOR" \
    -draw 'rectangle 221,401 232,412' \
    -draw 'rectangle 258,401 269,412' \
    -draw 'rectangle 297,401 308,412' \
    -draw 'rectangle 331,401 342,412' \
    -draw 'rectangle 369,401 380,412' \
    -draw 'rectangle 405,401 416,412' \
    "$TMP_DIR/cockpit-pre-marked.png"

# Earth: remove the generated magenta field, normalize the largest painting,
# then derive the three reductions with point sampling. Each scale receives
# four pixels of atmosphere allowance on either side and shares the 328-pixel
# atlas height.
magick "$RAW_DIR/earth.png" -alpha on -fuzz 25% -transparent '#ff00ff' \
    -trim +repage -filter point -resize 320x320\! \
    -channel A -threshold 50% +channel "$TMP_DIR/earth-320.png"

earth_x=0
for diameter in 48 96 192 320; do
    cell_width=$((diameter + 8))
    earth_y=$(((328 - diameter) / 2))
    magick "$TMP_DIR/earth-320.png" -filter point \
        -resize "${diameter}x${diameter}!" \
        -channel A -threshold 50% +channel "$TMP_DIR/earth-$diameter.png"
    magick -size "${cell_width}x328" xc:none \
        "$TMP_DIR/earth-$diameter.png" -geometry "+4+$earth_y" \
        -compose over -composite "$TMP_DIR/earth-cell-$diameter.png"
    if [ "$earth_x" -eq 0 ]; then
        cp "$TMP_DIR/earth-cell-$diameter.png" "$TMP_DIR/earth-atlas-pre.png"
    else
        magick "$TMP_DIR/earth-atlas-pre.png" \
            "$TMP_DIR/earth-cell-$diameter.png" +append \
            "$TMP_DIR/earth-atlas-next.png"
        mv "$TMP_DIR/earth-atlas-next.png" "$TMP_DIR/earth-atlas-pre.png"
    fi
    earth_x=$((earth_x + cell_width))
done

# Ships: split the accepted 8x3 sheet by proportional integer boundaries so
# a generator width that is not evenly divisible by eight remains lossless.
# Each cell is chroma-keyed and reduced independently, then nudged toward its
# facing direction to leave room at the rear for the matching flame cell.
ship_source_width=$(magick identify -format '%w' "$RAW_DIR/ships.png")
ship_source_height=$(magick identify -format '%h' "$RAW_DIR/ships.png")
ship_dx='4 3 0 -3 -4 -3 0 3'
ship_dy='0 -3 -4 -3 0 3 4 3'
row=0
while [ "$row" -lt 3 ]; do
    col=0
    row_file=''
    for dx in $ship_dx; do
        dy=$(printf '%s\n' $ship_dy | sed -n "$((col + 1))p")
        sx=$((col * ship_source_width / 8))
        sx_next=$(((col + 1) * ship_source_width / 8))
        sy=$((row * ship_source_height / 3))
        sy_next=$(((row + 1) * ship_source_height / 3))
        sw=$((sx_next - sx))
        sh=$((sy_next - sy))
        magick "$RAW_DIR/ships.png" -crop "${sw}x${sh}+$sx+$sy" +repage \
            -alpha on -fuzz 25% -transparent '#ff00ff' -trim +repage \
            -filter point -resize 36x36\> -channel A -threshold 50% +channel \
            "$TMP_DIR/ship-sprite.png"
        magick -size 48x48 xc:none "$TMP_DIR/ship-sprite.png" \
            -gravity center -geometry "+$dx+$dy" -compose over -composite \
            "$TMP_DIR/ship-$row-$col.png"
        if [ -z "$row_file" ]; then
            cp "$TMP_DIR/ship-$row-$col.png" "$TMP_DIR/ship-row-$row.png"
            row_file="$TMP_DIR/ship-row-$row.png"
        else
            magick "$row_file" "$TMP_DIR/ship-$row-$col.png" +append \
                "$TMP_DIR/ship-row-next.png"
            mv "$TMP_DIR/ship-row-next.png" "$row_file"
        fi
        col=$((col + 1))
    done
    row=$((row + 1))
done
magick "$TMP_DIR/ship-row-0.png" "$TMP_DIR/ship-row-1.png" \
    "$TMP_DIR/ship-row-2.png" -append "$TMP_DIR/ships-pre.png"

# Thrust: the raw generation supplies four authored flame frames. The pipeline
# scales them for each hull and rotates the complete 48x48 registration cell,
# preserving the nozzle contact point for all eight orientations.
angles='0 -45 -90 -135 180 135 90 45'
hull=0
while [ "$hull" -lt 3 ]; do
    frame=0
    while [ "$frame" -lt 4 ]; do
        case "$frame" in
            0) flame_w=$((6 + hull)); flame_h=$((4 + hull));;
            1) flame_w=$((9 + hull)); flame_h=$((5 + hull));;
            2) flame_w=$((12 + hull)); flame_h=$((7 + hull));;
            3) flame_w=$((10 + hull)); flame_h=$((6 + hull));;
        esac
        fx=$((frame * 543))
        magick "$RAW_DIR/thrust.png" -crop "543x724+$fx+0" +repage \
            -alpha on -fuzz 25% -transparent '#ff00ff' -trim +repage \
            -filter point -resize "${flame_w}x${flame_h}!" \
            -channel A -threshold 50% +channel "$TMP_DIR/flame.png"
        flame_x=$((12 - flame_w))
        flame_y=$(((48 - flame_h) / 2))
        magick -size 48x48 xc:none "$TMP_DIR/flame.png" \
            -geometry "+$flame_x+$flame_y" -compose over -composite \
            "$TMP_DIR/flame-base.png"
        col=0
        thrust_row=''
        for angle in $angles; do
            magick "$TMP_DIR/flame-base.png" -background none -rotate "$angle" \
                -gravity center -crop 48x48+0+0 +repage \
                -channel A -threshold 50% +channel \
                "$TMP_DIR/thrust-$hull-$frame-$col.png"
            if [ -z "$thrust_row" ]; then
                cp "$TMP_DIR/thrust-$hull-$frame-$col.png" \
                    "$TMP_DIR/thrust-row-$hull-$frame.png"
                thrust_row="$TMP_DIR/thrust-row-$hull-$frame.png"
            else
                magick "$thrust_row" "$TMP_DIR/thrust-$hull-$frame-$col.png" \
                    +append "$TMP_DIR/thrust-row-next.png"
                mv "$TMP_DIR/thrust-row-next.png" "$thrust_row"
            fi
            col=$((col + 1))
        done
        frame=$((frame + 1))
    done
    hull=$((hull + 1))
done
magick \
    "$TMP_DIR/thrust-row-0-0.png" "$TMP_DIR/thrust-row-0-1.png" \
    "$TMP_DIR/thrust-row-0-2.png" "$TMP_DIR/thrust-row-0-3.png" \
    "$TMP_DIR/thrust-row-1-0.png" "$TMP_DIR/thrust-row-1-1.png" \
    "$TMP_DIR/thrust-row-1-2.png" "$TMP_DIR/thrust-row-1-3.png" \
    "$TMP_DIR/thrust-row-2-0.png" "$TMP_DIR/thrust-row-2-1.png" \
    "$TMP_DIR/thrust-row-2-2.png" "$TMP_DIR/thrust-row-2-3.png" \
    -append "$TMP_DIR/thrust-pre.png"

# Buttons: split the generated 4x3 source and fit each cap into its exact
# 64x28 runtime cell while retaining transparent padding.
row=0
while [ "$row" -lt 3 ]; do
    col=0
    while [ "$col" -lt 4 ]; do
        bx=$((col * 362))
        by=$((row * 362))
        magick "$RAW_DIR/buttons.png" -crop "362x362+$bx+$by" +repage \
            -alpha on -fuzz 25% -transparent '#ff00ff' -trim +repage \
            -filter point -resize 54x22\! \
            -channel A -threshold 50% +channel "$TMP_DIR/button-cap.png"
        magick -size 64x28 xc:none "$TMP_DIR/button-cap.png" \
            -gravity center -compose over -composite \
            "$TMP_DIR/button-$row-$col.png"
        col=$((col + 1))
    done
    magick "$TMP_DIR/button-$row-0.png" "$TMP_DIR/button-$row-1.png" \
        "$TMP_DIR/button-$row-2.png" "$TMP_DIR/button-$row-3.png" \
        +append "$TMP_DIR/button-row-$row.png"
    row=$((row + 1))
done
magick "$TMP_DIR/button-row-0.png" "$TMP_DIR/button-row-1.png" \
    "$TMP_DIR/button-row-2.png" -append "$TMP_DIR/buttons-pre.png"

# Lamps: the source width is not evenly divisible by five, so use measured
# integer boundaries and normalize each authored lamp into one 12x12 cell.
lamp_bounds='0:434 434:435 869:434 1303:435 1738:434'
lamp=0
for bound in $lamp_bounds; do
    lx=${bound%%:*}
    lw=${bound##*:}
    magick "$RAW_DIR/lights.png" -crop "${lw}x724+$lx+0" +repage \
        -alpha on -fuzz 25% -transparent '#ff00ff' -trim +repage \
        -filter point -resize 12x12\! \
        -channel A -threshold 50% +channel "$TMP_DIR/lamp-$lamp.png"
    lamp=$((lamp + 1))
done
magick "$TMP_DIR/lamp-0.png" "$TMP_DIR/lamp-1.png" \
    "$TMP_DIR/lamp-2.png" "$TMP_DIR/lamp-3.png" \
    "$TMP_DIR/lamp-4.png" +append "$TMP_DIR/lights-pre.png"

# Cursor: trimming puts the arrow tip at (0,0), which is also the runtime
# hotspot. The authored shape is normalized to the required 16-pixel cell.
magick "$RAW_DIR/cursor.png" -alpha on -fuzz 25% \
    -transparent '#ff00ff' -trim +repage -filter point -resize 16x16\! \
    -channel A -threshold 50% +channel "$TMP_DIR/cursor-pre.png"

# Remove the last bright magenta edge samples that can survive generator
# antialiasing even after fuzzy keying. The accepted art uses no magenta, so
# these connected edge colors are key spill rather than authored pixels.
for keyed in earth-atlas ships thrust buttons lights cursor; do
    magick "$TMP_DIR/$keyed-pre.png" -alpha set -channel A \
        -fx 'a < 0.5 || (r > 0.35 && b > 0.35 && g < 0.20 && r > g*3 && b > g*3) ? 0 : 1' \
        +channel -channel A -threshold 50% +channel -background black \
        -alpha background "$TMP_DIR/$keyed-clean.png"
    mv "$TMP_DIR/$keyed-clean.png" "$TMP_DIR/$keyed-pre.png"
done

# Derive one shared palette from every prepared source. Reserve room for the
# three measurable cockpit colors plus black and white. Transparent pixels are
# normalized to black before quantization so they do not consume palette slots.
magick "$TMP_DIR/space-pre.png" "$TMP_DIR/cockpit-pre-marked.png" \
    "$TMP_DIR/earth-atlas-pre.png" "$TMP_DIR/ships-pre.png" \
    "$TMP_DIR/thrust-pre.png" "$TMP_DIR/buttons-pre.png" \
    "$TMP_DIR/lights-pre.png" "$TMP_DIR/cursor-pre.png" \
    -background '#05070c' -alpha remove -thumbnail '160x120>' \
    -append -colors 244 \
    -unique-colors "$TMP_DIR/remap-palette.png"
magick "$TMP_DIR/remap-palette.png" \
    "xc:$SCREEN_COLOR" "xc:$SOCKET_COLOR" "xc:$LAMP_COLOR" \
    xc:black xc:white +append -unique-colors "$SPACE_DIR/palette.png"

quantize_opaque()
{
    magick "$1" -alpha off -dither FloydSteinberg \
        -remap "$TMP_DIR/remap-palette.png" -strip "$2"
}

quantize_rgba()
{
    input=$1
    output=$2
    tag=$(basename "$output" .png)
    magick "$input" -alpha extract -threshold 50% "$TMP_DIR/$tag-alpha.png"
    magick "$input" -background black -alpha remove -dither FloydSteinberg \
        -remap "$TMP_DIR/remap-palette.png" "$TMP_DIR/$tag-rgb.png"
    magick "$TMP_DIR/$tag-rgb.png" "$TMP_DIR/$tag-alpha.png" \
        -compose CopyOpacity -composite -background black -alpha background \
        -strip "$output"
}

quantize_opaque "$TMP_DIR/space-pre.png" "$SPACE_DIR/space.png"
quantize_rgba "$TMP_DIR/earth-atlas-pre.png" "$SPACE_DIR/earth.png"
quantize_rgba "$TMP_DIR/ships-pre.png" "$SPACE_DIR/ships.png"
quantize_rgba "$TMP_DIR/thrust-pre.png" "$SPACE_DIR/thrust.png"
quantize_rgba "$TMP_DIR/cockpit-pre-marked.png" "$TMP_DIR/cockpit-remapped.png"
quantize_rgba "$TMP_DIR/buttons-pre.png" "$SPACE_DIR/buttons.png"
quantize_rgba "$TMP_DIR/lights-pre.png" "$SPACE_DIR/lights.png"
quantize_rgba "$TMP_DIR/cursor-pre.png" "$SPACE_DIR/cursor.png"

# Restore the exact measurable regions after remapping. All three colors are
# members of palette.png, so the finished cockpit still uses the shared set.
magick "$TMP_DIR/cockpit-remapped.png" \
    -fill "$SCREEN_COLOR" \
    -draw 'rectangle 189,197 449,369' \
    -draw 'rectangle 18,272 146,369' \
    -draw 'rectangle 492,272 620,369' \
    -fill "$SOCKET_COLOR" \
    -draw 'rectangle 81,437 128,458' \
    -draw 'rectangle 142,437 189,458' \
    -draw 'rectangle 204,437 251,458' \
    -draw 'rectangle 265,437 312,458' \
    -draw 'rectangle 327,437 374,458' \
    -draw 'rectangle 389,437 436,458' \
    -draw 'rectangle 451,437 498,458' \
    -draw 'rectangle 511,437 558,458' \
    -fill "$LAMP_COLOR" \
    -draw 'rectangle 221,401 232,412' \
    -draw 'rectangle 258,401 269,412' \
    -draw 'rectangle 297,401 308,412' \
    -draw 'rectangle 331,401 342,412' \
    -draw 'rectangle 369,401 380,412' \
    -draw 'rectangle 405,401 416,412' \
    -strip "$SPACE_DIR/cockpit.png"

# Windshield and monitor overlays are strictly derived from the coherent
# cockpit painting. The monitor interiors are cleared to reveal live content.
magick "$SPACE_DIR/cockpit.png" -alpha extract -negate -threshold 50% \
    -type bilevel -strip "$SPACE_DIR/windshield.png"
magick "$SPACE_DIR/cockpit.png" -crop 310x202+165+184 +repage \
    "$TMP_DIR/monitor-main-rgb.png"
magick -size 310x202 xc:white -fill black \
    -draw 'rectangle 24,13 284,185' "$TMP_DIR/monitor-main-alpha.png"
magick "$TMP_DIR/monitor-main-rgb.png" "$TMP_DIR/monitor-main-alpha.png" \
    -alpha off -compose CopyOpacity -composite -channel A -threshold 50% \
    +channel -strip "$SPACE_DIR/monitor_main.png"
magick "$SPACE_DIR/cockpit.png" -crop 158x121+3+260 +repage \
    "$TMP_DIR/monitor-small-rgb.png"
magick -size 158x121 xc:white -fill black \
    -draw 'rectangle 15,12 143,109' "$TMP_DIR/monitor-small-alpha.png"
magick "$TMP_DIR/monitor-small-rgb.png" "$TMP_DIR/monitor-small-alpha.png" \
    -alpha off -compose CopyOpacity -composite -channel A -threshold 50% \
    +channel -strip "$SPACE_DIR/monitor_small.png"

cat > "$SPACE_DIR/earth.ini" <<'EOF'
[earth48]
rect = 0 0 56 328
diameter = 48

[earth96]
rect = 56 0 104 328
diameter = 96

[earth192]
rect = 160 0 200 328
diameter = 192

[earth320]
rect = 360 0 328 328
diameter = 320
EOF

# Measure exact-color regions and the transparent windshield on the finished
# cockpit, then emit cockpit.ini. ImageMagick supplies raw RGBA bytes; the
# scanner itself uses only Python's standard library.
python3 - "$SPACE_DIR/cockpit.png" "$SPACE_DIR/cockpit.ini" \
    "$SCREEN_COLOR" "$SOCKET_COLOR" "$LAMP_COLOR" <<'PY'
import subprocess
import sys

image_path, ini_path, screen_hex, socket_hex, lamp_hex = sys.argv[1:]
width, height = 640, 480
rgba = subprocess.check_output([
    "magick", image_path, "-depth", "8", "RGBA:-"
])
if len(rgba) != width * height * 4:
    raise SystemExit("unexpected cockpit byte count")

def rgb(hex_color):
    return tuple(bytes.fromhex(hex_color.lstrip("#")))

def components(target, alpha=None):
    wanted = set()
    for y in range(height):
        for x in range(width):
            off = (y * width + x) * 4
            pixel = tuple(rgba[off:off + 4])
            if ((target is None or pixel[:3] == target) and
                    (alpha is None or pixel[3] == alpha)):
                wanted.add((x, y))
    found = []
    while wanted:
        seed = wanted.pop()
        stack = [seed]
        xs = [seed[0]]
        ys = [seed[1]]
        while stack:
            x, y = stack.pop()
            for neighbor in ((x - 1, y), (x + 1, y),
                             (x, y - 1), (x, y + 1)):
                if neighbor in wanted:
                    wanted.remove(neighbor)
                    stack.append(neighbor)
                    xs.append(neighbor[0])
                    ys.append(neighbor[1])
        found.append((min(xs), min(ys), max(xs) - min(xs) + 1,
                      max(ys) - min(ys) + 1, len(xs)))
    return found

glass = [c for c in components(None, 0) if c[4] > 100]
if not glass:
    raise SystemExit("windshield transparency not found")
gx0 = min(c[0] for c in glass)
gy0 = min(c[1] for c in glass)
gx1 = max(c[0] + c[2] for c in glass)
gy1 = max(c[1] + c[3] for c in glass)

screens = sorted((c for c in components(rgb(screen_hex), 255)
                  if c[4] > 1000), key=lambda c: c[0])
sockets = sorted((c for c in components(rgb(socket_hex), 255)
                  if c[2:] == (48, 22, 1056)), key=lambda c: c[0])
lamps = sorted((c for c in components(rgb(lamp_hex), 255)
                if c[2:] == (12, 12, 144)), key=lambda c: c[0])
if len(screens) != 3 or len(sockets) != 8 or len(lamps) != 6:
    raise SystemExit(
        f"layout detection failed: {len(screens)} screens, "
        f"{len(sockets)} buttons, {len(lamps)} lights")
main = max(screens, key=lambda c: c[4])
small = sorted((c for c in screens if c != main), key=lambda c: c[0])

with open(ini_path, "w", encoding="ascii") as out:
    out.write("[windshield]\n")
    out.write(f"rect = {gx0} {gy0} {gx1-gx0} {gy1-gy0}\n\n")
    out.write("[main_screen]\n")
    out.write(f"rect = {main[0]} {main[1]} {main[2]} {main[3]}\n\n")
    for number, rect in enumerate(small, 1):
        out.write(f"[screen{number}]\n")
        out.write(f"rect = {rect[0]} {rect[1]} {rect[2]} {rect[3]}\n\n")
    out.write("[buttons]\n")
    out.write("; the 8 sockets, left to right, top-left corner of the 64x28 cap\n")
    for number, rect in enumerate(sockets, 1):
        out.write(f"b{number} = {rect[0]+(rect[2]-64)//2} "
                  f"{rect[1]+(rect[3]-28)//2}\n")
    out.write("\n[lights]\n")
    for number, rect in enumerate(lamps, 1):
        out.write(f"l{number} = {rect[0]} {rect[1]}\n")
    out.write("\n[monitor_main]\n")
    out.write("pos = 165 184\n\n")
    out.write("[monitor_small]\n")
    out.write("s1 = 3 260\n")
    out.write("s2 = 477 260\n")
PY

# Native and 3x nearest-neighbor previews for every runtime asset.
ASSETS='space earth ships thrust cockpit windshield monitor_main monitor_small buttons lights cursor'
for asset in $ASSETS; do
    cp "$SPACE_DIR/$asset.png" "$PREVIEW_DIR/$asset.png"
    magick "$SPACE_DIR/$asset.png" -filter point -resize 300% \
        "$PREVIEW_DIR/$asset-3x.png"
done

# Cockpit composite: space and the 192-pixel Earth are visible only through
# the generated windshield; one orbital ship reinforces sprite scale.
magick "$SPACE_DIR/earth.png" -crop 200x200+160+64 +repage \
    "$TMP_DIR/earth-192-cell.png"
magick "$SPACE_DIR/ships.png" -crop 48x48+0+0 +repage \
    "$TMP_DIR/scout-right.png"
magick "$SPACE_DIR/space.png" "$TMP_DIR/earth-192-cell.png" \
    -geometry +380+4 -compose over -composite \
    "$TMP_DIR/scout-right.png" -geometry +74+82 -compose over -composite \
    "$SPACE_DIR/cockpit.png" -geometry +0+0 -compose over -composite \
    -filter point -resize 200% "$PREVIEW_DIR/cockpit-composite-2x.png"

# Orbital composite: the largest Earth cell plus three matching ship/flame
# pairs sampled from the authored atlases.
magick "$SPACE_DIR/earth.png" -crop 328x328+360+0 +repage \
    "$TMP_DIR/earth-320-cell.png"
magick "$SPACE_DIR/ships.png" -crop 48x48+0+0 +repage "$TMP_DIR/s0.png"
magick "$SPACE_DIR/thrust.png" -crop 48x48+0+96 +repage "$TMP_DIR/t0.png"
magick "$SPACE_DIR/ships.png" -crop 48x48+144+48 +repage "$TMP_DIR/s1.png"
magick "$SPACE_DIR/thrust.png" -crop 48x48+144+288 +repage "$TMP_DIR/t1.png"
magick "$SPACE_DIR/ships.png" -crop 48x48+288+96 +repage "$TMP_DIR/s2.png"
magick "$SPACE_DIR/thrust.png" -crop 48x48+288+528 +repage "$TMP_DIR/t2.png"
magick "$SPACE_DIR/space.png" "$TMP_DIR/earth-320-cell.png" \
    -geometry +156+76 -compose over -composite \
    "$TMP_DIR/t0.png" -geometry +88+92 -compose over -composite \
    "$TMP_DIR/s0.png" -geometry +88+92 -compose over -composite \
    "$TMP_DIR/t1.png" -geometry +515+116 -compose over -composite \
    "$TMP_DIR/s1.png" -geometry +515+116 -compose over -composite \
    "$TMP_DIR/t2.png" -geometry +104+364 -compose over -composite \
    "$TMP_DIR/s2.png" -geometry +104+364 -compose over -composite \
    -filter point -resize 200% "$PREVIEW_DIR/orbital-composite-2x.png"

# Structural validation: exact sizes, shared-palette cardinality, binary alpha,
# atlas metadata, and every emitted cockpit rectangle/point inside 640x480.
check_size()
{
    file=$1
    expected=$2
    actual=$(magick identify -format '%wx%h' "$file")
    [ "$actual" = "$expected" ] || {
        echo "Wrong size for $file: $actual (expected $expected)" >&2
        exit 1
    }
}

check_size "$SPACE_DIR/space.png" 640x480
check_size "$SPACE_DIR/earth.png" 688x328
check_size "$SPACE_DIR/ships.png" 384x144
check_size "$SPACE_DIR/thrust.png" 384x576
check_size "$SPACE_DIR/cockpit.png" 640x480
check_size "$SPACE_DIR/windshield.png" 640x480
check_size "$SPACE_DIR/monitor_main.png" 310x202
check_size "$SPACE_DIR/monitor_small.png" 158x121
check_size "$SPACE_DIR/buttons.png" 256x84
check_size "$SPACE_DIR/lights.png" 60x12
check_size "$SPACE_DIR/cursor.png" 16x16

for asset in $ASSETS; do
    colors=$(magick identify -format '%k' "$SPACE_DIR/$asset.png")
    [ "$colors" -le 256 ] || {
        echo "$asset.png has $colors colors (maximum is 256)" >&2
        exit 1
    }
done

palette_colors=$(magick identify -format '%k' "$SPACE_DIR/palette.png")
[ "$palette_colors" -le 256 ] || {
    echo "palette.png has $palette_colors colors" >&2
    exit 1
}

python3 - "$SPACE_DIR/cockpit.ini" "$SPACE_DIR/earth.ini" \
    "$SPACE_DIR/palette.png" "$SPACE_DIR" $ASSETS <<'PY'
import configparser
import subprocess
import sys

cockpit = configparser.ConfigParser(inline_comment_prefixes=(";",))
cockpit.read(sys.argv[1])
for section in ("windshield", "main_screen", "screen1", "screen2"):
    x, y, w, h = map(int, cockpit[section]["rect"].split())
    if min(x, y, w, h) < 0 or w == 0 or h == 0 or x+w > 640 or y+h > 480:
        raise SystemExit(f"out-of-bounds rectangle in [{section}]")
for key, value in cockpit["buttons"].items():
    x, y = map(int, value.split())
    if x < 0 or y < 0 or x+64 > 640 or y+28 > 480:
        raise SystemExit(f"out-of-bounds button {key}")
for key, value in cockpit["lights"].items():
    x, y = map(int, value.split())
    if x < 0 or y < 0 or x+12 > 640 or y+12 > 480:
        raise SystemExit(f"out-of-bounds light {key}")
monitor_sizes = {"monitor_main": (310, 202), "monitor_small": (158, 121)}
for section, size in monitor_sizes.items():
    for key, value in cockpit[section].items():
        x, y = map(int, value.split())
        if x < 0 or y < 0 or x+size[0] > 640 or y+size[1] > 480:
            raise SystemExit(f"out-of-bounds monitor {section}.{key}")

earth = configparser.ConfigParser()
earth.read(sys.argv[2])
for section in earth.sections():
    x, y, w, h = map(int, earth[section]["rect"].split())
    diameter = int(earth[section]["diameter"])
    if w != diameter+8 or x < 0 or y < 0 or x+w > 688 or y+h > 328:
        raise SystemExit(f"invalid Earth cell [{section}]")

def pixels(path, map_name):
    return subprocess.check_output([
        "magick", path, "-depth", "8", f"{map_name}:-"
    ])

palette_path, asset_dir, *asset_names = sys.argv[3:]
palette_rgb = pixels(palette_path, "RGB")
palette = {tuple(palette_rgb[i:i+3])
           for i in range(0, len(palette_rgb), 3)}
for name in asset_names:
    path = f"{asset_dir}/{name}.png"
    rgb = pixels(path, "RGB")
    colors = {tuple(rgb[i:i+3]) for i in range(0, len(rgb), 3)}
    extra = colors - palette
    if extra:
        raise SystemExit(f"{name}.png uses {len(extra)} colors outside palette.png")
    rgba = pixels(path, "RGBA")
    alpha = set(rgba[3::4])
    if not alpha <= {0, 255}:
        raise SystemExit(f"{name}.png has non-binary alpha values")
PY

echo "Space art rebuilt and validated in $SPACE_DIR"
