#pragma once
// > MODULE: WALLPAPER
// The desk's background: the splash's land seen from a still wooden
// pavilion, as Budokan's dojos (1989), drawn as early-1990s DOS golf
// simulators drew their courses, in 256 sober colors. Through the room's
// opening: a banded sky with clouds that drift, the faster the higher; a giant
// planet behind them; the painted horizon (mesas, giant mushrooms) across it;
// under it the ground in perspective, grass in patches, and a river between
// its banks whose water shimmers by palette cycling; on the ground the trees,
// rocks and bushes as sprites scaled by their distance, far to near, each
// with its dithered shadow; now and then a ship or birds crossing.
//
// The art is in assets/land, made by run/build-land-art.sh from Codex's
// masters (docs/art.md, "Land"); all of it and what is drawn here share its
// palette.png: 256 colors, the first KC_LAND_ART reserved for the sky, the
// water's cycle, the grass and the shore. A new land for each seed, made for
// the screen; then only the sky and the water change. Only raylib in it.
// Options > Wallpaper turns it off for the Voronoi plates (KC_WallpaperImage).
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "raylib.h"

// > INDEX
#define KC_WALLPAPER_PIXEL  3       // Screen pixels per texel at the least: make it this much smaller
#define KC_LAND_DIR         "assets/land"
// The palette's reserved ramps: their first index and how many
#define KC_LAND_SKY         0
#define KC_LAND_SKY_N       16
#define KC_LAND_WATER       16
#define KC_LAND_WATER_N     12      // A cycle: each water pixel goes through all of them
#define KC_LAND_GRASS       28
#define KC_LAND_GRASS_N     16      // Dark to light, the last ones the far haze
#define KC_LAND_SHORE       44
#define KC_LAND_SHORE_N     4
#define KC_LAND_ART         48      // From here, the art's own colors
#define KC_LAND_TREES       8       // Sprites in trees.png: two pines, a gold and an ember tree,
#define KC_LAND_MUSHROOM    4       // then these
#define KC_LAND_BUSH        5
#define KC_LAND_ROCK        6
#define KC_LAND_PINES       7       // Three together
#define KC_LAND_CLOUDS      6       // and in clouds.png
#define KC_LAND_DRIFT       14      // Clouds in the sky at the most

typedef struct {
    Image       image;              // Made for its size, in the palette's colors
    float       x, y, speed;        // Where it starts, in texels, and texels a second
} KC_LandCloud;

typedef struct {
    Color           palette[256];
    unsigned char   *nearest;       // 32x32x32: the palette's index nearest to a color
    Image           backdrop, trees, clouds, planet, room, ships;  // The art; what is missing is not drawn
    Rectangle       tree_box[KC_LAND_TREES], cloud_box[KC_LAND_CLOUDS];
    int             width, height;
    unsigned        seed;
    int             horizon;        // The ground's first row
    int             mountains;      // The side of the horizon's highest land: -1 left, 1 right
    Color           *sky;           // The sky alone
    Color           *land;          // What does not move; transparent where the sky shows
    unsigned char   *water;         // 0, or 1 + the pixel's step in the water's cycle
    Color           *pixels;        // The frame
    KC_LandCloud    drift[KC_LAND_DRIFT];
    int             drift_count;
    Image           ship[2];        // To the right, to the left
    Image           band;           // The horizon's art at this size: lower on a low screen
    int             step;           // Of the last frame made
} KC_Land;

bool    KC_LandLoad(KC_Land *land, const char *dir);    // The art and its palette; false without it
int     KC_LandPixel(const KC_Land *land, int screen_width);   // Screen pixels a texel: the land narrower than its horizon
void    KC_LandMake(KC_Land *land, int width, int height, unsigned seed);
bool    KC_LandFrame(KC_Land *land, double time);       // Its pixels at that time; false if they did not change
void    KC_LandFree(KC_Land *land);
void    KC_LandRamps(Color *palette);                   // The reserved ramps into a palette
int     KC_LandNearest(const Color *palette, int first, int count, Color color);
// The other background, Options > Wallpaper: Voronoi plates in pixel art, after
// ImKairos's wallpaper (examples/voronoi.h), quieter than the windows: the
// chrome's teal, dark, few tones, a lit side and a seam on each plate, some in
// the controls' orange. The caller unloads it
Image   KC_WallpaperImage(int width, int height, unsigned seed);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

#define KC_LAND_FPS         12      // Steps of its animation a second
#define KC_LAND_SHIP_S      40      // A ship crosses once in this long
#define KC_LAND_FLOCK_S     30      // and a flock of birds
#define KC_LAND_FOCAL       0.95f   // The camera's focal length, in widths of the screen
#define KC_LAND_EYE         1.6f    // Its height over the ground, in the world's units (a tree is 3 to 6)
#define KC_LAND_FAR         260.0f  // The ground goes this far, and then the horizon

// 0 to 1, always the same for the same arguments
static float KC_LandHash(int x, int y, unsigned seed, unsigned what)
{
    unsigned hash = (unsigned)x * 374761393u + (unsigned)y * 668265263u + seed * 2246822519u + what * 3266489917u;
    hash = (hash ^ (hash >> 15)) * 2246822519u;
    hash = (hash ^ (hash >> 13)) * 3266489917u;
    return (float)((hash ^ (hash >> 16)) & 0xffff) / 65535.0f;
}

// Smooth value noise, 0 to 1
static float KC_LandNoise(float x, float y, unsigned seed, unsigned what)
{
    float fx = floorf(x), fy = floorf(y);
    int   ix = (int)fx, iy = (int)fy;
    float tx = x - fx, ty = y - fy;
    tx = tx * tx * (3 - 2 * tx);
    ty = ty * ty * (3 - 2 * ty);
    float a = KC_LandHash(ix, iy, seed, what),     b = KC_LandHash(ix + 1, iy, seed, what);
    float c = KC_LandHash(ix, iy + 1, seed, what), d = KC_LandHash(ix + 1, iy + 1, seed, what);
    return a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty;
}

static float KC_LandFbm(float x, float y, unsigned seed, unsigned what)
{
    return 0.57f * KC_LandNoise(x, y, seed, what) + 0.29f * KC_LandNoise(x * 2.1f, y * 2.1f, seed, what + 1)
         + 0.14f * KC_LandNoise(x * 4.3f, y * 4.3f, seed, what + 2);
}

