#pragma once
// > MODULE: UI EDITOR
// The Editor window: tabs of the open documents, their commands, banners
// for changes on disk, the find bar and the text area.
//
// The text area is a control of its own, focused as ImKairos's inputs are
// (GUI_BASE_CONTROL_FOCUSED); while it has the focus it takes the keyboard.
#include "_ui_text.h"

#define KC_ROW_H        26
#define KC_SCROLLBAR_W  12

// > INDEX
void    KC_EditorContents(GUI_Window *window);
bool    KC_KeyRepeat(int key);
bool    KC_CtrlDown(void);
bool    KC_ShiftDown(void);
bool    KC_AltDown(void);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

bool KC_KeyRepeat(int key)  { return IsKeyPressed(key) || IsKeyPressedRepeat(key); }
bool KC_CtrlDown(void)      { return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL); }
bool KC_ShiftDown(void)     { return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); }
// Left Alt only: the right one is AltGr on many layouts, and types characters
bool KC_AltDown(void)       { return IsKeyDown(KEY_LEFT_ALT); }

static void KC_EditorOpenFind(KC_Document *doc)
{
    if (KC_DocHasSelection(doc)) {
        char *selection = KC_DocCopySelection(doc);
        if (selection != NULL && strchr(selection, '\n') == NULL)
            snprintf(APP.find_text, sizeof(APP.find_text), "%s", selection);
        free(selection);
    }
    APP.find_open           = true;
    APP.find_focus_request  = true;
}

static void KC_EditorFind(KC_Document *doc, bool forward)
{
    if (APP.find_text[0] == '\0') return;
    if (KC_DocFind(doc, APP.find_text, forward, APP.find_case)) APP.editor_ensure_visible = true;
    else KC_AppStatus(true, "Not found: %s", APP.find_text);
}

// The widest line, in columns, for the horizontal scroll (once per edit)
static int KC_EditorMaxColumns(int index)
{
    KC_Document *doc = &APP.docs[index];
    if (APP.doc_max_version[index] != doc->version) {
        int widest = 0;
        for (int line = 0; line < doc->line_count; line++) {
            size_t start = KC_DocLineStart(doc, line), end = KC_DocLineEnd(doc, line);
            if ((int)(end - start) <= widest) continue;
            int columns = KC_DocColumnOf(doc, end);
            if (columns > widest) widest = columns;
        }
        APP.doc_max_columns[index] = widest;
        APP.doc_max_version[index] = doc->version;
    }
    return APP.doc_max_columns[index];
}

