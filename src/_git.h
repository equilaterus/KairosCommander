#pragma once
// > MODULE: GIT
// What git knows of a project, read from child processes (KC_Proc) without
// blocking a frame: its branch and the commits that matter (no merges; the
// branch's own apart from the rest), and what a commit, or the work not
// committed yet, changed, file by file and line by line. Nothing is written
// in the repository, not even its index (GIT_OPTIONAL_LOCKS=0).
#include "_session.h"

#define KC_GIT_COMMITS      200         // Of each kind: the branch's own, the rest
#define KC_GIT_LOG_S        3.0         // Seconds between reads
#define KC_GIT_SHIP         "ship"      // In place of a commit's hash
#define KC_GIT_DIFF_MAX     8000000     // Bytes of a diff; the rest is not shown

// > TYPES
typedef struct {
    char            hash[65];
    char            author[48];
    char            subject[200];
    int64_t         time;
    bool            own;                // Of this branch: not in `base`
} KC_GitCommit;

typedef struct {
    KC_Proc         proc;
    bool            loaded, repository;
    char            branch[128];
    char            base[128];          // The main checkout's branch in a worktree, or the upstream; may be empty
    char            upstream[128];
    int             ahead, behind;      // Of the upstream
    int             changes;            // Files not committed
    KC_GitCommit    commits[KC_GIT_COMMITS * 2];    // The branch's own first
    int             count, own;
} KC_GitLog;

typedef struct {
    char            kind;               // ' ', '+', '-', '@' (a hunk), '\\' (a note of git)
    int             old_line, new_line; // 0 without one
    const char      *text;              // `length` bytes, not terminated
    int             length;
    int             mark_from, mark_to; // What changed in it from the line it replaces; equal for none
    int             state, row;         // The window's: highlighting, its first row
} KC_GitLine;

typedef struct {
    const char      *path;
    const char      *old_path;          // Renamed from, or NULL
    char            state;              // 'M', 'A', 'D', 'R'
    bool            binary;
    int             added, deleted;
    int             first, count;       // In lines
} KC_GitFile;

typedef struct {
    char            *text;              // The output everything points into
    const char      *root;              // The repository's directory
    const char      *author, *subject, *body;       // Of a commit; empty otherwise
    int64_t         time;
    bool            cut;                // Longer than KC_GIT_DIFF_MAX
    KC_GitFile      *files;
    KC_GitLine      *lines;
    int             file_count, line_count;
    int             added, deleted;
} KC_GitDiff;

// > INDEX
bool    KC_GitLogStart(KC_GitLog *log, const char *directory);
bool    KC_GitLogPoll(KC_GitLog *log);          // True once, when it was read
void    KC_GitLogFree(KC_GitLog *log);
// What `hash` changed, or the work not committed (new files too) when empty.
// KC_GIT_SHIP: the branch's work that its base does not have, committed or not
// (no author, the base as subject); with none, its last own commit, if any
bool    KC_GitDiffStart(KC_Proc *proc, const char *directory, const char *hash);
// Takes `text`, the process's output (malloc), and points into it
bool    KC_GitDiffParse(KC_GitDiff *diff, char *text);
void    KC_GitDiffFree(KC_GitDiff *diff);
void    KC_GitAge(int64_t time, int64_t now, char *out, size_t size);      // "5 min ago"

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

// The header: branch, base, upstream, ahead, behind, files not committed.
// Then a commit per line, "O" the branch's own, "H" the rest
static const char KC_GIT_LOG_SCRIPT[] =
    "exec 2>/dev/null; export LC_ALL=C GIT_OPTIONAL_LOCKS=0\n"
    "cd \"$(git rev-parse --show-toplevel)\" || exit 3\n"
    "dir=$(git rev-parse --absolute-git-dir) && [ -n \"$dir\" ] || exit 3\n"
    "common=$(git rev-parse --path-format=absolute --git-common-dir)\n"
    "branch=$(git symbolic-ref --short -q HEAD) || branch=\"detached at $(git rev-parse --short HEAD)\"\n"
    "up=$(git rev-parse --abbrev-ref --symbolic-full-name '@{upstream}') || up=\n"
    "base=$up\n"
    "[ \"$dir\" = \"$common\" ] || base=$(git --git-dir=\"$common\" symbolic-ref --short -q HEAD) || base=$up\n"
    "[ \"$base\" != \"$branch\" ] && git rev-parse -q --verify \"$base^{commit}\" >/dev/null || base=\n"
    "counts='0\t0'; [ -z \"$up\" ] || counts=$(git rev-list --left-right --count '@{upstream}...HEAD')\n"
    "set -- $counts\n"
    "printf '%s\\037%s\\037%s\\037%s\\037%s\\037%s\\n' \"$branch\" \"$base\" \"$up\" \"${2:-0}\" \"${1:-0}\" \"$(git status --porcelain -uall | wc -l)\"\n"
    "git rev-parse -q --verify HEAD >/dev/null || exit 0\n"
    "list() { kind=$1; shift; git log --no-merges --no-show-signature -n 200 --format=\"$kind%x1f%H%x1f%an%x1f%ct%x1f%s\" \"$@\" --; }\n"
    "if [ -n \"$base\" ]; then\n"
    "    list O HEAD --not \"$base\"\n"
    "    for start in $(git merge-base HEAD \"$base\"); do list H \"$start\"; done\n"
    "else list H HEAD; fi\n"
    "exit 0\n";