static const int KC_LAND_BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

// A whole tone of a ramp for `value`, dithered as the period did between two
static int KC_LandTone(float value, int count, int x, int y)
{
    int tone = (int)floorf(value + ((float)KC_LAND_BAYER[y & 3][x & 3] + 0.5f) / 16.0f - 0.5f);
    return tone < 0 ? 0 : tone >= count ? count - 1 : tone;
}

// > PALETTE
static void KC_LandRamp(Color *out, int count, const Color *keys, int key_count)
{
    for (int i = 0; i < count; i++) {
        float at = (float)i / (float)(count - 1) * (float)(key_count - 1);
        int   k  = (int)at >= key_count - 1 ? key_count - 2 : (int)at;
        float t  = at - (float)k;
        out[i] = (Color){ (unsigned char)(keys[k].r + (keys[k + 1].r - keys[k].r) * t), (unsigned char)(keys[k].g + (keys[k + 1].g - keys[k].g) * t),
                          (unsigned char)(keys[k].b + (keys[k + 1].b - keys[k].b) * t), 255 };
    }
}

void KC_LandRamps(Color *palette)
{
    // Sober, as the late-80s DOS backgrounds (Budokan's): a dull grey-blue
    // sky going pale at the horizon, shadows grey-violet, olive and dry straw
    // in the sun, dusty sienna rock, a slate river
    static const Color sky[]    = { { 38, 50, 78, 255 }, { 53, 68, 98, 255 }, { 82, 99, 133, 255 }, { 128, 139, 164, 255 }, { 152, 156, 174, 255 } };
    static const Color grass[]  = { { 24, 26, 30, 255 }, { 44, 42, 48, 255 }, { 62, 56, 56, 255 }, { 68, 62, 46, 255 }, { 104, 92, 62, 255 },
                                    { 132, 116, 72, 255 }, { 164, 146, 96, 255 }, { 136, 134, 148, 255 } };
    static const Color shore[]  = { { 46, 44, 52, 255 }, { 91, 65, 67, 255 }, { 150, 106, 90, 255 }, { 178, 140, 110, 255 } };
    // The water's cycle: mostly its slate blues, grey-white foam once
    static const Color water[KC_LAND_WATER_N] = {
        { 40, 50, 66, 255 }, { 46, 58, 76, 255 }, { 54, 68, 88, 255 }, { 64, 80, 102, 255 }, { 76, 92, 116, 255 }, { 92, 108, 132, 255 },
        { 130, 142, 160, 255 }, { 200, 204, 208, 255 }, { 116, 128, 148, 255 }, { 80, 96, 120, 255 }, { 62, 76, 98, 255 }, { 48, 60, 80, 255 } };
    KC_LandRamp(palette + KC_LAND_SKY, KC_LAND_SKY_N, sky, 5);
    KC_LandRamp(palette + KC_LAND_GRASS, KC_LAND_GRASS_N, grass, 8);
    KC_LandRamp(palette + KC_LAND_SHORE, KC_LAND_SHORE_N, shore, 4);
    memcpy(palette + KC_LAND_WATER, water, sizeof(water));
}

int KC_LandNearest(const Color *palette, int first, int count, Color color)
{
    int best = first, best_d = 1 << 30;
    for (int i = first; i < first + count; i++) {
        int dr = palette[i].r - color.r, dg = palette[i].g - color.g, db = palette[i].b - color.b;
        int d  = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
        if (d < best_d) { best_d = d; best = i; }
    }
    return best;
}

static Color KC_LandSnap(const KC_Land *land, Color color)
{
    if (land->nearest == NULL) return color;
    return land->palette[land->nearest[(color.r >> 3) * 1024 + (color.g >> 3) * 32 + (color.b >> 3)]];
}
// < PALETTE

// > ART
// The box around a strip's cell's opaque pixels
static Rectangle KC_LandBox(const Image *strip, int cell, int cells)
{
    Color *p = (Color *)strip->data;
    int w = strip->width / cells, x0 = w, y0 = strip->height, x1 = -1, y1 = -1;
    for (int y = 0; y < strip->height; y++)
        for (int x = 0; x < w; x++)
            if (p[y * strip->width + cell * w + x].a) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
    if (x1 < 0) return (Rectangle){ 0 };
    return (Rectangle){ (float)(cell * w + x0), (float)y0, (float)(x1 - x0 + 1), (float)(y1 - y0 + 1) };
}

static Image KC_LandArt(const char *dir, const char *name)
{
    const char *path = TextFormat("%s/%s", dir, name);
    if (!FileExists(path)) return (Image){ 0 };
    Image image = LoadImage(path);
    if (image.data != NULL) ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return image;
}

bool KC_LandLoad(KC_Land *land, const char *dir)
{
    memset(land, 0, sizeof(*land));
    KC_LandRamps(land->palette);
    Image palette = KC_LandArt(dir, "palette.png");
    if (palette.data != NULL && palette.width * palette.height >= 256) memcpy(land->palette, palette.data, sizeof(land->palette));
    if (palette.data != NULL) UnloadImage(palette);
    land->nearest = (unsigned char *)malloc(32 * 32 * 32);
    for (int i = 0; land->nearest != NULL && i < 32 * 32 * 32; i++) {
        Color c = { (unsigned char)((i >> 10) * 8 + 4), (unsigned char)(((i >> 5) & 31) * 8 + 4), (unsigned char)((i & 31) * 8 + 4), 255 };
        land->nearest[i] = (unsigned char)KC_LandNearest(land->palette, 0, 256, c);
    }
    land->backdrop  = KC_LandArt(dir, "backdrop.png");
    land->trees     = KC_LandArt(dir, "trees.png");
    land->clouds    = KC_LandArt(dir, "clouds.png");
    land->planet    = KC_LandArt(dir, "planet.png");
    land->room      = KC_LandArt(dir, "room.png");
    land->ships     = KC_LandArt(dir, "../space/ships.png");
    for (int i = 0; land->trees.data != NULL && i < KC_LAND_TREES; i++)    land->tree_box[i]  = KC_LandBox(&land->trees, i, KC_LAND_TREES);
    for (int i = 0; land->clouds.data != NULL && i < KC_LAND_CLOUDS; i++)  land->cloud_box[i] = KC_LandBox(&land->clouds, i, KC_LAND_CLOUDS);
    return land->backdrop.data != NULL && land->trees.data != NULL && land->clouds.data != NULL;
}