// > KEYBOARD
static void KC_EditorKeys(KC_Document *doc, int page_lines)
{
    bool ctrl = KC_CtrlDown(), shift = KC_ShiftDown();
    double now = GetTime();
    bool moved = true, typed = false;

    // Typed text first: within one frame it usually came before Enter
    // (AltGr may come with Ctrl)
    int codepoint;
    while ((codepoint = GetCharPressed()) > 0) {
        if (ctrl && !IsKeyDown(KEY_RIGHT_ALT)) continue;
        int length = 0;
        const char *utf8 = CodepointToUTF8(codepoint, &length);
        char text[8] = { 0 };
        memcpy(text, utf8, (size_t)length);
        KC_DocInsert(doc, text, now);
        typed = true;
    }

    if (ctrl && IsKeyPressed(KEY_A))                    KC_DocSelectAll(doc);
    else if (ctrl && IsKeyPressed(KEY_C)) {
        if (!KC_DocHasSelection(doc)) KC_DocSelectLine(doc, doc->cursor);
        char *text = KC_DocCopySelection(doc);
        if (text != NULL) SetClipboardText(text);
        free(text);
        moved = false;
    }
    else if (ctrl && IsKeyPressed(KEY_X)) {
        if (!KC_DocHasSelection(doc)) KC_DocSelectLine(doc, doc->cursor);
        char *text = KC_DocCopySelection(doc);
        if (text != NULL) SetClipboardText(text);
        free(text);
        KC_DocInsert(doc, "", now);
    }
    else if (ctrl && KC_KeyRepeat(KEY_V)) {
        const char *text = GetClipboardText();
        if (text != NULL) {
            // Clipboard text from elsewhere may have \r\n
            size_t length = strlen(text), used = 0;
            char *clean = malloc(length + 1);
            for (size_t i = 0; clean != NULL && i < length; i++)
                if (text[i] != '\r') clean[used++] = text[i];
            if (clean != NULL) {
                clean[used] = '\0';
                doc->coalesce = false;
                KC_DocInsert(doc, clean, now);
                doc->coalesce = false;
                free(clean);
            }
        }
    }
    else if (ctrl && shift && KC_KeyRepeat(KEY_Z))      KC_DocRedo(doc);
    else if (ctrl && KC_KeyRepeat(KEY_Z))               KC_DocUndo(doc);
    else if (ctrl && KC_KeyRepeat(KEY_Y))               KC_DocRedo(doc);
    else if (ctrl && IsKeyPressed(KEY_F))               { KC_EditorOpenFind(doc); moved = false; }
    else if (KC_KeyRepeat(KEY_F3))                      KC_EditorFind(doc, !shift);
    else if (KC_KeyRepeat(KEY_LEFT))    KC_DocMove(doc, ctrl ? EKC_Move_WordLeft : EKC_Move_Left, shift);
    else if (KC_KeyRepeat(KEY_RIGHT))   KC_DocMove(doc, ctrl ? EKC_Move_WordRight : EKC_Move_Right, shift);
    else if (KC_KeyRepeat(KEY_UP))      KC_DocMove(doc, EKC_Move_Up, shift);
    else if (KC_KeyRepeat(KEY_DOWN))    KC_DocMove(doc, EKC_Move_Down, shift);
    else if (KC_KeyRepeat(KEY_HOME))    KC_DocMove(doc, ctrl ? EKC_Move_DocStart : EKC_Move_LineStart, shift);
    else if (KC_KeyRepeat(KEY_END))     KC_DocMove(doc, ctrl ? EKC_Move_DocEnd : EKC_Move_LineEnd, shift);
    else if (KC_KeyRepeat(KEY_PAGE_UP)) {
        KC_DocMoveLines(doc, -page_lines, shift);
        doc->scroll_y -= page_lines * APP.mono.ch;
    }
    else if (KC_KeyRepeat(KEY_PAGE_DOWN)) {
        KC_DocMoveLines(doc, page_lines, shift);
        doc->scroll_y += page_lines * APP.mono.ch;
    }
    else if (KC_KeyRepeat(KEY_ENTER) || KC_KeyRepeat(KEY_KP_ENTER)) KC_DocNewline(doc, now);
    else if (!ctrl && KC_KeyRepeat(KEY_TAB)) KC_DocTab(doc, shift, now);
    else if (KC_KeyRepeat(KEY_BACKSPACE))   KC_DocBackspace(doc, ctrl, now);
    else if (KC_KeyRepeat(KEY_DELETE))      KC_DocDelete(doc, ctrl, now);
    else if (IsKeyPressed(KEY_ESCAPE)) {
        if (APP.find_open) APP.find_open = false;
        else KC_DocSetCursor(doc, doc->cursor, false);
    }
    else moved = false;

    if (moved || typed) {
        APP.editor_ensure_visible   = true;
        APP.editor_blink            = now;
    }
}
// < KEYBOARD

// > TEXT AREA
static size_t KC_EditorPosAt(const KC_Document *doc, Rectangle text, Vector2 mouse)
{
    int line    = (int)floorf((mouse.y - text.y + doc->scroll_y) / APP.mono.ch);
    int column  = (int)floorf((mouse.x - text.x + doc->scroll_x) / APP.mono.cw + 0.5f);
    if (line < 0) return 0;
    if (line >= doc->line_count) return doc->length;
    return KC_DocPosAt(doc, line, column < 0 ? 0 : column);
}

