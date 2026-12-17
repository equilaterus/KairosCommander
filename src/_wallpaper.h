#pragma once
// > MODULE: WALLPAPER
// The desk's background: Voronoi plates in pixel art, after ImKairos's
// wallpaper (examples/voronoi.h). Quieter than the windows over it: the
// chrome's teal, dark, with few tones, a lit side and a seam on each plate, and
// some plates in the orange of the controls. Only raylib in it.
#include <math.h>
#include "raylib.h"

// > INDEX
Image   KC_WallpaperImage(int width, int height, unsigned seed);    // The caller unloads it

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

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
#endif
// < MODULE: WALLPAPER