// At most five sixths of the horizon's width: never repeated, and with room
// to choose a stretch of it that cuts no mushroom
int KC_LandPixel(const KC_Land *land, int screen_width)
{
    int pixel = KC_WALLPAPER_PIXEL;
    if (land->backdrop.width > 0)
        while ((screen_width + pixel - 1) / pixel > land->backdrop.width * 5 / 6) pixel++;
    return pixel;
}

// A part of the art at another size: each pixel the average of the opaque
// ones under it, opaque if most are; sharpened against its neighbors, as the
// jeep's scenes are, so that a small tree keeps its lights and shadows; then
// the palette's nearest color
#define KC_LAND_SHARPEN     0.7f

static Image KC_LandScale(const KC_Land *land, const Image *art, Rectangle part, int width, int height, bool flip)
{
    Image image = GenImageColor(width < 1 ? 1 : width, height < 1 ? 1 : height, BLANK);
    Color *in = (Color *)art->data, *out = (Color *)image.data;
    int    w  = image.width, h = image.height;
    float *avg = (float *)calloc((size_t)w * (size_t)h * 4, sizeof(float));     // r, g, b and whether it is solid
    if (avg == NULL) return image;
    float sx = part.width / (float)w, sy = part.height / (float)h;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int x0 = (int)(part.x + (float)x * sx), x1 = (int)fmaxf((float)x0 + 1, part.x + (float)(x + 1) * sx);
            int y0 = (int)(part.y + (float)y * sy), y1 = (int)fmaxf((float)y0 + 1, part.y + (float)(y + 1) * sy);
            int r = 0, g = 0, b = 0, n = 0, all = 0;
            for (int j = y0; j < y1; j++)
                for (int i = x0; i < x1; i++) {
                    Color c = in[j * art->width + i];
                    all++;
                    if (c.a < 128) continue;
                    r += c.r; g += c.g; b += c.b; n++;
                }
            if (n * 2 < all || n == 0) continue;
            float *f = avg + 4 * (y * w + x);
            f[0] = (float)r / (float)n; f[1] = (float)g / (float)n; f[2] = (float)b / (float)n; f[3] = 1;
        }
    // Shrunk, it needs it; at its own size or bigger, not
    float amount = sx > 1.2f ? KC_LAND_SHARPEN : 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float *f = avg + 4 * (y * w + x), m[3] = { 0 }, n = 0, v[3];
            if (f[3] == 0) continue;
            for (int j = y - 1; j <= y + 1; j++)
                for (int i = x - 1; i <= x + 1; i++) {
                    if (i < 0 || j < 0 || i >= w || j >= h || avg[4 * (j * w + i) + 3] == 0) continue;
                    for (int k = 0; k < 3; k++) m[k] += avg[4 * (j * w + i) + k];
                    n++;
                }
            for (int k = 0; k < 3; k++) v[k] = fminf(255, fmaxf(0, f[k] + amount * (f[k] - m[k] / n)));
            Color c = { (unsigned char)v[0], (unsigned char)v[1], (unsigned char)v[2], 255 };
            out[y * w + (flip ? w - 1 - x : x)] = KC_LandSnap(land, c);
        }
    free(avg);
    return image;
}

// An image over a layer, its opaque pixels, above the row `limit`
static void KC_LandBlit(Color *layer, int width, int height, const Image *image, int left, int top, int limit)
{
    Color *p = (Color *)image->data;
    for (int y = 0; y < image->height; y++) {
        int ly = top + y;
        if (ly < 0 || ly >= height || ly >= limit) continue;
        for (int x = 0; x < image->width; x++) {
            int lx = left + x;
            if (lx < 0 || lx >= width || p[y * image->width + x].a == 0) continue;
            layer[ly * width + lx] = p[y * image->width + x];
        }
    }
}
// < ART

// > MAKE
static void KC_LandFreeMade(KC_Land *land)
{
    free(land->sky);
    free(land->land);
    free(land->water);
    free(land->pixels);
    land->sky = land->land = land->pixels = NULL;
    land->water = NULL;
    for (int i = 0; i < land->drift_count; i++) UnloadImage(land->drift[i].image);
    land->drift_count = 0;
    for (int i = 0; i < 2; i++) if (land->ship[i].data != NULL) UnloadImage(land->ship[i]);
    land->ship[0] = land->ship[1] = (Image){ 0 };
    if (land->band.data != NULL) UnloadImage(land->band);
    land->band = (Image){ 0 };
}

// The nearest distance seen: the ground's last row, or the room's railing
// (KC_LAND_SILL of the height), which hides what is nearer
#define KC_LAND_SILL        0.76f

static float KC_LandClosest(const KC_Land *land)
{
    int last = land->room.data != NULL ? (int)((float)land->height * KC_LAND_SILL) : land->height;
    return KC_LAND_EYE * KC_LAND_FOCAL * (float)land->width / (float)(last > land->horizon + 4 ? last - land->horizon : 4);
}

// Which side the near river turns to, and the near big tree stands on the other
static float KC_LandSide(const KC_Land *land) { return KC_LandHash(1, 0, land->seed, 5) < 0.5f ? -1.0f : 1.0f; }

// Where the river is at a distance, in the world's units across: far off it
// comes from the middle of the view, meandering; near, it turns to a corner
static float KC_LandRiver(const KC_Land *land, float z)
{
    float phase  = KC_LandHash(0, 0, land->seed, 5) * 6.28f, nearest = KC_LandClosest(land);
    float turn   = expf(-(z - nearest) / (nearest * 2.5f));
    float across = KC_LandSide(land) * (0.36f * turn + 0.02f) + (0.05f + 0.02f * turn) * sinf(z * 0.08f + phase);
    return across * z / KC_LAND_FOCAL;
}

