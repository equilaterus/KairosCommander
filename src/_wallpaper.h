#pragma once
// > MODULE: WALLPAPER
// The desk's background: the splash's landscape in pixel art, all of it made
// here, a new one for each seed. A sky that pales to the horizon, a banded
// planet, puffy clouds, flat-topped mesas of orange rock with purple shadows
// and pines on them, giant red mushrooms, a forest in the valley and a river
// down it between the near cliffs. Whole tones of a few ramps, dithered only
// where two meet, hazier the farther; dimmed at the end so the windows stay in
// front. Only raylib in it.
#include <math.h>
#include <stdlib.h>
#include "raylib.h"

// > INDEX
#define KC_WALLPAPER_PIXEL  3       // Screen pixels per texel at the least: make it this much smaller
Image   KC_WallpaperImage(int width, int height, unsigned seed);    // The caller unloads it

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

#define KC_SCENE_DIM    0.66f   // The whole scene, against the windows over it,
#define KC_SCENE_KNEE   92.0f   // and above this its lights less again (0 to 255)
#define KC_SCENE_SOFT   0.40f
#define KC_SCENE_LEVELS 3.0f    // Of the mesas' terraces

// The ramps, dark to light, after the splash's colors
static const Color KC_SCENE_SKY[]       = { { 20, 24, 66, 255 }, { 28, 38, 98, 255 }, { 40, 58, 134, 255 }, { 58, 84, 170, 255 }, { 84, 114, 198, 255 }, { 120, 146, 218, 255 }, { 162, 176, 230, 255 }, { 194, 196, 238, 255 } };
static const Color KC_SCENE_PLANET[]    = { { 30, 34, 84, 255 }, { 50, 62, 126, 255 }, { 76, 94, 166, 255 }, { 110, 130, 200, 255 }, { 150, 166, 222, 255 }, { 196, 204, 240, 255 } };
static const Color KC_SCENE_CLOUD[]     = { { 94, 96, 166, 255 }, { 130, 132, 200, 255 }, { 172, 172, 224, 255 }, { 214, 212, 240, 255 }, { 246, 244, 252, 255 } };
static const Color KC_SCENE_ROCK[]      = { { 44, 30, 66, 255 }, { 74, 44, 90, 255 }, { 112, 58, 96, 255 }, { 156, 78, 82, 255 }, { 198, 106, 66, 255 }, { 226, 144, 84, 255 }, { 244, 190, 124, 255 } };
static const Color KC_SCENE_PINE[]      = { { 12, 26, 34, 255 }, { 20, 46, 44, 255 }, { 34, 74, 50, 255 }, { 64, 104, 54, 255 }, { 104, 132, 60, 255 } };
static const Color KC_SCENE_AUTUMN[]    = { { 66, 36, 34, 255 }, { 124, 66, 32, 255 }, { 184, 108, 40, 255 }, { 226, 158, 60, 255 } };
static const Color KC_SCENE_WATER[]     = { { 34, 48, 116, 255 }, { 58, 86, 168, 255 }, { 100, 136, 210, 255 }, { 162, 190, 236, 255 }, { 228, 236, 250, 255 } };
static const Color KC_SCENE_CAP[]       = { { 70, 18, 42, 255 }, { 124, 26, 44, 255 }, { 176, 40, 48, 255 }, { 214, 68, 60, 255 }, { 238, 116, 94, 255 } };
static const Color KC_SCENE_SPOT[]      = { { 176, 150, 150, 255 }, { 212, 196, 188, 255 }, { 242, 230, 216, 255 } };
static const Color KC_SCENE_STEM[]      = { { 80, 56, 70, 255 }, { 128, 92, 90, 255 }, { 180, 142, 118, 255 }, { 220, 192, 158, 255 } };
#define KC_RAMP(ramp)   ramp, (int)(sizeof(ramp) / sizeof(ramp[0]))

typedef struct {
    Color       *pixels;
    int         width, height;
    unsigned    seed;
    float       horizon;        // Where the sky meets the land, in texels
    float       river;          // The river's middle at the valley's top
    Color       haze;           // What the far things fade into
} KC_Scene;