static void KC_EditorEnsureVisible(KC_Document *doc, Rectangle text)
{
    float cw = APP.mono.cw, ch = APP.mono.ch;
    float y = KC_DocLineOf(doc, doc->cursor) * ch;
    float x = KC_DocColumnOf(doc, doc->cursor) * cw;
    if (y < doc->scroll_y) doc->scroll_y = y;
    if (y + ch > doc->scroll_y + text.height) doc->scroll_y = y + ch - text.height;
    if (x < doc->scroll_x + cw * 4) doc->scroll_x = fmaxf(0, x - cw * 4);
    if (x > doc->scroll_x + text.width - cw * 4) doc->scroll_x = x - text.width + cw * 4;
}

// Draws one line: selection and matches behind, then the colored text
static void KC_EditorDrawLine(KC_Document *doc, int line, Rectangle text, float y, size_t sel_start, size_t sel_end)
{
    static uint8_t classes[65536];
    float cw = APP.mono.cw, ch = APP.mono.ch;
    size_t start    = KC_DocLineStart(doc, line);
    size_t end      = KC_DocLineEnd(doc, line);
    size_t length   = end - start;
    const char *chars = doc->text + start;
    size_t colored  = length < sizeof(classes) ? length : sizeof(classes);
    KC_SyntaxLine(doc->language, chars, colored, KC_DocSyntaxState(doc, line), classes);
    float origin    = text.x - doc->scroll_x;
    float right     = text.x + text.width;

    // Matches of the find bar
    size_t needle = APP.find_open ? strlen(APP.find_text) : 0;
    for (size_t i = 0; needle > 0 && i + needle <= length; i++) {
        bool match = APP.find_case ? strncmp(chars + i, APP.find_text, needle) == 0
                                   : strncasecmp(chars + i, APP.find_text, needle) == 0;
        if (!match) continue;
        float x0 = origin + KC_DocColumnOf(doc, start + i) * cw;
        float x1 = origin + KC_DocColumnOf(doc, start + i + needle) * cw;
        DrawRectangleRec((Rectangle){ x0, y, x1 - x0, ch }, KC_COLOR_MATCH);
        i += needle - 1;
    }
    // Selection, and one cell for its new line
    if (sel_start < sel_end && sel_start <= end && sel_end > start) {
        size_t from = sel_start > start ? sel_start : start;
        size_t to   = sel_end < end ? sel_end : end;
        float x0 = origin + KC_DocColumnOf(doc, from) * cw;
        float x1 = origin + KC_DocColumnOf(doc, to) * cw + (sel_end > end ? cw : 0);
        DrawRectangleRec((Rectangle){ x0, y, x1 - x0, ch }, KC_COLOR_SELECT);
    }
    // Text
    int column = 0;
    for (size_t i = 0; i < length;) {
        int size = 1;
        int codepoint = (unsigned char)chars[i] < 0x80 ? chars[i] : GetCodepointNext(chars + i, &size);
        if (codepoint == '\t') {
            column = (column / KC_DOC_TAB_WIDTH + 1) * KC_DOC_TAB_WIDTH;
            i += (size_t)size;
            continue;
        }
        float x = origin + column * cw;
        if (x > right) break;
        if (x + cw * 2 >= text.x) {
            Color color = KC_SYNTAX_COLORS[i < colored ? classes[i] : EKC_Syn_Text];
            KC_MonoGlyph(&APP.mono, codepoint, x, y, color);
        }
        column += 1;
        i += (size_t)size;
    }
}