// The ground: meadow in patches, lighter and hazier far away; the river with
// its shore. The grass's tone of each pixel goes in `tone` for the shadows
static void KC_LandGround(KC_Land *land, unsigned char *tone)
{
    int w = land->width, h = land->height;
    float focal = KC_LAND_FOCAL * (float)w;
    for (int y = land->horizon; y < h; y++) {
        float z = KC_LAND_EYE * focal / ((float)(y - land->horizon) + 0.5f);
        float river = KC_LandRiver(land, z), half = 0.55f + 0.006f * z;
        float far   = fminf(1, z / KC_LAND_FAR);
        for (int x = 0; x < w; x++) {
            float wx = ((float)x + 0.5f - (float)w / 2) * z / focal;
            float at = fabsf(wx - river);
            int   i  = y * w + x;
            if (at < half) {
                // Its step in the cycle: bands that come down the river
                float phase = z * 0.6f + 3.0f * KC_LandNoise(wx * 0.7f, z * 0.25f, land->seed, 6)
                            + 5.0f * KC_LandNoise(wx * 2.5f, z * 4.0f, land->seed, 10) + (at / half) * 2;
                land->water[i] = (unsigned char)(1 + ((int)floorf(phase) % KC_LAND_WATER_N + KC_LAND_WATER_N) % KC_LAND_WATER_N);
                land->land[i]  = land->palette[KC_LAND_WATER];
                continue;
            }
            // The banks: sandstone in broken slabs, lit on top, violet in
            // their cracks, dark where the water meets them
            float bank = KC_LandNoise(wx * 0.6f, z * 0.35f, land->seed, 11);
            float wide = 0.15f + fminf(0.3f, 0.8f * bank * bank) + 0.004f * fminf(z, KC_LAND_FAR);
            if (at < half + wide) {
                // Flat colors, not dithered: slabs, a violet crack between them
                float slab = KC_LandNoise(wx * 2.2f, z * 1.4f, land->seed, 7);
                int   t    = at < half + 0.12f ? 0 : slab < 0.28f ? 1 : at > half + wide * 0.8f && slab > 0.55f ? 3 : 2;
                land->land[i] = land->palette[KC_LAND_SHORE + t];
                continue;
            }
            float patch = KC_LandFbm(wx * 0.09f, z * 0.09f, land->seed, 8);
            float blade = KC_LandHash((int)floorf(wx * 3), (int)floorf(z * 3), land->seed, 9);
            float tuft  = KC_LandNoise(wx * 1.6f, z * 1.6f, land->seed, 12) - 0.5f;
            // Olive in the hollows, gold in the sun, lavender far off
            float value = 7.0f + 6.0f * patch + 1.0f * blade * (1 - far) + 2.0f * tuft * (1 - far) + 5.0f * far * far + 2.5f * far;
            int   t     = KC_LandTone(value, KC_LAND_GRASS_N, x, y);
            tone[i]       = (unsigned char)t;
            land->land[i] = land->palette[KC_LAND_GRASS + t];
            // Near, tufts of dry grass catching the sun, in clumps: a blade
            // in the middle and two that lean out, a shadow at their foot
            float clump = KC_LandNoise(wx * 0.5f, z * 0.5f, land->seed, 13);
            if (far < 0.07f && y > land->horizon + 3 && x > 0 && x < w - 1 && t < 11
                && KC_LandHash(x, y, land->seed, 14) > 0.995f - 0.03f * clump * clump) {
                land->land[i]         = land->palette[KC_LAND_GRASS + (t > 5 ? t - 2 : 3)];
                land->land[i - w]     = land->palette[KC_LAND_GRASS + 12];
                land->land[i - w - 1] = land->palette[KC_LAND_GRASS + 13];
                land->land[i - w + 1] = land->palette[KC_LAND_GRASS + 11];
                land->land[i - 2 * w] = land->palette[KC_LAND_GRASS + 13];
            }
        }
    }
}

typedef struct { float z, wx; int sprite; float tall; } KC_LandThing;

static int KC_LandFarFirst(const void *a, const void *b)
{
    float za = ((const KC_LandThing *)a)->z, zb = ((const KC_LandThing *)b)->z;
    return za < zb ? 1 : za > zb ? -1 : 0;
}