// A layer of land seen from the front: its top in each column
typedef struct {
    float       base, height;   // Its lowest top and how high it rises over it, in heights of the scene
    float       width;          // Of its hills, in heights of the scene
    float       mesa;           // How flat its tops and how steep its sides: 0 rounded hills
    float       haze;           // 0 near, 1 lost in the haze
    float       valley;         // How much lower it is where the river goes
    float       trees;          // Pines on its tops, 0 to 1
    bool        forest;         // Its ground is the forest's and not rock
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
    float whole = floorf(value), part = KC_SceneClamp((value - whole - 0.5f) * 2.5f + 0.5f, 0, 1);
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
        float value = (float)(count - 1) * powf(KC_SceneClamp((float)y / scene->horizon, 0, 1), 0.8f);
        for (int x = 0; x < scene->width; x++) KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_SKY), value, x, y), 0);
    }
}

// Banded, lit from the top left, on the right of the sky
static void KC_ScenePlanet(KC_Scene *scene)
{
    float h = (float)scene->height, radius = h * (0.13f + 0.05f * KC_SceneHash(1, 0, scene->seed, 40));
    float cx = (float)scene->width * (0.70f + 0.16f * KC_SceneHash(2, 0, scene->seed, 40));
    float cy = h * (0.15f + 0.05f * KC_SceneHash(3, 0, scene->seed, 40));
    for (int y = (int)(cy - radius); y <= (int)(cy + radius); y++)
        for (int x = (int)(cx - radius); x <= (int)(cx + radius); x++) {
            float nx = ((float)x + 0.5f - cx) / radius, ny = ((float)y + 0.5f - cy) / radius, d2 = nx * nx + ny * ny;
            if (d2 > 1) continue;
            float nz    = sqrtf(1 - d2);
            float light = -0.55f * nx - 0.45f * ny + 0.70f * nz;
            float bands = KC_SceneNoise(0.5f, ny * 7 + 0.8f * KC_SceneNoise(nx * 3, ny * 3, scene->seed, 42), scene->seed, 41);
            float value = 0.6f + 4.4f * light + 1.6f * (bands - 0.5f) - (d2 > 0.93f ? 0.8f : 0);
            KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_PLANET), value, x, y), 0.15f);
        }
}

// Puffs on a flat base, smaller and hazier toward the horizon
static void KC_SceneClouds(KC_Scene *scene)
{
    float h = (float)scene->height, w = (float)scene->width;
    int count = 4 + (int)(w / h * 4);
    for (int i = 0; i < count; i++) {
        float near  = ((float)i + KC_SceneHash(i, 0, scene->seed, 50)) / (float)count;
        float base  = scene->horizon - h * (0.03f + 0.36f * near);
        float size  = h * (0.012f + 0.034f * near);
        float cx    = (KC_SceneHash(i, 1, scene->seed, 50) * 1.2f - 0.1f) * w;
        int   puffs = 3 + (int)(KC_SceneHash(i, 2, scene->seed, 50) * 5);
        float px[8], py[8], pr[8], left = cx, right = cx, top = base;
        for (int j = 0; j < puffs; j++) {
            float middle = 1 - fabsf((float)j - (float)(puffs - 1) / 2) / ((float)puffs / 2 + 0.5f);
            pr[j] = size * (0.55f + 0.5f * middle + 0.35f * KC_SceneHash(i, 10 + j, scene->seed, 51));
            px[j] = cx + ((float)j - (float)(puffs - 1) / 2) * size * 1.05f + (KC_SceneHash(i, 20 + j, scene->seed, 51) - 0.5f) * size * 0.5f;
            py[j] = base - pr[j] * 0.35f - middle * size * 0.5f;
            left  = fminf(left, px[j] - pr[j]);
            right = fmaxf(right, px[j] + pr[j]);
            top   = fminf(top, py[j] - pr[j]);
        }
        for (int y = (int)top; y <= (int)base; y++)
            for (int x = (int)left; x <= (int)right; x++) {
                float best = 0, nx = 0, ny = 0;
                for (int j = 0; j < puffs; j++) {
                    float dx = ((float)x + 0.5f - px[j]) / pr[j], dy = ((float)y + 0.5f - py[j]) / pr[j];
                    float inside = 1 - sqrtf(dx * dx + dy * dy);
                    if (inside > best) { best = inside; nx = dx; ny = dy; }
                }
                if (best <= 0) continue;
                float value = 2.4f - 1.9f * ny - 0.7f * nx - ((float)y > base - 1.5f ? 1.2f : 0);
                KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_CLOUD), value, x, y), 0.45f * (1 - near));
            }
    }
}
// < SKY

