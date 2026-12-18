# Orbital and cockpit art

The art in `assets/space/` is an original, shared-palette set for the Orbital
and Cockpit views. It uses hard-edged, limited-color SVGA pixel painting:
charcoal and oxidized metal, petrol-blue shadows, warm orange light, compact
color ramps, and visible ordered dithering. The visual reference is early-1990s
Amiga and PC flight-simulator art, especially the material contrast and cockpit
lighting of that period, without reproducing any existing ship, cockpit, logo,
or interface.

The source illustrations were made with the built-in image-generation tool.
Every accepted generation is unchanged in `assets/space/raw/`; its complete
prompt is the adjacent `<name>.prompt.txt`. The ship sheet records both its
generation prompt and the accepted background-only correction. Rejected
generations are not kept in the project.

## Runtime assets

- `space.png` is the opaque 640x480 star field and faint rust-colored nebula.
- `earth.png` is the transparent one-row atlas for 48, 96, 192, and 320 pixel
  Earth diameters. `earth.ini` gives each full-height cell and diameter.
- `ships.png` is the 8x3 atlas of the scout, courier/freighter, and explorer.
  Columns run right, up-right, up, up-left, left, down-left, down, down-right.
- `thrust.png` has four animated flame rows per hull, with all eight matching
  orientations in each row.
- `cockpit.png` is the 640x480 cockpit overlay. The three windshield panes are
  transparent; the CRT interiors, eight button positions, and six lamp
  positions are empty for program-drawn content.
- `windshield.png` is the 1-bit glass mask derived from cockpit transparency.
- `monitor_main.png` and `monitor_small.png` are transparent-interior bezel
  overlays cut from the final cockpit.
- `buttons.png` is a 4x3 atlas: gray, petrol, orange, and red columns; normal,
  hovered, and pressed rows. Cells are 64x28.
