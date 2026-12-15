# Art for the Orbital and Cockpit views (brief for Codex)

Kairos Commander is a native IDE (C99, raylib) for working with Claude Code
agents. Its new interface looks like a 1993 MS-DOS space flight simulator: each
agent session is a spaceship around the Earth (Orbital view), and selecting one
shows the inside of its cockpit (Cockpit view), whose monitors show the agent's
tasks and conversation. The code that draws the views is written separately;
you only make the art and its pipeline.

Work only in `assets/space/`, `run/build-art.sh` and `docs/art.md`. Do not
touch `src/`, `tst/`, `lib/` or git (no commits).

## Use the image generation tool

You have an image generation tool: use it to create the original
illustrations. Generate each asset below separately. If the tool is not
available, stop and write that limitation in `docs/art.md`, and prepare the
pipeline only. Never replace an illustration with a procedural placeholder.

A first attempt was stopped: `run/build-art.sh` may hold a partial
pipeline from it; fix it or rewrite it. Generate every asset again in the
style below (the cockpit and the ships matter most).

Put every raw generation, unchanged, in `assets/space/raw/` (keep the ones you
use; delete rejected ones), with the prompt used next to it
(`<name>.prompt.txt`).

## Art direction

The style, above everything: **SVGA 256 colors, retro Amiga-era pixel art,
inspired by Origin Systems' Strike Commander (1993) and Wing Commander
(1990-1993)**: hand-painted Deluxe Paint-style pixel art, a limited
palette with visible color ramps, ordered/Amiga-style dithering on metal and
skies, chunky readable pixels at 320-640 px wide, strong rim light and
specular highlights on metal, warm cockpit lighting against cold space.
Cockpits seen from the pilot's seat with a thick canopy frame, a dashboard
of MFD screens and physical switches; ships as pre-rendered/painted 3/4
sprites like those games' fighters, with crisp silhouettes.

Inspired by, never copied: every ship, cockpit and object must be an
original design. Do not reproduce any ship, cockpit, character, logo or
interface of Strike Commander, Wing Commander or any other game.

Also: the existing Kairos Commander illustration
(`lib/imkairos/art/broky/ai/commander.png`: look at it), industrial panels,
analog instruments; dark gray metal, petrol blue (teal) and orange accents.

- Logical resolution 640x480, at most 256 colors for the main assets (one
  shared palette), hard pixel edges, no antialiasing against transparency, no
  bilinear blur, controlled dithering.
- Avoid: cartoon, chiptune/NES "8-bit" look, neon cyberpunk, modern web/flat
  UI, vector illustration, and modern illustrations merely pixelated by a
  filter. A modern high-resolution painting downscaled is NOT acceptable:
  the result must read as pixel art made for a 256-color SVGA screen.
- No text, letters, numbers, logos, code, progress bars or screen contents in
  any image. Screens are empty and dark; labels and data are drawn by the
  program.

## The assets (final files in `assets/space/`, PNG)

Sizes are in logical pixels (the program scales by whole factors with
nearest-neighbor). Transparent assets use binary alpha (0 or 255) only.

1. `space.png` 640x480, opaque: deep space, stars of a few sizes, a faint warm
   nebula. No planet, no ships.
2. `earth.png`: the Earth seen from orbit, lit from the upper left, thin blue
   atmosphere rim, clouds, night side dark. One atlas, one row, transparent
   outside the disc, four scales by diameter: 48, 96, 192, 320 (each cell as
   wide as its diameter plus 8 px of margin for the atmosphere glow, cells
   left to right, all the same height = tallest). Draw the 320 one and derive
   the others by careful pixel-art reduction (cleaned by hand/process, not
   blurry). Also write `earth.ini` with each cell's rectangle and diameter.
