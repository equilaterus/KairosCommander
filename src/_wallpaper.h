#pragma once
// > MODULE: WALLPAPER
// The desk's background: the splash's landscape in pixel art, all of it made
// here, a new one for each seed, in the splash's own vivid colors. A blue sky
// that pales to the horizon, a cratered planet, heaped clouds, buttes of
// orange rock seen three-quarters (a sunlit side on the left, a purple shadow
// side on the right, strata and cracks across the front), pines and autumn
// trees, giant red mushrooms, a dense forest in the valley and a river down it
// between the near cliffs. Lit from the top left. Whole tones of a few ramps,
// dithered only where two meet, bluer the farther. Only raylib in it.
#include <math.h>
#include <stdlib.h>
#include "raylib.h"

// > INDEX
#define KC_WALLPAPER_PIXEL  3       // Screen pixels per texel at the least: make it this much smaller
Image   KC_WallpaperImage(int width, int height, unsigned seed);    // The caller unloads it

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

// The ramps, dark to light, after the splash's colors
static const Color KC_SCENE_SKY[]       = { { 22, 28, 84, 255 }, { 32, 48, 126, 255 }, { 44, 74, 168, 255 }, { 60, 106, 202, 255 }, { 88, 140, 224, 255 }, { 126, 172, 238, 255 }, { 170, 202, 246, 255 }, { 210, 226, 250, 255 } };
static const Color KC_SCENE_PLANET[]    = { { 40, 42, 104, 255 }, { 66, 76, 150, 255 }, { 100, 116, 192, 255 }, { 138, 158, 222, 255 }, { 178, 196, 240, 255 }, { 220, 228, 252, 255 } };
static const Color KC_SCENE_CLOUD[]     = { { 96, 92, 170, 255 }, { 128, 128, 200, 255 }, { 164, 168, 226, 255 }, { 202, 206, 244, 255 }, { 234, 236, 252, 255 }, { 255, 255, 255, 255 } };
static const Color KC_SCENE_ROCK[]      = { { 52, 30, 76, 255 }, { 86, 46, 104, 255 }, { 132, 64, 104, 255 }, { 176, 80, 72, 255 }, { 212, 108, 62, 255 }, { 236, 146, 80, 255 }, { 248, 186, 116, 255 }, { 252, 220, 160, 255 } };
static const Color KC_SCENE_PINE[]      = { { 10, 30, 34, 255 }, { 16, 54, 46, 255 }, { 28, 84, 54, 255 }, { 50, 116, 60, 255 }, { 92, 150, 64, 255 }, { 146, 182, 76, 255 } };
static const Color KC_SCENE_GOLD[]      = { { 78, 50, 22, 255 }, { 150, 102, 30, 255 }, { 210, 158, 44, 255 }, { 244, 210, 90, 255 } };
static const Color KC_SCENE_EMBER[]     = { { 80, 30, 26, 255 }, { 146, 58, 30, 255 }, { 204, 100, 38, 255 }, { 240, 152, 62, 255 } };
static const Color KC_SCENE_WATER[]     = { { 36, 64, 150, 255 }, { 60, 104, 200, 255 }, { 100, 156, 232, 255 }, { 170, 212, 248, 255 }, { 240, 250, 255, 255 } };
static const Color KC_SCENE_CAP[]       = { { 92, 18, 40, 255 }, { 148, 28, 44, 255 }, { 200, 46, 50, 255 }, { 232, 78, 66, 255 }, { 248, 126, 102, 255 } };
static const Color KC_SCENE_SPOT[]      = { { 196, 160, 160, 255 }, { 236, 214, 200, 255 }, { 255, 244, 230, 255 } };
static const Color KC_SCENE_STEM[]      = { { 90, 58, 76, 255 }, { 142, 102, 98, 255 }, { 196, 160, 128, 255 }, { 232, 208, 168, 255 } };
#define KC_RAMP(ramp)   ramp, (int)(sizeof(ramp) / sizeof(ramp[0]))

typedef struct {
    Color       *pixels;
    int         width, height;
    unsigned    seed;
    float       horizon;        // Where the sky meets the land, in texels
    float       river;          // The river's middle at the valley's top
    float       valley;         // The valley's top, where the river starts
    Color       haze;           // What the far things fade into
} KC_Scene;