// > LAND
static void KC_ScenePine(KC_Scene *scene, float cx, float root, float height, float haze)
{
    for (int y = (int)(root - height); y <= (int)root; y++) {
        float down = ((float)y - (root - height)) / height;
        // Three tiers, each wider at its foot
        float tier = fmodf(down * 3.0f, 1.0f), half = height * (0.06f + 0.16f * down) * (0.6f + 0.4f * tier);
        for (int x = (int)floorf(cx - half); x <= (int)ceilf(cx + half); x++) {
            float across = ((float)x + 0.5f - cx) / (half + 0.5f);
            KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_PINE), 1.8f - 1.4f * across + 0.6f * tier, x, y), haze);
        }
    }
}

// A round tree with its autumn leaves
static void KC_SceneLeafy(KC_Scene *scene, float cx, float root, float height, float haze)
{
    float radius = height * 0.34f, cy = root - radius;
    for (int y = (int)(cy - radius); y <= (int)root; y++)
        for (int x = (int)(cx - radius); x <= (int)(cx + radius); x++) {
            float dx = ((float)x + 0.5f - cx) / radius, dy = ((float)y + 0.5f - cy) / radius;
            if (dx * dx + dy * dy > 1 - 0.6f * KC_SceneHash(x, y, scene->seed, 60)) continue;
            KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_AUTUMN), 1.9f - 1.2f * dx - 1.2f * dy, x, y), haze);
        }
}

static void KC_SceneRidge(KC_Scene *scene, const KC_Ridge *ridge)
{
    float h = (float)scene->height, w = (float)scene->width;
    float *top = (float *)malloc(sizeof(float) * (size_t)scene->width);
    if (top == NULL) return;
    for (int x = 0; x < scene->width; x++) {
        float u     = (float)x / (h * ridge->width);
        float n     = KC_SceneFbm(u, 0.5f, scene->seed, ridge->what, 3);
        // Terraces: whole levels with steep steps between them
        float level = KC_SceneClamp((n - 0.28f) / 0.44f, 0, 0.999f) * KC_SCENE_LEVELS, whole = floorf(level);
        float plate = ridge->mesa > 0 ? (whole + KC_SceneClamp((level - whole - 0.5f) * ridge->mesa + 0.5f, 0, 1)) / KC_SCENE_LEVELS : n;
        float rise  = 0.85f * plate + 0.15f * n + 0.05f * KC_SceneFbm(u * 9, 3.5f, scene->seed, ridge->what + 7, 2);
        float dx    = ((float)x - scene->river) / (w * 0.22f);
        rise *= 1 - ridge->valley * expf(-dx * dx);
        top[x] = h * ridge->base - h * ridge->height * rise;
    }
    float column = fmaxf(2, h * 0.014f);
    int   bottom = ridge->until > 0 && h * ridge->until < h ? (int)ceilf(h * ridge->until) : scene->height;
    for (int x = 0; x < scene->width; x++)
        for (int y = (int)ceilf(top[x]); y < bottom; y++) {
            float below = (float)y - top[x];
            Color color;
            if (ridge->forest) {
                float value = 1.6f + 1.4f * KC_SceneFbm((float)x / (h * 0.02f), (float)y / (h * 0.01f), scene->seed, ridge->what + 20, 2) - fminf(1.2f, below / (h * 0.12f));
                color = KC_SceneTone(KC_RAMP(KC_SCENE_PINE), value, x, y);
            } else {
                // Columns of rock with a lit and a shaded side, strata across
                // them, sunlit and shaded patches, darker toward its foot
                float u      = (float)x / column + 1.2f * KC_SceneNoise((float)y / (column * 4), 0.5f, scene->seed, ridge->what + 21);
                float part   = u - floorf(u);
                float edge   = part < 0.2f ? 0.9f : part > 0.8f ? -0.9f : 0;
                float shaft  = KC_SceneHash((int)floorf(u), (int)((float)y / (column * 6)), scene->seed, ridge->what + 22) - 0.5f;
                float strata = KC_SceneNoise((float)x / (h * 0.2f), (float)y / (h * 0.011f), scene->seed, ridge->what + 23) - 0.5f;
                float patch  = KC_SceneFbm((float)x / (h * 0.14f), (float)y / (h * 0.14f), scene->seed, ridge->what + 24, 2) - 0.5f;
                float value  = 3.5f + edge + 0.8f * shaft + 1.4f * strata + 3.4f * patch - 3.2f * below / (h * (ridge->height + 0.05f));
                if (below < 1.5f) value = 5.6f;
                color = KC_SceneTone(KC_RAMP(KC_SCENE_ROCK), value, x, y);
            }
            KC_ScenePut(scene, x, y, color, ridge->haze);
        }
    // Trees on its flat tops: pines, and some in autumn
    float size = h * (0.016f + 0.04f * (1 - ridge->haze) * (1 - ridge->haze));
    int   step = (int)fmaxf(1, size * 0.32f);
    for (int x = 0; ridge->trees > 0 && x < scene->width; x += step) {
        if (KC_SceneHash(x, 0, scene->seed, ridge->what + 30) > ridge->trees) continue;
        int   reach = (int)(size * 0.3f), left = x - reach < 0 ? 0 : x - reach, right = x + reach >= scene->width ? scene->width - 1 : x + reach;
        if (fabsf(top[left] - top[x]) > size * 0.35f || fabsf(top[right] - top[x]) > size * 0.35f) continue;
        float cx = (float)x + KC_SceneHash(x, 1, scene->seed, ridge->what + 30) * (float)step;
        float tall = size * (0.6f + 0.6f * KC_SceneHash(x, 2, scene->seed, ridge->what + 30));
        float root = top[x] + size * 0.25f + (ridge->forest ? size * 2.2f * KC_SceneHash(x, 3, scene->seed, ridge->what + 30) : 0);
        if (KC_SceneHash(x, 4, scene->seed, ridge->what + 30) < 0.12f) KC_SceneLeafy(scene, cx, root, tall * 0.8f, ridge->haze);
        else KC_ScenePine(scene, cx, root, tall, ridge->haze);
    }
    free(top);
}