static void KC_EditorArea(int index, Rectangle area)
{
    KC_Document *doc = &APP.docs[index];
    float cw = APP.mono.cw, ch = APP.mono.ch;
    int digits = 3;
    for (int n = doc->line_count; n >= 1000; n /= 10) digits++;
    float gutter    = (digits + 2) * cw;
    Rectangle text  = { area.x + gutter, area.y, area.width - gutter - KC_SCROLLBAR_W, area.height - KC_SCROLLBAR_W };
    Rectangle vbar  = { area.x + area.width - KC_SCROLLBAR_W, area.y, KC_SCROLLBAR_W, area.height - KC_SCROLLBAR_W };
    Rectangle hbar  = { text.x, area.y + area.height - KC_SCROLLBAR_W, text.width, KC_SCROLLBAR_W };
    int page_lines  = (int)(text.height / ch);
    float content_h = (doc->line_count + 2) * ch;
    float content_w = (KC_EditorMaxColumns(index) + 8) * cw;
    Vector2 mouse   = GUI_CTX.temp->cursor_current;
    APP.shape_text  = text;

    if (APP.editor_focus_request) {
        GUI_CTX.temp->control_focus_ptr = KC_EDITOR_FOCUS;
        APP.editor_focus_request = false;
    }
    GUI_BASE_CONTROL_FOCUSED(KC_EDITOR_FOCUS, area, "Editor", KC_Basename(doc->path),
        ((GUI_Opt){ .colors = GUI_GetThemeColor(), .font = GUI_GetFont() }))
    (void)is_activable;

    // Mouse
    if (just_focused) {
        if (CheckCollisionPointRec(mouse, vbar)) {
            APP.drag = EKC_Drag_VBar;
        } else if (CheckCollisionPointRec(mouse, hbar)) {
            APP.drag = EKC_Drag_HBar;
        } else if (mouse.x < text.x) {
            KC_DocSelectLine(doc, KC_EditorPosAt(doc, text, (Vector2){ text.x, mouse.y }));
            APP.drag = EKC_Drag_None;
        } else if (GUI_IsDoubleClick()) {
            KC_DocSelectWord(doc, KC_EditorPosAt(doc, text, mouse));
            APP.drag = EKC_Drag_None;
        } else {
            KC_DocSetCursor(doc, KC_EditorPosAt(doc, text, mouse), KC_ShiftDown());
            APP.drag = EKC_Drag_Text;
        }
        APP.editor_blink = GetTime();
    }
    if (APP.drag != EKC_Drag_None && !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) APP.drag = EKC_Drag_None;
    if (is_focused && APP.drag == EKC_Drag_Text) {
        // Dragging past the edges scrolls
        if (mouse.y < text.y)                   doc->scroll_y -= ch;
        if (mouse.y > text.y + text.height)     doc->scroll_y += ch;
        if (mouse.x > text.x + text.width)      doc->scroll_x += cw;
        if (mouse.x < text.x)                   doc->scroll_x -= cw;
        KC_DocSetCursor(doc, KC_EditorPosAt(doc, text, mouse), true);
    }
    if (is_focused && APP.drag == EKC_Drag_VBar)
        doc->scroll_y = (mouse.y - vbar.y) / vbar.height * content_h - text.height / 2;
    if (is_focused && APP.drag == EKC_Drag_HBar)
        doc->scroll_x = (mouse.x - hbar.x) / hbar.width * content_w - text.width / 2;
    if (is_cursor_over) {
        GUI_CTX.temp->window_wheel_child = true;
        float wheel = GetMouseWheelMove();
        if (KC_ShiftDown()) doc->scroll_x -= wheel * cw * 8;
        else                doc->scroll_y -= wheel * ch * 3;
        if (CheckCollisionPointRec(mouse, text)) GUI_CTX.temp->cursor = EGUI_Cursor_Text;
    }
    if (is_focused) KC_EditorKeys(doc, page_lines > 1 ? page_lines - 1 : 1);
    if (APP.editor_ensure_visible) {
        KC_EditorEnsureVisible(doc, text);
        APP.editor_ensure_visible = false;
    }
    doc->scroll_y = Clamp(doc->scroll_y, 0, fmaxf(0, content_h - text.height));
    doc->scroll_x = Clamp(doc->scroll_x, 0, fmaxf(0, content_w - text.width));

    // Draw
    GUI_BeginControlScissor();
        DrawRectangleRec(area, KC_COLOR_BG);
        DrawRectangleRec((Rectangle){ area.x, area.y, gutter - cw / 2, area.height }, KC_COLOR_GUTTER);
        int first   = (int)(doc->scroll_y / ch);
        int last    = (int)((doc->scroll_y + text.height) / ch) + 1;
        int current = KC_DocLineOf(doc, doc->cursor);
        size_t sel_start, sel_end;
        KC_DocSelection(doc, &sel_start, &sel_end);
        for (int line = first; line <= last && line < doc->line_count; line++) {
            float y = text.y + line * ch - doc->scroll_y;
            char number[16];
            snprintf(number, sizeof(number), "%*d", digits, line + 1);
            KC_MonoText(&APP.mono, number, area.x + cw / 2, y, text.x, line == current ? KC_COLOR_NUMBER_ON : KC_COLOR_NUMBER);
        }
    EndScissorMode();
    BeginScissorModeRect(RectIntersection(text, GUI_GetWindow(GUI_CTX.temp->window_current_id)->workspace));
        for (int line = first; line <= last && line < doc->line_count; line++) {
            float y = text.y + line * ch - doc->scroll_y;
            if (line == current && sel_start == sel_end) DrawRectangleRec((Rectangle){ text.x, y, text.width, ch }, KC_COLOR_LINE);
            KC_EditorDrawLine(doc, line, text, y, sel_start, sel_end);
        }
        // Caret: blinks, steady while typing
        bool blink_on = fmod(GetTime() - APP.editor_blink, 1.0) < 0.6;
        if (is_focused && blink_on) {
            float x = text.x + KC_DocColumnOf(doc, doc->cursor) * cw - doc->scroll_x;
            float y = text.y + current * ch - doc->scroll_y;
            DrawRectangleRec((Rectangle){ x - 1, y, 2 * (float)APP.mono.scale, ch }, KC_COLOR_CARET);
        }
    EndScissorMode();
    GUI_BeginControlScissor();
        KC_DrawScrollbar(vbar, doc->scroll_y, content_h, text.height, true);
        KC_DrawScrollbar(hbar, doc->scroll_x, content_w, text.width, false);
        DrawRectangleRec((Rectangle){ vbar.x, hbar.y, KC_SCROLLBAR_W, KC_SCROLLBAR_W }, KC_COLOR_GUTTER);
        if (!is_focused) DrawRectangleLinesEx(area, 1, KC_COLOR_SCROLL);
    EndScissorMode();
}
// < TEXT AREA

