#pragma once
// > MODULE: UI TERMINAL
// The Terminal window: a tab per process (shells, Claude Code, project
// commands) and the screen of the selected one. A ship's cockpit shows its
// Claude Code's screen with the same control; a terminal is in one place at a
// time (its size is the process's).
//
// While the screen has the focus every key goes to the process, Ctrl and Alt
// combinations included, except Ctrl+Shift+C / Ctrl+Shift+V (copy, paste),
// Shift+PageUp / Shift+PageDown (scrollback) and the IDE's F-keys.
#include "_ui_editor.h"
#include "_keyboard.h"

#define KC_SCROLLBAR_W  12

// > INDEX
void    KC_TerminalContents(GUI_Window *window);
void    KC_TerminalStartClaude(const char *mode);
int     KC_SpaceCockpitOfTerm(int slot);        // _ui_space.h: the ship whose cockpit shows it, -1 if none
void    KC_SpaceSetScreen(int session, int screen);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

void KC_TerminalStartClaude(const char *mode)
{
    char claude[KC_PATH_MAX];
    KC_ClaudePath(claude, sizeof(claude));
    char *plain[]       = { claude, NULL };
    char *with_mode[]   = { claude, (char *)mode, NULL };
    const char *title   = mode == NULL ? "claude" : strcmp(mode, "--continue") == 0 ? "claude -c" : "claude -r";
    KC_AppNewTerminal(title, mode == NULL ? plain : with_mode);
}

static Color KC_TermColor(const uint8_t rgb[3])
{
    return (Color){ rgb[0], rgb[1], rgb[2], 255 };
}

// The selection, ordered, in terminal rows (negative: scrollback)
static bool KC_TermSelected(int slot, int row, int col)
{
    if (!APP.term_has_selection || APP.term_sel_slot != slot) return false;
    int r0 = APP.term_sel_row0, c0 = APP.term_sel_col0, r1 = APP.term_sel_row1, c1 = APP.term_sel_col1;
    if (r0 > r1 || (r0 == r1 && c0 > c1)) { int r = r0, c = c0; r0 = r1; c0 = c1; r1 = r; c1 = c; }
    if (row < r0 || row > r1) return false;
    if (row == r0 && col < c0) return false;
    if (row == r1 && col > c1) return false;
    return true;
}

static void KC_TermCopySelection(const KC_Terminal *term)
{
    if (!APP.term_has_selection || term != &APP.terms[APP.term_sel_slot]) return;
    int r0 = APP.term_sel_row0, c0 = APP.term_sel_col0, r1 = APP.term_sel_row1, c1 = APP.term_sel_col1;
    if (r0 > r1 || (r0 == r1 && c0 > c1)) { int r = r0, c = c0; r0 = r1; c0 = c1; r1 = r; c1 = c; }
    size_t capacity = (size_t)(r1 - r0 + 1) * (size_t)(term->cols + 1) * 4 + 1;
    char *text = malloc(capacity);
    if (text == NULL) return;
    KC_TermText(term, r0, c0, r1, c1, text, capacity);
    SetClipboardText(text);
    free(text);
    KC_AppStatus(false, "Copied the terminal selection");
}

static void KC_TermPasteClipboard(KC_Terminal *term)
{
    const char *text = GetClipboardText();
    if (text != NULL) KC_TermPaste(term, text);
}

// > KEYBOARD
static VTermModifier KC_TermModifiers(void)
{
    int mod = VTERM_MOD_NONE;
    if (KC_ShiftDown()) mod |= VTERM_MOD_SHIFT;
    if (KC_AltDown())   mod |= VTERM_MOD_ALT;
    if (KC_CtrlDown())  mod |= VTERM_MOD_CTRL;
    return (VTermModifier)mod;
}

