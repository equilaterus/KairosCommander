#pragma once
// > MODULE: UI TEXT
// Monospaced text in cells, for the editor, the terminals and the explorer:
// Unifont, the GUI's own font, loaded with the symbols terminal programs use
// (or, by choice, raylib's pixel font for ASCII and Latin-1, Unifont for the rest)
// (box drawing, blocks, arrows, braille spinners, dingbats) and drawn at whole
// scales so it stays sharp; 1.5x has its own 24 px glyphs, their edges smooth,
// as pixels repeated unevenly would make the strokes uneven.
//
// raylib looks glyphs up one by one through the whole font; KC_Mono keeps an
// index per codepoint instead, so a full terminal screen costs nothing.
#include "_app.h"

#define KC_MONO_PATH    BROKY_FNT_ROOT "/unifont-17.0.01.otf"
#define KC_MONO_SIZE    16

// > PALETTE
// The tree and the terminal in the colors of ImKairos's KairosEditor theme
// (a flat charcoal code editor, the one of GUI_FileEditor); window chrome
// comes from the ImKairos theme
#define KC_COLOR_BG         (Color){  30,  30,  32, 255 }
#define KC_COLOR_TEXT       (Color){ 212, 212, 212, 255 }
#define KC_COLOR_LINE       (Color){  42,  42,  46, 255 }
#define KC_COLOR_SELECT     (Color){  28,  84, 140, 255 }
#define KC_COLOR_NUMBER     (Color){ 110, 112, 118, 255 }
#define KC_COLOR_CARET      (Color){ 226, 222, 200, 255 }
#define KC_COLOR_TERM_BG    (Color){  37,  37,  40, 255 }   // The file editor's
#define KC_COLOR_TERM_FG    (Color){ 212, 212, 212, 255 }
#define KC_COLOR_SCROLL     (Color){  50,  51,  56, 255 }
#define KC_COLOR_THUMB      (Color){ 100, 102, 110, 255 }
#define KC_COLOR_DIR        (Color){ 222, 132,  82, 255 }

// The windows with a title bar: ImKairos draws the bar in the window's theme,
// so two palettes the IDE does not use are the light (Gray) and the dark
// (Abstractica) windows with a dark bar and white text (KC_DeskSetupColors).
// Their contents go back to the surface's own theme with KC_WindowSurface
#define KC_LOOK_TITLE_LIGHT EGUI_ThemeColor_Purple
#define KC_LOOK_TITLE_DARK  EGUI_ThemeColor_Sky
#define KC_LOOK_TITLE_GOLD  EGUI_ThemeColor_KairosOrange    // A commander's cockpit

// > INDEX
bool    KC_MonoLoad(KC_Mono *mono, float scale);
void    KC_MonoUnload(KC_Mono *mono);
void    KC_MonoSetScale(KC_Mono *mono, float scale);
float   KC_MonoNextScale(float scale, int step);
void    KC_MonoGlyph(const KC_Mono *mono, int codepoint, float x, float y, Color tint);
float   KC_MonoText(const KC_Mono *mono, const char *text, float x, float y, float max_x, Color tint);
int     KC_MonoWidth(int codepoint);
EGUI_ThemeColor KC_TextTheme(EGUI_ThemeColor surface, EGUI_ThemeColor color);
void    KC_WindowSurface(const GUI_Window *window);     // First in the contents of a window with a title
void    KC_DrawScrollbar(Rectangle track, float offset, float content, float visible, bool vertical);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

// The theme for a colored text (GUI_Text has no background) on a surface:
// Gray, Green, Red and Orange have dark text, for the light windows (Gray)
EGUI_ThemeColor KC_TextTheme(EGUI_ThemeColor surface, EGUI_ThemeColor color)
{
    if (surface == EGUI_ThemeColor_Gray) return color == EGUI_ThemeColor_Abstractica ? EGUI_ThemeColor_Gray : color;
    switch (color) {
    case EGUI_ThemeColor_Gray:      return EGUI_ThemeColor_KairosEditor;
    case EGUI_ThemeColor_Green:     return EGUI_ThemeColor_KairosGreen;
    case EGUI_ThemeColor_Red:       return EGUI_ThemeColor_KairosRed;
    case EGUI_ThemeColor_Orange:    return EGUI_ThemeColor_KairosOrange;
    default:                        return color;
    }
}

