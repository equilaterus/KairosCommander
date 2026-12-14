#ifndef KC_H
#define KC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <time.h>

#include "layout.h"

#define KC_PATH_MAX       4096
#define KC_NAME_MAX       256
#define KC_MAX_RECENTS    16
#define KC_MAX_DOCUMENTS  16
#define KC_MAX_ENTRIES    4096
#define KC_DOCUMENT_CAP   (1024 * 1024)
#define KC_UNDO_LIMIT     32
#define KC_MAX_OPEN_FILES 16

typedef struct KC_RecentProject {
    char path[KC_PATH_MAX];
    char name[KC_NAME_MAX];
    int64_t opened_at;
} KC_RecentProject;

typedef struct KC_History {
    KC_RecentProject items[KC_MAX_RECENTS];
    int count;
    char last_project[KC_PATH_MAX];
} KC_History;

typedef struct KC_WindowPlacement {
    int id;
    float x, y, width, height;
    bool docked;
    char slot[KC_SLOT_NAME_MAX];
} KC_WindowPlacement;

typedef struct KC_Workspace {
    int version;
    char files[KC_MAX_OPEN_FILES][KC_PATH_MAX];
    int file_count;
    int selected_file;
    KC_WindowPlacement windows[8];
    int window_count;
} KC_Workspace;

typedef enum KC_Language {
    KC_LANG_TEXT,
    KC_LANG_C,
    KC_LANG_CPP,
    KC_LANG_JSON,
    KC_LANG_MARKDOWN,
    KC_LANG_SHELL,
    KC_LANG_CONFIG
} KC_Language;

typedef struct KC_Document {
    char path[KC_PATH_MAX];
    char *text;
    char *shadow;
    size_t capacity;
    size_t size;
    uint64_t saved_hash;
    time_t disk_mtime;
    off_t disk_size;
    bool dirty;
    bool conflict;
    KC_Language language;
    char *undo[KC_UNDO_LIMIT];
    char *redo[KC_UNDO_LIMIT];
    int undo_count;
    int redo_count;
} KC_Document;

typedef struct KC_ExplorerEntry {
    char path[KC_PATH_MAX];
    char name[KC_NAME_MAX];
    int depth;
    bool is_dir;
} KC_ExplorerEntry;

typedef struct KC_Explorer {
    KC_ExplorerEntry entries[KC_MAX_ENTRIES];
    int count;
} KC_Explorer;

typedef struct KC_Commands {
    char build[512];
    char run[512];
    char test[512];
    char clean[512];
} KC_Commands;

const char *kc_basename(const char *path);
bool kc_normalize_directory(const char *path, char *output, size_t output_size);
bool kc_path_inside(const char *root, const char *path);
uint64_t kc_hash_bytes(const void *bytes, size_t size);
const char *kc_language_name(KC_Language language);
KC_Language kc_language_for_path(const char *path);

bool kc_history_load(KC_History *history);
bool kc_history_save(const KC_History *history);
void kc_history_add(KC_History *history, const char *path);
void kc_history_remove(KC_History *history, int index);

bool kc_workspace_load(const char *project, KC_Workspace *workspace);
bool kc_workspace_save(const char *project, const KC_Workspace *workspace);

bool kc_document_open(KC_Document *document, const char *path);
void kc_document_close(KC_Document *document);
bool kc_document_save(KC_Document *document);
bool kc_document_reload(KC_Document *document);
void kc_document_sync_edit(KC_Document *document);
bool kc_document_undo(KC_Document *document);
bool kc_document_redo(KC_Document *document);
bool kc_document_poll_external(KC_Document *document);
int kc_document_line_count(const KC_Document *document);

bool kc_explorer_scan(KC_Explorer *explorer, const char *root);
bool kc_file_create(const char *root, const char *relative, bool directory);
bool kc_file_rename(const char *root, const char *relative, const char *new_relative);
bool kc_file_delete_empty(const char *root, const char *relative);

void kc_commands_load(const char *project, KC_Commands *commands);

#endif
