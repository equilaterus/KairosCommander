// Builds the wallpaper's art (assets/land) from Codex's masters in
// assets/land/raw: keys out their flat magenta, cuts the sprites of each
// sheet, scales down by averaging, and makes the 256-color palette that every
// piece and the program's sky, water and grass share (docs/art.md, "Land").
// Built and run by run/build-land-art.sh. Only raylib.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "raylib.h"

#define IMPLEMENT_ALL
#include "_wallpaper.h"     // The palette's reserved ramps (KC_LAND_*)

#define RAW         "assets/land/raw/"
#define OUT         "assets/land/"
#define BAND_H      120     // The backdrop's height, in the wallpaper's pixels
#define BAND_FOOT   0.50f   // Its foot in the painting, a part of its height: the canyon past it is the program's ground
#define SPRITE_DIV  2       // The sprites' masters, this much smaller than Codex's
#define PLANET_W    140     // The planet's width at most, in the wallpaper's pixels
#define ROOM_H      400     // The room's height, in the wallpaper's pixels: more than a screen's

// The flat magenta around the pieces, and the pink that bleeds into their edges
// (only near the pure one, red and blue alike: a mushroom's pinkish red stays)
static bool Key(Color c) { return c.r > 190 && c.b > 190 && c.g < 90 && abs(c.r - c.b) < 50; }
static bool Bleed(Color c) { return c.r > 150 && c.b > 150 && (int)fminf(c.r, c.b) - c.g > 80 && abs(c.r - c.b) < 60; }

// The background, transparent: the magenta (and the near-transparent halo
// Codex sometimes leaves) that touches the image's edges, flooded from them,
// so that purple inside the art stays; then the pink that bled into the edges
static void KeyOut(Image *image)
{
    Color *p = (Color *)image->data;
    int w = image->width, h = image->height, top = 0;
    int *stack = (int *)malloc(sizeof(int) * (size_t)(w * h));
    unsigned char *seen = (unsigned char *)calloc((size_t)(w * h), 1);
#define KC_BACKGROUND(i) (Key(p[i]) || p[i].a < 200)
#define KC_PUSH(i) do { int at_ = (i); if (!seen[at_] && KC_BACKGROUND(at_)) { seen[at_] = 1; stack[top++] = at_; } } while (0)
    for (int x = 0; x < w; x++) { KC_PUSH(x); KC_PUSH((h - 1) * w + x); }
    for (int y = 0; y < h; y++) { KC_PUSH(y * w); KC_PUSH(y * w + w - 1); }
    while (top > 0) {
        int i = stack[--top], x = i % w, y = i / w;
        p[i].a = 0;
        if (x > 0)      KC_PUSH(i - 1);
        if (x < w - 1)  KC_PUSH(i + 1);
        if (y > 0)      KC_PUSH(i - w);
        if (y < h - 1)  KC_PUSH(i + w);
    }
#undef KC_PUSH
#undef KC_BACKGROUND
    for (int i = 0; i < w * h; i++) if (!seen[i]) p[i].a = p[i].a < 200 ? 0 : 255;
    for (int pass = 0; pass < 2; pass++) {
        unsigned char *edge = (unsigned char *)calloc((size_t)(w * h), 1);
        for (int y = 1; y < h - 1; y++)
            for (int x = 1; x < w - 1; x++) {
                int i = y * w + x;
                if (p[i].a == 0 || !Bleed(p[i])) continue;
                if (p[i - 1].a == 0 || p[i + 1].a == 0 || p[i - w].a == 0 || p[i + w].a == 0) edge[i] = 1;
            }
        for (int i = 0; i < w * h; i++) if (edge[i]) p[i].a = 0;
        free(edge);
    }
    free(stack);
    free(seen);
}

// Smaller by averaging the opaque pixels of each box; opaque if most of it is
static Image Shrink(const Image *source, int width, int height)
{
    Image image = GenImageColor(width, height, BLANK);
    Color *in = (Color *)source->data, *out = (Color *)image.data;
    float sx = (float)source->width / (float)width, sy = (float)source->height / (float)height;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            int x0 = (int)(x * sx), x1 = (int)fmaxf((float)x0 + 1, (x + 1) * sx), y0 = (int)(y * sy), y1 = (int)fmaxf((float)y0 + 1, (y + 1) * sy);
            float r = 0, g = 0, b = 0;
            int   n = 0, all = 0;
            for (int j = y0; j < y1 && j < source->height; j++)
                for (int i = x0; i < x1 && i < source->width; i++) {
                    Color c = in[j * source->width + i];
                    all++;
                    if (c.a == 0) continue;
                    r += c.r; g += c.g; b += c.b; n++;
                }
            if (n * 2 > all) out[y * width + x] = (Color){ (unsigned char)(r / n), (unsigned char)(g / n), (unsigned char)(b / n), 255 };
        }
    return image;
}

