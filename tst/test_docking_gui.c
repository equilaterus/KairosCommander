// Real ImKairos window frames with scripted raylib input, following
// lib/imkairos/docs/testing.md. Exercises Commander's immediate-mode docking.
#define main CommanderApplicationMain
#include "../src/main.c"
#undef main
#include "tests/input.h"

static bool preview_drawn;

static void Frame(void)
{
    Rectangle limits = AppWindowLimits();
    AppApplyDockedShapes();
    BeginTextureMode(GUI_STATE.buffer);
    ClearBackground(BLACK);
    GUI_BeginDraw(EGUI_Cursor_Default);
        GUI_UpdateAndDrawWindows(limits);
        preview_drawn = AppDrawDockPreview();
    GUI_EndDraw();
    EndTextureMode();

    BeginDrawing();
        ClearBackground(BLACK);
    EndDrawing();
    AppUpdateDocking();
    TEST_EndFrame();
}

static Vector2 Center(KC_Rect rectangle)
{
    return (Vector2){ rectangle.x + rectangle.width * 0.5f,
        rectangle.y + rectangle.height * 0.5f };
}

static Vector2 TitlePoint(int id)
{
    Rectangle title = GUI_GetWindowTitle(GUI_GetWindow(id)->shape);
    return (Vector2){ title.x + title.width * 0.5f, title.y + title.height * 0.5f };
}

static void BeginDrag(int id)
{
    Vector2 title = TitlePoint(id);
    TEST_IN.mouse = title;
    Frame();
    TEST_Click(title);
    Frame();
}

static Vector2 SlotTarget(int index)
{
    KC_Rect slot = kc_layout_from_normalized(kc_layout_slot(index)->rect,
        AppToRect(AppWindowLimits()));
    return Center(kc_layout_slot_target(slot));
}

int main(void)
{
    memset(&APP, 0, sizeof(APP));
    APP.selected_document = -1;
    TEST_Expect("assets found beside the test executable", AppPrepareAssets());
    InitArtWorkingDirectory();
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(800, 450, "GUI test: Commander docking");
    SetTargetFPS(60);

    GUI_STATE = GUI_MakeStateDefault((Vector2){ 800, 450 });
    GUI_SETUP = GUI_LoadSetupDefault();
    GUI_TEMP = GUI_MakeTempDefault();
    GUI_SetContext(&GUI_STATE, &GUI_SETUP, &GUI_TEMP);

    AppOpenMainWindows();
    AppPrepareWorkspaceWindows();
    Frame();
    TEST_Expect("three initial windows", GUI_CountWindows() == 3);
    TEST_Expect("initial windows docked",
        AppPlacement(KC_EXPLORER_WINDOW)->docked &&
        AppPlacement(KC_EDITOR_WINDOW)->docked &&
        AppPlacement(KC_TERMINAL_WINDOW)->docked);

    // Drag Editor onto Explorer: the immediate-mode preview is drawn during
    // the drag and the occupied slots swap on release.
    BeginDrag(KC_EDITOR_WINDOW);
    TEST_Drag(SlotTarget(0));
    Frame();
    TEST_Expect("window action is moving",
        GUI_TEMP.window_current_action == EGUI_WindowAction_Moving);
    TEST_Expect("dock preview drawn in the moving frame", preview_drawn);
    TEST_Expect("Explorer target selected", AppDockTarget(NULL) == 0);
    TEST_Release();
    Frame();
    TEST_Expect("Editor docked in Explorer slot",
        AppPlacement(KC_EDITOR_WINDOW)->docked &&
        strcmp(AppPlacement(KC_EDITOR_WINDOW)->slot, "explorer") == 0);
    TEST_Expect("Explorer swapped into Editor slot",
        AppPlacement(KC_EXPLORER_WINDOW)->docked &&
        strcmp(AppPlacement(KC_EXPLORER_WINDOW)->slot, "editor") == 0);

    // Shift uses the same drag but suppresses the docking target on release.
    BeginDrag(KC_EDITOR_WINDOW);
    TEST_HoldKey(KEY_LEFT_SHIFT);
    TEST_Drag(SlotTarget(2));
    Frame();
    TEST_Expect("Shift suppresses dock target", AppDockTarget(NULL) == -1);
    TEST_Release();
    Frame();
    TEST_ReleaseKeys();
    TEST_Expect("Shift drop leaves Editor floating",
        !AppPlacement(KC_EDITOR_WINDOW)->docked);
    TEST_Expect("Terminal keeps its slot",
        AppPlacement(KC_TERMINAL_WINDOW)->docked &&
        strcmp(AppPlacement(KC_TERMINAL_WINDOW)->slot, "terminal") == 0);

    AppDockAll();
    TEST_Expect("Dock all restores default slots",
        strcmp(AppPlacement(KC_EXPLORER_WINDOW)->slot, "explorer") == 0 &&
        strcmp(AppPlacement(KC_EDITOR_WINDOW)->slot, "editor") == 0 &&
        strcmp(AppPlacement(KC_TERMINAL_WINDOW)->slot, "terminal") == 0);

    GUI_UnloadSetup(&GUI_SETUP);
    GUI_UnloadState(&GUI_STATE);
    CloseWindow();
    return TEST_FAILURES == 0 ? 0 : 1;
}