void KC_WindowSurface(const GUI_Window *window)
{
    if (window->colors == KC_LOOK_TITLE_LIGHT || window->colors == KC_LOOK_TITLE_GOLD) GUI_SetThemeColors(EGUI_ThemeColor_Gray);
    if (window->colors == KC_LOOK_TITLE_DARK)   GUI_SetThemeColors(EGUI_ThemeColor_Abstractica);
}

// Unifont with every character of the IDE's text, `size` px high
static Font KC_MonoLoadFont(int size)
{
    static const int ranges[][2] = {
        { 0x0020, 0x007E }, { 0x00A0, 0x024F }, { 0x0370, 0x03FF }, { 0x0400, 0x04FF },
        { 0x2000, 0x206F }, { 0x2070, 0x20CF }, { 0x2100, 0x218F }, { 0x2190, 0x23FF },
        { 0x2400, 0x24FF }, { 0x2500, 0x25FF }, { 0x2600, 0x27BF }, { 0x27C0, 0x27FF },
        { 0x2800, 0x28FF }, { 0x2900, 0x29FF }, { 0x2B00, 0x2BFF }, { 0xE0A0, 0xE0B3 },
        { 0xFFFD, 0xFFFD },
    };
    int count = 0;
    for (size_t i = 0; i < sizeof(ranges) / sizeof(ranges[0]); i++) count += ranges[i][1] - ranges[i][0] + 1;
    int *codepoints = malloc((size_t)count * sizeof(int));
    if (codepoints == NULL) return (Font){ 0 };
    int n = 0;
    for (size_t i = 0; i < sizeof(ranges) / sizeof(ranges[0]); i++)
        for (int c = ranges[i][0]; c <= ranges[i][1]; c++) codepoints[n++] = c;
    Font font = LoadFontEx(KC_MONO_PATH, size, codepoints, count);
    free(codepoints);
    if (IsFontValid(font)) SetTextureFilter(font.texture, TEXTURE_FILTER_POINT);
    return font;
}

bool KC_MonoLoad(KC_Mono *mono, float scale)
{
    mono->font = KC_MonoLoadFont(KC_MONO_SIZE);
    if (!IsFontValid(mono->font)) return false;
    mono->glyph = malloc(0x10000 * sizeof(int16_t));
    if (mono->glyph == NULL) return false;
    for (int i = 0; i < 0x10000; i++) mono->glyph[i] = -1;
    mono->fallback = 0;
    for (int i = 0; i < mono->font.glyphCount; i++) {
        int value = mono->font.glyphs[i].value;
        if (value >= 0 && value < 0x10000) mono->glyph[value] = (int16_t)i;
        if (value == 0xFFFD) mono->fallback = i;
    }
    KC_MonoSetScale(mono, scale);
    return true;
}

void KC_MonoUnload(KC_Mono *mono)
{
    UnloadFont(mono->font);
    if (IsFontValid(mono->font_half)) UnloadFont(mono->font_half);
    free(mono->glyph);
    memset(mono, 0, sizeof(*mono));
}

static const float KC_MONO_SCALES[] = { 1, 1.5f, 2, 3, 4 };
#define KC_MONO_SCALE_COUNT ((int)(sizeof(KC_MONO_SCALES) / sizeof(KC_MONO_SCALES[0])))

// The size `step` places after `scale` (or before: -1), the nearest with 0
float KC_MonoNextScale(float scale, int step)
{
    int at = 0;
    for (int i = 1; i < KC_MONO_SCALE_COUNT; i++)
        if (fabsf(KC_MONO_SCALES[i] - scale) < fabsf(KC_MONO_SCALES[at] - scale)) at = i;
    at += step;
    return KC_MONO_SCALES[at < 0 ? 0 : at >= KC_MONO_SCALE_COUNT ? KC_MONO_SCALE_COUNT - 1 : at];
}