3. `ships.png`: three original ship hull designs (rows: a light scout, a
   medium freighter/courier, a heavier explorer), each in 8 orientations
   (columns: facing right, up-right, up, up-left, left, down-left, down,
   down-right; seen from above at about 3/4), 48x48 cells, transparent.
   Industrial, believable, the same light direction in every cell. Each ship
   has a visible engine nozzle at its rear.
4. `thrust.png`: engine flame for every ship cell, 4 animation frames: same
   cell grid as `ships.png` (48x48) with rows = hull x frame (hull 0 frames
   0-3, hull 1 frames 0-3, hull 2 frames 0-3) and the same 8 columns; each
   flame is positioned so that drawing the thrust cell under the ship cell at
   the same position puts the flame at that ship's nozzle. Warm orange/white,
   transparent background.
5. `cockpit.png` 640x480: the first-person cockpit, one coherent composition
   designed as a whole first, then cut into pieces. The windshield (upper part,
   with struts) is fully transparent so space and the Earth are drawn behind
   it. Below it the console: one main CRT monitor in the center (large: about
   300x210 px of screen interior), two or three smaller secondary screens
   (about 150x110 each) for instruments, a row of 8 empty physical button
   sockets for the controls, places for small indicator lights, and analog
   detail (gauges with no numbers, switches, vents, cables, rivets). The
   screens' interiors are flat, very dark (petrol-black) rectangles.
6. `windshield.png` 640x480: the windshield mask, white where glass is, black
   elsewhere (1-bit).
7. `monitor_main.png` and `monitor_small.png`: the bezels of the main and the
   secondary monitors cut out of the cockpit (transparent interior), to be
   drawn over the screen contents (glass edge, shadow on the screen).
8. `buttons.png`: physical push buttons with no label, 64x28 cells; columns:
   four colorways (gray, petrol blue, orange, red); rows: normal, hovered (a
   little lit), pressed (sunk, lit). They must sit in the cockpit's sockets.
9. `lights.png`: indicator lamps 12x12, cells left to right: off, green,
   amber, red, blue (lit ones with a small glow inside the cell).
10. `cursor.png`: a custom mouse pointer, 16x16, hotspot at (0, 0), in the
    same style (metal and orange), readable over dark and light.

## Layout file

Write `assets/space/cockpit.ini`, measured on the final `cockpit.png` (by a
script, not by eye), in logical pixels:

```ini
[windshield]
rect = x y w h          ; bounding box of the glass
[main_screen]
rect = x y w h          ; interior of the main CRT (what the program fills)
[screen1]
rect = x y w h
[screen2]
rect = x y w h
[screen3]               ; if there is a third one
rect = x y w h
[buttons]
; the 8 sockets, left to right, top-left corner of the 64x28 cap
b1 = x y
...
b8 = x y
[lights]
l1 = x y                ; places for 12x12 lamps, as many as the art has
...
[monitor_main]
pos = x y               ; where monitor_main.png goes
[monitor_small]
s1 = x y                ; where monitor_small.png goes over each small screen
...
```

## Pipeline: `run/build-art.sh` (POSIX sh + ImageMagick 7 `magick`)

Reproducible from `assets/space/raw/` to the final files: size
normalization, one shared 256-color palette (`assets/space/palette.png`),
palette reduction with controlled dithering, binary transparency, atlases,
and validation (sizes, color count <= 256 in each final asset, alpha only 0
or 255, the layout's rectangles inside the image). It writes previews to
`assets/space/preview/`: each asset at native resolution and at 3x with
nearest-neighbor, and a composite at 2x of the cockpit over space with the
Earth (192) behind the windshield and a ship, plus the orbital composite
(space, Earth 320 in the center, a few ships with flames).

No Python packages beyond the standard library; prefer `magick`.

## Review before you finish

Look at every preview yourself. Do not accept blurry, inconsistent results,
or ones that look like a modern illustration pixelated by a filter; generate
again or correct them. Then write `docs/art.md`: what each asset is, how to
rebuild them, the palette, the prompts' summary, and any limitation.
