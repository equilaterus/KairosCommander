#define _XOPEN_SOURCE 700
#include "kc.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static bool kc_config_dir(char *output, size_t capacity)
{
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    int written;

    if (xdg != NULL && xdg[0] != '\0')
        written = snprintf(output, capacity, "%s/kairos-commander", xdg);
    else if (home != NULL && home[0] != '\0')
        written = snprintf(output, capacity, "%s/.config/kairos-commander", home);
    else
        return false;
    if (written < 0 || (size_t)written >= capacity) return false;
    if (mkdir(output, 0700) != 0 && errno != EEXIST) return false;
    return true;
}

static char *kc_trim(char *text)
{
    char *end;
    while (isspace((unsigned char)*text)) text++;
    end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) end--;
    *end = '\0';
    return text;
}

const char *kc_basename(const char *path)
{
    const char *slash;
    if (path == NULL || path[0] == '\0') return "";
    slash = strrchr(path, '/');
    return slash == NULL ? path : slash + 1;
}

bool kc_normalize_directory(const char *path, char *output, size_t output_size)
{
    char resolved[KC_PATH_MAX];
    struct stat status;
    if (path == NULL || realpath(path, resolved) == NULL) return false;
    if (stat(resolved, &status) != 0 || !S_ISDIR(status.st_mode)) return false;
    if (strlen(resolved) + 1 > output_size) return false;
    strcpy(output, resolved);
    return true;
}

bool kc_path_inside(const char *root, const char *path)
{
    size_t length = strlen(root);
    if (strncmp(root, path, length) != 0) return false;
    return path[length] == '\0' || path[length] == '/';
}