// A layer of land seen from the front: its top in each column
typedef struct {
    float       base, height;   // Its lowest top and how high it rises over it, in heights of the scene
    float       block;          // The buttes' width, in heights of the scene; 0 rolling ground
    float       haze;           // 0 near, 1 lost in the haze
    float       valley;         // How much lower it is where the river goes
    float       trees;          // Trees in clumps on its tops, 0 to 1
    float       until;          // Drawn down to the next one's base (its top is never lower); 0 to the bottom
    unsigned    what;
} KC_Ridge;

// 0 to 1, always the same for the same arguments
static float KC_SceneHash(int x, int y, unsigned seed, unsigned what)
{
    unsigned hash = (unsigned)x * 374761393u + (unsigned)y * 668265263u + seed * 2246822519u + what * 3266489917u;
    hash = (hash ^ (hash >> 15)) * 2246822519u;
    hash = (hash ^ (hash >> 13)) * 3266489917u;
    return (float)((hash ^ (hash >> 16)) & 0xffff) / 65535.0f;
}

// Smooth value noise, 0 to 1
static float KC_SceneNoise(float x, float y, unsigned seed, unsigned what)
{
    float fx = floorf(x), fy = floorf(y);
    int   ix = (int)fx, iy = (int)fy;
    float tx = x - fx, ty = y - fy;
    tx = tx * tx * (3 - 2 * tx);
    ty = ty * ty * (3 - 2 * ty);
    float a = KC_SceneHash(ix, iy, seed, what),     b = KC_SceneHash(ix + 1, iy, seed, what);
    float c = KC_SceneHash(ix, iy + 1, seed, what), d = KC_SceneHash(ix + 1, iy + 1, seed, what);
    return a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty;
}

static float KC_SceneFbm(float x, float y, unsigned seed, unsigned what, int octaves)
{
    float sum = 0, amplitude = 0.5f, total = 0;
    for (int i = 0; i < octaves; i++) {
        sum         += amplitude * KC_SceneNoise(x, y, seed, what + (unsigned)i * 101u);
        total       += amplitude;
        amplitude   *= 0.5f;
        x *= 2.03f;
        y *= 2.03f;
    }
    return sum / total;
}

static float KC_SceneClamp(float value, float low, float high) { return value < low ? low : value > high ? high : value; }

// A whole tone of the ramp for `value` (0 its darkest), dithered only in a
// narrow seam where two tones meet
static Color KC_SceneTone(const Color *ramp, int count, float value, int x, int y)
{
    static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    float whole = floorf(value), part = KC_SceneClamp((value - whole - 0.5f) * 3.0f + 0.5f, 0, 1);
    int   tone  = (int)whole + (part > ((float)bayer[y & 3][x & 3] + 0.5f) / 16.0f ? 1 : 0);
    return ramp[tone < 0 ? 0 : tone >= count ? count - 1 : tone];
}

// Into the scene, faded `haze` toward its haze
static void KC_ScenePut(KC_Scene *scene, int x, int y, Color color, float haze)
{
    if (x < 0 || y < 0 || x >= scene->width || y >= scene->height) return;
    if (haze > 0) {
        color.r = (unsigned char)(color.r + (scene->haze.r - color.r) * haze);
        color.g = (unsigned char)(color.g + (scene->haze.g - color.g) * haze);
        color.b = (unsigned char)(color.b + (scene->haze.b - color.b) * haze);
    }
    scene->pixels[y * scene->width + x] = color;
}

// > SKY
static void KC_SceneSky(KC_Scene *scene)
{
    int count = (int)(sizeof(KC_SCENE_SKY) / sizeof(KC_SCENE_SKY[0]));
    for (int y = 0; y < scene->height; y++) {
        float value = (float)(count - 1) * powf(KC_SceneClamp((float)y / scene->horizon, 0, 1), 1.3f) + 0.3f;
        for (int x = 0; x < scene->width; x++) KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_SKY), value, x, y), 0);
    }
}