void KC_MonoSetScale(KC_Mono *mono, float scale)
{
    mono->scale = KC_MonoNextScale(scale, 0);
    mono->cw    = KC_MONO_SIZE / 2 * mono->scale;
    mono->ch    = KC_MONO_SIZE * mono->scale;
    if (mono->scale == 1.5f && !IsFontValid(mono->font_half)) mono->font_half = KC_MonoLoadFont(KC_MONO_SIZE * 3 / 2);
}

// Cells a codepoint takes: Unifont draws East Asian wide characters 16 px wide
int KC_MonoWidth(int codepoint)
{
    if (codepoint >= 0x1100 && (codepoint <= 0x115F || (codepoint >= 0x2E80 && codepoint <= 0xA4CF) ||
        (codepoint >= 0xAC00 && codepoint <= 0xD7A3) || (codepoint >= 0xF900 && codepoint <= 0xFAFF) ||
        (codepoint >= 0xFF00 && codepoint <= 0xFF60) || (codepoint >= 0x1F300 && codepoint <= 0x1FAFF)))
        return 2;
    return 1;
}

// raylib's own font (10 px, ASCII and Latin-1), centered in the 8x16 cell
static bool KC_MonoPixelGlyph(const KC_Mono *mono, int codepoint, float x, float y, Color tint)
{
    if (!((codepoint > ' ' && codepoint < 0x7F) || (codepoint >= 0xA1 && codepoint <= 0xFF))) return false;
    Font font = GetFontDefault();
    int index = GetGlyphIndex(font, codepoint);
    if (font.glyphs[index].value != codepoint) return false;
    float scale = mono->scale;
    Rectangle source = font.recs[index];
    float left = floorf((mono->cw - source.width * scale) / 2 / scale) * scale;
    Rectangle dest = { x + left, y + 3 * scale + font.glyphs[index].offsetY * scale, source.width * scale, source.height * scale };
    DrawTexturePro(font.texture, source, dest, (Vector2){ 0, 0 }, 0, tint);
    return true;
}

void KC_MonoGlyph(const KC_Mono *mono, int codepoint, float x, float y, Color tint)
{
    if (codepoint <= ' ') return;
    if (mono->pixel && KC_MonoPixelGlyph(mono, codepoint, x, y, tint)) return;
    int index = codepoint < 0x10000 ? mono->glyph[codepoint] : -1;
    if (index < 0) index = mono->fallback;
    bool half           = mono->scale == 1.5f && IsFontValid(mono->font_half);
    const Font *font    = half ? &mono->font_half : &mono->font;     // The same characters, in the same order
    float scale         = half ? 1 : mono->scale;
    float pad           = (float)font->glyphPadding;
    Rectangle rec       = font->recs[index];
    Rectangle source    = { rec.x - pad, rec.y - pad, rec.width + 2 * pad, rec.height + 2 * pad };
    Rectangle dest      = { x + (font->glyphs[index].offsetX - pad) * scale, y + (font->glyphs[index].offsetY - pad) * scale,
                            source.width * scale, source.height * scale };
    DrawTexturePro(font->texture, source, dest, (Vector2){ 0, 0 }, 0, tint);
}

// Draws UTF-8 text from x until max_x; returns where it ended
float KC_MonoText(const KC_Mono *mono, const char *text, float x, float y, float max_x, Color tint)
{
    while (*text != '\0') {
        int size = 0;
        int codepoint = GetCodepointNext(text, &size);
        float width = mono->cw * KC_MonoWidth(codepoint);
        if (x + width > max_x) break;
        KC_MonoGlyph(mono, codepoint, x, y, tint);
        x += width;
        text += size;
    }
    return x;
}

void KC_DrawScrollbar(Rectangle track, float offset, float content, float visible, bool vertical)
{
    DrawRectangleRec(track, KC_COLOR_SCROLL);
    if (content <= visible || content <= 0) return;
    float length    = vertical ? track.height : track.width;
    float thumb     = fmaxf(length * visible / content, 16);
    float position  = (length - thumb) * offset / (content - visible);
    Rectangle shape = vertical ? (Rectangle){ track.x + 2, track.y + position, track.width - 4, thumb }
                               : (Rectangle){ track.x + position, track.y + 2, thumb, track.height - 4 };
    DrawRectangleRec(shape, KC_COLOR_THUMB);
}
#endif
// < MODULE: UI TEXT
