#pragma once
// > MODULE: DOCUMENT
// The text of one file being edited.
//
// The text is one UTF-8 buffer with an index of line starts; positions are
// byte offsets. Every change goes through KC_DocReplace, which records it
// for undo. The selection runs between `anchor` and `cursor`, in either order.
//
// Changes on disk (Claude Code editing the file): KC_DocPollDisk reloads a
// clean document as an undoable edit, and marks a dirty one as a conflict
// that the user settles with KC_DocReload (also undoable) or KC_DocKeepMine.
#ifndef IDE_SYNTAX_HL
 #include <ctype.h>
 #include <errno.h>
 #include <fcntl.h>
 #include <stdbool.h>
 #include <stddef.h>
 #include <stdint.h>
 #include <stdio.h>
 #include <stdlib.h>
 #include <string.h>
 #include <sys/stat.h>
 #include <sys/types.h>
 #include <unistd.h>
 #include "_syntax.h"
#endif

#define KC_DOC_PATH_MAX     4096
#define KC_DOC_MAX_BYTES    (16 * 1024 * 1024)
#define KC_DOC_TAB_WIDTH    4
#define KC_DOC_UNDO_MAX     512
#define KC_DOC_COALESCE_S   1.0     // Typing within this many seconds is one undo step

// > TYPES
typedef struct {
    size_t          pos;
    char            *removed;
    size_t          removed_length;
    char            *inserted;
    size_t          inserted_length;
    size_t          cursor_before, anchor_before;
    double          time;
} KC_Edit;

typedef enum {
    EKC_Move_Left,
    EKC_Move_Right,
    EKC_Move_Up,
    EKC_Move_Down,
    EKC_Move_WordLeft,
    EKC_Move_WordRight,
    EKC_Move_LineStart,         // First non-blank, then column 0
    EKC_Move_LineEnd,
    EKC_Move_DocStart,
    EKC_Move_DocEnd,
} EKC_Move;

typedef enum {
    EKC_Disk_Same,              // Nothing new on disk
    EKC_Disk_Reloaded,          // Changed and the document was clean: reloaded
    EKC_Disk_Conflict,          // Changed while the document has unsaved changes
    EKC_Disk_Deleted,           // The file is gone
} EKC_Disk;

typedef struct {
    char            path[KC_DOC_PATH_MAX];
    char            *text;
    size_t          length, capacity;
    size_t          *lines;             // Offset where each line starts
    int             line_count, line_capacity;
    size_t          cursor, anchor;
    int             goal_column;        // Column Up/Down keep, -1 if none
    KC_Language     language;
    bool            crlf;               // Saved with \r\n
    bool            use_tabs;           // Tab inserts \t (Makefiles, tab-indented files)
    // Undo
    KC_Edit         undo[KC_DOC_UNDO_MAX];
    int             undo_count;
    KC_Edit         redo[KC_DOC_UNDO_MAX];
    int             redo_count;
    bool            coalesce;           // The next typed character joins the last edit
    // Saved state and disk
    uint64_t        saved_hash;
    bool            dirty;
    uint64_t        version;            // Changes on every edit (caches)
    int64_t         disk_mtime_ns;
    off_t           disk_size;
    bool            conflict;           // Disk changed while dirty
    bool            missing;            // Deleted on disk
    // Syntax state at the start of each line (KC_DocSyntaxState)
    uint8_t         *line_state;
    uint64_t        line_state_version;
    // View, kept with the document
    float           scroll_x, scroll_y;
} KC_Document;