// Cratered and streaked, lit from the left, high on the right of the sky
static void KC_ScenePlanet(KC_Scene *scene)
{
    float h = (float)scene->height, radius = h * (0.12f + 0.05f * KC_SceneHash(1, 0, scene->seed, 40));
    float cx = (float)scene->width * (0.70f + 0.18f * KC_SceneHash(2, 0, scene->seed, 40));
    float cy = h * (0.15f + 0.06f * KC_SceneHash(3, 0, scene->seed, 40));
    for (int y = (int)(cy - radius) - 1; y <= (int)(cy + radius) + 1; y++)
        for (int x = (int)(cx - radius) - 1; x <= (int)(cx + radius) + 1; x++) {
            float nx = ((float)x + 0.5f - cx) / radius, ny = ((float)y + 0.5f - cy) / radius, d2 = nx * nx + ny * ny;
            if (d2 > 1) continue;
            float nz      = sqrtf(1 - d2);
            float light   = -0.62f * nx - 0.38f * ny + 0.68f * nz;
            // On the sphere: streaks along its latitude, darker maria, craters
            float sx      = nx / (nz + 0.35f), sy = ny / (nz + 0.35f);
            float streak  = KC_SceneNoise(sx * 1.5f, sy * 9, scene->seed, 41) - 0.5f;
            float maria   = KC_SceneFbm(sx * 2.2f + 9, sy * 2.2f, scene->seed, 42, 3) - 0.5f;
            float crater  = KC_SceneNoise(sx * 7, sy * 7, scene->seed, 43);
            float value   = 0.4f + 5.0f * KC_SceneClamp(light, 0, 1) + 0.9f * streak + 2.2f * maria
                          + (crater > 0.78f ? -0.9f : crater > 0.72f ? 0.7f : 0);
            if (d2 > 0.86f && light > 0.2f) value += 1.0f;     // The lit limb
            KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_PLANET), value, x, y), 0);
        }
}

// Cumulus: a heap of puffs on a flat base, shaded under and on the right,
// smaller and bluer toward the horizon
static void KC_SceneClouds(KC_Scene *scene)
{
    float h = (float)scene->height, w = (float)scene->width;
    int count = 5 + (int)(w / h * 3);
    for (int i = 0; i < count; i++) {
        float near  = ((float)i + KC_SceneHash(i, 0, scene->seed, 50)) / (float)count;
        float base  = scene->horizon - h * (0.05f + 0.40f * near);
        float size  = h * (0.022f + 0.05f * near);
        float span  = size * (3.0f + 4.0f * KC_SceneHash(i, 3, scene->seed, 50));
        float cx    = (KC_SceneHash(i, 1, scene->seed, 50) * 1.2f - 0.1f) * w;
        int   puffs = 5 + (int)(span / size * 1.3f);
        if (puffs > 16) puffs = 16;
        float px[16], py[16], pr[16], left = cx, right = cx, top = base;
        for (int j = 0; j < puffs; j++) {
            float along = (float)j / (float)(puffs - 1), heap = sinf(along * PI);
            pr[j] = size * (0.35f + 0.65f * heap) * (0.75f + 0.5f * KC_SceneHash(i, 10 + j, scene->seed, 51));
            px[j] = cx + (along - 0.5f) * span + (KC_SceneHash(i, 30 + j, scene->seed, 51) - 0.5f) * size * 0.6f;
            py[j] = base - pr[j] * 0.55f - heap * size * (0.2f + 0.6f * KC_SceneHash(i, 50 + j, scene->seed, 51));
            left  = fminf(left, px[j] - pr[j]);
            right = fmaxf(right, px[j] + pr[j]);
            top   = fminf(top, py[j] - pr[j]);
        }
        float tall = base - top;
        for (int y = (int)top; y <= (int)base; y++)
            for (int x = (int)left; x <= (int)right; x++) {
                // The puff in front: the one the pixel is deepest in, the later
                // (lower and nearer) ones first
                float best = 0, nx = 0, ny = 0;
                for (int j = 0; j < puffs; j++) {
                    float dx = ((float)x + 0.5f - px[j]) / pr[j], dy = ((float)y + 0.5f - py[j]) / pr[j];
                    float inside = 1 - sqrtf(dx * dx + dy * dy);
                    if (inside > best) { best = inside; nx = dx; ny = dy; }
                }
                if (best <= 0) continue;
                float low   = 1 - (base - (float)y) / tall;
                float value = 4.2f - 1.6f * ny - 1.1f * nx - 2.6f * low * low;
                KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_CLOUD), value, x, y), 0.35f * (1 - near));
            }
    }
}
// < SKY