static void KC_TerminalKeys(KC_Terminal *term, int slot, int page)
{
    static const struct { int key; VTermKey vterm; } keys[] = {
        { KEY_ENTER, VTERM_KEY_ENTER }, { KEY_KP_ENTER, VTERM_KEY_ENTER }, { KEY_TAB, VTERM_KEY_TAB },
        { KEY_BACKSPACE, VTERM_KEY_BACKSPACE }, { KEY_ESCAPE, VTERM_KEY_ESCAPE },
        { KEY_UP, VTERM_KEY_UP }, { KEY_DOWN, VTERM_KEY_DOWN }, { KEY_LEFT, VTERM_KEY_LEFT },
        { KEY_RIGHT, VTERM_KEY_RIGHT }, { KEY_INSERT, VTERM_KEY_INS }, { KEY_DELETE, VTERM_KEY_DEL },
        { KEY_HOME, VTERM_KEY_HOME }, { KEY_END, VTERM_KEY_END },
        { KEY_PAGE_UP, VTERM_KEY_PAGEUP }, { KEY_PAGE_DOWN, VTERM_KEY_PAGEDOWN },
        { KEY_F1, VTERM_KEY_FUNCTION(1) }, { KEY_F2, VTERM_KEY_FUNCTION(2) }, { KEY_F3, VTERM_KEY_FUNCTION(3) },
        { KEY_F4, VTERM_KEY_FUNCTION(4) }, { KEY_F8, VTERM_KEY_FUNCTION(8) }, { KEY_F9, VTERM_KEY_FUNCTION(9) },
        { KEY_F10, VTERM_KEY_FUNCTION(10) }, { KEY_F11, VTERM_KEY_FUNCTION(11) }, { KEY_F12, VTERM_KEY_FUNCTION(12) },
    };
    bool ctrl = KC_CtrlDown(), shift = KC_ShiftDown();
    VTermModifier mod = KC_TermModifiers();
    bool typed = false;

    if (ctrl && shift && IsKeyPressed(KEY_C)) { KC_TermCopySelection(term); return; }
    if ((ctrl && shift && IsKeyPressed(KEY_V)) || (shift && IsKeyPressed(KEY_INSERT))) {
        KC_TermPasteClipboard(term);
        APP.term_view[slot] = 0;
        return;
    }
    if (shift && KC_KeyRepeat(KEY_PAGE_UP))     { APP.term_view[slot] += page; return; }
    if (shift && KC_KeyRepeat(KEY_PAGE_DOWN))   { APP.term_view[slot] -= page; return; }

    // Typed text first: within one frame it usually came before Enter
    int codepoint;
    while ((codepoint = GetCharPressed()) > 0) {
        if (ctrl && !IsKeyDown(KEY_RIGHT_ALT)) continue;    // Sent below from the key
        if (KC_AltDown() && !ctrl && codepoint < 128 && isalpha(codepoint)) continue;
        KC_TermChar(term, (uint32_t)codepoint, VTERM_MOD_NONE);
        typed = true;
    }
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        if (!KC_KeyRepeat(keys[i].key)) continue;
        KC_TermKey(term, keys[i].vterm, mod);
        typed = true;
    }
    // Ctrl and Alt with a letter, digit or symbol: GLFW gives no character
    // for Ctrl combinations, so they come from the key
    if (ctrl || KC_AltDown()) {
        for (int key = KEY_A; key <= KEY_Z; key++) {
            if (!KC_KeyRepeat(key)) continue;
            KC_TermChar(term, (uint32_t)('a' + key - KEY_A), mod & ~VTERM_MOD_SHIFT);
            typed = true;
        }
        static const struct { int key; uint32_t ch; } symbols[] = {
            { KEY_SPACE, ' ' }, { KEY_LEFT_BRACKET, '[' }, { KEY_RIGHT_BRACKET, ']' }, { KEY_BACKSLASH, '\\' },
            { KEY_SLASH, '/' }, { KEY_MINUS, '-' }, { KEY_PERIOD, '.' }, { KEY_COMMA, ',' },
            { KEY_ZERO, '0' }, { KEY_ONE, '1' }, { KEY_TWO, '2' }, { KEY_THREE, '3' }, { KEY_FOUR, '4' },
            { KEY_FIVE, '5' }, { KEY_SIX, '6' }, { KEY_SEVEN, '7' }, { KEY_EIGHT, '8' }, { KEY_NINE, '9' },
        };
        for (size_t i = 0; ctrl && i < sizeof(symbols) / sizeof(symbols[0]); i++) {
            if (!KC_KeyRepeat(symbols[i].key)) continue;
            KC_TermChar(term, symbols[i].ch, mod & ~VTERM_MOD_SHIFT);
            typed = true;
        }
    }
    if (typed) {
        APP.term_view[slot]     = 0;
        APP.term_has_selection  = false;
    }
}
// < KEYBOARD