uint64_t kc_hash_bytes(const void *bytes, size_t size)
{
    const unsigned char *data = bytes;
    uint64_t hash = UINT64_C(1469598103934665603);
    for (size_t i = 0; i < size; i++) {
        hash ^= data[i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

KC_Language kc_language_for_path(const char *path)
{
    const char *name = kc_basename(path);
    const char *dot = strrchr(name, '.');
    if (dot == NULL) {
        if (strcmp(name, "Makefile") == 0 || strcmp(name, "Dockerfile") == 0)
            return KC_LANG_CONFIG;
        return KC_LANG_TEXT;
    }
    if (!strcmp(dot, ".c") || !strcmp(dot, ".h")) return KC_LANG_C;
    if (!strcmp(dot, ".cc") || !strcmp(dot, ".cpp") || !strcmp(dot, ".cxx") ||
        !strcmp(dot, ".hh") || !strcmp(dot, ".hpp")) return KC_LANG_CPP;
    if (!strcmp(dot, ".json")) return KC_LANG_JSON;
    if (!strcmp(dot, ".md") || !strcmp(dot, ".markdown")) return KC_LANG_MARKDOWN;
    if (!strcmp(dot, ".sh") || !strcmp(dot, ".bash") || !strcmp(dot, ".zsh")) return KC_LANG_SHELL;
    if (!strcmp(dot, ".ini") || !strcmp(dot, ".cfg") || !strcmp(dot, ".conf") ||
        !strcmp(dot, ".toml") || !strcmp(dot, ".yaml") || !strcmp(dot, ".yml")) return KC_LANG_CONFIG;
    return KC_LANG_TEXT;
}

const char *kc_language_name(KC_Language language)
{
    static const char *names[] = { "Text", "C", "C++", "JSON", "Markdown", "Shell", "Config" };
    return language >= KC_LANG_TEXT && language <= KC_LANG_CONFIG ? names[language] : "Text";
}

bool kc_history_load(KC_History *history)
{
    char directory[KC_PATH_MAX], path[KC_PATH_MAX + 64], line[KC_PATH_MAX + 64];
    FILE *file;
    memset(history, 0, sizeof(*history));
    if (!kc_config_dir(directory, sizeof(directory))) return false;
    snprintf(path, sizeof(path), "%s/history.ini", directory);
    file = fopen(path, "r");
    if (file == NULL) return errno == ENOENT;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *value = strchr(line, '=');
        if (value == NULL) continue;
        *value++ = '\0';
        value = kc_trim(value);
        if (!strcmp(kc_trim(line), "last")) {
            snprintf(history->last_project, sizeof(history->last_project), "%s", value);
        } else if (!strcmp(kc_trim(line), "recent") && history->count < KC_MAX_RECENTS) {
            KC_RecentProject *item = &history->items[history->count++];
            char *separator = strrchr(value, '|');
            if (separator != NULL) {
                *separator++ = '\0';
                item->opened_at = strtoll(separator, NULL, 10);
            }
            snprintf(item->path, sizeof(item->path), "%s", value);
            snprintf(item->name, sizeof(item->name), "%s", kc_basename(value));
        }
    }
    fclose(file);
    return true;
}

bool kc_history_save(const KC_History *history)
{
    char directory[KC_PATH_MAX], path[KC_PATH_MAX + 64], temporary[KC_PATH_MAX + 64];
    FILE *file;
    if (!kc_config_dir(directory, sizeof(directory))) return false;
    snprintf(path, sizeof(path), "%s/history.ini", directory);
    snprintf(temporary, sizeof(temporary), "%s/.history.%ld.tmp", directory, (long)getpid());
    file = fopen(temporary, "w");
    if (file == NULL) return false;
    fprintf(file, "version=1\nlast=%s\n", history->last_project);
    for (int i = 0; i < history->count; i++)
        fprintf(file, "recent=%s|%lld\n", history->items[i].path,
            (long long)history->items[i].opened_at);
    if (fclose(file) != 0 || rename(temporary, path) != 0) {
        unlink(temporary);
        return false;
    }
    return true;
}

void kc_history_remove(KC_History *history, int index)
{
    if (index < 0 || index >= history->count) return;
    memmove(&history->items[index], &history->items[index + 1],
        (size_t)(history->count - index - 1) * sizeof(history->items[0]));
    history->count--;
}

void kc_history_add(KC_History *history, const char *path)
{
    int existing = -1;
    for (int i = 0; i < history->count; i++)
        if (!strcmp(history->items[i].path, path)) existing = i;
    if (existing >= 0) kc_history_remove(history, existing);
    if (history->count == KC_MAX_RECENTS) history->count--;
    memmove(&history->items[1], &history->items[0],
        (size_t)history->count * sizeof(history->items[0]));
    snprintf(history->items[0].path, sizeof(history->items[0].path), "%s", path);
    snprintf(history->items[0].name, sizeof(history->items[0].name), "%s", kc_basename(path));
    history->items[0].opened_at = (int64_t)time(NULL);
    history->count++;
    snprintf(history->last_project, sizeof(history->last_project), "%s", path);
}

static bool kc_workspace_path(const char *project, char *path, size_t capacity)
{
    char directory[KC_PATH_MAX];
    uint64_t hash;
    if (!kc_config_dir(directory, sizeof(directory))) return false;
    hash = kc_hash_bytes(project, strlen(project));
    return snprintf(path, capacity, "%s/workspace-%016llx.ini", directory,
        (unsigned long long)hash) < (int)capacity;
}

bool kc_workspace_load(const char *project, KC_Workspace *workspace)
{
    char path[KC_PATH_MAX + 64], line[KC_PATH_MAX + 64];
    FILE *file;
    bool legacy_docked = false;
    memset(workspace, 0, sizeof(*workspace));
    workspace->selected_file = -1;
    if (!kc_workspace_path(project, path, sizeof(path))) return false;
    file = fopen(path, "r");
    if (file == NULL) return errno == ENOENT;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *value = strchr(line, '=');
        if (value == NULL) continue;
        *value++ = '\0';
        value = kc_trim(value);
        if (!strcmp(kc_trim(line), "version")) {
            workspace->version = atoi(value);
        } else if (!strcmp(kc_trim(line), "file") && workspace->file_count < KC_MAX_OPEN_FILES) {
            snprintf(workspace->files[workspace->file_count++], KC_PATH_MAX, "%s", value);
        } else if (!strcmp(kc_trim(line), "selected")) {
            workspace->selected_file = atoi(value);
        } else if (!strcmp(kc_trim(line), "docked")) {
            legacy_docked = atoi(value) != 0;
        } else if (!strcmp(kc_trim(line), "window") && workspace->window_count < 8) {
            KC_WindowPlacement *window = &workspace->windows[workspace->window_count];
            int docked;
            if (sscanf(value, "%d,%d,%31[^,],%f,%f,%f,%f", &window->id, &docked,
                    window->slot, &window->x, &window->y, &window->width, &window->height) == 7) {
                window->docked = docked != 0;
                workspace->window_count++;
            } else if (sscanf(value, "%d,%f,%f,%f,%f", &window->id, &window->x,
                    &window->y, &window->width, &window->height) == 5) {
                workspace->window_count++;
            }
        }
    }
    fclose(file);
    if (workspace->version < 2 && legacy_docked) {
        for (int i = 0; i < workspace->window_count; i++) workspace->windows[i].docked = true;
    }
    return true;
}

bool kc_workspace_save(const char *project, const KC_Workspace *workspace)
{
    char path[KC_PATH_MAX + 64], temporary[KC_PATH_MAX + 96];
    FILE *file;
    if (!kc_workspace_path(project, path, sizeof(path))) return false;
    snprintf(temporary, sizeof(temporary), "%s.%ld.tmp", path, (long)getpid());
    file = fopen(temporary, "w");
    if (file == NULL) return false;
    fprintf(file, "version=2\nselected=%d\n", workspace->selected_file);
    for (int i = 0; i < workspace->file_count; i++) fprintf(file, "file=%s\n", workspace->files[i]);
    for (int i = 0; i < workspace->window_count; i++) {
        const KC_WindowPlacement *window = &workspace->windows[i];
        fprintf(file, "window=%d,%d,%s,%.6f,%.6f,%.6f,%.6f\n", window->id,
            window->docked ? 1 : 0, window->slot[0] != '\0' ? window->slot : "none",
            window->x, window->y, window->width, window->height);
    }
    if (fclose(file) != 0 || rename(temporary, path) != 0) {
        unlink(temporary);
        return false;
    }
    return true;
}

static bool kc_read_document(KC_Document *document)
{
    FILE *file;
    struct stat status;
    size_t read_size;
    if (stat(document->path, &status) != 0 || !S_ISREG(status.st_mode) ||
        status.st_size < 0 || status.st_size >= (off_t)document->capacity) return false;
    file = fopen(document->path, "rb");
    if (file == NULL) return false;
    read_size = fread(document->text, 1, (size_t)status.st_size, file);
    if (ferror(file)) { fclose(file); return false; }
    fclose(file);
    document->text[read_size] = '\0';
    document->size = read_size;
    document->disk_mtime = status.st_mtime;
    document->disk_size = status.st_size;
    document->saved_hash = kc_hash_bytes(document->text, document->size);
    memcpy(document->shadow, document->text, document->size + 1);
    document->dirty = false;
    document->conflict = false;
    return true;
}

bool kc_document_open(KC_Document *document, const char *path)
{
    memset(document, 0, sizeof(*document));
    document->capacity = KC_DOCUMENT_CAP;
    document->text = calloc(document->capacity, 1);
    document->shadow = calloc(document->capacity, 1);
    if (document->text == NULL || document->shadow == NULL) {
        kc_document_close(document);
        return false;
    }
    if (strlen(path) >= sizeof(document->path)) { kc_document_close(document); return false; }
    strcpy(document->path, path);
    document->language = kc_language_for_path(path);
    if (!kc_read_document(document)) { kc_document_close(document); return false; }
    return true;
}

void kc_document_close(KC_Document *document)
{
    for (int i = 0; i < document->undo_count; i++) free(document->undo[i]);
    for (int i = 0; i < document->redo_count; i++) free(document->redo[i]);
    free(document->text);
    free(document->shadow);
    memset(document, 0, sizeof(*document));
}

static void kc_stack_clear(char **stack, int *count)
{
    for (int i = 0; i < *count; i++) free(stack[i]);
    *count = 0;
}

static void kc_stack_push(char **stack, int *count, const char *text)
{
    char *copy = strdup(text);
    if (copy == NULL) return;
    if (*count == KC_UNDO_LIMIT) {
        free(stack[0]);
        memmove(&stack[0], &stack[1], (KC_UNDO_LIMIT - 1) * sizeof(stack[0]));
        (*count)--;
    }
    stack[(*count)++] = copy;
}

void kc_document_sync_edit(KC_Document *document)
{
    size_t size = strnlen(document->text, document->capacity);
    if (size == document->capacity) document->text[--size] = '\0';
    if (strcmp(document->text, document->shadow) != 0) {
        kc_stack_push(document->undo, &document->undo_count, document->shadow);
        kc_stack_clear(document->redo, &document->redo_count);
        memcpy(document->shadow, document->text, size + 1);
    }
    document->size = size;
    document->dirty = kc_hash_bytes(document->text, size) != document->saved_hash;
}

static bool kc_document_restore(KC_Document *document, char **from, int *from_count,
                                char **to, int *to_count)
{
    char *snapshot;
    if (*from_count == 0) return false;
    kc_stack_push(to, to_count, document->text);
    snapshot = from[--(*from_count)];
    snprintf(document->text, document->capacity, "%s", snapshot);
    free(snapshot);
    document->size = strlen(document->text);
    memcpy(document->shadow, document->text, document->size + 1);
    document->dirty = kc_hash_bytes(document->text, document->size) != document->saved_hash;
    return true;
}

bool kc_document_undo(KC_Document *document)
{
    return kc_document_restore(document, document->undo, &document->undo_count,
        document->redo, &document->redo_count);
}

bool kc_document_redo(KC_Document *document)
{
    return kc_document_restore(document, document->redo, &document->redo_count,
        document->undo, &document->undo_count);
}

bool kc_document_save(KC_Document *document)
{
    char temporary[KC_PATH_MAX + 64];
    struct stat status;
    FILE *file;
    snprintf(temporary, sizeof(temporary), "%s.kairos-%ld.tmp", document->path, (long)getpid());
    file = fopen(temporary, "wb");
    if (file == NULL) return false;
    if (fwrite(document->text, 1, document->size, file) != document->size ||
        fflush(file) != 0 || fsync(fileno(file)) != 0 || fclose(file) != 0) {
        unlink(temporary);
        return false;
    }
    if (stat(document->path, &status) == 0) chmod(temporary, status.st_mode & 0777);
    if (rename(temporary, document->path) != 0) { unlink(temporary); return false; }
    if (stat(document->path, &status) != 0) return false;
    document->saved_hash = kc_hash_bytes(document->text, document->size);
    document->disk_mtime = status.st_mtime;
    document->disk_size = status.st_size;
    document->dirty = false;
    document->conflict = false;
    return true;
}

bool kc_document_reload(KC_Document *document)
{
    bool loaded = kc_read_document(document);
    if (loaded) {
        kc_stack_clear(document->undo, &document->undo_count);
        kc_stack_clear(document->redo, &document->redo_count);
    }
    return loaded;
}

bool kc_document_poll_external(KC_Document *document)
{
    struct stat status;
    char *bytes;
    FILE *file;
    size_t size;
    uint64_t hash;
    if (stat(document->path, &status) != 0 || !S_ISREG(status.st_mode)) {
        document->conflict = true;
        return true;
    }
    if (status.st_mtime == document->disk_mtime && status.st_size == document->disk_size) return false;
    if (status.st_size < 0 || status.st_size >= (off_t)document->capacity) {
        document->conflict = true;
        return true;
    }
    bytes = malloc((size_t)status.st_size + 1);
    if (bytes == NULL) return false;
    file = fopen(document->path, "rb");
    if (file == NULL) { free(bytes); return false; }
    size = fread(bytes, 1, (size_t)status.st_size, file);
    fclose(file);
    bytes[size] = '\0';
    hash = kc_hash_bytes(bytes, size);
    free(bytes);
    if (hash == document->saved_hash) {
        document->disk_mtime = status.st_mtime;
        document->disk_size = status.st_size;
        return false;
    }
    if (document->dirty) {
        document->conflict = true;
        return true;
    }
    return kc_document_reload(document);
}

int kc_document_line_count(const KC_Document *document)
{
    int count = 1;
    for (size_t i = 0; i < document->size; i++) if (document->text[i] == '\n') count++;
    return count;
}

static bool kc_ignored_name(const char *name)
{
    static const char *ignored[] = { ".git", ".hg", ".svn", "node_modules", "vendor",
        "target", "build", "dist", ".cache", ".idea", ".vscode", "__pycache__" };
    for (size_t i = 0; i < sizeof(ignored) / sizeof(ignored[0]); i++)
        if (!strcmp(name, ignored[i])) return true;
    return false;
}

static int kc_entry_compare(const void *left, const void *right)
{
    const KC_ExplorerEntry *a = left, *b = right;
    if (a->is_dir != b->is_dir) return a->is_dir ? -1 : 1;
    return strcasecmp(a->name, b->name);
}

static void kc_explorer_walk(KC_Explorer *explorer, const char *path, int depth)
{
    DIR *directory;
    struct dirent *item;
    KC_ExplorerEntry *local;
    int count = 0;
    if (depth > 32 || (directory = opendir(path)) == NULL) return;
    local = calloc(1024, sizeof(*local));
    if (local == NULL) { closedir(directory); return; }
    while ((item = readdir(directory)) != NULL && count < 1024) {
        char child[KC_PATH_MAX];
        struct stat status;
        if (item->d_name[0] == '.' && (!strcmp(item->d_name, ".") || !strcmp(item->d_name, ".."))) continue;
        if (kc_ignored_name(item->d_name)) continue;
        if (snprintf(child, sizeof(child), "%s/%s", path, item->d_name) >= (int)sizeof(child)) continue;
        if (lstat(child, &status) != 0) continue;
        snprintf(local[count].path, sizeof(local[count].path), "%s", child);
        snprintf(local[count].name, sizeof(local[count].name), "%s", item->d_name);
        local[count].depth = depth;
        local[count].is_dir = S_ISDIR(status.st_mode);
        count++;
    }
    closedir(directory);
    qsort(local, (size_t)count, sizeof(local[0]), kc_entry_compare);
    for (int i = 0; i < count && explorer->count < KC_MAX_ENTRIES; i++) {
        explorer->entries[explorer->count++] = local[i];
        if (local[i].is_dir) kc_explorer_walk(explorer, local[i].path, depth + 1);
    }
    free(local);
}

bool kc_explorer_scan(KC_Explorer *explorer, const char *root)
{
    struct stat status;
    memset(explorer, 0, sizeof(*explorer));
    if (stat(root, &status) != 0 || !S_ISDIR(status.st_mode)) return false;
    kc_explorer_walk(explorer, root, 0);
    return true;
}

static bool kc_safe_relative(const char *relative)
{
    const char *part = relative;
    if (relative == NULL || relative[0] == '\0' || relative[0] == '/') return false;
    while (*part != '\0') {
        const char *slash = strchr(part, '/');
        size_t length = slash == NULL ? strlen(part) : (size_t)(slash - part);
        if (length == 0 || (length == 1 && part[0] == '.') ||
            (length == 2 && part[0] == '.' && part[1] == '.')) return false;
        if (slash == NULL) break;
        part = slash + 1;
    }
    return true;
}

static bool kc_join_relative(const char *root, const char *relative, char *path, size_t capacity)
{
    if (!kc_safe_relative(relative)) return false;
    return snprintf(path, capacity, "%s/%s", root, relative) < (int)capacity;
}

bool kc_file_create(const char *root, const char *relative, bool directory)
{
    char path[KC_PATH_MAX];
    int fd;
    if (!kc_join_relative(root, relative, path, sizeof(path))) return false;
    if (directory) return mkdir(path, 0755) == 0;
    fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (fd < 0) return false;
    return close(fd) == 0;
}

bool kc_file_rename(const char *root, const char *relative, const char *new_relative)
{
    char old_path[KC_PATH_MAX], new_path[KC_PATH_MAX];
    struct stat status;
    if (!kc_join_relative(root, relative, old_path, sizeof(old_path)) ||
        !kc_join_relative(root, new_relative, new_path, sizeof(new_path))) return false;
    if (lstat(new_path, &status) == 0) return false;
    return rename(old_path, new_path) == 0;
}

bool kc_file_delete_empty(const char *root, const char *relative)
{
    char path[KC_PATH_MAX];
    struct stat status;
    if (!kc_join_relative(root, relative, path, sizeof(path)) || lstat(path, &status) != 0) return false;
    if (S_ISDIR(status.st_mode)) return rmdir(path) == 0;
    if (S_ISREG(status.st_mode) || S_ISLNK(status.st_mode)) return unlink(path) == 0;
    return false;
}

void kc_commands_load(const char *project, KC_Commands *commands)
{
    char path[KC_PATH_MAX], line[1024];
    bool in_commands = false;
    FILE *file;
    memset(commands, 0, sizeof(*commands));
    snprintf(commands->build, sizeof(commands->build), "make");
    snprintf(commands->run, sizeof(commands->run), "make run");
    snprintf(commands->test, sizeof(commands->test), "make test");
    snprintf(commands->clean, sizeof(commands->clean), "make clean");
    snprintf(path, sizeof(path), "%s/.kairos-commander.ini", project);
    file = fopen(path, "r");
    if (file == NULL) return;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *text = kc_trim(line), *equals;
        if (text[0] == '\0' || text[0] == '#' || text[0] == ';') continue;
        if (text[0] == '[') { in_commands = !strcmp(text, "[commands]"); continue; }
        if (!in_commands || (equals = strchr(text, '=')) == NULL) continue;
        *equals++ = '\0';
        text = kc_trim(text);
        equals = kc_trim(equals);
        if (!strcmp(text, "build")) snprintf(commands->build, sizeof(commands->build), "%s", equals);
        else if (!strcmp(text, "run")) snprintf(commands->run, sizeof(commands->run), "%s", equals);
        else if (!strcmp(text, "test")) snprintf(commands->test, sizeof(commands->test), "%s", equals);
        else if (!strcmp(text, "clean")) snprintf(commands->clean, sizeof(commands->clean), "%s", equals);
    }
    fclose(file);
}