// > TREES
// A pine of tiers, its left side in the sun
static void KC_ScenePine(KC_Scene *scene, float cx, float root, float tall, float haze)
{
    int   tiers = tall < 7 ? 2 : tall < 14 ? 3 : 4;
    float top   = root - tall;
    for (int y = (int)top; y <= (int)root; y++) {
        float down = ((float)y + 0.5f - top) / tall;
        float tier = fmodf(down * (float)tiers, 1.0f);
        float half = tall * (0.05f + 0.26f * down) * (0.55f + 0.45f * tier) + 0.3f;
        for (int x = (int)floorf(cx - half); x <= (int)floorf(cx + half); x++) {
            float across = ((float)x + 0.5f - cx) / (half + 0.5f);
            float value  = 3.2f - 1.9f * (across + 1) - 1.0f * tier + 0.6f * (1 - down);
            KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_PINE), value, x, y), haze);
        }
    }
}

// A round crown, green or in autumn's gold or ember
static void KC_SceneCrown(KC_Scene *scene, float cx, float root, float tall, int kind, float haze)
{
    float radius = tall * 0.42f, cy = root - radius;
    const Color *ramp = kind == 0 ? KC_SCENE_PINE + 1 : kind == 1 ? KC_SCENE_GOLD : KC_SCENE_EMBER;
    for (int y = (int)(cy - radius) - 1; y <= (int)(cy + radius); y++)
        for (int x = (int)(cx - radius) - 1; x <= (int)(cx + radius) + 1; x++) {
            float dx = ((float)x + 0.5f - cx) / radius, dy = ((float)y + 0.5f - cy) / radius;
            float edge = 1 - 0.35f * KC_SceneNoise((float)x * 0.9f, (float)y * 0.9f, scene->seed, 61);
            if (dx * dx + dy * dy > edge * edge) continue;
            float clump = KC_SceneNoise((float)x / 1.6f, (float)y / 1.6f, scene->seed, 62) - 0.5f;
            KC_ScenePut(scene, x, y, KC_SceneTone(ramp, 4, 1.9f - 1.3f * dx - 1.2f * dy + 1.2f * clump, x, y), haze);
        }
}

// Pines mostly, some crowns; `autumn` of them in gold and ember
static void KC_SceneTree(KC_Scene *scene, float cx, float root, float tall, float autumn, float haze, int id)
{
    float kind = KC_SceneHash(id, (int)root, scene->seed, 63);
    if (kind < autumn * 0.55f)      KC_SceneCrown(scene, cx, root, tall * 0.8f, 1, haze);
    else if (kind < autumn)         KC_SceneCrown(scene, cx, root, tall * 0.8f, 2, haze);
    else if (kind < autumn + 0.12f) KC_SceneCrown(scene, cx, root, tall * 0.8f, 0, haze);
    else                            KC_ScenePine(scene, cx, root, tall, haze);
}
// < TREES

// > LAND
// Where the river is at row y: its middle and half its width; false above it
static bool KC_SceneRiverAt(const KC_Scene *scene, float y, float *middle, float *half)
{
    float h = (float)scene->height;
    if (y < scene->valley) return false;
    float near = (y - scene->valley) / (h - scene->valley);
    *middle = scene->river + (float)scene->width * 0.08f * near
            + h * (0.008f + 0.07f * near) * sinf((y - scene->valley) / (h * (0.03f + 0.03f * near)) + (float)(scene->seed & 7));
    *half   = h * (0.005f + 0.085f * near * near);
    return true;
}