// Trees in woods and alone, boulders, a few giant mushrooms far off; their
// shadows first, toward the right, then they, far to near
static void KC_LandThings(KC_Land *land, unsigned char *tone)
{
    if (land->trees.data == NULL) return;
    int w = land->width, h = land->height;
    float focal = KC_LAND_FOCAL * (float)w;
    float nearest = KC_LandClosest(land);
    int   count = 0, wanted = 420;
    KC_LandThing *things = (KC_LandThing *)malloc(sizeof(KC_LandThing) * (size_t)(wanted + 24));    // And the near ones, the frame and a mushroom (16)
    if (things == NULL) return;
    for (int i = 0; i < wanted * 6 && count < wanted; i++) {
        float z   = nearest * 2.2f * powf(KC_LAND_FAR * 0.8f / (nearest * 2.2f), powf(KC_LandHash(i, 0, land->seed, 20), 0.7f));
        float wx  = (KC_LandHash(i, 1, land->seed, 20) - 0.5f) * 1.3f * (float)w * z / focal;
        float kind = KC_LandHash(i, 2, land->seed, 20);
        float off   = fabsf(wx - KC_LandRiver(land, z));
        if (off < 2.4f + 0.01f * z) continue;
        // Woods by patches, and along the river: its banks are wooded, so
        // the middle of the view is trees and water, not an empty meadow
        float woods = KC_LandFbm(wx * 0.035f, z * 0.035f, land->seed, 21) + (z > nearest * 7 ? 0.3f * expf(-off / 5.0f) : 0);
        KC_LandThing t = { z, wx, 0, 0 };
        // In three planes: near, trees only to the sides; in the middle the
        // river between its woods, far enough that the mountains show above
        float across = fabsf(wx * focal / z) / (float)w;
        if (z < nearest * (land->room.data != NULL ? 5.0f : 7.0f) && across < 0.30f + 0.08f * KC_LandHash(i, 8, land->seed, 20)) continue;
        if (kind < 0.05f)       { t.sprite = KC_LAND_ROCK; t.tall = 1.4f + 1.4f * KC_LandHash(i, 3, land->seed, 20); }
        else if (kind < 0.10f)  { t.sprite = KC_LAND_BUSH; t.tall = 1.0f + 0.8f * KC_LandHash(i, 3, land->seed, 20); }
        else {
            if (woods < 0.52f && KC_LandHash(i, 4, land->seed, 20) > 0.06f) continue;  // Meadow, a tree alone now and then
            float which = KC_LandHash(i, 5, land->seed, 20);
            t.sprite = which < 0.28f ? 0 : which < 0.50f ? 1 : which < 0.64f ? KC_LAND_PINES : which < 0.84f ? 2 : 3;
            t.tall   = (t.sprite < 2 || t.sprite == KC_LAND_PINES ? 5.5f : 4.5f) * (0.75f + 0.5f * KC_LandHash(i, 6, land->seed, 20))
                     * (land->room.data != NULL ? 0.8f : 1);    // From the room, the horizon shows above them
        }
        things[count++] = t;
    }
    // Near, a few rocks and bushes, also in the middle: the ground is never bare
    for (int i = 0; i < 12; i++) {
        float z  = nearest * (1.3f + 5.0f * KC_LandHash(i, 1, land->seed, 24));
        float wx = (KC_LandHash(i, 2, land->seed, 24) - 0.5f) * 1.2f * (float)w * z / focal;
        if (fabsf(wx - KC_LandRiver(land, z)) < 2.6f) continue;
        bool rock = KC_LandHash(i, 3, land->seed, 24) < 0.45f;
        things[count++] = (KC_LandThing){ z, wx, rock ? KC_LAND_ROCK : KC_LAND_BUSH, (rock ? 0.5f : 0.6f) + 0.5f * KC_LandHash(i, 4, land->seed, 24) };
    }
    // A big tree near, on the side the river does not turn to, cut by the
    // screen's edge: it frames the view, as the splash's window does
    {
        float tall = 6.0f, z = tall * focal / ((float)h * 0.62f), across = 0.47f + 0.05f * KC_LandHash(0, 1, land->seed, 25);
        int   pick = KC_LandHash(0, 2, land->seed, 25) < 0.5f ? 1 : 2 + (KC_LandHash(0, 3, land->seed, 25) < 0.5f);
        things[count++] = (KC_LandThing){ z, -KC_LandSide(land) * across * z / KC_LAND_FOCAL, pick, tall };
    }
    // Foliage in the bottom corner on the big tree's side, its foot under
    // the screen's edge: the foreground's frame
    // (as big as painted at the most, a third of it under the edge)
    for (int i = 0; i < 2; i++) {
        float size = fminf(land->tree_box[KC_LAND_BUSH].height * 0.95f, (float)h * 0.3f) * (1 - 0.25f * (float)i);
        float z    = KC_LAND_EYE * focal / ((float)(h - land->horizon) + size * (0.3f - 0.15f * (float)i));
        float across = 0.30f + 0.13f * (float)i + 0.05f * KC_LandHash(i, 1, land->seed, 26);
        if (size > 4) things[count++] = (KC_LandThing){ z, -KC_LandSide(land) * across * z / KC_LAND_FOCAL, KC_LAND_BUSH, size * z / focal };
    }
    // Now and then a giant mushroom on the plain, far off (the biggest are
    // in the painted horizon)
    if (KC_LandHash(9, 0, land->seed, 23) < 0.5f) {
        float z = 170 + 60 * KC_LandHash(0, 1, land->seed, 23), across = 0.12f + 0.76f * KC_LandHash(0, 2, land->seed, 23);
        things[count++] = (KC_LandThing){ z, (across - 0.5f) * (float)w * z / focal, KC_LAND_MUSHROOM, 15 + 6 * KC_LandHash(0, 3, land->seed, 23) };
    }
    qsort(things, (size_t)count, sizeof(KC_LandThing), KC_LandFarFirst);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < count; i++) {
            Rectangle box = land->tree_box[things[i].sprite];
            if (box.height <= 0) continue;
            float base = (float)land->horizon + KC_LAND_EYE * focal / things[i].z;
            float cx   = (float)w / 2 + things[i].wx * focal / things[i].z;
            int   tall = (int)(things[i].tall * focal / things[i].z + 0.5f);
            int   wide = (int)((float)tall * box.width / box.height + 0.5f);
            // Never bigger than painted (its pixels would show doubled) nor than most of the screen
            if (tall < 2 || tall > (int)box.height || tall > h * 7 / 10 || cx + (float)wide < 0 || cx - (float)wide > (float)w) continue;
            if (pass == 0) {
                // Its shadow on the grass, toward the lower right (the light
                // is up to the left): darker in the middle, dithered at its edge
                if (tall < 5) continue;
                float rx = (float)wide * 0.46f, ry = fmaxf(1, (float)wide * 0.10f);
                float sx = cx + (float)wide * 0.16f, sy = base + ry * 0.35f;
                for (int y = (int)(sy - ry); y <= (int)(sy + ry) + 1; y++)
                    for (int x = (int)(sx - rx); x <= (int)(sx + rx) + 1; x++) {
                        if (x < 0 || x >= w || y < land->horizon || y >= h) continue;
                        float dx = ((float)x + 0.5f - sx) / rx, dy = ((float)y + 0.5f - sy) / ry, d = dx * dx + dy * dy;
                        int   p  = y * w + x;
                        if (d > 1 || tone[p] == 0xff || (d > 0.55f && ((x + y) & 1))) continue;
                        land->land[p] = land->palette[KC_LAND_GRASS + (tone[p] > 3 ? tone[p] - 3 : 1)];
                        tone[p] = 0xff;     // Shadows that overlap do not darken twice
                    }
                continue;
            }
            // Mirrored now and then; not what is lit from one side
            bool  flip  = KC_LandHash(i, 7, land->seed, 22) < 0.5f && things[i].sprite != KC_LAND_ROCK && things[i].sprite != KC_LAND_MUSHROOM;
            Image image = KC_LandScale(land, &land->trees, box, wide, tall, flip);
            int   left  = (int)(cx - (float)wide / 2), top = (int)base - tall + 1;
            KC_LandBlit(land->land, w, h, &image, left, top, h);
            for (int y = 0; y < image.height; y++)      // Water under it is no longer water
                for (int x = 0; x < image.width; x++) {
                    int lx = left + x, ly = top + y;
                    if (lx >= 0 && lx < w && ly >= 0 && ly < h && ((Color *)image.data)[y * image.width + x].a) land->water[ly * w + lx] = 0;
                }
            UnloadImage(image);
        }
    free(things);
}