// The box around the opaque pixels of a part; false if there are none
static bool Bounds(const Image *image, Rectangle part, Rectangle *box)
{
    Color *p = (Color *)image->data;
    int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
    for (int y = (int)part.y; y < (int)(part.y + part.height); y++)
        for (int x = (int)part.x; x < (int)(part.x + part.width); x++)
            if (p[y * image->width + x].a) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
    if (x1 < 0) return false;
    *box = (Rectangle){ (float)x0, (float)y0, (float)(x1 - x0 + 1), (float)(y1 - y0 + 1) };
    return true;
}

// The pieces of a sheet: its `count` biggest blots of opaque pixels (each
// with the specks close around it), in reading order by the sheet's `rows`;
// each made smaller and put standing on the bottom of its cell of a strip
typedef struct { Rectangle box; int area; } Blot;

static int ByArea(const void *a, const void *b) { return ((const Blot *)b)->area - ((const Blot *)a)->area; }
static int ROWS_H;
static int Reading(const void *a, const void *b)
{
    const Blot *p = (const Blot *)a, *q = (const Blot *)b;
    int rp = (int)((p->box.y + p->box.height / 2) / (float)ROWS_H), rq = (int)((q->box.y + q->box.height / 2) / (float)ROWS_H);
    return rp != rq ? rp - rq : (int)(p->box.x - q->box.x);
}

static Image Strip(const char *name, int count, int rows, int divide)
{
    Image sheet = LoadImage(TextFormat(RAW "%s.png", name));
    if (sheet.data == NULL) { fprintf(stderr, "land-art: no " RAW "%s.png\n", name); exit(1); }
    ImageFormat(&sheet, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    KeyOut(&sheet);
    Color *p = (Color *)sheet.data;
    int w = sheet.width, h = sheet.height, blots = 0, cap = 1 << 16;
    int *label = (int *)calloc((size_t)(w * h), sizeof(int)), *stack = (int *)malloc(sizeof(int) * (size_t)(w * h));
    Blot *blot = (Blot *)malloc(sizeof(Blot) * (size_t)cap);
    for (int start = 0; start < w * h; start++) {
        if (p[start].a == 0 || label[start] || blots == cap) continue;
        int top = 0, x0 = w, y0 = h, x1 = 0, y1 = 0, area = 0;
        label[start] = ++blots;
        stack[top++] = start;
        while (top > 0) {
            int i = stack[--top], x = i % w, y = i / w;
            area++;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                    int n = ny * w + nx;
                    if (p[n].a && !label[n]) { label[n] = blots; stack[top++] = n; }
                }
        }
        blot[blots - 1] = (Blot){ { (float)x0, (float)y0, (float)(x1 - x0 + 1), (float)(y1 - y0 + 1) }, area };
    }
    if (blots < count) { fprintf(stderr, "land-art: %s: %d pieces, %d wanted\n", name, blots, count); exit(1); }
    // The biggest are the pieces; a speck inside a piece's box stays with it,
    // one outside every box (spray the painter left around it) goes
    Blot *sorted = (Blot *)malloc(sizeof(Blot) * (size_t)blots);
    memcpy(sorted, blot, sizeof(Blot) * (size_t)blots);
    qsort(sorted, (size_t)blots, sizeof(Blot), ByArea);
    ROWS_H = h / rows;
    qsort(sorted, (size_t)count, sizeof(Blot), Reading);
    // Each piece alone: what is not its own nor a speck of it, cleared
    int cell_w = 0, cell_h = 0;
    Image pieces[16];
    for (int i = 0; i < count; i++) {
        Rectangle box = sorted[i].box;
        Image piece = ImageFromImage(sheet, box);
        Color *q = (Color *)piece.data;
        for (int y = 0; y < piece.height; y++)
            for (int x = 0; x < piece.width; x++) {
                int l = label[((int)box.y + y) * w + (int)box.x + x];
                if (l == 0) continue;
                Rectangle own = blot[l - 1].box;
                bool inside = own.x >= box.x && own.y >= box.y && own.x + own.width <= box.x + box.width && own.y + own.height <= box.y + box.height;
                if (!inside) q[y * piece.width + x].a = 0;
            }
        pieces[i] = Shrink(&piece, (int)box.width / divide, (int)box.height / divide);
        UnloadImage(piece);
        if (pieces[i].width + 2 > cell_w)  cell_w = pieces[i].width + 2;
        if (pieces[i].height + 1 > cell_h) cell_h = pieces[i].height + 1;
    }
    Image strip = GenImageColor(cell_w * count, cell_h, BLANK);
    for (int i = 0; i < count; i++) {
        ImageDraw(&strip, pieces[i], (Rectangle){ 0, 0, (float)pieces[i].width, (float)pieces[i].height },
            (Rectangle){ (float)(i * cell_w + (cell_w - pieces[i].width) / 2), (float)(cell_h - pieces[i].height),
                         (float)pieces[i].width, (float)pieces[i].height }, WHITE);
        UnloadImage(pieces[i]);
    }
    free(label);
    free(stack);
    free(blot);
    free(sorted);
    UnloadImage(sheet);
    return strip;
}

