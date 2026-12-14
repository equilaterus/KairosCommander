#pragma once
// > MODULE: EXPLORER
// The project's directory tree, as rows to draw: only the directories the
// user expanded are read, so rescanning it every second stays cheap and
// shows what Claude Code or a build changed.
//
// File operations stay inside the project. Deleting removes one file or one
// empty directory: never a tree.
#ifndef IDE_SYNTAX_HL
 #include <dirent.h>
 #include <errno.h>
 #include <stdbool.h>
 #include <stdio.h>
 #include <stdlib.h>
 #include <string.h>
 #include <sys/stat.h>
 #include <unistd.h>
 #include "_project.h"
#endif

#define KC_EXPLORER_MAX_ROWS    8192
#define KC_EXPLORER_MAX_OPEN    256
#define KC_NAME_MAX             256

// > TYPES
typedef struct {
    char            path[KC_PATH_MAX];
    char            name[KC_NAME_MAX];
    int             depth;
    bool            is_dir;
    bool            expanded;
} KC_ExplorerRow;

typedef struct {
    char            root[KC_PATH_MAX];
    KC_ExplorerRow  *rows;
    int             count;
    bool            truncated;              // More than KC_EXPLORER_MAX_ROWS
    char            (*open)[KC_PATH_MAX];   // Expanded directories (absolute)
    int             open_count;
    uint64_t        signature;              // Changes when the listing changes
} KC_Explorer;

// > INDEX
bool    KC_ExplorerInit(KC_Explorer *explorer, const char *root);
void    KC_ExplorerFree(KC_Explorer *explorer);
bool    KC_ExplorerScan(KC_Explorer *explorer);
bool    KC_ExplorerIsOpen(const KC_Explorer *explorer, const char *path);
void    KC_ExplorerToggle(KC_Explorer *explorer, const char *path);
void    KC_ExplorerReveal(KC_Explorer *explorer, const char *path);
bool    KC_ExplorerIgnored(const char *name);
// File operations: `name` is one path component; errors in `error`
bool    KC_FileCreate(const char *root, const char *directory, const char *name, bool is_dir, char *out_path, char *error, size_t error_size);
bool    KC_FileRename(const char *root, const char *path, const char *name, char *out_path, char *error, size_t error_size);
bool    KC_FileDelete(const char *root, const char *path, char *error, size_t error_size);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

// Directories that are never worth browsing: version control, build output,
// dependencies and caches
bool KC_ExplorerIgnored(const char *name)
{
    static const char *ignored[] = {
        ".git", ".hg", ".svn", "node_modules", "bin", "obj", "build", "out", "dist", "target",
        ".cache", "__pycache__", ".venv", "venv", ".idea", ".vs", ".gradle", ".next", "zig-cache",
        ".zig-cache", "cmake-build-debug", "cmake-build-release", "tmp", NULL
    };
    for (int i = 0; ignored[i] != NULL; i++)
        if (strcmp(name, ignored[i]) == 0) return true;
    return false;
}

bool KC_ExplorerInit(KC_Explorer *explorer, const char *root)
{
    memset(explorer, 0, sizeof(*explorer));
    snprintf(explorer->root, sizeof(explorer->root), "%s", root);
    explorer->rows = calloc(KC_EXPLORER_MAX_ROWS, sizeof(KC_ExplorerRow));
    explorer->open = calloc(KC_EXPLORER_MAX_OPEN, KC_PATH_MAX);
    return explorer->rows != NULL && explorer->open != NULL;
}

void KC_ExplorerFree(KC_Explorer *explorer)
{
    free(explorer->rows);
    free(explorer->open);
    memset(explorer, 0, sizeof(*explorer));
}

bool KC_ExplorerIsOpen(const KC_Explorer *explorer, const char *path)
{
    for (int i = 0; i < explorer->open_count; i++)
        if (strcmp(explorer->open[i], path) == 0) return true;
    return false;
}

void KC_ExplorerToggle(KC_Explorer *explorer, const char *path)
{
    for (int i = 0; i < explorer->open_count; i++) {
        if (strcmp(explorer->open[i], path) != 0) continue;
        memmove(explorer->open[i], explorer->open[i + 1], (size_t)(explorer->open_count - i - 1) * KC_PATH_MAX);
        explorer->open_count--;
        return;
    }
    if (explorer->open_count < KC_EXPLORER_MAX_OPEN)
        snprintf(explorer->open[explorer->open_count++], KC_PATH_MAX, "%s", path);
}

// Expands every directory between the root and `path`
void KC_ExplorerReveal(KC_Explorer *explorer, const char *path)
{
    char directory[KC_PATH_MAX];
    size_t root_length = strlen(explorer->root);
    if (!KC_PathInside(explorer->root, path)) return;
    for (const char *slash = path + root_length + 1; (slash = strchr(slash, '/')) != NULL; slash++) {
        snprintf(directory, sizeof(directory), "%.*s", (int)(slash - path), path);
        if (!KC_ExplorerIsOpen(explorer, directory)) KC_ExplorerToggle(explorer, directory);
    }
}

typedef struct {
    char    name[KC_NAME_MAX];
    bool    is_dir;
} KC_DirItem;

static int KC_DirItemCompare(const void *a, const void *b)
{
    const KC_DirItem *left = a, *right = b;
    if (left->is_dir != right->is_dir) return left->is_dir ? -1 : 1;
    return strcasecmp(left->name, right->name);
}