// > SCREEN
static void KC_TerminalScreen(int slot, Rectangle area)
{
    KC_Terminal *term   = &APP.terms[slot];
    float cw = APP.mono.cw, ch = APP.mono.ch;
    float pad           = 4;
    Rectangle bar       = { area.x + area.width - KC_SCROLLBAR_W, area.y, KC_SCROLLBAR_W, area.height };
    Rectangle screen    = { area.x + pad, area.y + pad, area.width - KC_SCROLLBAR_W - 2 * pad, area.height - 2 * pad };
    int cols = (int)(screen.width / cw), rows = (int)(screen.height / ch);
    KC_TermResize(term, rows, cols);
    rows = term->rows;
    cols = term->cols;
    Vector2 mouse = GUI_CTX.temp->cursor_current;

    // Keep the view on the same lines while new ones arrive
    if (APP.term_view[slot] > 0) APP.term_view[slot] += term->sb_count - APP.term_sb_seen[slot];
    APP.term_sb_seen[slot] = term->sb_count;
    if (term->alt_screen) APP.term_view[slot] = 0;

    GUI_BASE_CONTROL_FOCUSED(KC_TERMINAL_FOCUS(slot), area, "Terminal", term->title,
        ((GUI_Opt){ .colors = GUI_GetThemeColor(), .font = GUI_GetFont() }))
    (void)is_activable;

    int view        = APP.term_view[slot];
    int mouse_col   = (int)Clamp(floorf((mouse.x - screen.x) / cw), 0, cols - 1);
    int mouse_row   = (int)Clamp(floorf((mouse.y - screen.y) / ch), 0, rows - 1);
    bool to_program = term->mouse_mode != VTERM_PROP_MOUSE_NONE && !KC_ShiftDown();

    // Mouse: selection here, or to the program when it asked for the mouse
    if (just_focused) {
        if (to_program) {
            KC_TermMouse(term, mouse_row, mouse_col, 1, true, VTERM_MOD_NONE);
        } else {
            APP.term_selecting      = true;
            APP.term_sel_slot       = slot;
            APP.term_has_selection  = false;
            APP.term_sel_row0 = APP.term_sel_row1 = mouse_row - view;
            APP.term_sel_col0 = APP.term_sel_col1 = mouse_col;
            if (GUI_IsDoubleClick()) {
                // A word: up to spaces on both sides
                KC_TermCell cell;
                int row = mouse_row - view, c0 = mouse_col, c1 = mouse_col;
                while (c0 > 0 && KC_TermGetCell(term, row, c0 - 1, &cell) && cell.ch > ' ') c0--;
                while (c1 < cols - 1 && KC_TermGetCell(term, row, c1 + 1, &cell) && cell.ch > ' ') c1++;
                APP.term_sel_col0 = c0;
                APP.term_sel_col1 = c1;
                APP.term_has_selection  = true;
                APP.term_selecting      = false;
            }
        }
    }
    if (APP.term_selecting && APP.term_sel_slot == slot) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            if (mouse.y < screen.y) APP.term_view[slot]++;
            if (mouse.y > screen.y + screen.height) APP.term_view[slot]--;
            APP.term_sel_row1 = mouse_row - APP.term_view[slot];
            APP.term_sel_col1 = mouse_col;
            APP.term_has_selection = APP.term_sel_row1 != APP.term_sel_row0 || APP.term_sel_col1 != APP.term_sel_col0;
        } else {
            APP.term_selecting = false;
        }
    }
    if (is_focused && to_program && IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        KC_TermMouse(term, mouse_row, mouse_col, 1, false, VTERM_MOD_NONE);
    if (is_cursor_over && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        if (APP.term_has_selection && APP.term_sel_slot == slot) { KC_TermCopySelection(term); APP.term_has_selection = false; }
        else KC_TermPasteClipboard(term);
    }
    if (is_cursor_over) {
        GUI_CTX.temp->window_wheel_child = true;
        float wheel = GetMouseWheelMove();
        if (wheel != 0) {
            if (to_program) {
                KC_TermMouse(term, mouse_row, mouse_col, wheel > 0 ? 4 : 5, true, VTERM_MOD_NONE);
            } else if (term->alt_screen) {
                for (int i = 0; i < 3; i++) KC_TermKey(term, wheel > 0 ? VTERM_KEY_UP : VTERM_KEY_DOWN, VTERM_MOD_NONE);
            } else {
                APP.term_view[slot] += (int)(wheel * 3);
            }
        }
        GUI_CTX.temp->cursor = EGUI_Cursor_Text;
    }
    if (is_focused) KC_TerminalKeys(term, slot, rows - 1);
    APP.term_view[slot] = (int)Clamp(APP.term_view[slot], 0, term->sb_count);
    view = APP.term_view[slot];

    // Draw: backgrounds of a row, then its text
    GUI_BeginControlScissor();
        DrawRectangleRec(area, KC_COLOR_TERM_BG);
        int cursor_row, cursor_col;
        KC_TermCursor(term, &cursor_row, &cursor_col);
        // The on-screen keyboard stays off the line being written
        if (cursor_row + view < rows)
            KC_KeyboardField(KC_TERMINAL_FOCUS(slot), (Rectangle){ screen.x, screen.y + (cursor_row + view) * ch, screen.width, ch });
        bool blink_on = fmod(GetTime(), 1.0) < 0.6 || term->output_bytes == 0;
        static KC_TermCell line[1024];
        for (int d = 0; d < rows; d++) {
            int row = d - view;
            float y = screen.y + d * ch;
            int count = cols < 1024 ? cols : 1024;
            for (int col = 0; col < count; col++) KC_TermGetCell(term, row, col, &line[col]);
            for (int col = 0; col < count; col++) {
                KC_TermCell cell = line[col];
                bool reverse    = (cell.attr & KC_TERM_REVERSE) != 0;
                bool selected   = KC_TermSelected(slot, row, col);
                bool has_bg     = reverse || !(cell.attr & KC_TERM_DEFAULT_BG) || selected;
                if (!has_bg) continue;
                Color bg = reverse ? ((cell.attr & KC_TERM_DEFAULT_FG) ? KC_COLOR_TERM_FG : KC_TermColor(cell.fg))
                                   : KC_TermColor(cell.bg);
                if (selected) bg = KC_COLOR_SELECT;
                float width = (cell.attr & KC_TERM_WIDE) ? 2 * cw : cw;
                DrawRectangleRec((Rectangle){ screen.x + col * cw, y, width, ch }, bg);
            }
            for (int col = 0; col < count; col++) {
                KC_TermCell cell = line[col];
                if (cell.ch <= ' ' || cell.ch == KC_TERM_CONTINUED) continue;
                bool reverse = (cell.attr & KC_TERM_REVERSE) != 0;
                Color fg = (cell.attr & KC_TERM_DEFAULT_FG) ? KC_COLOR_TERM_FG : KC_TermColor(cell.fg);
                if (reverse) fg = (cell.attr & KC_TERM_DEFAULT_BG) ? KC_COLOR_TERM_BG : KC_TermColor(cell.bg);
                if ((cell.attr & KC_TERM_BOLD) && (cell.attr & KC_TERM_DEFAULT_FG)) fg = WHITE;
                KC_MonoGlyph(&APP.mono, (int)cell.ch, screen.x + col * cw, y, fg);
                if (cell.attr & KC_TERM_UNDERLINE)
                    DrawRectangleRec((Rectangle){ screen.x + col * cw, y + ch - APP.mono.scale, cw, (float)APP.mono.scale }, fg);
            }
        }
        // Cursor: a block with the focus, an outline without
        int cursor_d = cursor_row + view;
        if (term->cursor_visible && cursor_d < rows && (term->running || term->fd >= 0)) {
            Rectangle block = { screen.x + cursor_col * cw, screen.y + cursor_d * ch, cw, ch };
            if (is_focused && blink_on) {
                KC_TermCell cell;
                KC_TermGetCell(term, cursor_row, cursor_col, &cell);
                DrawRectangleRec(block, KC_COLOR_CARET);
                if (cell.ch > ' ' && cell.ch != KC_TERM_CONTINUED) KC_MonoGlyph(&APP.mono, (int)cell.ch, block.x, block.y, KC_COLOR_TERM_BG);
            } else if (!is_focused) {
                DrawRectangleLinesEx(block, 1, KC_COLOR_CARET);
            }
        }
        KC_DrawScrollbar(bar, (float)(term->sb_count - view), (float)(term->sb_count + rows), (float)rows, true);
        if (view > 0) {
            const char *note = TextFormat(" %d lines up - Shift+PgDn or type to follow ", view);
            float width = (float)TextLength(note) * cw;
            DrawRectangleRec((Rectangle){ screen.x + screen.width - width, screen.y, width, ch }, KC_COLOR_CARET);
            KC_MonoText(&APP.mono, note, screen.x + screen.width - width, screen.y, screen.x + screen.width, KC_COLOR_TERM_BG);
        }
        if (!is_focused) DrawRectangleLinesEx(area, 1, KC_COLOR_SCROLL);
    EndScissorMode();
}
// < SCREEN