// Bits left floating by the key (the spots of a cap whose rim went with the
// magenta), fewer than `least` pixels together: transparent
static void Specks(Image *image, int least)
{
    Color *p = (Color *)image->data;
    int w = image->width, h = image->height;
    int *stack = (int *)malloc(sizeof(int) * (size_t)(w * h)), *blot = (int *)malloc(sizeof(int) * (size_t)(w * h));
    unsigned char *seen = (unsigned char *)calloc((size_t)(w * h), 1);
    for (int start = 0; start < w * h; start++) {
        if (p[start].a == 0 || seen[start]) continue;
        int top = 0, n = 0;
        seen[start] = 1;
        stack[top++] = start;
        while (top > 0) {
            int i = stack[--top], x = i % w, y = i / w;
            blot[n++] = i;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int nx = x + dx, ny = y + dy, at = ny * w + nx;
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h || seen[at] || p[at].a == 0) continue;
                    seen[at] = 1;
                    stack[top++] = at;
                }
        }
        if (n < least) for (int i = 0; i < n; i++) p[blot[i]].a = 0;
    }
    free(stack);
    free(blot);
    free(seen);
}

// The horizon: the painting's band of scenery, from its highest mesa down to
// BAND_FOOT, BAND_H high
static Image Backdrop(void)
{
    Image raw = LoadImage(RAW "backdrop.png");
    if (raw.data == NULL) { fprintf(stderr, "land-art: no " RAW "backdrop.png\n"); exit(1); }
    ImageFormat(&raw, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    KeyOut(&raw);
    Specks(&raw, 400);
    Rectangle box;
    if (!Bounds(&raw, (Rectangle){ 0, 0, (float)raw.width, (float)raw.height }, &box)) exit(1);
    // Its foot: at BAND_FOOT, or the lowest row that is opaque nearly all across
    Color *p = (Color *)raw.data;
    int foot = (int)fminf(box.y + box.height - 1, (float)raw.height * BAND_FOOT);
    for (; foot > box.y; foot--) {
        int n = 0;
        for (int x = 0; x < raw.width; x++) n += p[foot * raw.width + x].a != 0;
        if (n > raw.width * 9 / 10) break;
    }
    Image band = ImageFromImage(raw, (Rectangle){ 0, box.y, (float)raw.width, (float)foot + 1 - box.y });
    Image out  = Shrink(&band, (int)((float)raw.width * BAND_H / band.height), BAND_H);
    UnloadImage(band);
    UnloadImage(raw);
    return out;
}

// The planet alone, cut round from its edit of the painting
static Image Planet(void)
{
    Image raw = LoadImage(RAW "planet.png");
    if (raw.data == NULL) { fprintf(stderr, "land-art: no " RAW "planet.png\n"); exit(1); }
    ImageFormat(&raw, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    KeyOut(&raw);
    Specks(&raw, 400);
    Rectangle box;
    if (!Bounds(&raw, (Rectangle){ 0, 0, (float)raw.width, (float)raw.height }, &box)) exit(1);
    Image part = ImageFromImage(raw, box);
    Image out  = Shrink(&part, PLANET_W, (int)(PLANET_W * box.height / box.width));
    UnloadImage(part);
    UnloadImage(raw);
    return out;
}

// The room in front: its opening onto the land is magenta in the middle, not
// at the edges, so every magenta pixel goes, then the pink bled into its rim
static Image Room(void)
{
    Image raw = LoadImage(RAW "room.png");
    if (raw.data == NULL) { fprintf(stderr, "land-art: no " RAW "room.png\n"); exit(1); }
    ImageFormat(&raw, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color *p = (Color *)raw.data;
    for (int i = 0; i < raw.width * raw.height; i++) if (Key(p[i])) p[i].a = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int y = 1; y < raw.height - 1; y++)
            for (int x = 1; x < raw.width - 1; x++) {
                int i = y * raw.width + x;
                if (p[i].a && Bleed(p[i]) && (p[i - 1].a == 0 || p[i + 1].a == 0 || p[i - raw.width].a == 0 || p[i + raw.width].a == 0)) p[i].a = 1;
            }
    for (int i = 0; i < raw.width * raw.height; i++) if (p[i].a == 1) p[i].a = 0;
    Image out = Shrink(&raw, raw.width * ROOM_H / raw.height, ROOM_H);
    UnloadImage(raw);
    return out;
}

// > PALETTE
typedef struct { int first, count; } Box;
static Color *SAMPLES;

static int Channel(Color c, int k) { return k == 0 ? c.r : k == 1 ? c.g : c.b; }
static int SORT_K;
static int ByChannel(const void *a, const void *b) { return Channel(*(const Color *)a, SORT_K) - Channel(*(const Color *)b, SORT_K); }

// Median cut of the art's colors into `want` colors
static int MedianCut(int count, int want, Color *out)
{
    Box boxes[256] = { { 0, count } };
    int n = 1;
    while (n < want) {
        int best = -1, best_range = 0, best_k = 0;
        for (int i = 0; i < n; i++) {
            if (boxes[i].count < 2) continue;
            for (int k = 0; k < 3; k++) {
                int lo = 255, hi = 0;
                for (int j = boxes[i].first; j < boxes[i].first + boxes[i].count; j += 1 + boxes[i].count / 4096) {
                    int v = Channel(SAMPLES[j], k);
                    if (v < lo) lo = v;
                    if (v > hi) hi = v;
                }
                // Big boxes of many pixels first
                int range = (hi - lo) * (int)sqrtf((float)boxes[i].count);
                if (range > best_range) { best_range = range; best = i; best_k = k; }
            }
        }
        if (best < 0) break;
        SORT_K = best_k;
        qsort(SAMPLES + boxes[best].first, (size_t)boxes[best].count, sizeof(Color), ByChannel);
        int half = boxes[best].count / 2;
        boxes[n] = (Box){ boxes[best].first + half, boxes[best].count - half };
        boxes[best].count = half;
        n++;
    }
    for (int i = 0; i < n; i++) {
        float r = 0, g = 0, b = 0;
        for (int j = boxes[i].first; j < boxes[i].first + boxes[i].count; j++) { r += SAMPLES[j].r; g += SAMPLES[j].g; b += SAMPLES[j].b; }
        float m = (float)boxes[i].count;
        out[i] = (Color){ (unsigned char)(r / m + 0.5f), (unsigned char)(g / m + 0.5f), (unsigned char)(b / m + 0.5f), 255 };
    }
    return n;
}

static void Remap(Image *image, const Color *palette)
{
    Color *p = (Color *)image->data;
    for (int i = 0; i < image->width * image->height; i++)
        if (p[i].a) p[i] = palette[KC_LandNearest(palette, KC_LAND_ART, 256 - KC_LAND_ART, p[i])];
}
// < PALETTE

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    Image backdrop = Backdrop();
    Image trees    = Strip("trees", KC_LAND_TREES, 2, SPRITE_DIV);
    Image clouds   = Strip("clouds", KC_LAND_CLOUDS, 2, SPRITE_DIV);
    Image planet   = Planet();
    Image room     = Room();
    // The colors of all the art, for the palette's free entries
    Image *all[5] = { &backdrop, &trees, &clouds, &planet, &room };
    int count = 0;
    for (int i = 0; i < 5; i++) count += all[i]->width * all[i]->height;
    SAMPLES = (Color *)malloc(sizeof(Color) * (size_t)count);
    count = 0;
    for (int i = 0; i < 5; i++) {
        Color *p = (Color *)all[i]->data;
        for (int j = 0; j < all[i]->width * all[i]->height; j++) if (p[j].a) SAMPLES[count++] = p[j];
    }
    Color palette[256] = { 0 };
    KC_LandRamps(palette);
    int made = MedianCut(count, 256 - KC_LAND_ART, palette + KC_LAND_ART);
    for (int i = KC_LAND_ART + made; i < 256; i++) palette[i] = palette[KC_LAND_ART];
    for (int i = 0; i < 5; i++) Remap(all[i], palette);
    Image strip = GenImageColor(256, 1, BLANK);
    for (int i = 0; i < 256; i++) ((Color *)strip.data)[i] = palette[i];
    bool ok = ExportImage(strip, OUT "palette.png") && ExportImage(backdrop, OUT "backdrop.png")
           && ExportImage(trees, OUT "trees.png") && ExportImage(clouds, OUT "clouds.png") && ExportImage(planet, OUT "planet.png") && ExportImage(room, OUT "room.png");
    printf("land-art: backdrop %dx%d, trees %dx%d, clouds %dx%d, planet %dx%d, room %dx%d, %d colors of the art\n",
        backdrop.width, backdrop.height, trees.width, trees.height, clouds.width, clouds.height, planet.width, planet.height, room.width, room.height, made);
    return ok ? 0 : 1;
}