// The ridge's top in each column: buttes in a row (flat tops, steep sides,
// some spires and gaps), or rolling ground without `block`
static void KC_RidgeTops(const KC_Scene *scene, const KC_Ridge *ridge, float *top)
{
    float h = (float)scene->height, w = (float)scene->width;
    float level = 0.5f;
    int   x = 0, i = 0;
    while (x < scene->width) {
        float width = ridge->block > 0 ? h * ridge->block * (0.35f + 1.3f * KC_SceneHash(i, 0, scene->seed, ridge->what)) : w;
        float kind  = KC_SceneHash(i, 1, scene->seed, ridge->what);
        float rise  = level;
        if (kind < 0.22f)       { width *= 0.6f; rise = 0.04f + 0.12f * KC_SceneHash(i, 2, scene->seed, ridge->what); }   // A gap
        else if (kind < 0.34f)  { width *= 0.22f; rise = fminf(1.1f, level + 0.4f); }                                         // A spire
        else level = rise = KC_SceneClamp(level + (KC_SceneHash(i, 3, scene->seed, ridge->what) - 0.5f) * 1.1f, 0.25f, 1);
        // Lower where the river goes, a whole butte at a time
        float dx = ((float)x + width / 2 - scene->river) / (w * 0.2f);
        rise *= 1 - ridge->valley * expf(-dx * dx);
        for (int end = x + (int)fmaxf(2, width); x < end && x < scene->width; x++) {
            float r = rise;
            if (ridge->block <= 0) {
                float across = ((float)x - scene->river) / (w * 0.2f);
                r = (0.2f + 0.8f * KC_SceneFbm((float)x / (h * 0.25f), 0.5f, scene->seed, ridge->what, 3)) * (1 - ridge->valley * expf(-across * across));
            }
            // Weathered edges on its top
            r += 0.03f * (KC_SceneNoise((float)x / 3, 0.5f, scene->seed, ridge->what + 1) - 0.5f);
            top[x] = h * ridge->base - h * ridge->height * r;
        }
        i++;
    }
    // Cliffs not quite plumb: wider at their foot
    float *plumb = (float *)malloc(sizeof(float) * (size_t)scene->width);
    if (plumb == NULL) return;
    for (int c = 0; c < scene->width; c++) plumb[c] = top[c];
    int reach = (int)fmaxf(1, h * 0.02f);
    for (int c = 0; c < scene->width; c++)
        for (int d = -reach; d <= reach; d++)
            if (c + d >= 0 && c + d < scene->width) top[c] = fminf(top[c], plumb[c + d] + (float)abs(d) * 3.5f);
    free(plumb);
}

// Rock seen three-quarters from the left: a sunlit side by the left edges, a
// shadow side by the right ones, the front between them with its strata and
// cracks, darker toward its foot; a pale rim on its tops
static Color KC_RidgeRock(const KC_Scene *scene, const KC_Ridge *ridge, int x, int y, float below, int left, int right)
{
    float h     = (float)scene->height;
    float side  = fmaxf(2, h * 0.03f * (1 - 0.5f * ridge->haze));
    float depth = below / (h * ridge->height + 4);
    float value = 4.7f - 3.2f * powf(KC_SceneClamp(depth, 0, 1.4f), 0.8f);
    // Strata: bands a little tilted, a pale ledge on each
    float band_h = fmaxf(3, h * 0.016f);
    float layer  = ((float)y + 0.05f * (float)x + 2.5f * KC_SceneNoise((float)x / 18, 0.5f, scene->seed, ridge->what + 20)) / band_h;
    int   band   = (int)floorf(layer);
    float in     = (layer - (float)band) * band_h;
    value += 1.0f * (KC_SceneHash(band, 0, scene->seed, ridge->what + 21) - 0.5f);
    bool ledge = KC_SceneHash(band, 1, scene->seed, ridge->what + 21) < 0.45f;
    if (ledge && in < 1)            value += 0.9f;
    else if (ledge && in < 2)       value -= 0.5f;
    // Patches in the sun and in the shade, large
    value += 1.6f * (KC_SceneFbm((float)x / (h * 0.12f), (float)y / (h * 0.12f), scene->seed, ridge->what + 25, 2) - 0.5f);
    // Cracks down the front, a lit pixel on their right
    float cell_w = fmaxf(5, h * 0.045f);
    float u      = (float)x + 3.5f * KC_SceneNoise((float)y / 6, 0.5f, scene->seed, ridge->what + 22);
    int   cell   = (int)floorf(u / cell_w);
    float at     = u - (float)cell * cell_w;
    if (KC_SceneHash(cell, 0, scene->seed, ridge->what + 23) < 0.32f
        && KC_SceneNoise((float)cell * 3.1f, (float)y / (h * 0.06f), scene->seed, ridge->what + 24) > 0.42f) {
        if (at < 1)                 value -= 1.8f;
        else if (at < 2)            value += 0.5f;
    }
    if ((float)left < side)         value = 6.0f - 1.4f * depth + (in < 1 ? 0.6f : 0);
    else if ((float)right < side * 1.3f) value = 1.8f - 0.8f * depth + 0.6f * (KC_SceneNoise((float)x / 2, (float)y / 5, scene->seed, ridge->what + 26) - 0.5f);
    if (below < 1)                  value = (float)right < side * 1.3f ? 4.2f : 7.0f;
    return KC_SceneTone(KC_RAMP(KC_SCENE_ROCK), value, x, y);
}