// The repository's directory, the commit (author, time, subject, body), \036,
// then the patch
static const char KC_GIT_DIFF_SCRIPT[] =
    "exec 2>/dev/null; export LC_ALL=C GIT_OPTIONAL_LOCKS=0\n"
    "root=$(git rev-parse --show-toplevel) && cd \"$root\" || exit 3\n"
    "printf '%s\\n' \"$root\"\n"
    "g() { git -c core.quotePath=false \"$@\"; }\n"
    "flags='-p -M --no-color --no-ext-diff --submodule=short --src-prefix=a/ --dst-prefix=b/'\n"
    "commit=$1 name= from=\n"
    // Its base as the Git tab has it, or where that was pushed, whichever has more
    "if [ \"$1\" = " KC_GIT_SHIP " ]; then\n"
    "    commit= branch=$(git symbolic-ref --short -q HEAD)\n"
    "    name=$(git rev-parse --abbrev-ref --symbolic-full-name '@{upstream}') || name=\n"
    "    common=$(git rev-parse --path-format=absolute --git-common-dir)\n"
    "    [ \"$(git rev-parse --absolute-git-dir)\" = \"$common\" ] || name=$(git --git-dir=\"$common\" symbolic-ref --short -q HEAD)\n"
    "    [ -z \"$name\" ] || from=$(git merge-base HEAD \"$name\" $(git rev-parse -q --verify \"$name@{upstream}\"))\n"
    "    if git diff --quiet \"${from:-HEAD}\" -- && [ -z \"$(git ls-files --others --exclude-standard | head -n 1)\" ]; then\n"
    // Only what was committed here: not what came with a merge, nor what was undone
    "        for own in $(git reflog show --format='%H %gs' \"$branch\" -- | sed -n '/^[0-9a-f]* commit (merge)/d; s/^\\([0-9a-f]*\\) commit.*/\\1/p' | head -n 50); do\n"
    "            git merge-base --is-ancestor \"$own\" HEAD && commit=$own && break\n"
    "        done\n"
    "    fi\n"
    "fi\n"
    "if [ -n \"$commit\" ]; then\n"
    "    git log -1 --no-show-signature --format='%an%x1f%ct%x1f%s%x1f%b%x1e' \"$commit\" --\n"
    "    g show --no-show-signature --format= $flags \"$commit\" --\n"
    "else\n"
    "    printf '\\037\\037%s\\037\\036\\n' \"$name\"\n"
    "    base=$from; [ -n \"$base\" ] || base=$(git rev-parse -q --verify HEAD) || base=$(git hash-object -t tree /dev/null)\n"
    "    g diff $flags \"$base\" --\n"
    "    git ls-files -z --others --exclude-standard | head -z -n 100 |\n"
    "        xargs -0 -r -n 1 git -c core.quotePath=false diff $flags --no-index -- /dev/null\n"
    "fi | head -c \"$2\"\n"
    "exit 0\n";

// The next field of a line, terminated; NULL after the last one
static char *KC_GitField(char **at, char separator)
{
    char *field = *at;
    if (field == NULL) return "";
    char *end = strchr(field, separator);
    if (end != NULL) *end++ = '\0';
    *at = end;
    return field;
}

// > LOG
bool KC_GitLogStart(KC_GitLog *log, const char *directory)
{
    char *argv[] = { "sh", "-c", (char *)KC_GIT_LOG_SCRIPT, NULL };
    return KC_ProcStart(&log->proc, directory, argv);
}

