#ifndef KC_LAYOUT_H
#define KC_LAYOUT_H

#include <stdbool.h>

#define KC_LAYOUT_SLOT_COUNT 3
#define KC_SLOT_NAME_MAX     32

typedef struct KC_Rect {
    float x, y, width, height;
} KC_Rect;

typedef struct KC_LayoutSlot {
    const char *id;
    KC_Rect rect;
} KC_LayoutSlot;

const KC_LayoutSlot *kc_layout_slot(int index);
int kc_layout_slot_index(const char *id);
int kc_layout_slot_at(KC_Rect region, float x, float y);
KC_Rect kc_layout_from_normalized(KC_Rect normalized, KC_Rect region);
KC_Rect kc_layout_to_normalized(KC_Rect rect, KC_Rect region);
KC_Rect kc_layout_keep_inside(KC_Rect rect, KC_Rect region);
KC_Rect kc_layout_slot_target(KC_Rect slot);
bool kc_rect_contains(KC_Rect rect, float x, float y);

#endif