// > INDEX
bool    KC_DocOpen(KC_Document *doc, const char *path, char *error, size_t error_size);
void    KC_DocClose(KC_Document *doc);
bool    KC_DocSave(KC_Document *doc, char *error, size_t error_size);
EKC_Disk KC_DocPollDisk(KC_Document *doc, double now);
bool    KC_DocReload(KC_Document *doc, double now);
void    KC_DocKeepMine(KC_Document *doc);
// Editing (all undoable)
void    KC_DocReplace(KC_Document *doc, size_t start, size_t end, const char *text, size_t length, double now);
void    KC_DocInsert(KC_Document *doc, const char *text, double now);
void    KC_DocNewline(KC_Document *doc, double now);
void    KC_DocTab(KC_Document *doc, bool outdent, double now);
void    KC_DocBackspace(KC_Document *doc, bool word, double now);
void    KC_DocDelete(KC_Document *doc, bool word, double now);
bool    KC_DocUndo(KC_Document *doc);
bool    KC_DocRedo(KC_Document *doc);
// Cursor and selection
void    KC_DocMove(KC_Document *doc, EKC_Move move, bool select);
void    KC_DocMoveLines(KC_Document *doc, int lines, bool select);
void    KC_DocSetCursor(KC_Document *doc, size_t pos, bool select);
void    KC_DocSelectAll(KC_Document *doc);
void    KC_DocSelectWord(KC_Document *doc, size_t pos);
void    KC_DocSelectLine(KC_Document *doc, size_t pos);
bool    KC_DocHasSelection(const KC_Document *doc);
void    KC_DocSelection(const KC_Document *doc, size_t *start, size_t *end);
char   *KC_DocCopySelection(const KC_Document *doc);
bool    KC_DocFind(KC_Document *doc, const char *needle, bool forward, bool match_case);
int     KC_DocCountMatches(const KC_Document *doc, const char *needle, bool match_case);
// Lines and columns (columns count tabs to the next tab stop)
int     KC_DocLineOf(const KC_Document *doc, size_t pos);
size_t  KC_DocLineStart(const KC_Document *doc, int line);
size_t  KC_DocLineEnd(const KC_Document *doc, int line);
int     KC_DocColumnOf(const KC_Document *doc, size_t pos);
size_t  KC_DocPosAt(const KC_Document *doc, int line, int column);
int     KC_DocSyntaxState(KC_Document *doc, int line);
uint64_t KC_Hash(const void *bytes, size_t size);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