// > WINDOW
void KC_TerminalContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    if (!APP.project_open) {
        GUI_GridForY(KC_ROW_H);
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "Open a project to start terminals in it.");
        return;
    }
    // Tabs: the title, and how its process is doing
    for (int i = 0; i < APP.term_count; i++) {
        KC_Terminal *term = &APP.terms[APP.term_order[i]];
        if (term->running)                  snprintf(APP.term_labels[i], sizeof(APP.term_labels[i]), "%s", term->title);
        else if (term->exit_status == 0)    snprintf(APP.term_labels[i], sizeof(APP.term_labels[i]), "%s [ok]", term->title);
        else                                snprintf(APP.term_labels[i], sizeof(APP.term_labels[i]), "%s [%d]", term->title, term->exit_status);
        APP.term_tabs[i] = (GUI_Tab){ .label = APP.term_labels[i] };
    }
    APP.term_strip.count = APP.term_count;
    if (APP.term_count > 0) {
        GUI_GridForXY(0, GUI_TabStripHeight(GUI_GetFont()), 0);
        GUI_TabStrip(GUI_MakeBox(GUI_GridNextY()), &APP.term_strip);
        if (APP.term_strip.clicked >= 0) {
            APP.term_focus_request = true;
            APP.term_has_selection = false;
        }
        if (APP.term_strip.right_clicked >= 0 && !APP.terms[APP.term_order[APP.term_strip.right_clicked]].running)
            KC_AppCloseTerminal(APP.term_strip.right_clicked);
    }

    KC_Terminal *term = KC_AppSelectedTerminal();
    GUI_GridForCols(9, KC_ROW_H);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Shell", NULL)) KC_AppNewTerminal("shell", NULL);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Claude", NULL)) KC_TerminalStartClaude(NULL);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Continue", NULL)) KC_TerminalStartClaude("--continue");
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Resume", NULL)) KC_TerminalStartClaude("--resume");
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Stop", NULL) && term != NULL)
        KC_TermStop(term, GetTime());
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), term != NULL && term->running ? "Kill tab" : "Close tab", NULL)) {
        KC_AppCloseTerminal(APP.term_selected);
        return;
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Copy", NULL) && term != NULL) KC_TermCopySelection(term);
    // The font: raylib's pixel font or Unifont (also the explorer's and the monitors')
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), APP.mono.pixel ? "Unifont" : "Pixel font", NULL)) {
        APP.settings.pixel_font = !APP.mono.pixel;
        APP.mono.pixel          = APP.settings.pixel_font;
        KC_SettingsSave(&APP.settings);
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Paste", NULL) && term != NULL) {
        KC_TermPasteClipboard(term);
        APP.term_focus_request = true;
    }
    if (term == NULL) {
        GUI_GridForY(KC_ROW_H);
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "No terminals: start a shell or Claude Code.");
        return;
    }
    int slot = APP.term_order[APP.term_selected];
    int ship = KC_SpaceCockpitOfTerm(slot);
    if (ship >= 0) {
        APP.term_focus_request = false;
        GUI_GridForCols(4, KC_ROW_H);
        GUI_Text(GUI_MakeBox(GUI_GridNextXn(3)), TextFormat("This screen is in %s's cockpit.", APP.sessions[ship].name));
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Show it here", NULL)) {
            KC_SpaceSetScreen(ship, 1);
            APP.term_focus_request = true;
        }
        return;
    }
    if (APP.term_focus_request) {
        GUI_CTX.temp->control_focus_ptr = KC_TERMINAL_FOCUS(slot);
        APP.term_focus_request = false;
    }
    GUI_GridForXY(0, -60, 0);
    APP.shape_screen = GUI_GridNextY();
    KC_TerminalScreen(slot, APP.shape_screen);
}
// < WINDOW
#endif
// < MODULE: UI TERMINAL