static void KC_GitLogParse(KC_GitLog *log, char *text)
{
    char *line = KC_GitField(&text, '\n');
    snprintf(log->branch, sizeof(log->branch), "%s", KC_GitField(&line, '\037'));
    snprintf(log->base, sizeof(log->base), "%s", KC_GitField(&line, '\037'));
    snprintf(log->upstream, sizeof(log->upstream), "%s", KC_GitField(&line, '\037'));
    log->ahead      = atoi(KC_GitField(&line, '\037'));
    log->behind     = atoi(KC_GitField(&line, '\037'));
    log->changes    = atoi(KC_GitField(&line, '\037'));
    log->count      = log->own = 0;
    while (text != NULL && *text != '\0' && log->count < KC_GIT_COMMITS * 2) {
        line = KC_GitField(&text, '\n');
        const char *kind        = KC_GitField(&line, '\037');
        if (line == NULL) continue;
        KC_GitCommit *commit    = &log->commits[log->count++];
        commit->own             = kind[0] == 'O';
        snprintf(commit->hash, sizeof(commit->hash), "%s", KC_GitField(&line, '\037'));
        snprintf(commit->author, sizeof(commit->author), "%s", KC_GitField(&line, '\037'));
        commit->time            = strtoll(KC_GitField(&line, '\037'), NULL, 10);
        snprintf(commit->subject, sizeof(commit->subject), "%s", line != NULL ? line : "");
        log->own += commit->own;
    }
}

bool KC_GitLogPoll(KC_GitLog *log)
{
    if (!log->proc.running || !KC_ProcPoll(&log->proc)) return false;
    log->loaded     = true;
    log->repository = log->proc.exit_status == 0;
    if (log->repository) KC_GitLogParse(log, log->proc.out);
    KC_ProcFree(&log->proc);
    return true;
}

void KC_GitLogFree(KC_GitLog *log)
{
    KC_ProcFree(&log->proc);
    log->loaded = log->repository = false;
    log->count  = log->own = 0;
}

void KC_GitAge(int64_t time_of, int64_t now, char *out, size_t size)
{
    int64_t seconds = now - time_of;
    time_t when     = (time_t)time_of;
    if (seconds < 60)                   snprintf(out, size, "now");
    else if (seconds < 3600)            snprintf(out, size, "%d min ago", (int)(seconds / 60));
    else if (seconds < 86400)           snprintf(out, size, "%d h ago", (int)(seconds / 3600));
    else if (seconds < 14 * 86400)      snprintf(out, size, "%d d ago", (int)(seconds / 86400));
    else if (strftime(out, size, "%Y-%m-%d", localtime(&when)) == 0 && size > 0) out[0] = '\0';
}
// < LOG

// > DIFF
bool KC_GitDiffStart(KC_Proc *proc, const char *directory, const char *hash)
{
    char limit[16];
    snprintf(limit, sizeof(limit), "%d", KC_GIT_DIFF_MAX);
    char *argv[] = { "sh", "-c", (char *)KC_GIT_DIFF_SCRIPT, "sh", (char *)hash, limit, NULL };
    return KC_ProcStart(proc, directory, argv);
}

// "b/src/a.c", quoted when it has odd characters, a tab after it when spaces
static const char *KC_GitPath(char *path)
{
    if (path[0] == '"') {
        path++;
        char *quote = strrchr(path, '"');
        if (quote != NULL) *quote = '\0';
    }
    path[strcspn(path, "\t")] = '\0';
    if ((path[0] == 'a' || path[0] == 'b') && path[1] == '/') path += 2;
    return path;
}

// The part of two lines that differs: from the first byte that does to the
// last one, whole characters. None when nearly nothing is the same
static void KC_GitMark(KC_GitLine *a, KC_GitLine *b)
{
    int shorter = a->length < b->length ? a->length : b->length, from = 0, tail = 0, indent = 0;
    while (from < shorter && a->text[from] == b->text[from]) from++;
    while (from > 0 && from < a->length && ((unsigned char)a->text[from] & 0xC0) == 0x80) from--;
    while (tail < shorter - from && a->text[a->length - 1 - tail] == b->text[b->length - 1 - tail]) tail++;
    while (tail > 0 && ((unsigned char)a->text[a->length - tail] & 0xC0) == 0x80) tail--;
    while (indent < from && (a->text[indent] == ' ' || a->text[indent] == '\t')) indent++;
    if ((from - indent + tail) * 4 < shorter - indent || from - indent + tail == 0) return;
    a->mark_from = b->mark_from = from;
    a->mark_to = a->length - tail;
    b->mark_to = b->length - tail;
}

// As many lines added as deleted before them: each one against its own
static void KC_GitMarkLines(KC_GitLine *lines, int count)
{
    for (int i = 0; i < count;) {
        int deleted = i;
        while (deleted < count && lines[deleted].kind == '-') deleted++;
        int added = deleted;
        while (added < count && lines[added].kind == '+') added++;
        int pairs = deleted - i;
        if (pairs > 0 && added - deleted == pairs)
            for (int pair = 0; pair < pairs; pair++) KC_GitMark(&lines[i + pair], &lines[deleted + pair]);
        i = added > i ? added : i + 1;
    }
}