static void KC_SceneRidge(KC_Scene *scene, const KC_Ridge *ridge)
{
    float h = (float)scene->height;
    float *top = (float *)malloc(sizeof(float) * (size_t)scene->width);
    int   *left = (int *)malloc(sizeof(int) * (size_t)scene->width);
    if (top == NULL || left == NULL) { free(top); free(left); return; }
    KC_RidgeTops(scene, ridge, top);
    int bottom = ridge->until > 0 && ridge->until < 1 ? (int)ceilf(h * ridge->until) : scene->height;
    int first  = scene->height;
    for (int x = 0; x < scene->width; x++) first = (int)fminf((float)first, ceilf(top[x]));
    for (int y = first < 0 ? 0 : first; y < bottom; y++) {
        // How far each rock pixel of this row is from the air on its left and right
        int run = 0;
        for (int x = 0; x < scene->width; x++) {
            run = (float)y >= top[x] ? run + 1 : 0;
            left[x] = run - 1;
        }
        run = 0;
        for (int x = scene->width - 1; x >= 0; x--) {
            if ((float)y < top[x]) { run = 0; continue; }
            run++;
            Color color;
            if (ridge->block > 0) {
                // Rock that goes on past the picture's edge has no side there
                int from_left = left[x] == x ? 1000 : left[x], from_right = run - 1 == scene->width - 1 - x ? 1000 : run - 1;
                color = KC_RidgeRock(scene, ridge, x, y, (float)y - top[x], from_left, from_right);
            }
            else {
                float value = 2.0f + 1.6f * (KC_SceneFbm((float)x / 4, (float)y / 2.5f, scene->seed, ridge->what + 20, 2) - 0.5f) - fminf(1.0f, ((float)y - top[x]) / (h * 0.2f));
                color = KC_SceneTone(KC_RAMP(KC_SCENE_PINE), value, x, y);
            }
            KC_ScenePut(scene, x, y, color, ridge->haze);
        }
    }
    // Trees on its flat tops, in clumps
    float size = h * (0.016f + 0.045f * (1 - ridge->haze) * (1 - ridge->haze));
    int   step = (int)fmaxf(1, size * 0.28f);
    for (int x = 0; ridge->trees > 0 && x < scene->width; x += step) {
        float clump = KC_SceneNoise((float)x / (h * 0.06f), 0.5f, scene->seed, ridge->what + 30);
        if (clump < 1 - ridge->trees || KC_SceneHash(x, 0, scene->seed, ridge->what + 31) < 0.25f) continue;
        int reach = (int)(size * 0.3f), l = x - reach < 0 ? 0 : x - reach, r = x + reach >= scene->width ? scene->width - 1 : x + reach;
        if (fabsf(top[l] - top[x]) > 2 || fabsf(top[r] - top[x]) > 2) continue;
        float cx   = (float)x + KC_SceneHash(x, 1, scene->seed, ridge->what + 31) * (float)step;
        float tall = size * (0.55f + 0.6f * KC_SceneHash(x, 2, scene->seed, ridge->what + 31));
        KC_SceneTree(scene, cx, top[x] + 1 + KC_SceneHash(x, 3, scene->seed, ridge->what + 31) * 2, tall, 0.3f, ridge->haze, x);
    }
    free(top);
    free(left);
}

