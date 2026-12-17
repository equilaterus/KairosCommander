#pragma once
// > MODULE: UI EDITOR
// The Editor window: tabs of the open documents, their commands, banners
// for changes on disk, the find bar and the text area, ImKairos's
// GUI_FileEditor (each document is a GUI_Document and its own focus).
#include "_ui_text.h"

#define KC_ROW_H        26
#define KC_LOOK_TEXT    EGUI_ThemeColor_KairosEditor    // The text area

// > INDEX
void    KC_EditorContents(GUI_Window *window);
// Whether a document has the keyboard
bool    KC_EditorFocused(void);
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

bool KC_EditorFocused(void)
{
    const void *focus = GUI_CTX.temp->control_focus_ptr;
    return focus >= (const void *)&APP.docs[0] && focus < (const void *)&APP.docs[KC_MAX_DOCS];
}

static void KC_EditorOpenFind(GUI_Document *doc)
{
    if (GUI_DocHasSelection(doc)) {
        char *selection = GUI_DocCopySelection(doc);
        if (selection != NULL && strchr(selection, '\n') == NULL)
            snprintf(APP.find_text, sizeof(APP.find_text), "%s", selection);
        free(selection);
    }
    APP.find_open           = true;
    APP.find_focus_request  = true;
}

static void KC_EditorFind(GUI_Document *doc, bool forward)
{
    if (APP.find_text[0] == '\0') return;
    if (GUI_DocFind(doc, APP.find_text, forward, APP.find_case)) doc->ensure_visible = true;
    else KC_AppStatus(true, "Not found: %s", APP.find_text);
}

// > TEXT AREA
// ImKairos's GUI_FileEditor: the text, its keys and mouse, the gutter, the
// scrollbars and the matches. Here: the find bar's text in the document (F3
// and the matches use it), the text zoom (Text +/-), focus requests, Ctrl+F
// and Escape for the find bar, and what its check of the disk found.
static void KC_EditorArea(int index, Rectangle area)
{
    GUI_Document *doc = &APP.docs[index];
    snprintf(doc->find, sizeof(doc->find), "%s", APP.find_text);
    doc->find_case      = APP.find_case;
    doc->show_matches   = APP.find_open;
    doc->zoom           = (float)APP.mono.scale;
    APP.shape_text      = area;

    if (APP.editor_focus_request) {
        GUI_SetFocus(doc);
        APP.editor_focus_request = false;
    }
    GUI_Box box     = GUI_MakeBox(area);
    box.opt.font    = EGUI_Font_Default;            // Unifont: monospaced
    box.opt.colors  = KC_LOOK_TEXT;
    KC_AppDiskChange(index, GUI_FileEditor(box, doc));

    if (GUI_IsFocused(doc)) {
        if (KC_CtrlDown() && IsKeyPressed(KEY_F))   KC_EditorOpenFind(doc);
        if (IsKeyPressed(KEY_ESCAPE))               APP.find_open = false;
    }
}
// < TEXT AREA

// > WINDOW
static void KC_EditorBanners(GUI_Document *doc, int index)
{
    if (doc->conflict) {
        GUI_GridForCols(5, KC_ROW_H);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextXn(3), KC_TextTheme(GUI_GetThemeColor(), EGUI_ThemeColor_Red)), "Changed on disk while you have unsaved changes");
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Reload disk", NULL)) {
            GUI_DocReload(doc);
            KC_AppStatus(false, "Reloaded %s from disk: Ctrl+Z brings your text back", KC_Basename(doc->path));
        }
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Keep mine", NULL)) {
            GUI_DocKeepMine(doc);
            KC_AppStatus(false, "Kept your text: saving %s will overwrite the disk", KC_Basename(doc->path));
        }
    } else if (doc->missing) {
        GUI_GridForCols(5, KC_ROW_H);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextXn(3), KC_TextTheme(GUI_GetThemeColor(), EGUI_ThemeColor_Red)), "Deleted on disk");
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save again", NULL)) KC_AppSaveDoc(index);
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Close", NULL)) KC_AppCloseDoc(index);
    }
    if (APP.prompt == EKC_Prompt_CloseDoc && APP.prompt_doc == index) {
        GUI_GridForCols(5, KC_ROW_H);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextXn(2), KC_TextTheme(GUI_GetThemeColor(), EGUI_ThemeColor_Red)), TextFormat("%s has unsaved changes", KC_Basename(doc->path)));
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save, close", NULL)) {
            APP.prompt = EKC_Prompt_None;
            if (KC_AppSaveDoc(index)) KC_AppCloseDoc(index);
        }
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Discard", NULL)) {
            APP.prompt = EKC_Prompt_None;
            KC_AppCloseDoc(index);
        }
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Cancel", NULL)) APP.prompt = EKC_Prompt_None;
    }
}

static void KC_EditorFindBar(GUI_Document *doc)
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
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), TextFormat("%d found", GUI_DocCountMatches(doc, APP.find_text, APP.find_case)));
}

void KC_EditorContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    if (APP.doc_count == 0) {
        GUI_GridForY(KC_ROW_H);
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "No open files: pick one in the Project window.");
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "Ctrl+S save  Ctrl+F find  Ctrl+W close  Ctrl+Tab next file");
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "F7 build  F5 run  F6 test  Shift+F5 stop  Ctrl+` terminal");
        return;
    }
    // Tabs
    for (int i = 0; i < APP.doc_count; i++) {
        GUI_Document *doc = &APP.docs[i];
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
    GUI_Document *doc = &APP.docs[index];

    // Commands and where the cursor is
    GUI_GridForCols(9, KC_ROW_H);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save", NULL)) KC_AppSaveDoc(index);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Close", NULL)) {
        if (doc->dirty) { APP.prompt = EKC_Prompt_CloseDoc; APP.prompt_doc = index; }
        else { KC_AppCloseDoc(index); return; }
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Undo", NULL)) { GUI_DocUndo(doc); doc->ensure_visible = true; }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Redo", NULL)) { GUI_DocRedo(doc); doc->ensure_visible = true; }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Find", NULL)) KC_EditorOpenFind(doc);
    GUI_Text(GUI_MakeBox(GUI_GridNextXn(4)), TextFormat("Ln %d, Col %d  %s  %s  %s",
        GUI_DocLineOf(doc, doc->cursor) + 1, GUI_DocColumnOf(doc, doc->cursor) + 1,
        GUI_LangName(doc->lang), doc->crlf ? "CRLF" : "LF", doc->use_tabs ? "Tabs" : "Spaces"));

    KC_EditorBanners(doc, index);
    if (index >= APP.doc_count) return;     // Closed from a banner
    if (APP.find_open) KC_EditorFindBar(doc);

    GUI_GridForXY(0, -60, 0);
    KC_EditorArea(index, GUI_GridNextY());
}
// < WINDOW
#endif
// < MODULE: UI EDITOR