uint64_t KC_Hash(const void *bytes, size_t size)
{
    const unsigned char *data = bytes;
    uint64_t hash = UINT64_C(1469598103934665603);
    for (size_t i = 0; i < size; i++) {
        hash ^= data[i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

// > TEXT STORAGE
static bool KC_DocReserve(KC_Document *doc, size_t length)
{
    if (length + 1 <= doc->capacity) return true;
    size_t capacity = doc->capacity ? doc->capacity : 4096;
    while (capacity < length + 1) capacity *= 2;
    char *grown = realloc(doc->text, capacity);
    if (grown == NULL) return false;
    doc->text       = grown;
    doc->capacity   = capacity;
    return true;
}

static void KC_DocIndexLines(KC_Document *doc)
{
    int count = 1;
    for (size_t i = 0; i < doc->length; i++) count += doc->text[i] == '\n';
    if (count > doc->line_capacity) {
        int capacity = doc->line_capacity ? doc->line_capacity : 256;
        while (capacity < count) capacity *= 2;
        size_t *grown = realloc(doc->lines, (size_t)capacity * sizeof(size_t));
        if (grown == NULL) return;
        doc->lines          = grown;
        doc->line_capacity  = capacity;
    }
    int line = 0;
    doc->lines[line++] = 0;
    for (size_t i = 0; i < doc->length; i++)
        if (doc->text[i] == '\n') doc->lines[line++] = i + 1;
    doc->line_count = count;
}

// Replaces bytes without recording the change
static void KC_DocRawReplace(KC_Document *doc, size_t start, size_t end, const char *text, size_t length)
{
    if (start > doc->length) start = doc->length;
    if (end > doc->length) end = doc->length;
    if (end < start) end = start;
    size_t new_length = doc->length - (end - start) + length;
    if (!KC_DocReserve(doc, new_length)) return;
    memmove(doc->text + start + length, doc->text + end, doc->length - end);
    memcpy(doc->text + start, text, length);
    doc->length = new_length;
    doc->text[doc->length] = '\0';
    KC_DocIndexLines(doc);
    doc->version++;
    doc->dirty = KC_Hash(doc->text, doc->length) != doc->saved_hash;
}

static char *KC_DocDuplicate(const char *text, size_t length)
{
    char *copy = malloc(length + 1);
    if (copy == NULL) return NULL;
    memcpy(copy, text, length);
    copy[length] = '\0';
    return copy;
}

static void KC_DocFreeEdit(KC_Edit *edit)
{
    free(edit->removed);
    free(edit->inserted);
    memset(edit, 0, sizeof(*edit));
}

static void KC_DocClearRedo(KC_Document *doc)
{
    for (int i = 0; i < doc->redo_count; i++) KC_DocFreeEdit(&doc->redo[i]);
    doc->redo_count = 0;
}

static void KC_DocPushUndo(KC_Document *doc, KC_Edit edit)
{
    if (doc->undo_count == KC_DOC_UNDO_MAX) {
        KC_DocFreeEdit(&doc->undo[0]);
        memmove(doc->undo, doc->undo + 1, (KC_DOC_UNDO_MAX - 1) * sizeof(KC_Edit));
        doc->undo_count--;
    }
    doc->undo[doc->undo_count++] = edit;
}
// < TEXT STORAGE

// > FILES
// Reads a text file: \r\n becomes \n, a file with NUL bytes is binary
static char *KC_DocReadFile(const char *path, size_t *length, bool *crlf, struct stat *info, char *error, size_t error_size)
{
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) { snprintf(error, error_size, "%s", strerror(errno)); return NULL; }
    if (fstat(fd, info) != 0 || !S_ISREG(info->st_mode)) {
        snprintf(error, error_size, "Not a regular file");
        close(fd);
        return NULL;
    }
    if (info->st_size > KC_DOC_MAX_BYTES) {
        snprintf(error, error_size, "File too large (over %d MiB)", KC_DOC_MAX_BYTES / (1024 * 1024));
        close(fd);
        return NULL;
    }
    size_t size = (size_t)info->st_size;
    char *text  = malloc(size + 1);
    size_t used = 0;
    if (text == NULL) { close(fd); snprintf(error, error_size, "Out of memory"); return NULL; }
    while (used < size) {
        ssize_t count = read(fd, text + used, size - used);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) break;
        used += (size_t)count;
    }
    close(fd);
    if (memchr(text, '\0', used) != NULL) {
        free(text);
        snprintf(error, error_size, "Binary file");
        return NULL;
    }
    *crlf = false;
    size_t out = 0;
    for (size_t i = 0; i < used; i++) {
        if (text[i] == '\r' && i + 1 < used && text[i + 1] == '\n') { *crlf = true; continue; }
        text[out++] = text[i];
    }
    text[out] = '\0';
    *length = out;
    return text;
}

static int64_t KC_DocMtime(const struct stat *info)
{
    return (int64_t)info->st_mtim.tv_sec * 1000000000 + info->st_mtim.tv_nsec;
}

static bool KC_DocDetectTabs(const KC_Document *doc)
{
    const char *name = strrchr(doc->path, '/');
    name = name ? name + 1 : doc->path;
    if (strcmp(name, "Makefile") == 0 || strcmp(name, "makefile") == 0 || strstr(name, ".mk") != NULL)
        return true;
    int tabs = 0, spaces = 0;
    for (int i = 0; i < doc->line_count; i++) {
        char c = doc->text[doc->lines[i]];
        tabs    += c == '\t';
        spaces  += c == ' ';
    }
    return tabs > spaces;
}

bool KC_DocOpen(KC_Document *doc, const char *path, char *error, size_t error_size)
{
    struct stat info;
    size_t length;
    bool crlf;
    char *text = KC_DocReadFile(path, &length, &crlf, &info, error, error_size);
    if (text == NULL) return false;
    memset(doc, 0, sizeof(*doc));
    snprintf(doc->path, sizeof(doc->path), "%s", path);
    doc->text           = text;
    doc->length         = length;
    doc->capacity       = (size_t)info.st_size + 1;
    doc->crlf           = crlf;
    doc->goal_column    = -1;
    doc->language       = KC_LanguageForPath(path);
    doc->saved_hash     = KC_Hash(text, length);
    doc->disk_mtime_ns  = KC_DocMtime(&info);
    doc->disk_size      = info.st_size;
    doc->version        = 1;
    KC_DocIndexLines(doc);
    doc->use_tabs       = KC_DocDetectTabs(doc);
    return true;
}

void KC_DocClose(KC_Document *doc)
{
    for (int i = 0; i < doc->undo_count; i++) KC_DocFreeEdit(&doc->undo[i]);
    KC_DocClearRedo(doc);
    free(doc->text);
    free(doc->lines);
    free(doc->line_state);
    memset(doc, 0, sizeof(*doc));
}

// Writes a temporary file beside it and renames it over the original, so a
// crash never leaves half a file. A symlink is followed, not replaced.
bool KC_DocSave(KC_Document *doc, char *error, size_t error_size)
{
    char target[KC_DOC_PATH_MAX], temporary[KC_DOC_PATH_MAX + 64];
    struct stat info;
    mode_t mode = 0644;
    if (realpath(doc->path, target) == NULL) snprintf(target, sizeof(target), "%s", doc->path);
    if (stat(target, &info) == 0) mode = info.st_mode & 07777;
    const char *slash = strrchr(target, '/');
    int directory = slash ? (int)(slash - target) : 0;
    snprintf(temporary, sizeof(temporary), "%.*s/.%s.kc-%ld.tmp", directory, target,
        slash ? slash + 1 : target, (long)getpid());

    int fd = open(temporary, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
    if (fd < 0) { snprintf(error, error_size, "%s", strerror(errno)); return false; }
    bool ok = true;
    size_t start = 0;
    for (size_t i = 0; ok && i <= doc->length; i++) {
        bool line_end = i == doc->length || (doc->crlf && doc->text[i] == '\n');
        if (!line_end) continue;
        size_t length = i - start;
        ok = write(fd, doc->text + start, length) == (ssize_t)length;
        if (ok && i < doc->length) ok = write(fd, "\r\n", 2) == 2;
        start = i + 1;
    }
    if (ok) ok = fsync(fd) == 0;
    if (close(fd) != 0) ok = false;
    if (ok) ok = rename(temporary, target) == 0;
    if (!ok) {
        snprintf(error, error_size, "%s", strerror(errno));
        unlink(temporary);
        return false;
    }
    if (stat(target, &info) == 0) {
        doc->disk_mtime_ns  = KC_DocMtime(&info);
        doc->disk_size      = info.st_size;
    }
    doc->saved_hash = KC_Hash(doc->text, doc->length);
    doc->dirty      = false;
    doc->conflict   = false;
    doc->missing    = false;
    return true;
}

// Replaces the whole text with the disk's, as one undoable edit, keeping the
// cursor on the same line and column
static void KC_DocTakeDisk(KC_Document *doc, char *text, size_t length, const struct stat *info, double now)
{
    int line    = KC_DocLineOf(doc, doc->cursor);
    int column  = KC_DocColumnOf(doc, doc->cursor);
    doc->coalesce = false;
    KC_DocReplace(doc, 0, doc->length, text, length, now);
    doc->coalesce       = false;
    doc->saved_hash     = KC_Hash(doc->text, doc->length);
    doc->dirty          = false;
    doc->conflict       = false;
    doc->missing        = false;
    doc->disk_mtime_ns  = KC_DocMtime(info);
    doc->disk_size      = info->st_size;
    if (line >= doc->line_count) line = doc->line_count - 1;
    doc->cursor = doc->anchor = KC_DocPosAt(doc, line, column);
    free(text);
}

EKC_Disk KC_DocPollDisk(KC_Document *doc, double now)
{
    struct stat info;
    if (stat(doc->path, &info) != 0) {
        if (doc->missing) return EKC_Disk_Same;
        doc->missing = true;
        return EKC_Disk_Deleted;
    }
    if (!doc->missing && KC_DocMtime(&info) == doc->disk_mtime_ns && info.st_size == doc->disk_size)
        return EKC_Disk_Same;

    char error[128];
    size_t length;
    bool crlf;
    char *text = KC_DocReadFile(doc->path, &length, &crlf, &info, error, sizeof(error));
    if (text == NULL) return EKC_Disk_Same;
    doc->missing        = false;
    doc->disk_mtime_ns  = KC_DocMtime(&info);
    doc->disk_size      = info.st_size;
    uint64_t hash = KC_Hash(text, length);
    if (hash == KC_Hash(doc->text, doc->length)) {
        // Same text (touched, or saved by us): nothing to reload
        doc->saved_hash = hash;
        doc->dirty      = false;
        doc->conflict   = false;
        free(text);
        return EKC_Disk_Same;
    }
    if (!doc->dirty) {
        doc->crlf = crlf;
        KC_DocTakeDisk(doc, text, length, &info, now);
        return EKC_Disk_Reloaded;
    }
    free(text);
    bool was_conflict = doc->conflict;
    doc->conflict = true;
    return was_conflict ? EKC_Disk_Same : EKC_Disk_Conflict;
}

// Takes the disk's text; the unsaved text stays one undo away
bool KC_DocReload(KC_Document *doc, double now)
{
    struct stat info;
    char error[128];
    size_t length;
    bool crlf;
    char *text = KC_DocReadFile(doc->path, &length, &crlf, &info, error, sizeof(error));
    if (text == NULL) return false;
    doc->crlf = crlf;
    KC_DocTakeDisk(doc, text, length, &info, now);
    return true;
}

// Keeps the unsaved text: the next save writes it over the disk's
void KC_DocKeepMine(KC_Document *doc)
{
    doc->conflict = false;
}
// < FILES

// > LINES AND COLUMNS
int KC_DocLineOf(const KC_Document *doc, size_t pos)
{
    int low = 0, high = doc->line_count - 1;
    while (low < high) {
        int middle = (low + high + 1) / 2;
        if (doc->lines[middle] <= pos) low = middle;
        else high = middle - 1;
    }
    return low;
}

size_t KC_DocLineStart(const KC_Document *doc, int line)
{
    if (line <= 0) return 0;
    if (line >= doc->line_count) return doc->length;
    return doc->lines[line];
}

size_t KC_DocLineEnd(const KC_Document *doc, int line)
{
    if (line < 0) return 0;
    if (line + 1 >= doc->line_count) return doc->length;
    return doc->lines[line + 1] - 1;
}

static bool KC_DocIsContinuation(char c) { return ((unsigned char)c & 0xC0) == 0x80; }

static size_t KC_DocNextChar(const KC_Document *doc, size_t pos)
{
    if (pos >= doc->length) return doc->length;
    pos++;
    while (pos < doc->length && KC_DocIsContinuation(doc->text[pos])) pos++;
    return pos;
}

static size_t KC_DocPrevChar(const KC_Document *doc, size_t pos)
{
    if (pos == 0) return 0;
    pos--;
    while (pos > 0 && KC_DocIsContinuation(doc->text[pos])) pos--;
    return pos;
}

int KC_DocColumnOf(const KC_Document *doc, size_t pos)
{
    size_t i = KC_DocLineStart(doc, KC_DocLineOf(doc, pos));
    int column = 0;
    while (i < pos && i < doc->length) {
        column = doc->text[i] == '\t' ? (column / KC_DOC_TAB_WIDTH + 1) * KC_DOC_TAB_WIDTH : column + 1;
        i = KC_DocNextChar(doc, i);
    }
    return column;
}

// The position on `line` nearest to `column`
size_t KC_DocPosAt(const KC_Document *doc, int line, int column)
{
    if (line < 0) return 0;
    if (line >= doc->line_count) return doc->length;
    size_t i    = KC_DocLineStart(doc, line);
    size_t end  = KC_DocLineEnd(doc, line);
    int current = 0;
    while (i < end) {
        int next = doc->text[i] == '\t' ? (current / KC_DOC_TAB_WIDTH + 1) * KC_DOC_TAB_WIDTH : current + 1;
        if (column < next) return (column - current) * 2 < next - current ? i : KC_DocNextChar(doc, i);
        current = next;
        i = KC_DocNextChar(doc, i);
    }
    return end;
}

int KC_DocSyntaxState(KC_Document *doc, int line)
{
    if (doc->line_state_version != doc->version || doc->line_state == NULL) {
        uint8_t *states = realloc(doc->line_state, (size_t)doc->line_count + 1);
        if (states == NULL) return 0;
        doc->line_state = states;
        int state = 0;
        for (int i = 0; i < doc->line_count; i++) {
            states[i] = (uint8_t)state;
            size_t start = KC_DocLineStart(doc, i);
            state = KC_SyntaxLine(doc->language, doc->text + start, KC_DocLineEnd(doc, i) - start, state, NULL);
        }
        doc->line_state_version = doc->version;
    }
    return line >= 0 && line < doc->line_count ? doc->line_state[line] : 0;
}
// < LINES AND COLUMNS

// > EDITING
void KC_DocReplace(KC_Document *doc, size_t start, size_t end, const char *text, size_t length, double now)
{
    if (start > end) { size_t swap = start; start = end; end = swap; }
    if (end > doc->length) end = doc->length;
    if (start == end && length == 0) return;
    KC_Edit *last = doc->undo_count > 0 ? &doc->undo[doc->undo_count - 1] : NULL;
    bool typing = start == end && length == 1 && text[0] != '\n' && text[0] != ' ';
    bool join   = typing && doc->coalesce && last != NULL && last->removed_length == 0 &&
                  start == last->pos + last->inserted_length && now - last->time < KC_DOC_COALESCE_S;
    if (join) {
        char *grown = realloc(last->inserted, last->inserted_length + 2);
        if (grown != NULL) {
            grown[last->inserted_length++] = text[0];
            grown[last->inserted_length] = '\0';
            last->inserted  = grown;
            last->time      = now;
        }
    } else {
        KC_Edit edit = {
            .pos                = start,
            .removed            = KC_DocDuplicate(doc->text + start, end - start),
            .removed_length     = end - start,
            .inserted           = KC_DocDuplicate(text, length),
            .inserted_length    = length,
            .cursor_before      = doc->cursor,
            .anchor_before      = doc->anchor,
            .time               = now,
        };
        KC_DocPushUndo(doc, edit);
    }
    KC_DocClearRedo(doc);
    KC_DocRawReplace(doc, start, end, text, length);
    doc->cursor = doc->anchor = start + length;
    doc->goal_column    = -1;
    doc->coalesce       = typing || (length == 1 && text[0] == ' ');
}

void KC_DocInsert(KC_Document *doc, const char *text, double now)
{
    size_t start, end;
    KC_DocSelection(doc, &start, &end);
    KC_DocReplace(doc, start, end, text, strlen(text), now);
}

// New line with the indentation of the current one, one level more after {
void KC_DocNewline(KC_Document *doc, double now)
{
    size_t start, end;
    KC_DocSelection(doc, &start, &end);
    size_t line_start = KC_DocLineStart(doc, KC_DocLineOf(doc, start));
    char text[256] = "\n";
    size_t length = 1;
    for (size_t i = line_start; i < start && length < sizeof(text) - 8; i++) {
        if (doc->text[i] != ' ' && doc->text[i] != '\t') break;
        text[length++] = doc->text[i];
    }
    size_t before = start;
    while (before > line_start && doc->text[before - 1] == ' ') before--;
    if (before > line_start && doc->text[before - 1] == '{') {
        if (doc->use_tabs) text[length++] = '\t';
        else for (int i = 0; i < KC_DOC_TAB_WIDTH; i++) text[length++] = ' ';
    }
    KC_DocReplace(doc, start, end, text, length, now);
}

// Tab indents: at the cursor, or every selected line; Shift+Tab outdents
void KC_DocTab(KC_Document *doc, bool outdent, double now)
{
    size_t start, end;
    KC_DocSelection(doc, &start, &end);
    int first = KC_DocLineOf(doc, start);
    int last  = KC_DocLineOf(doc, end);
    if (last > first && end == KC_DocLineStart(doc, last)) last--;
    if (!outdent && first == last && (start == end || KC_DocLineOf(doc, end) == first)) {
        if (doc->use_tabs) { KC_DocReplace(doc, start, end, "\t", 1, now); return; }
        int column  = KC_DocColumnOf(doc, start);
        int spaces  = KC_DOC_TAB_WIDTH - column % KC_DOC_TAB_WIDTH;
        KC_DocReplace(doc, start, end, "        ", (size_t)spaces, now);
        return;
    }
    // Rebuild the block of lines with one level more or less
    size_t block_start  = KC_DocLineStart(doc, first);
    size_t block_end    = KC_DocLineEnd(doc, last);
    size_t capacity     = (block_end - block_start) + (size_t)(last - first + 1) * KC_DOC_TAB_WIDTH + 1;
    char *block         = malloc(capacity);
    size_t length       = 0;
    if (block == NULL) return;
    for (int line = first; line <= last; line++) {
        size_t i = KC_DocLineStart(doc, line), line_end = KC_DocLineEnd(doc, line);
        if (outdent) {
            if (i < line_end && doc->text[i] == '\t') i++;
            else for (int n = 0; n < KC_DOC_TAB_WIDTH && i < line_end && doc->text[i] == ' '; n++) i++;
        } else if (i < line_end) {
            if (doc->use_tabs) block[length++] = '\t';
            else for (int n = 0; n < KC_DOC_TAB_WIDTH; n++) block[length++] = ' ';
        }
        memcpy(block + length, doc->text + i, line_end - i);
        length += line_end - i;
        if (line < last) block[length++] = '\n';
    }
    doc->coalesce = false;
    KC_DocReplace(doc, block_start, block_end, block, length, now);
    free(block);
    doc->anchor = block_start;
    doc->cursor = block_start + length;
}

static bool KC_DocWordChar(char c) { return isalnum((unsigned char)c) || c == '_' || ((unsigned char)c & 0x80); }

static size_t KC_DocWordLeft(const KC_Document *doc, size_t pos)
{
    while (pos > 0 && isspace((unsigned char)doc->text[pos - 1])) pos--;
    if (pos > 0 && KC_DocWordChar(doc->text[pos - 1]))
        while (pos > 0 && KC_DocWordChar(doc->text[pos - 1])) pos--;
    else if (pos > 0)
        pos = KC_DocPrevChar(doc, pos);
    return pos;
}

static size_t KC_DocWordRight(const KC_Document *doc, size_t pos)
{
    if (pos < doc->length && KC_DocWordChar(doc->text[pos]))
        while (pos < doc->length && KC_DocWordChar(doc->text[pos])) pos++;
    else if (pos < doc->length && !isspace((unsigned char)doc->text[pos]))
        pos = KC_DocNextChar(doc, pos);
    while (pos < doc->length && doc->text[pos] != '\n' && isspace((unsigned char)doc->text[pos])) pos++;
    return pos;
}

void KC_DocBackspace(KC_Document *doc, bool word, double now)
{
    size_t start, end;
    KC_DocSelection(doc, &start, &end);
    if (start != end) { KC_DocReplace(doc, start, end, "", 0, now); return; }
    if (start == 0) return;
    size_t from = word ? KC_DocWordLeft(doc, start) : KC_DocPrevChar(doc, start);
    // In the indentation, back to the previous tab stop
    size_t line_start = KC_DocLineStart(doc, KC_DocLineOf(doc, start));
    bool indentation = !word && !doc->use_tabs && start > line_start;
    for (size_t i = line_start; indentation && i < start; i++) indentation = doc->text[i] == ' ';
    if (indentation) {
        int column = KC_DocColumnOf(doc, start);
        int spaces = column % KC_DOC_TAB_WIDTH ? column % KC_DOC_TAB_WIDTH : KC_DOC_TAB_WIDTH;
        from = start - (size_t)spaces;
    }
    doc->coalesce = false;
    KC_DocReplace(doc, from, start, "", 0, now);
}

void KC_DocDelete(KC_Document *doc, bool word, double now)
{
    size_t start, end;
    KC_DocSelection(doc, &start, &end);
    if (start != end) { KC_DocReplace(doc, start, end, "", 0, now); return; }
    if (start >= doc->length) return;
    size_t to = word ? KC_DocWordRight(doc, start) : KC_DocNextChar(doc, start);
    doc->coalesce = false;
    KC_DocReplace(doc, start, to, "", 0, now);
}

bool KC_DocUndo(KC_Document *doc)
{
    if (doc->undo_count == 0) return false;
    KC_Edit edit = doc->undo[--doc->undo_count];
    KC_DocRawReplace(doc, edit.pos, edit.pos + edit.inserted_length, edit.removed, edit.removed_length);
    doc->cursor         = edit.cursor_before;
    doc->anchor         = edit.anchor_before;
    if (doc->cursor > doc->length) doc->cursor = doc->length;
    if (doc->anchor > doc->length) doc->anchor = doc->length;
    doc->coalesce       = false;
    doc->goal_column    = -1;
    if (doc->redo_count == KC_DOC_UNDO_MAX) KC_DocFreeEdit(&doc->redo[--doc->redo_count]);
    doc->redo[doc->redo_count++] = edit;
    return true;
}

bool KC_DocRedo(KC_Document *doc)
{
    if (doc->redo_count == 0) return false;
    KC_Edit edit = doc->redo[--doc->redo_count];
    KC_DocRawReplace(doc, edit.pos, edit.pos + edit.removed_length, edit.inserted, edit.inserted_length);
    doc->cursor = doc->anchor = edit.pos + edit.inserted_length;
    doc->coalesce       = false;
    doc->goal_column    = -1;
    KC_DocPushUndo(doc, edit);
    return true;
}
// < EDITING

// > CURSOR AND SELECTION
bool KC_DocHasSelection(const KC_Document *doc)
{
    return doc->cursor != doc->anchor;
}

void KC_DocSelection(const KC_Document *doc, size_t *start, size_t *end)
{
    *start  = doc->cursor < doc->anchor ? doc->cursor : doc->anchor;
    *end    = doc->cursor < doc->anchor ? doc->anchor : doc->cursor;
}

char *KC_DocCopySelection(const KC_Document *doc)
{
    size_t start, end;
    KC_DocSelection(doc, &start, &end);
    return KC_DocDuplicate(doc->text + start, end - start);
}

void KC_DocSetCursor(KC_Document *doc, size_t pos, bool select)
{
    doc->cursor = pos > doc->length ? doc->length : pos;
    if (!select) doc->anchor = doc->cursor;
    doc->coalesce       = false;
    doc->goal_column    = -1;
}

void KC_DocMoveLines(KC_Document *doc, int lines, bool select)
{
    int line = KC_DocLineOf(doc, doc->cursor);
    if (doc->goal_column < 0) doc->goal_column = KC_DocColumnOf(doc, doc->cursor);
    int goal    = doc->goal_column;
    int target  = line + lines;
    size_t pos;
    if (target < 0)                     pos = 0;
    else if (target >= doc->line_count) pos = doc->length;
    else                                pos = KC_DocPosAt(doc, target, goal);
    doc->cursor = pos;
    if (!select) doc->anchor = pos;
    doc->coalesce       = false;
    doc->goal_column    = goal;
}

void KC_DocMove(KC_Document *doc, EKC_Move move, bool select)
{
    size_t start, end, pos = doc->cursor;
    KC_DocSelection(doc, &start, &end);
    int line = KC_DocLineOf(doc, pos);
    switch (move) {
    case EKC_Move_Up:       KC_DocMoveLines(doc, -1, select); return;
    case EKC_Move_Down:     KC_DocMoveLines(doc, 1, select); return;
    case EKC_Move_Left:     pos = start != end && !select ? start : KC_DocPrevChar(doc, pos); break;
    case EKC_Move_Right:    pos = start != end && !select ? end : KC_DocNextChar(doc, pos); break;
    case EKC_Move_WordLeft: pos = KC_DocWordLeft(doc, pos); break;
    case EKC_Move_WordRight: pos = KC_DocWordRight(doc, pos); break;
    case EKC_Move_LineEnd:  pos = KC_DocLineEnd(doc, line); break;
    case EKC_Move_DocStart: pos = 0; break;
    case EKC_Move_DocEnd:   pos = doc->length; break;
    case EKC_Move_LineStart: {
        size_t line_start = KC_DocLineStart(doc, line), first = line_start;
        while (first < KC_DocLineEnd(doc, line) && (doc->text[first] == ' ' || doc->text[first] == '\t')) first++;
        pos = pos == first ? line_start : first;
    } break;
    }
    KC_DocSetCursor(doc, pos, select);
}

void KC_DocSelectAll(KC_Document *doc)
{
    doc->anchor = 0;
    doc->cursor = doc->length;
}

void KC_DocSelectWord(KC_Document *doc, size_t pos)
{
    size_t start = pos, end = pos;
    while (start > 0 && KC_DocWordChar(doc->text[start - 1])) start--;
    while (end < doc->length && KC_DocWordChar(doc->text[end])) end++;
    if (start == end && end < doc->length && doc->text[end] != '\n') end = KC_DocNextChar(doc, end);
    doc->anchor = start;
    doc->cursor = end;
}

void KC_DocSelectLine(KC_Document *doc, size_t pos)
{
    int line = KC_DocLineOf(doc, pos);
    doc->anchor = KC_DocLineStart(doc, line);
    doc->cursor = line + 1 < doc->line_count ? KC_DocLineStart(doc, line + 1) : doc->length;
}

static bool KC_DocMatchAt(const KC_Document *doc, size_t pos, const char *needle, size_t length, bool match_case)
{
    if (pos + length > doc->length) return false;
    if (match_case) return memcmp(doc->text + pos, needle, length) == 0;
    for (size_t i = 0; i < length; i++)
        if (tolower((unsigned char)doc->text[pos + i]) != tolower((unsigned char)needle[i])) return false;
    return true;
}

// Selects the next (or previous) match from the selection, wrapping around
bool KC_DocFind(KC_Document *doc, const char *needle, bool forward, bool match_case)
{
    size_t length = strlen(needle), start, end;
    if (length == 0 || length > doc->length) return false;
    KC_DocSelection(doc, &start, &end);
    size_t last     = doc->length - length;
    size_t count    = last + 1;
    // Forward from the selection's start (past it when it is a match),
    // backward from the position before it
    size_t origin   = forward ? start + (start != end) : start + count - 1;
    for (size_t step = 0; step < count; step++) {
        size_t pos = forward ? (origin + step) % count : (origin + count - step % count) % count;
        if (KC_DocMatchAt(doc, pos, needle, length, match_case)) {
            doc->anchor         = pos;
            doc->cursor         = pos + length;
            doc->goal_column    = -1;
            doc->coalesce       = false;
            return true;
        }
    }
    return false;
}

int KC_DocCountMatches(const KC_Document *doc, const char *needle, bool match_case)
{
    size_t length = strlen(needle);
    int count = 0;
    if (length == 0) return 0;
    for (size_t pos = 0; pos + length <= doc->length; pos++) {
        if (KC_DocMatchAt(doc, pos, needle, length, match_case)) {
            count++;
            pos += length - 1;
        }
    }
    return count;
}
// < CURSOR AND SELECTION
#endif
// < MODULE: DOCUMENT
