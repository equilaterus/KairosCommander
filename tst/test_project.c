// Project and explorer tests: history, workspace, commands, the tree and
// file operations, on a temporary configuration and project
#define IMPLEMENT_ALL 1
#include "_explorer.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); failures++; } } while (0)

static char base[256], project[512];

static void Write(const char *relative, const char *text)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", project, relative);
    FILE *file = fopen(path, "w");
    fputs(text, file);
    fclose(file);
}

static void TestHistory(void)
{
    KC_History history;
    KC_HistoryLoad(&history);
    CHECK(history.count == 0 && history.last[0] == '\0');
    KC_HistoryAdd(&history, "/a");
    KC_HistoryAdd(&history, "/b");
    KC_HistoryAdd(&history, "/a");      // Moves to the front, not repeated
    CHECK(history.count == 2);
    CHECK(strcmp(history.items[0].path, "/a") == 0 && strcmp(history.last, "/a") == 0);
    CHECK(KC_HistorySave(&history));
    KC_History loaded;
    KC_HistoryLoad(&loaded);
    CHECK(loaded.count == 2 && strcmp(loaded.items[1].path, "/b") == 0 && strcmp(loaded.last, "/a") == 0);
    KC_HistoryRemove(&loaded, 0);
    CHECK(loaded.count == 1 && strcmp(loaded.items[0].path, "/b") == 0 && loaded.last[0] == '\0');
    for (int i = 0; i < 40; i++) {
        char path[32];
        snprintf(path, sizeof(path), "/p%d", i);
        KC_HistoryAdd(&loaded, path);
    }
    CHECK(loaded.count == KC_MAX_RECENTS && strcmp(loaded.items[0].path, "/p39") == 0);
}

static void TestWorkspace(void)
{
    KC_Workspace workspace, loaded;
    KC_WorkspaceDefault(&workspace);
    workspace.file_count = 2;
    snprintf(workspace.files[0], KC_PATH_MAX, "%s/main.c", project);
    snprintf(workspace.files[1], KC_PATH_MAX, "%s/notes.md", project);
    workspace.file_lines[1] = 42;
    workspace.selected = 1;
    workspace.explorer_width = 0.3f;
    workspace.windows[EKC_Win_Terminal] = (KC_Placement){ false, 10, 20, 700, 300, EKC_Win_Terminal };
    workspace.windows[EKC_Win_Editor].docked = true;
    workspace.windows[EKC_Win_Explorer].slot = EKC_Win_Editor;     // Swapped
    workspace.windows[EKC_Win_Editor].slot   = EKC_Win_Explorer;
    workspace.expanded_count = 1;
    snprintf(workspace.expanded[0], KC_PATH_MAX, "%s/src", project);
    CHECK(KC_WorkspaceSave(project, &workspace));
    KC_WorkspaceLoad(project, &loaded);
    CHECK(loaded.file_count == 2 && loaded.selected == 1 && loaded.file_lines[1] == 42);
    CHECK(strcmp(loaded.files[1], workspace.files[1]) == 0);
    CHECK(loaded.explorer_width > 0.29f && loaded.explorer_width < 0.31f);
    CHECK(!loaded.windows[EKC_Win_Terminal].docked && loaded.windows[EKC_Win_Terminal].width == 700);
    CHECK(loaded.windows[EKC_Win_Editor].docked);
    CHECK(loaded.windows[EKC_Win_Explorer].slot == EKC_Win_Editor && loaded.windows[EKC_Win_Editor].slot == EKC_Win_Explorer);
    CHECK(loaded.expanded_count == 1);
    // Another project starts from the defaults
    KC_WorkspaceLoad("/elsewhere", &loaded);
    // (floating over the cockpit)
    CHECK(loaded.file_count == 0 && !loaded.windows[EKC_Win_Terminal].docked && !loaded.windows[EKC_Win_Editor].docked);

    KC_Settings settings;
    KC_SettingsLoad(&settings);
    CHECK(!settings.pixel_font && !settings.gui_unifont);    // By default texts in Unifont, the GUI in ShareTech
    CHECK(settings.fullscreen && settings.maximized && !settings.deck_mode);
    settings.font_scale = 1.5f;
    settings.fullscreen = false;
    settings.width = 1000;
    CHECK(!settings.clock_24h);
    settings.clock_24h = true;
    CHECK(settings.music_on);                               // Music on by default
    settings.music_on = false;
    CHECK(KC_SettingsSave(&settings));
    KC_SettingsLoad(&settings);
    CHECK(!settings.music_on && settings.clock_24h && settings.font_scale == 1.5f && settings.width == 1000 && !settings.fullscreen);
}