// The valley's floor: a dense forest, back to front, bigger nearer, and the
// river through it
static void KC_SceneForest(KC_Scene *scene, float from, float haze)
{
    float h = (float)scene->height, w = (float)scene->width;
    for (int y = (int)from; y < scene->height; y++)
        for (int x = 0; x < scene->width; x++) {
            float value = 1.6f + 1.4f * (KC_SceneFbm((float)x / 5, (float)y / 3, scene->seed, 70, 2) - 0.5f);
            KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_PINE), value, x, y), haze);
        }
    // The river
    for (int y = (int)from; y < scene->height; y++) {
        float middle, half;
        if (!KC_SceneRiverAt(scene, (float)y, &middle, &half)) continue;
        float near = ((float)y - from) / (h - from);
        for (int x = (int)(middle - half) - 1; x <= (int)(middle + half) + 1; x++) {
            float across = fabsf(((float)x + 0.5f - middle) / (half + 0.5f));
            if (across > 1.1f) continue;
            float glint  = KC_SceneNoise((float)x / (h * 0.025f), (float)y / (h * 0.004f), scene->seed, 80);
            float value  = 1.6f + 0.6f * near - 1.0f * across * across + (glint > 0.70f ? 2.6f : glint > 0.62f ? 1.0f : 0);
            if (across > 0.92f) value = 4.2f;       // Foam on its banks
            KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_WATER), value, x, y), haze * (1 - near));
        }
    }
    // The trees, row by row, never in the river
    for (float y = from - h * 0.01f; y < h + h * 0.05f;) {
        float near = KC_SceneClamp((y - from) / (h - from), 0, 1);
        float size = h * (0.028f + 0.05f * near);
        float gap  = fmaxf(1, size * 0.42f);
        float middle = -1000, half = 0;
        KC_SceneRiverAt(scene, y, &middle, &half);
        for (float x = -gap * KC_SceneHash((int)y, 0, scene->seed, 71); x < w + gap; x += gap) {
            int id = (int)(x * 7 + y * 131);
            float cx = x + (KC_SceneHash(id, 1, scene->seed, 72) - 0.5f) * gap;
            if (fabsf(cx - middle) < half + size * 0.25f) continue;
            if (KC_SceneHash(id, 2, scene->seed, 72) < 0.15f) continue;   // A clearing
            float tall = size * (0.7f + 0.6f * KC_SceneHash(id, 3, scene->seed, 72));
            KC_SceneTree(scene, cx, y + (KC_SceneHash(id, 4, scene->seed, 72) - 0.5f) * gap * 0.6f, tall, 0.32f, haze * (1 - near), id);
        }
        y += fmaxf(1, size * 0.3f);
    }
}