// > WINDOW
static void KC_EditorBanners(KC_Document *doc, int index)
{
    if (doc->conflict) {
        GUI_GridForCols(5, KC_ROW_H);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextXn(3), EGUI_ThemeColor_KairosRed), "Changed on disk while you have unsaved changes");
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_KairosRed), "Reload disk", NULL)) {
            KC_DocReload(doc, GetTime());
            KC_AppStatus(false, "Reloaded %s from disk: Ctrl+Z brings your text back", KC_Basename(doc->path));
        }
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Keep mine", NULL)) {
            KC_DocKeepMine(doc);
            KC_AppStatus(false, "Kept your text: saving %s will overwrite the disk", KC_Basename(doc->path));
        }
    } else if (doc->missing) {
        GUI_GridForCols(5, KC_ROW_H);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextXn(3), EGUI_ThemeColor_KairosRed), "Deleted on disk");
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save again", NULL)) KC_AppSaveDoc(index);
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Close", NULL)) KC_AppCloseDoc(index);
    }
    if (APP.prompt == EKC_Prompt_CloseDoc && APP.prompt_doc == index) {
        GUI_GridForCols(5, KC_ROW_H);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextXn(2), EGUI_ThemeColor_KairosRed), TextFormat("%s has unsaved changes", KC_Basename(doc->path)));
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save, close", NULL)) {
            APP.prompt = EKC_Prompt_None;
            if (KC_AppSaveDoc(index)) KC_AppCloseDoc(index);
        }
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_KairosRed), "Discard", NULL)) {
            APP.prompt = EKC_Prompt_None;
            KC_AppCloseDoc(index);
        }
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Cancel", NULL)) APP.prompt = EKC_Prompt_None;
    }
}