// Giant, a red cap with pale spots on a stem that flares at its foot
static void KC_SceneMushroom(KC_Scene *scene, float cx, float base, float size, float haze)
{
    float neck = base - size * 1.35f;
    for (int y = (int)neck; y <= (int)base; y++) {
        float down = ((float)y - neck) / (base - neck);
        float half = size * (0.10f + 0.04f * down + 0.26f * powf(down, 4));
        for (int x = (int)(cx - half); x <= (int)(cx + half); x++) {
            float across = ((float)x + 0.5f - cx) / half;
            float fiber  = KC_SceneNoise((float)x / 1.5f, (float)y / (size * 0.3f), (unsigned)cx, 70) - 0.5f;
            KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_STEM), 1.9f - 1.6f * across + fiber, x, y), haze);
        }
    }
    float rx = size * 1.05f, ry = size * 0.46f, gills = size * 0.10f, cy = neck + size * 0.06f;
    for (int y = (int)(cy - ry); y <= (int)(cy + gills); y++)
        for (int x = (int)(cx - rx); x <= (int)(cx + rx); x++) {
            float nx = ((float)x + 0.5f - cx) / rx, ny = ((float)y + 0.5f - cy) / ry;
            if ((float)y > cy) {
                // Its underside, narrower lower down
                if (fabsf(nx) > 1 - 0.6f * ((float)y - cy) / gills) continue;
                KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_STEM), 0.6f + 0.6f * ((x & 1) ? 1.0f : 0.0f) - 0.4f * nx, x, y), haze);
                continue;
            }
            float d2 = nx * nx + ny * ny;
            if (d2 > 1) continue;
            float light = -0.5f * nx - 0.6f * ny + 0.62f * sqrtf(1 - d2);
            float spot  = KC_SceneNoise((float)x / (size * 0.08f), (float)y / (size * 0.06f), (unsigned)cx, 71);
            Color color = spot > 0.74f ? KC_SceneTone(KC_RAMP(KC_SCENE_SPOT), 0.4f + 2.4f * light, x, y)
                                       : KC_SceneTone(KC_RAMP(KC_SCENE_CAP), 0.4f + 4.2f * light, x, y);
            KC_ScenePut(scene, x, y, color, haze);
        }
}