// Giant: a red umbrella with pale spots on a stem that flares at its foot
static void KC_SceneMushroom(KC_Scene *scene, float cx, float base, float size, float haze)
{
    float neck = base - size * 1.4f;
    for (int y = (int)neck; y <= (int)base; y++) {
        float down = ((float)y - neck) / (base - neck);
        float half = size * (0.13f + 0.05f * down + 0.34f * powf(down, 4));
        for (int x = (int)floorf(cx - half); x <= (int)floorf(cx + half); x++) {
            float across = ((float)x + 0.5f - cx) / half;
            float fiber  = KC_SceneNoise((float)x / 1.4f, (float)y / (size * 0.25f), (unsigned)cx, 73) - 0.5f;
            KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_STEM), 2.2f - 1.7f * across + 1.2f * fiber - (down < 0.12f ? 1.2f : 0), x, y), haze);
        }
    }
    float rx = size * 1.15f, ry = size * 0.55f, cy = neck + size * 0.10f, droop = size * 0.14f, gills = size * 0.10f;
    for (int y = (int)(cy - ry) - 1; y <= (int)(cy + droop + gills) + 1; y++)
        for (int x = (int)(cx - rx) - 1; x <= (int)(cx + rx) + 1; x++) {
            float nx = ((float)x + 0.5f - cx) / rx, ax = fabsf(nx);
            if (ax > 1) continue;
            float dome = cy - ry * powf(1 - powf(ax, 2.4f), 0.55f);   // Its top
            float rim  = cy + droop * powf(ax, 3);                     // The edge, drooping out
            float fy   = (float)y + 0.5f;
            if (fy < dome) continue;
            if (fy > rim) {
                // The gills under it, between the rim and the stem
                if (fy > rim + gills * (1 - ax) * 1.5f || ax < 0.12f) continue;
                KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_STEM), 0.5f + ((x & 1) ? 0.8f : 0) - 0.3f * nx, x, y), haze);
                continue;
            }
            float ny    = (fy - cy) / ry;
            float nz    = sqrtf(fmaxf(0, 1 - ax * ax - fminf(1, ny * ny)));
            float light = -0.55f * nx - 0.55f * ny + 0.62f * nz;
            // Round spots on a jittered grid
            float gu = (float)x / (size * 0.22f), gv = (float)y / (size * 0.16f), spot = 9;
            for (int j = -1; j <= 1; j++)
                for (int i = -1; i <= 1; i++) {
                    int   ci = (int)floorf(gu) + i, cj = (int)floorf(gv) + j;
                    float sx = (float)ci + KC_SceneHash(ci, cj, (unsigned)cx, 74), sy = (float)cj + KC_SceneHash(ci, cj, (unsigned)cx, 75);
                    float r  = 0.18f + 0.22f * KC_SceneHash(ci, cj, (unsigned)cx, 76);
                    spot = fminf(spot, sqrtf((gu - sx) * (gu - sx) + (gv - sy) * (gv - sy)) / r);
                }
            Color color = spot < 1 && fy < rim - 1 ? KC_SceneTone(KC_RAMP(KC_SCENE_SPOT), 0.6f + 2.2f * light, x, y)
                                                   : KC_SceneTone(KC_RAMP(KC_SCENE_CAP), 0.4f + 4.6f * light - (fy > rim - 1.5f ? 1.2f : 0), x, y);
            KC_ScenePut(scene, x, y, color, haze);
        }
}
// < LAND

Image KC_WallpaperImage(int width, int height, unsigned seed)
{
    Image image = GenImageColor(width, height, BLACK);
    if (image.data == NULL || width < 8 || height < 8) return image;
    float h = (float)height, w = (float)width;
    KC_Scene scene = { .pixels = (Color *)image.data, .width = width, .height = height, .seed = seed,
                       .horizon = h * 0.56f, .valley = h * 0.70f, .river = w * (0.44f + 0.20f * KC_SceneHash(0, 0, seed, 90)),
                       .haze = { 146, 160, 226, 255 } };
    KC_SceneSky(&scene);
    KC_ScenePlanet(&scene);
    KC_SceneClouds(&scene);
    KC_SceneRidge(&scene, &(KC_Ridge){ .base = 0.57f, .height = 0.09f, .block = 0.30f, .haze = 0.62f, .until = 0.60f, .what = 100 });
    KC_SceneRidge(&scene, &(KC_Ridge){ .base = 0.61f, .height = 0.22f, .block = 0.24f, .haze = 0.24f, .trees = 0.35f, .valley = 0.3f, .until = 0.67f, .what = 200 });
    // Mushrooms away from the river, the second smaller and farther
    float side = (scene.river > w * 0.54f ? 0.12f : 0.72f) + 0.16f * KC_SceneHash(1, 0, seed, 90);
    KC_SceneMushroom(&scene, w * side + (side < 0.5f ? 1 : -1) * h * 0.45f, h * 0.63f, h * 0.055f, 0.38f);
    KC_SceneMushroom(&scene, w * side, h * 0.66f, h * 0.14f, 0.12f);
    KC_SceneRidge(&scene, &(KC_Ridge){ .base = 0.68f, .height = 0.10f, .block = 0.20f, .haze = 0.18f, .trees = 0.5f, .valley = 0.7f, .until = 0.70f, .what = 300 });
    KC_SceneForest(&scene, scene.valley, 0.12f);
    KC_SceneRidge(&scene, &(KC_Ridge){ .base = 1.04f, .height = 0.40f, .block = 0.36f, .trees = 0.45f, .valley = 0.95f, .what = 500 });
    return image;
}
#endif
// < MODULE: WALLPAPER