static void KC_ExplorerScanDir(KC_Explorer *explorer, const char *directory, int depth)
{
    DIR *handle = opendir(directory);
    if (handle == NULL) return;
    int count = 0, capacity = 64;
    KC_DirItem *items = malloc((size_t)capacity * sizeof(KC_DirItem));
    struct dirent *entry;
    while (items != NULL && (entry = readdir(handle)) != NULL) {
        const char *name = entry->d_name;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
        char path[KC_PATH_MAX];
        struct stat info;
        if (snprintf(path, sizeof(path), "%s/%s", directory, name) >= (int)sizeof(path)) continue;
        if (stat(path, &info) != 0) continue;
        bool is_dir = S_ISDIR(info.st_mode);
        if (is_dir && KC_ExplorerIgnored(name)) continue;
        if (count == capacity) {
            capacity *= 2;
            KC_DirItem *grown = realloc(items, (size_t)capacity * sizeof(KC_DirItem));
            if (grown == NULL) break;
            items = grown;
        }
        snprintf(items[count].name, KC_NAME_MAX, "%s", name);
        items[count].is_dir = is_dir;
        count++;
    }
    closedir(handle);
    if (items == NULL) return;
    qsort(items, (size_t)count, sizeof(KC_DirItem), KC_DirItemCompare);
    for (int i = 0; i < count; i++) {
        if (explorer->count == KC_EXPLORER_MAX_ROWS) { explorer->truncated = true; break; }
        KC_ExplorerRow *row = &explorer->rows[explorer->count++];
        snprintf(row->path, sizeof(row->path), "%s/%s", directory, items[i].name);
        snprintf(row->name, sizeof(row->name), "%s", items[i].name);
        row->depth      = depth;
        row->is_dir     = items[i].is_dir;
        row->expanded   = row->is_dir && KC_ExplorerIsOpen(explorer, row->path);
        explorer->signature = KC_Hash(row->path, strlen(row->path)) ^ (explorer->signature * 31);
        if (row->expanded) KC_ExplorerScanDir(explorer, row->path, depth + 1);
    }
    free(items);
}

// Lists the tree again; returns true when it changed
bool KC_ExplorerScan(KC_Explorer *explorer)
{
    uint64_t before     = explorer->signature;
    explorer->count     = 0;
    explorer->truncated = false;
    explorer->signature = 0;
    KC_ExplorerScanDir(explorer, explorer->root, 0);
    return explorer->signature != before;
}

static bool KC_ValidName(const char *name, char *error, size_t error_size)
{
    if (name[0] == '\0' || strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || strchr(name, '/') != NULL) {
        snprintf(error, error_size, "Invalid name: use one file or directory name");
        return false;
    }
    return true;
}

bool KC_FileCreate(const char *root, const char *directory, const char *name, bool is_dir, char *out_path, char *error, size_t error_size)
{
    char path[KC_PATH_MAX];
    if (!KC_ValidName(name, error, error_size)) return false;
    if (!KC_PathInside(root, directory)) { snprintf(error, error_size, "Outside the project"); return false; }
    snprintf(path, sizeof(path), "%s/%s", directory, name);
    if (access(path, F_OK) == 0) { snprintf(error, error_size, "%s already exists", name); return false; }
    bool ok;
    if (is_dir) {
        ok = mkdir(path, 0755) == 0;
    } else {
        int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
        ok = fd >= 0;
        if (ok) close(fd);
    }
    if (!ok) { snprintf(error, error_size, "%s", strerror(errno)); return false; }
    if (out_path != NULL) snprintf(out_path, KC_PATH_MAX, "%s", path);
    return true;
}

bool KC_FileRename(const char *root, const char *path, const char *name, char *out_path, char *error, size_t error_size)
{
    char target[KC_PATH_MAX];
    if (!KC_ValidName(name, error, error_size)) return false;
    if (!KC_PathInside(root, path) || strcmp(root, path) == 0) {
        snprintf(error, error_size, "Outside the project");
        return false;
    }
    const char *slash = strrchr(path, '/');
    snprintf(target, sizeof(target), "%.*s/%s", (int)(slash - path), path, name);
    if (access(target, F_OK) == 0) { snprintf(error, error_size, "%s already exists", name); return false; }
    if (rename(path, target) != 0) { snprintf(error, error_size, "%s", strerror(errno)); return false; }
    if (out_path != NULL) snprintf(out_path, KC_PATH_MAX, "%s", target);
    return true;
}

bool KC_FileDelete(const char *root, const char *path, char *error, size_t error_size)
{
    struct stat info;
    if (!KC_PathInside(root, path) || strcmp(root, path) == 0) {
        snprintf(error, error_size, "Outside the project");
        return false;
    }
    if (lstat(path, &info) != 0) { snprintf(error, error_size, "%s", strerror(errno)); return false; }
    bool ok = S_ISDIR(info.st_mode) ? rmdir(path) == 0 : unlink(path) == 0;
    if (!ok) {
        if (errno == ENOTEMPTY || errno == EEXIST) snprintf(error, error_size, "The directory is not empty");
        else snprintf(error, error_size, "%s", strerror(errno));
    }
    return ok;
}
#endif
// < MODULE: EXPLORER