// The painted horizon, its foot on the ground's first row: a stretch of it
// as wide as the screen, never cut in two; mirrored side by side only on a
// screen wider than all of it
static void KC_LandBackdrop(KC_Land *land)
{
    if (land->band.data == NULL) return;
    Image *b = &land->band;
    int top = land->horizon - b->height, spare = b->width - land->width, shift = 0;
    // Of the stretches, one whose edges cut no mushroom and, of those, one
    // with its highest land in a third at a side (mountains to one side, the
    // middle open to the distance); the seed's among equals. A mushroom is
    // found by its shape, not its color (a far one is hazy): under its cap
    // there is sky, a column of land, sky and land again; a mesa has none
    int *under = (int *)calloc((size_t)b->width, sizeof(int)), *tall = (int *)calloc((size_t)b->width, sizeof(int));
    for (int x = 0; under != NULL && tall != NULL && x < b->width; x++)
        for (int y = 0; y < b->height; y++) {
            bool solid = ((Color *)b->data)[y * b->width + x].a != 0;
            if (solid && tall[x] == 0) tall[x] = b->height - y;
            else if (!solid && tall[x] > 0) under[x]++;
        }
    // The caps: runs of such columns (gaps of 3 at most) 5 or more wide, and
    // runs less than 50 apart together (a cap's two sides, its stem between)
    int caps[16][2], cap_count = 0, run = -1, run_end = -1;
    for (int x = 0; under != NULL && x <= b->width; x++) {
        bool hollow = x < b->width && under[x] >= 2;
        if (run >= 0 && (hollow || (x < b->width && x - run_end <= 3))) { if (hollow) run_end = x; continue; }
        if (run >= 0 && run_end - run >= 4) {
            if (cap_count > 0 && run - caps[cap_count - 1][1] < 50) caps[cap_count - 1][1] = run_end;
            else if (cap_count < 16) { caps[cap_count][0] = run; caps[cap_count][1] = run_end; cap_count++; }
        }
        run = hollow ? x : -1;
        run_end = x;
    }
    for (int at = 0, best = 1 << 30; under != NULL && tall != NULL && at <= spare; at++) {
        int third = land->width / 3, left = 0, right = 0, cut = 0, end = at + land->width - 1;
        for (int x = 0; x < third; x++) { left += tall[at + x]; right += tall[end - x]; }
        for (int c = 0; c < cap_count; c++) cut += (caps[c][0] < at && at <= caps[c][1]) + (caps[c][0] <= end && end < caps[c][1]);
        int score = cut * 100000 - (left > right ? left : right) / third * 100 + (int)(KC_LandHash(at, 0, land->seed, 30) * 400);
        if (score < best) { best = score; shift = at; land->mountains = left > right ? -1 : 1; }
    }
    free(under);
    free(tall);
    for (int y = 0; y < b->height; y++) {
        int ly = top + y;
        if (ly < 0 || ly >= land->height) continue;
        for (int x = 0; x < land->width; x++) {
            int at = x + shift, tile = at / b->width, in = at % b->width;
            if (tile & 1) in = b->width - 1 - in;
            Color c = ((Color *)b->data)[y * b->width + in];
            if (c.a) land->land[ly * land->width + x] = c;
        }
    }
}

// The room the land is seen from, still in front of it: as high as the
// screen; its left half at the left, its right half at the right, and on a
// wider screen a stretch of its middle (only the lintel, the railing and the
// floor) repeated between them. Nothing moves behind it
static void KC_LandRoom(KC_Land *land)
{
    if (land->room.data == NULL) return;
    int w = land->width, h = land->height;
    int rw = (int)((float)land->room.width * (float)h / (float)land->room.height + 0.5f);
    Image room = KC_LandScale(land, &land->room, (Rectangle){ 0, 0, (float)land->room.width, (float)land->room.height }, rw, h, false);
    int left = rw / 2, right = rw - left, stretch = rw / 6 > 8 ? rw / 6 : 8;
    for (int y = 0; y < h && y < room.height; y++)
        for (int x = 0; x < w; x++) {
            int sx = x < w / 2 && x < left ? x : x >= w / 2 && w - 1 - x < right ? rw - w + x : left - stretch / 2 + (x - left) % stretch;
            Color c = ((Color *)room.data)[y * room.width + sx];
            if (c.a == 0) continue;
            land->land[y * w + x]  = c;
            land->water[y * w + x] = 0;
        }
    UnloadImage(room);
}

