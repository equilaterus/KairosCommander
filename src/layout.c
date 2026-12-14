#include "layout.h"

#include <string.h>

static const KC_LayoutSlot KC_IDE_LAYOUT[KC_LAYOUT_SLOT_COUNT] = {
    { "explorer", { 0.0f, 0.0f, 0.24f, 0.68f } },
    { "editor",   { 0.24f, 0.0f, 0.76f, 0.68f } },
    { "terminal", { 0.0f, 0.68f, 1.0f, 0.32f } }
};

const KC_LayoutSlot *kc_layout_slot(int index)
{
    return index >= 0 && index < KC_LAYOUT_SLOT_COUNT ? &KC_IDE_LAYOUT[index] : NULL;
}

int kc_layout_slot_index(const char *id)
{
    for (int i = 0; i < KC_LAYOUT_SLOT_COUNT; i++)
        if (id != NULL && strcmp(KC_IDE_LAYOUT[i].id, id) == 0) return i;
    return -1;
}

bool kc_rect_contains(KC_Rect rect, float x, float y)
{
    return x >= rect.x && y >= rect.y && x <= rect.x + rect.width &&
        y <= rect.y + rect.height;
}

KC_Rect kc_layout_from_normalized(KC_Rect normalized, KC_Rect region)
{
    return (KC_Rect){ region.x + normalized.x * region.width,
        region.y + normalized.y * region.height,
        normalized.width * region.width, normalized.height * region.height };
}

KC_Rect kc_layout_to_normalized(KC_Rect rect, KC_Rect region)
{
    if (region.width <= 0.0f || region.height <= 0.0f) return (KC_Rect){ 0, 0, 1, 1 };
    return (KC_Rect){ (rect.x - region.x) / region.width,
        (rect.y - region.y) / region.height,
        rect.width / region.width, rect.height / region.height };
}

KC_Rect kc_layout_keep_inside(KC_Rect rect, KC_Rect region)
{
    if (rect.width > region.width) rect.width = region.width;
    if (rect.height > region.height) rect.height = region.height;
    if (rect.x < region.x) rect.x = region.x;
    if (rect.y < region.y) rect.y = region.y;
    if (rect.x + rect.width > region.x + region.width)
        rect.x = region.x + region.width - rect.width;
    if (rect.y + rect.height > region.y + region.height)
        rect.y = region.y + region.height - rect.height;
    return rect;
}

int kc_layout_slot_at(KC_Rect region, float x, float y)
{
    for (int i = 0; i < KC_LAYOUT_SLOT_COUNT; i++) {
        KC_Rect slot = kc_layout_from_normalized(KC_IDE_LAYOUT[i].rect, region);
        if (kc_rect_contains(slot, x, y)) return i;
    }
    return -1;
}

KC_Rect kc_layout_slot_target(KC_Rect slot)
{
    float width = slot.width * 0.4f;
    float height = slot.height * 0.4f;
    if (width > 260.0f) width = 260.0f;
    if (height > 160.0f) height = 160.0f;
    return (KC_Rect){ slot.x + (slot.width - width) * 0.5f,
        slot.y + (slot.height - height) * 0.5f, width, height };
}