static void KC_EditorFindBar(KC_Document *doc)
{
    GUI_GridForCols(8, KC_ROW_H);
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), "Find:");
    if (APP.find_focus_request) {
        GUI_CTX.temp->control_focus_ptr = APP.find_text;
        APP.find_focus_request = false;
    }
    GUI_Input(GUI_MakeBox(GUI_GridNextXn(3)), APP.find_text, APP.find_text, sizeof(APP.find_text), EGUI_Input_Text);
    bool find_focused = GUI_CTX.temp->control_focus_ptr == APP.find_text;
    if (find_focused && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) KC_EditorFind(doc, !KC_ShiftDown());
    if (find_focused && IsKeyPressed(KEY_ESCAPE)) {
        APP.find_open = false;
        APP.editor_focus_request = true;
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Prev", NULL)) KC_EditorFind(doc, false);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Next", NULL)) KC_EditorFind(doc, true);
    GUI_Check(GUI_MakeBox(GUI_GridNextX()), &APP.find_case, "Aa", "aa");
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), TextFormat("%d found", KC_DocCountMatches(doc, APP.find_text, APP.find_case)));
}

void KC_EditorContents(GUI_Window *window)
{
    (void)window;
    if (APP.doc_count == 0) {
        GUI_GridForY(KC_ROW_H);
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "No open files: pick one in the Project window.");
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "Ctrl+S save  Ctrl+F find  Ctrl+W close  Ctrl+Tab next file");
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "F7 build  F5 run  F6 test  Shift+F5 stop  Ctrl+` terminal");
        return;
    }
    // Tabs
    for (int i = 0; i < APP.doc_count; i++) {
        KC_Document *doc = &APP.docs[i];
        snprintf(APP.doc_labels[i], sizeof(APP.doc_labels[i]), "%s%s%s", KC_Basename(doc->path),
            doc->dirty ? " *" : "", doc->conflict ? " !" : "");
        APP.doc_tabs[i] = (GUI_Tab){ .label = APP.doc_labels[i] };
    }
    APP.doc_strip.count = APP.doc_count;
    GUI_GridForXY(0, GUI_TabStripHeight(GUI_GetFont()), 0);
    GUI_TabStrip(GUI_MakeBox(GUI_GridNextY()), &APP.doc_strip);
    if (APP.doc_strip.clicked >= 0) {
        KC_AppSelectDoc(APP.doc_strip.clicked);
        APP.editor_focus_request = true;
    }
    if (APP.doc_strip.right_clicked >= 0) {
        int index = APP.doc_strip.right_clicked;
        if (APP.docs[index].dirty) { APP.prompt = EKC_Prompt_CloseDoc; APP.prompt_doc = index; KC_AppSelectDoc(index); }
        else { KC_AppCloseDoc(index); return; }
    }
    int index = APP.doc_selected;
    if (index < 0) return;
    KC_Document *doc = &APP.docs[index];

    // Commands and where the cursor is
    GUI_GridForCols(9, KC_ROW_H);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save", NULL)) KC_AppSaveDoc(index);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Close", NULL)) {
        if (doc->dirty) { APP.prompt = EKC_Prompt_CloseDoc; APP.prompt_doc = index; }
        else { KC_AppCloseDoc(index); return; }
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Undo", NULL)) { KC_DocUndo(doc); APP.editor_ensure_visible = true; }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Redo", NULL)) { KC_DocRedo(doc); APP.editor_ensure_visible = true; }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Find", NULL)) KC_EditorOpenFind(doc);
    GUI_Text(GUI_MakeBox(GUI_GridNextXn(4)), TextFormat("Ln %d, Col %d  %s  %s  %s",
        KC_DocLineOf(doc, doc->cursor) + 1, KC_DocColumnOf(doc, doc->cursor) + 1,
        KC_LanguageName(doc->language), doc->crlf ? "CRLF" : "LF", doc->use_tabs ? "Tabs" : "Spaces"));

    KC_EditorBanners(doc, index);
    if (index >= APP.doc_count) return;     // Closed from a banner
    if (APP.find_open) KC_EditorFindBar(doc);

    GUI_GridForXY(0, -60, 0);
    KC_EditorArea(index, GUI_GridNextY());
}
// < WINDOW
#endif
// < MODULE: UI EDITOR