void KC_LandMake(KC_Land *land, int width, int height, unsigned seed)
{
    KC_LandFreeMade(land);
    land->width  = width;
    land->height = height;
    land->seed   = seed;
    land->step   = -1;
    // The horizon's art at most a little over a third of the height, but
    // always wider than the land with room to choose where
    if (land->backdrop.data != NULL) {
        Image *b = &land->backdrop;
        int high = (int)fmaxf(fminf((float)b->height, (float)height * 0.36f), (float)width * 1.2f * (float)b->height / (float)b->width + 1);
        if (high > b->height) high = b->height;
        land->band = high == b->height ? ImageCopy(*b)
                   : KC_LandScale(land, b, (Rectangle){ 0, 0, (float)b->width, (float)b->height }, b->width * high / b->height, high, false);
    }
    // The ground from a little under the middle (higher behind the room's
    // railing, which hides the nearest); the horizon's art over it
    land->horizon = (int)((float)height * (land->room.data != NULL ? 0.52f : 0.55f));
    if (land->band.data != NULL && land->horizon - land->band.height < height / 8) land->horizon = height / 8 + land->band.height;
    if (land->horizon > height - 8) land->horizon = height - 8;
    size_t n = (size_t)width * (size_t)height;
    land->sky    = (Color *)calloc(n, sizeof(Color));
    land->land   = (Color *)calloc(n, sizeof(Color));
    land->pixels = (Color *)calloc(n, sizeof(Color));
    land->water  = (unsigned char *)calloc(n, 1);
    unsigned char *tone = (unsigned char *)malloc(n);
    if (!land->sky || !land->land || !land->pixels || !land->water || !tone) { free(tone); KC_LandFreeMade(land); return; }
    memset(tone, 0xff, n);
    // The sky in bands, darker up high, dithered where they meet
    for (int y = 0; y < height; y++) {
        float value = (float)KC_LAND_SKY_N * powf(fminf(1, (float)y / (float)land->horizon), 1.1f) + 1.5f;
        for (int x = 0; x < width; x++) land->sky[y * width + x] = land->palette[KC_LAND_SKY + KC_LandTone(value, KC_LAND_SKY_N, x, y)];
    }
    KC_LandGround(land, tone);
    KC_LandBackdrop(land);
    // The giant planet, high on the side away from the mountains, behind
    // everything else in the sky: the clouds drift in front of it
    if (land->planet.data != NULL) {
        int   size = (int)fminf((float)land->planet.width, fminf((float)height * 0.42f, (float)width * 0.3f));
        Image disc = KC_LandScale(land, &land->planet, (Rectangle){ 0, 0, (float)land->planet.width, (float)land->planet.height },
                                  size, size * land->planet.height / land->planet.width, false);
        float x = (float)width * (0.5f - (float)land->mountains * (0.27f + 0.06f * KC_LandHash(4, 0, seed, 44))) - (float)disc.width / 2;
        KC_LandBlit(land->sky, width, height, &disc, (int)x, (int)((float)land->horizon * (0.06f + 0.08f * KC_LandHash(4, 1, seed, 44))), land->horizon);
        UnloadImage(disc);
    }
    KC_LandThings(land, tone);
    KC_LandRoom(land);
    free(tone);
    // Clouds: bigger and faster the higher, small and slow by the horizon
    int sky_h = land->horizon - (land->band.data != NULL ? land->band.height / 3 : 0);
    land->drift_count = land->clouds.data == NULL ? 0 : (int)fminf(KC_LAND_DRIFT, 4.0f + (float)width / 110);
    for (int i = 0; i < land->drift_count; i++) {
        float high  = 1 - ((float)i + KC_LandHash(i, 0, seed, 40)) / (float)land->drift_count;
        int   which = (int)(KC_LandHash(i, 1, seed, 40) * KC_LAND_CLOUDS) % KC_LAND_CLOUDS;
        Rectangle box = land->cloud_box[which];
        int   wide  = (int)((float)height * (0.12f + 0.30f * high * high) * fmaxf(1, box.width / fmaxf(box.height, 1)) * 0.6f);
        if (wide > (int)box.width) wide = (int)box.width;     // Never bigger than painted: its pixels would show doubled
        int   tall  = (int)((float)wide * box.height / fmaxf(box.width, 1));
        land->drift[i] = (KC_LandCloud){ KC_LandScale(land, &land->clouds, box, wide, tall, KC_LandHash(i, 2, seed, 40) < 0.5f),
                                         KC_LandHash(i, 3, seed, 40) * (float)(width + wide),
                                         (float)sky_h * (0.80f - 0.78f * high) - (float)tall / 2,
                                         0.6f + 4.0f * high * high };
    }
    // The ship that crosses, small
    if (land->ships.data != NULL) {
        float cell = (float)land->ships.width / 8;
        int   hull = (int)(KC_LandHash(3, 0, seed, 41) * 3) % 3, size = (int)fmaxf(10, (float)height * 0.06f);
        land->ship[0] = KC_LandScale(land, &land->ships, (Rectangle){ 0, (float)hull * cell, cell, cell }, size, size, false);
        land->ship[1] = KC_LandScale(land, &land->ships, (Rectangle){ 4 * cell, (float)hull * cell, cell, cell }, size, size, false);
    }
}
// < MAKE

// > FRAME
bool KC_LandFrame(KC_Land *land, double time)
{
    if (land->pixels == NULL) return false;
    int step = (int)floor(time * KC_LAND_FPS);
    if (step == land->step) return false;
    land->step = step;
    int w = land->width, h = land->height;
    memcpy(land->pixels, land->sky, sizeof(Color) * (size_t)w * (size_t)h);
    for (int i = 0; i < land->drift_count; i++) {
        KC_LandCloud *c = &land->drift[i];
        double span = (double)(w + c->image.width);
        float  x    = (float)fmod((double)c->x + (double)c->speed * time, span);
        KC_LandBlit(land->pixels, w, h, &c->image, (int)floorf(x) - c->image.width, (int)c->y, land->horizon);
    }
    // A ship now and then, across the sky behind the horizon's art
    double flight = fmod(time, KC_LAND_SHIP_S);
    int    which  = (int)(time / KC_LAND_SHIP_S);
    if (land->ship[0].data != NULL && flight < KC_LAND_SHIP_S * 0.4) {
        bool  left = KC_LandHash(which, 0, land->seed, 42) < 0.5f;
        float x    = (float)(flight / (KC_LAND_SHIP_S * 0.4)) * (float)(w + land->ship[0].width * 2) - (float)land->ship[0].width;
        float y    = (float)land->horizon * (0.12f + 0.3f * KC_LandHash(which, 1, land->seed, 42));
        KC_LandBlit(land->pixels, w, h, &land->ship[left ? 1 : 0], left ? w - (int)x : (int)x, (int)y, land->horizon);
    }
    // A flock now and then, in a V, flapping
    double flock = fmod(time + KC_LAND_SHIP_S / 2, KC_LAND_FLOCK_S);
    int    which_flock = (int)((time + KC_LAND_SHIP_S / 2) / KC_LAND_FLOCK_S);
    if (flock < KC_LAND_FLOCK_S * 0.6) {
        bool  left = KC_LandHash(which_flock, 0, land->seed, 43) < 0.5f;
        float run  = (float)(flock / (KC_LAND_FLOCK_S * 0.6)) * (float)(w + 60) - 30;
        float lead = left ? (float)w - run : run;
        float high = (float)land->horizon * (0.15f + 0.35f * KC_LandHash(which_flock, 1, land->seed, 43)) + 3 * sinf((float)time * 0.7f);
        int   birds = 3 + (int)(KC_LandHash(which_flock, 2, land->seed, 43) * 5);
        Color ink = land->palette[KC_LAND_GRASS];        // The shadows' indigo: darker than the deepest sky
        for (int b = 0; b < birds; b++) {
            // Behind the leader, on the two arms of the V
            int   rank = (b + 1) / 2, side = b % 2 ? 1 : -1;
            int   bx   = (int)lead + (left ? rank * 5 : -rank * 5), by = (int)high + side * rank * 3;
            bool  up   = ((step / 3) + b) % 2 == 0;
            int   wing[3][2] = { { -1, up ? -1 : 0 }, { 0, 0 }, { 1, up ? -1 : 0 } };
            for (int k = 0; k < 3; k++) {
                int px = bx + wing[k][0], py = by + wing[k][1];
                if (px >= 0 && px < w && py >= 0 && py < land->horizon) land->pixels[py * w + px] = ink;
            }
        }
    }
    int cycle = (step / 2) % KC_LAND_WATER_N;
    for (int i = 0; i < w * h; i++) {
        if (land->water[i])       land->pixels[i] = land->palette[KC_LAND_WATER + ((land->water[i] - 1 - cycle) % KC_LAND_WATER_N + KC_LAND_WATER_N) % KC_LAND_WATER_N];
        else if (land->land[i].a) land->pixels[i] = land->land[i];
    }
    return true;
}