bool KC_GitDiffParse(KC_GitDiff *diff, char *text)
{
    memset(diff, 0, sizeof(*diff));
    diff->text  = text;
    diff->root  = diff->author = diff->subject = diff->body = "";
    if (text == NULL) return false;
    size_t length = strlen(text), lines = 1, files = 0;
    diff->cut   = length >= KC_GIT_DIFF_MAX;
    char *at    = text;
    diff->root  = KC_GitField(&at, '\n');
    if (at == NULL) return false;
    char *head  = KC_GitField(&at, '\036');
    diff->author    = KC_GitField(&head, '\037');
    diff->time      = strtoll(KC_GitField(&head, '\037'), NULL, 10);
    diff->subject   = KC_GitField(&head, '\037');
    diff->body      = head != NULL ? head : "";
    if (at == NULL) return true;
    for (const char *p = at; *p != '\0'; p++) {
        if (*p != '\n') continue;
        lines++;
        files += strncmp(p + 1, "diff --git ", 11) == 0;
    }
    diff->lines = calloc(lines + 1, sizeof(KC_GitLine));
    diff->files = calloc(files + 1, sizeof(KC_GitFile));
    if (diff->lines == NULL || diff->files == NULL) return false;

    // A hunk's header says how many lines it has: inside, "--- x" is a deleted
    // "-- x", not a file's name
    KC_GitFile *file = NULL;
    int old_left = 0, new_left = 0, old_line = 0, new_line = 0;
    while (at != NULL && *at != '\0') {
        char *line = KC_GitField(&at, '\n');
        bool inside = old_left > 0 || new_left > 0;
        if (!inside && strncmp(line, "diff --git ", 11) == 0 && (size_t)diff->file_count <= files) {
            file = &diff->files[diff->file_count++];
            file->state = 'M';
            file->first = diff->line_count;
            // The same name twice; the lines after it say it better, if any
            size_t both = strlen(line + 11);
            file->path  = KC_GitPath(line + 11 + both / 2 + 1);
            continue;
        }
        if (file == NULL) continue;
        if (!inside && line[0] != '@' && line[0] != '\\') {
            if (strncmp(line, "new file", 8) == 0)              file->state = 'A';
            else if (strncmp(line, "deleted file", 12) == 0)    file->state = 'D';
            else if (strncmp(line, "rename from ", 12) == 0)    { file->state = 'R'; file->old_path = line + 12; }
            else if (strncmp(line, "rename to ", 10) == 0)      file->path = line + 10;
            else if (strncmp(line, "Binary files ", 13) == 0)   file->binary = true;
            else if (strncmp(line, "--- ", 4) == 0 && strcmp(line + 4, "/dev/null") != 0) file->path = KC_GitPath(line + 4);
            else if (strncmp(line, "+++ ", 4) == 0 && strcmp(line + 4, "/dev/null") != 0) file->path = KC_GitPath(line + 4);
            continue;
        }
        KC_GitLine *out = &diff->lines[diff->line_count++];
        file->count++;
        out->kind       = line[0] != '\0' ? line[0] : ' ';
        out->text       = line[0] != '\0' ? line + 1 : line;
        if (!inside && line[0] == '@') {
            int old_count = 1, new_count = 1;
            char *p = strchr(line, '-');
            if (p != NULL) { old_line = (int)strtol(p + 1, &p, 10); if (*p == ',') old_count = (int)strtol(p + 1, &p, 10); }
            p = p != NULL ? strchr(p, '+') : NULL;
            if (p != NULL) { new_line = (int)strtol(p + 1, &p, 10); if (*p == ',') new_count = (int)strtol(p + 1, &p, 10); }
            old_left    = old_count;
            new_left    = new_count;
            out->text   = line;
        } else if (out->kind == '+') {
            out->new_line = new_line++; new_left--;
            file->added++;
        } else if (out->kind == '-') {
            out->old_line = old_line++; old_left--;
            file->deleted++;
        } else if (out->kind == ' ') {
            out->old_line = old_line++; old_left--;
            out->new_line = new_line++; new_left--;
        }
        out->length = (int)strlen(out->text);
        if (out->length > 0 && out->text[out->length - 1] == '\r') out->length--;
    }
    for (int i = 0; i < diff->file_count; i++) {
        KC_GitMarkLines(diff->lines + diff->files[i].first, diff->files[i].count);
        diff->added     += diff->files[i].added;
        diff->deleted   += diff->files[i].deleted;
    }
    return true;
}

void KC_GitDiffFree(KC_GitDiff *diff)
{
    free(diff->text);
    free(diff->files);
    free(diff->lines);
    memset(diff, 0, sizeof(*diff));
    diff->root = diff->author = diff->subject = diff->body = "";      // Shown while the next one is read
}
// < DIFF
#endif
// < MODULE: GIT