// Down from the valley's top, wider and winding as it comes near
static void KC_SceneRiver(KC_Scene *scene, float from)
{
    float h = (float)scene->height;
    for (int y = (int)from; y < scene->height; y++) {
        float near   = ((float)y - from) / (h - from);
        float middle = scene->river + (float)scene->width * 0.10f * near
                     + h * (0.01f + 0.06f * near) * sinf(((float)y - from) / (h * 0.035f) + (float)(scene->seed & 7));
        float half   = h * (0.004f + 0.07f * near * near);
        for (int x = (int)(middle - half); x <= (int)(middle + half); x++) {
            float across = fabsf(((float)x + 0.5f - middle) / (half + 0.5f));
            float glint  = KC_SceneNoise((float)x / (h * 0.02f), (float)y / (h * 0.003f), scene->seed, 80);
            float value  = 1.4f + 0.8f * near - 1.2f * across * across + (glint > 0.72f ? 2.5f : 0);
            KC_ScenePut(scene, x, y, KC_SceneTone(KC_RAMP(KC_SCENE_WATER), value, x, y), 0.25f * (1 - near));
        }
    }
}
// < LAND

Image KC_WallpaperImage(int width, int height, unsigned seed)
{
    Image image = GenImageColor(width, height, BLACK);
    if (image.data == NULL || width < 8 || height < 8) return image;
    float h = (float)height, w = (float)width;
    KC_Scene scene = { .pixels = (Color *)image.data, .width = width, .height = height, .seed = seed,
                       .horizon = h * 0.56f, .river = w * (0.48f + 0.16f * KC_SceneHash(0, 0, seed, 90)),
                       .haze = { 150, 158, 218, 255 } };
    KC_SceneSky(&scene);
    KC_ScenePlanet(&scene);
    KC_SceneClouds(&scene);
    KC_SceneRidge(&scene, &(KC_Ridge){ .base = 0.57f, .height = 0.09f, .width = 0.22f, .mesa = 3, .haze = 0.66f, .until = 0.60f, .what = 100 });
    KC_SceneRidge(&scene, &(KC_Ridge){ .base = 0.60f, .height = 0.24f, .width = 0.34f, .mesa = 7, .haze = 0.30f, .trees = 0.25f, .valley = 0.3f, .until = 0.67f, .what = 200 });
    // Mushrooms away from the river, the second smaller and farther
    float side = (scene.river > w * 0.56f ? 0.14f : 0.72f) + 0.14f * KC_SceneHash(1, 0, seed, 90);
    KC_SceneMushroom(&scene, w * side, h * 0.64f, h * 0.13f, 0.18f);
    KC_SceneMushroom(&scene, w * side + (side < 0.5f ? 1 : -1) * h * 0.42f, h * 0.62f, h * 0.06f, 0.36f);
    KC_SceneRidge(&scene, &(KC_Ridge){ .base = 0.67f, .height = 0.10f, .width = 0.26f, .mesa = 6, .haze = 0.22f, .trees = 0.55f, .valley = 0.6f, .until = 0.70f, .what = 300 });
    KC_SceneRidge(&scene, &(KC_Ridge){ .base = 0.70f, .height = 0.02f, .width = 0.08f, .haze = 0.08f, .trees = 1, .forest = true, .what = 400 });
    KC_SceneRiver(&scene, h * 0.70f);
    KC_SceneRidge(&scene, &(KC_Ridge){ .base = 1.04f, .height = 0.44f, .width = 0.50f, .mesa = 8, .trees = 0.5f, .valley = 0.9f, .what = 500 });
    for (int i = 0; i < width * height; i++) {
        Color *pixel = &scene.pixels[i];
        float most   = fmaxf((float)pixel->r, fmaxf((float)pixel->g, (float)pixel->b)) * KC_SCENE_DIM;
        float scale  = KC_SCENE_DIM * (most > KC_SCENE_KNEE ? (KC_SCENE_KNEE + (most - KC_SCENE_KNEE) * KC_SCENE_SOFT) / most : 1);
        pixel->r = (unsigned char)(pixel->r * scale);
        pixel->g = (unsigned char)(pixel->g * scale);
        pixel->b = (unsigned char)(pixel->b * scale);
    }
    return image;
}
#endif
// < MODULE: WALLPAPER