void KC_LandFree(KC_Land *land)
{
    KC_LandFreeMade(land);
    Image *art[6] = { &land->backdrop, &land->trees, &land->clouds, &land->planet, &land->room, &land->ships };
    for (int i = 0; i < 6; i++) if (art[i]->data != NULL) UnloadImage(*art[i]);
    free(land->nearest);
    memset(land, 0, sizeof(*land));
}
// < FRAME

// > VORONOI
#define KC_PLATE_SIZE   84      // Side of the grid's square with one plate, in texels
#define KC_PLATE_JITTER 0.76f   // How far its center goes in it: 0 a grid, 1 anywhere (slivers)
#define KC_PLATE_EDGE   2.2f    // The seam and the lit or dark line by it
#define KC_PLATE_TONES  7

static const Color KC_PLATE_COLORS[3][KC_PLATE_TONES] = {
    // Teal, blue and ember; the first tone is the seam's
    { { 10, 17, 21, 255 }, { 18, 30, 35, 255 }, { 23, 39, 44, 255 }, { 29, 49, 54, 255 }, { 36, 60, 64, 255 }, { 45, 73, 76, 255 }, { 62, 95, 96, 255 } },
    { { 10, 17, 21, 255 }, { 19, 27, 40, 255 }, { 24, 35, 51, 255 }, { 30, 44, 62, 255 }, { 37, 54, 74, 255 }, { 46, 66, 87, 255 }, { 64, 88, 109, 255 } },
    { { 10, 17, 21, 255 }, { 36, 27, 27, 255 }, { 47, 34, 31, 255 }, { 59, 42, 36, 255 }, { 73, 52, 42, 255 }, { 90, 65, 50, 255 }, { 124, 91, 66, 255 } },
};

// 0 to 1, always the same for the same square of the grid
static float KC_PlateRandom(int column, int row, unsigned seed, unsigned what)
{
    unsigned hash = (unsigned)column * 374761393u + (unsigned)row * 668265263u + seed * 2246822519u + what * 3266489917u;
    hash = (hash ^ (hash >> 15)) * 2246822519u;
    hash = (hash ^ (hash >> 13)) * 3266489917u;
    return (float)((hash ^ (hash >> 16)) & 0xffff) / 65535.0f;
}

static Vector2 KC_PlateCenter(int column, int row, unsigned seed)
{
    return (Vector2){ ((float)column + 0.5f + (KC_PlateRandom(column, row, seed, 0) - 0.5f) * KC_PLATE_JITTER) * KC_PLATE_SIZE,
                      ((float)row    + 0.5f + (KC_PlateRandom(column, row, seed, 1) - 0.5f) * KC_PLATE_JITTER) * KC_PLATE_SIZE };
}

Image KC_WallpaperImage(int width, int height, unsigned seed)
{
    static const int dither[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    Image image     = GenImageColor(width, height, BLACK);
    Color *pixels   = (Color *)image.data;
    if (pixels == NULL) return image;
    for (int y = 0; y < height; y++) {
        Vector2 around[25];     // The centers around the square, two squares away at most
        for (int x = 0; x < width; x++) {
            int column = x / KC_PLATE_SIZE, row = y / KC_PLATE_SIZE, own = 0;
            if (x % KC_PLATE_SIZE == 0)
                for (int i = 0; i < 25; i++) around[i] = KC_PlateCenter(column + i % 5 - 2, row + i / 5 - 2, seed);
            float squared[25], closest = INFINITY;
            for (int i = 0; i < 25; i++) {
                float dx = around[i].x - (float)x, dy = around[i].y - (float)y;
                squared[i] = dx * dx + dy * dy;
                if (squared[i] < closest) {
                    closest = squared[i];
                    own = i;
                }
            }
            // The closest side, if it is near: how far, and how much it faces
            // the light (top left). It is (squared[i] - closest) / 2 / length
            // away, and the plates with a side in common are 3 squares apart at most
            float side = INFINITY, facing = 0;
            for (int i = 0; i < 25; i++) {
                if (i == own || squared[i] - closest > 2 * KC_PLATE_EDGE * 3 * KC_PLATE_SIZE) continue;
                float nx = around[i].x - around[own].x, ny = around[i].y - around[own].y;
                float length = sqrtf(nx * nx + ny * ny);
                float distance = (squared[i] - closest) / 2 / length;
                if (distance < side) {
                    side    = distance;
                    facing  = -(nx * 0.5f + ny * 0.86f) / length;
                }
            }
            int plate_column = column + own % 5 - 2, plate_row = row + own / 5 - 2;
            float kind  = KC_PlateRandom(plate_column, plate_row, seed, 2);
            int   ramp  = kind > 0.94f ? 2 : kind > 0.60f ? 1 : 0;
            // Each plate its tone, darker away from the light; whole tones, dithered
            float light = 1.9f + 1.7f * KC_PlateRandom(plate_column, plate_row, seed, 3)
                        - ((float)x - around[own].x + 1.7f * ((float)y - around[own].y)) / (KC_PLATE_SIZE * 1.9f);
            int tone = (int)floorf(light + ((float)dither[y & 3][x & 3] + 0.5f) / 16.0f);
            if (side < 1.0f)        tone = 0;
            else if (side < KC_PLATE_EDGE)   tone += facing > 0.25f ? 2 : facing < -0.25f ? -1 : 0;
            if (side >= 1.0f && tone < 1) tone = 1;
            if (tone >= KC_PLATE_TONES) tone = KC_PLATE_TONES - 1;
            pixels[y * width + x] = KC_PLATE_COLORS[ramp][tone];
        }
    }
    return image;
}
// < VORONOI
#endif
// < MODULE: WALLPAPER
