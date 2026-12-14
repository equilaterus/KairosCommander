#define _POSIX_C_SOURCE 200809L
#include "kc.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void write_text(const char *path, const char *text)
{
    FILE *file = fopen(path, "w");
    assert(file != NULL);
    assert(fputs(text, file) >= 0);
    assert(fclose(file) == 0);
}

int main(void)
{
    char root[] = "/tmp/kairos-core-XXXXXX";
    char path[KC_PATH_MAX], nested[KC_PATH_MAX];
    KC_History history, loaded_history;
    KC_Workspace workspace = {0}, loaded_workspace;
    KC_Document document;
    static KC_Explorer explorer;
    KC_Commands commands;

    assert(mkdtemp(root) != NULL);
    snprintf(path, sizeof(path), "%s/config", root);
    assert(mkdir(path, 0700) == 0);
    assert(setenv("XDG_CONFIG_HOME", path, 1) == 0);

    memset(&history, 0, sizeof(history));
    kc_history_add(&history, root);
    assert(history.count == 1);
    assert(kc_history_save(&history));
    assert(kc_history_load(&loaded_history));
    assert(loaded_history.count == 1);
    assert(strcmp(loaded_history.last_project, root) == 0);

    snprintf(path, sizeof(path), "%s/source.c", root);
    write_text(path, "int main(void) { return 0; }\n");
    snprintf(workspace.files[0], sizeof(workspace.files[0]), "%s", path);
    workspace.file_count = 1;
    workspace.selected_file = 0;
    workspace.version = 2;
    workspace.windows[0] = (KC_WindowPlacement){ .id = 2, .x = 0.2f, .y = 0.1f,
        .width = 0.6f, .height = 0.7f, .docked = true };
    snprintf(workspace.windows[0].slot, sizeof(workspace.windows[0].slot), "editor");
    workspace.window_count = 1;
    assert(kc_workspace_save(root, &workspace));
    assert(kc_workspace_load(root, &loaded_workspace));
    assert(loaded_workspace.file_count == 1 && loaded_workspace.selected_file == 0);
    assert(loaded_workspace.windows[0].width > 0.59f);
    assert(loaded_workspace.windows[0].docked);
    assert(strcmp(loaded_workspace.windows[0].slot, "editor") == 0);

    {
        KC_Rect region = { 0, 40, 1000, 700 };
        KC_Rect normalized = { 0.1f, 0.2f, 0.5f, 0.4f };
        KC_Rect canvas = kc_layout_from_normalized(normalized, region);
        KC_Rect roundtrip = kc_layout_to_normalized(canvas, region);
        KC_Rect target = kc_layout_slot_target(canvas);
        assert(roundtrip.x > 0.099f && roundtrip.x < 0.101f);
        assert(kc_rect_contains(target, target.x + 1, target.y + 1));
        assert(kc_layout_slot_at(region, 10, 50) == 0);
        assert(kc_layout_slot_index("terminal") == 2);
    }

    assert(kc_document_open(&document, path));
    snprintf(document.text, document.capacity, "int changed;\n");
    kc_document_sync_edit(&document);
    assert(document.dirty && document.undo_count == 1);
    assert(kc_document_undo(&document));
    assert(strstr(document.text, "main") != NULL);
    assert(kc_document_redo(&document));
    assert(strstr(document.text, "changed") != NULL);
    assert(kc_document_save(&document) && !document.dirty);
    write_text(path, "external\n");
    assert(kc_document_poll_external(&document));
    assert(strcmp(document.text, "external\n") == 0);
    snprintf(document.text, document.capacity, "local\n");
    kc_document_sync_edit(&document);
    sleep(1);
    write_text(path, "external conflict\n");
    assert(kc_document_poll_external(&document) && document.conflict);
    kc_document_close(&document);

    assert(kc_file_create(root, "folder", true));
    assert(kc_file_create(root, "folder/note.txt", false));
    assert(kc_file_rename(root, "folder/note.txt", "folder/renamed.txt"));
    assert(!kc_file_delete_empty(root, "folder"));
    assert(kc_file_delete_empty(root, "folder/renamed.txt"));
    assert(kc_file_delete_empty(root, "folder"));
    assert(!kc_file_create(root, "../escape", false));

    snprintf(nested, sizeof(nested), "%s/node_modules", root);
    assert(mkdir(nested, 0755) == 0);
    assert(kc_explorer_scan(&explorer, root));
    for (int i = 0; i < explorer.count; i++) assert(strcmp(explorer.entries[i].name, "node_modules") != 0);

    snprintf(path, sizeof(path), "%s/.kairos-commander.ini", root);
    write_text(path, "[commands]\nbuild = cc main.c\ntest = ./tests\n");
    kc_commands_load(root, &commands);
    assert(strcmp(commands.build, "cc main.c") == 0);
    assert(strcmp(commands.test, "./tests") == 0);
    assert(strcmp(commands.clean, "make clean") == 0);

    printf("core tests passed\n");
    return 0;
}