static void TestCommands(void)
{
    KC_Commands commands;
    KC_CommandsLoad(project, &commands);
    CHECK(commands.build[0] == '\0' && !commands.from_file);
    Write("Makefile", "all:\n");
    KC_CommandsLoad(project, &commands);
    CHECK(strcmp(commands.build, "make") == 0 && strcmp(commands.test, "make test") == 0 && !commands.from_file);
    Write(KC_PROJECT_INI, "# mine\n[commands]\nbuild = make -j8 all\nrun = ./bin/game --windowed\n");
    KC_CommandsLoad(project, &commands);
    CHECK(commands.from_file);
    CHECK(strcmp(commands.build, "make -j8 all") == 0);
    CHECK(strcmp(commands.run, "./bin/game --windowed") == 0);
    CHECK(strcmp(commands.test, "make test") == 0);     // Not in the file: guessed
    CHECK(KC_CommandsCreateFile(project, &commands));   // Exists: left as it is
    char path[1024], text[256];
    snprintf(path, sizeof(path), "%s/%s", project, KC_PROJECT_INI);
    FILE *file = fopen(path, "r");
    size_t n = fread(text, 1, sizeof(text) - 1, file);
    text[n] = '\0';
    fclose(file);
    CHECK(strncmp(text, "# mine", 6) == 0);
}

static void TestExplorer(void)
{
    char path[1024], created[KC_PATH_MAX], error[128];
    snprintf(path, sizeof(path), "%s/src", project);
    mkdir(path, 0755);
    snprintf(path, sizeof(path), "%s/.git", project);
    mkdir(path, 0755);
    snprintf(path, sizeof(path), "%s/node_modules", project);
    mkdir(path, 0755);
    Write("src/b.c", "");
    Write("src/A.h", "");
    Write("readme.md", "");

    KC_Explorer explorer;
    CHECK(KC_ExplorerInit(&explorer, project));
    CHECK(KC_ExplorerScan(&explorer));
    // Directories first, ignored ones hidden, collapsed by default
    CHECK(explorer.count == 4);
    CHECK(strcmp(explorer.rows[0].name, "src") == 0 && explorer.rows[0].is_dir && !explorer.rows[0].expanded);
    for (int i = 0; i < explorer.count; i++)
        CHECK(strcmp(explorer.rows[i].name, ".git") != 0 && strcmp(explorer.rows[i].name, "node_modules") != 0);
    KC_ExplorerToggle(&explorer, explorer.rows[0].path);
    CHECK(KC_ExplorerScan(&explorer));
    CHECK(explorer.count == 6);
    CHECK(strcmp(explorer.rows[1].name, "A.h") == 0 && explorer.rows[1].depth == 1);
    CHECK(!KC_ExplorerScan(&explorer));         // Nothing changed

    // An external change shows on the next scan
    Write("src/new.c", "");
    CHECK(KC_ExplorerScan(&explorer));
    CHECK(explorer.count == 7);

    // Create, rename, delete
    snprintf(path, sizeof(path), "%s/src", project);
    CHECK(KC_FileCreate(project, path, "made.c", false, created, error, sizeof(error)));
    CHECK(access(created, F_OK) == 0);
    CHECK(!KC_FileCreate(project, path, "made.c", false, NULL, error, sizeof(error)));
    CHECK(!KC_FileCreate(project, path, "../escape.c", false, NULL, error, sizeof(error)));
    CHECK(!KC_FileCreate(project, "/tmp", "x.c", false, NULL, error, sizeof(error)));
    CHECK(KC_FileRename(project, created, "renamed.c", created, error, sizeof(error)));
    CHECK(strstr(created, "/src/renamed.c") != NULL && access(created, F_OK) == 0);
    CHECK(KC_FileDelete(project, created, error, sizeof(error)));
    CHECK(access(created, F_OK) != 0);
    // Never a tree: a directory with files is refused
    CHECK(!KC_FileDelete(project, path, error, sizeof(error)));
    CHECK(strcmp(error, "The directory is not empty") == 0);
    CHECK(access(path, F_OK) == 0);
    CHECK(!KC_FileDelete(project, project, error, sizeof(error)));
    CHECK(KC_FileCreate(project, path, "empty", true, created, error, sizeof(error)));
    CHECK(KC_FileDelete(project, created, error, sizeof(error)));

    // Reveal opens the directories down to a file
    KC_ExplorerToggle(&explorer, path);
    CHECK(!KC_ExplorerIsOpen(&explorer, path));
    snprintf(created, sizeof(created), "%s/src/b.c", project);
    KC_ExplorerReveal(&explorer, created);
    CHECK(KC_ExplorerIsOpen(&explorer, path));
    KC_ExplorerFree(&explorer);
}

int main(void)
{
    char config[300];
    snprintf(base, sizeof(base), "/tmp/kc-test-project-XXXXXX");
    if (mkdtemp(base) == NULL) return 1;
    snprintf(config, sizeof(config), "%s/config", base);
    snprintf(project, sizeof(project), "%s/project", base);
    mkdir(project, 0755);
    setenv("XDG_CONFIG_HOME", config, 1);
    char normalized[KC_PATH_MAX];
    CHECK(KC_NormalizeDirectory(project, normalized, sizeof(normalized)));
    CHECK(!KC_NormalizeDirectory("/no/such/dir", normalized, sizeof(normalized)));
    CHECK(KC_PathInside("/a/b", "/a/b/c") && !KC_PathInside("/a/b", "/a/bc"));
    TestHistory();
    TestWorkspace();
    TestCommands();
    TestExplorer();
    char command[400];
    snprintf(command, sizeof(command), "rm -r '%s'", base);
    if (system(command) != 0) return 1;
    if (failures) { fprintf(stderr, "project: %d failure(s)\n", failures); return 1; }
    printf("project tests passed\n");
    return 0;
}