- `lights.png` is a five-cell 12x12 strip: off, green, amber, red, and blue.
- `cursor.png` is a 16x16 pointer with hotspot `(0, 0)`; the IDE does not use it (the pointer stays ImKairos's own).
- `cockpit.ini` is measured from the final remapped cockpit by the build script;
  it records all screen rectangles, cap and lamp positions, and bezel origins.

## Rebuilding

Install ImageMagick 7 so that `magick` is on `PATH`, then run from the project
root:

```sh
sh run/build-art.sh
```

The POSIX shell pipeline:

1. verifies all eight raw PNGs and their prompt files;
2. normalizes the two full-frame paintings to 640x480 with point sampling;
3. removes the green windshield and magenta isolation fields, contracts any
   remaining bright key-color spill, and forces binary transparency;
4. derives all four Earth sizes from the authored 320-pixel painting, splits
   the 8x3 ship source, and builds the 48x48 ship atlas;
5. scales the four authored flames per hull and rotates complete registration
   cells into the eight ship orientations;
6. cuts and normalizes buttons, lamps, and the cursor;
7. derives one shared indexed palette, remaps every asset, and cuts the
   transparent monitor bezels from the final cockpit;
8. measures `cockpit.ini`, writes `earth.ini`, creates all previews, and runs
   structural validation.

The Earth reductions and sprite reductions use hard point sampling followed by
the shared indexed remap. This keeps silhouettes and pixel clusters crisp; no
bilinear filtering is used. The generated source art already uses deliberate
block clusters and indexed-style ramps rather than smooth painted gradients.

## Palette and validation

`palette.png` is the shared 249-color palette used by every runtime PNG. It is
derived from the accepted art with reserved exact colors for blank CRTs, button
recesses, lamp wells, black, and white. The current individual assets use from
2 to 230 colors.

The build fails if a final size is wrong, an asset exceeds 256 colors, a color
falls outside `palette.png`, alpha contains a value other than 0 or 255, an
atlas descriptor is inconsistent, or any measured cockpit rectangle or point
falls outside the 640x480 logical canvas. It also verifies monitor overlay
bounds. Preview output in `assets/space/preview/` contains every asset at native
size and 3x nearest-neighbor scale, plus 2x cockpit and orbital composites.

## Review and limitations

All native, 3x, and composite previews were reviewed after the final rebuild.
The review caught and corrected magenta edge spill, opaque monitor interiors,
and the partial pipeline's non-terminating ship-row loop. A separate temporary
registration composite confirmed that the real button caps, lamp states, and
monitor bezels align with the measured cockpit positions.

The image generator did not reach the brief's approximate 300x210 main-screen
interior and 150x110 secondary interiors exactly. A stricter second cockpit
pass improved them to 261x173 and 129x98 logical pixels (the two secondary
screens are normalized to the same size). These are the only known visual
size shortfall. The final cockpit has six lamp wells, which is supported by the
layout format's “as many as the art has” rule.

# Land

The desk's wallpaper (`src/_wallpaper.h`) draws the splash's land the way
early-1990s DOS golf simulators drew their courses: a painted horizon
backdrop, a ground plane in perspective, and trees as sprites scaled by their
distance and drawn far to near, each with its dithered shadow; in one
256-color palette, as VGA had. Its look is the splash's, not a new one: the
horizon is a painting of the land seen through the splash's window, and every
sprite and cloud was painted with that painting as reference; the ramps the
program draws with (sky, grass, shore, water) are sampled from it: indigo and
violet shadows, olive and gold in the sun, orange sandstone, no meadow green.

It is made at the screen's size divided by `KC_LandPixel` and drawn that many
times bigger, nearest-neighbor: `KC_WALLPAPER_PIXEL` (3), or more on a screen
so wide that the land would be wider than five sixths of its horizon (so it is
never repeated, and there is room to choose a stretch of it that cuts no
mushroom: `KC_LandBackdrop` looks at the caps' red on its edges).

## Composition

In three planes, as the splash's window: far, the horizon's stretch with its
highest land in a third at one side (`land->mountains`) and the planet high
on the other; in the middle, the river coming out of the view's middle
between wooded banks, far enough that the mountains show above them; near,
an open meadow with rocks and bushes, the river turning to one bottom corner
(`KC_LandSide`) and, on the other side, a big tree and foliage cut by the
screen's edges, framing it.

## What moves

The land is made once per seed and size, a fifth wider than the screen
(`KC_LAND_PAN`), and the view pans slowly across it and back, eased at both
ends, once every `KC_LAND_PAN_S` (`KC_LandPan`): the desk draws the texture
from there, moved by whole screen pixels, so it slides smoothly and its texels
stay whole. In it, only the sky and the water change, at `KC_LAND_FPS` steps a
second.

- Clouds drift right, bigger and faster the higher they are, never bigger
  than painted.
- The river shimmers by palette cycling: each water pixel keeps its step in
  the 12 colors of `KC_LAND_WATER` (deep blues and a white foam) and the
  colors turn, so bands of glints come down the river.
- A flock of birds in a V crosses every `KC_LAND_FLOCK_S`, flapping, and a
  ship from `assets/space/ships.png` every `KC_LAND_SHIP_S`.

## Art

`assets/land/raw` holds Codex's masters unchanged, each with the prompt that
made it (`<name>.prompt.txt`), made as the jeep's scenes are: one painting
first, the rest from it, as edits or with it as the technique reference:

- `painting.png`: the land of the splash's window, without the cockpit (the
  splash, `lib/imkairos/art/broky/ai/commander.png`, its reference).
- `backdrop.png`: an edit of the painting, its sky flat magenta: the horizon.
- `trees.png`: 8 sprites painted like the painting's, in reading order: slender
  pine, broad pine, gold and ember trees, giant mushroom, bush, rock, three
  pines. Each one's foot is finished (roots on a tuft of grass), never cut by
  a straight line. The order is the program's (`KC_LAND_MUSHROOM`...).
- `clouds.png`: 6 cumulus painted like the painting's.
- `planet.png`: an edit of the painting with only its giant planet, made
  whole where clouds covered it; the program paints it high in the sky, on
  the side away from the mountains, and the clouds drift in front of it.

A new master: `sh run/illustrate.sh assets/land/raw/NAME.png PROMPT.txt
REFERENCE.png...`, which runs Codex signed in with the user's ChatGPT account.
Then `sh run/build-land-art.sh` (`run/land-art.c`, only raylib) makes what the
program loads:

1. keys out the background: near-pure magenta, or Codex's own transparency and
   its soft halo, flooded from the edges so purple and a cap's pinkish red
   inside the art stay, then the pink that bled into the edges;
2. cuts the sheets into their biggest blots (a speck goes with the piece whose
   box holds it; one outside every box goes), in reading order, half Codex's
   size, standing on the bottom of equal cells of one strip;
3. drops what the key left floating in the backdrop and cuts its band, from
   the highest mesa down to half the painting, to 120 pixels high; cuts the
   planet round, 140 pixels wide;
4. makes `palette.png`: the first 48 colors reserved (`KC_LandRamps`: 16 sky,
   12 water cycle, 16 grass, 4 shore), the other 208 by median cut of the art,
   and remaps every piece to it.

At run time a sprite at another size takes each pixel as the average of the
opaque ones under it, sharpened against its neighbors when it was shrunk (as
the jeep's `scene_lab` does, so a small tree keeps its lights and shadows),
snapped to the palette's nearest color (a 32x32x32 table), so everything on
screen stays in the 256 colors; `tst/test_gui.c` checks it, that the colors
are the splash's, and that only the sky and the water move.
