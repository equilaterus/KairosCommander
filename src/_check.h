#pragma once
// > MODULE: CHECK
// Whether a project is as the C ones of this workshop (ImKairos, Kairos
// Commander and the games) are: its AGENTS.md says what a ship needs to work
// on it, its folders and its unity build are the usual ones, and its tests are
// simple, one command that opens no window, makes no sound and does not wait.
//
// It only reads text: no compiler, nothing of the project runs. What it finds
// is a hint for a person or a ship to judge, with the file it is about.
//
// Also the base instructions: what a ship is told in a project that has no
// AGENTS.md, and what a new AGENTS.md starts from. assets/project.md, or the
// user's own copy in the configuration directory.
#include <dirent.h>
#include <strings.h>
#include "_project.h"

#define KC_CHECK_MAX        48
#define KC_CHECK_FILES      1500            // Sources read
#define KC_CHECK_FILE_MAX   (4 << 20)       // A larger one is data: not read
#define KC_CHECK_DEPTH      6
#define KC_CHECK_LONG       250             // Lines of an AGENTS.md: every ship reads it all
#define KC_BASE_FILE        "assets/project.md"
#define KC_BASE_NAME        "project.md"    // The user's, in the configuration directory
#define KC_BASE_MAX         12288

typedef enum {
    EKC_CheckGroup_Agents,
    EKC_CheckGroup_Structure,
    EKC_CheckGroup_Tests,
    EKC_CheckGroup_Count
} EKC_CheckGroup;

typedef enum {
    EKC_Check_Ok,
    EKC_Check_Look,         // It may be on purpose
    EKC_Check_Missing,
    EKC_Check_None,         // Not for this project
} EKC_Check;

typedef struct {
    EKC_CheckGroup  group;
    EKC_Check       state;
    char            title[48];
    char            detail[320];
} KC_CheckItem;

typedef struct {
    KC_CheckItem    items[KC_CHECK_MAX];
    int             count;
} KC_Check;

// > INDEX
void    KC_CheckRun(const char *project, KC_Check *check);
int     KC_CheckCount(const KC_Check *check, EKC_CheckGroup group, EKC_Check state);
// What is not OK in a group, a line each, for the ship that will fix it
void    KC_CheckFindings(const KC_Check *check, EKC_CheckGroup group, char *out, size_t size);
// The project's AGENTS.md, else its CLAUDE.md; false (and where AGENTS.md would be) without any
bool    KC_AgentsPath(const char *project, char *out, size_t size);
// The base instructions' file: the user's (`own`) or the one of the repository
bool    KC_BasePath(char *out, size_t size, bool *own);
bool    KC_BaseOwn(char *out, size_t size);     // The user's, copied from the repository's the first time
bool    KC_AgentsCreate(const char *project);   // From the base; never over one there is
char    *KC_ReadText(const char *path, size_t max);     // malloc'd, NULL if it cannot be read or is larger

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

typedef struct {
    char    *path;          // Relative to the project
    char    *text;          // Without comments
    bool    test;           // Of the tests' folders, or a tool named as one
    bool    reached;        // Included from a program
} KC_CheckFile;

typedef struct {
    const char      *project;
    KC_CheckFile    files[KC_CHECK_FILES];
    int             count;
    bool            cut;
} KC_CheckSources;

char *KC_ReadText(const char *path, size_t max)
{
    struct stat info;
    if (stat(path, &info) != 0 || !S_ISREG(info.st_mode) || (size_t)info.st_size > max) return NULL;
    FILE *file = fopen(path, "r");
    if (file == NULL) return NULL;
    char *text  = malloc((size_t)info.st_size + 1);
    size_t got  = text != NULL ? fread(text, 1, (size_t)info.st_size, file) : 0;
    fclose(file);
    if (text != NULL) text[got] = '\0';
    return text;
}

// > TEXT
static bool KC_CheckWordChar(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// Any of the words of `any` ("push|merge"), upper case or not
static bool KC_CheckHas(const char *text, const char *any)
{
    if (text == NULL) return false;
    for (const char *word = any; *word != '\0';) {
        size_t length = strcspn(word, "|");
        for (const char *p = text; *p != '\0'; p++)
            if (strncasecmp(p, word, length) == 0) return true;
        word += length + (word[length] == '|');
    }
    return false;
}

// Blanks the comments of a C source, its lines as they were
static void KC_CheckNoComments(char *text)
{
    for (char *p = text; *p != '\0';) {
        if (*p == '"' || *p == '\'') {
            char quote = *p++;
            while (*p != '\0' && *p != quote && *p != '\n') p += p[0] == '\\' && p[1] != '\0' ? 2 : 1;
            if (*p != '\0') p++;
        } else if (p[0] == '/' && p[1] == '/') {
            while (*p != '\0' && *p != '\n') *p++ = ' ';
        } else if (p[0] == '/' && p[1] == '*') {
            while (*p != '\0' && !(p[0] == '*' && p[1] == '/')) { if (*p != '\n') *p = ' '; p++; }
            if (*p != '\0') { p[0] = p[1] = ' '; p += 2; }
        } else {
            p++;
        }
    }
}

// The same of a shell script or a Makefile: a # that starts a word
static void KC_CheckNoShellComments(char *text)
{
    bool comment = false;
    for (char *p = text; *p != '\0'; p++) {
        if (*p == '\n') comment = false;
        else if (*p == '#' && (p == text || p[-1] == ' ' || p[-1] == '\t' || p[-1] == '\n')) comment = true;
        if (comment) *p = ' ';
    }
}

// Where `name` is called in a source without comments, not inside a string;
// NULL if it is not. Its arguments follow the result
static const char *KC_CheckCall(const char *text, const char *name)
{
    size_t length = strlen(name);
    for (const char *p = text; *p != '\0';) {
        if (*p == '"' || *p == '\'') {
            char quote = *p++;
            while (*p != '\0' && *p != quote && *p != '\n') p += p[0] == '\\' && p[1] != '\0' ? 2 : 1;
            if (*p != '\0') p++;
        } else if (KC_CheckWordChar(*p)) {
            const char *word = p;
            while (KC_CheckWordChar(*p)) p++;
            const char *after = p + strspn(p, " ");
            if ((size_t)(p - word) == length && strncmp(word, name, length) == 0 && *after == '(') return after + 1;
        } else {
            p++;
        }
    }
    return NULL;
}
// < TEXT

// > SOURCES
static bool KC_CheckEnds(const char *text, const char *end)
{
    size_t length = strlen(text), end_length = strlen(end);
    return length >= end_length && strcmp(text + length - end_length, end) == 0;
}

static bool KC_CheckStarts(const char *text, const char *start)
{
    return strncmp(text, start, strlen(start)) == 0;
}

// The C sources under a folder; what is third party, built or data is not the project's
static void KC_CheckScan(KC_CheckSources *sources, const char *folder, int depth)
{
    static const char *not_own[] = { "lib", "3rd", "external", "vendor", "bin", "build", "tmp", "work", "art", "node_modules" };
    char path[KC_PATH_MAX];
    snprintf(path, sizeof(path), "%s/%s", sources->project, folder);
    DIR *handle = depth < KC_CHECK_DEPTH ? opendir(path) : NULL;
    if (handle == NULL) return;
    struct dirent *entry;
    while ((entry = readdir(handle)) != NULL) {
        const char *name = entry->d_name;
        char relative[KC_PATH_MAX], full[2 * KC_PATH_MAX];
        struct stat info;
        if (name[0] == '.') continue;
        if (snprintf(relative, sizeof(relative), "%s%s%s", folder, folder[0] ? "/" : "", name) >= (int)sizeof(relative)) continue;
        snprintf(full, sizeof(full), "%s/%s", sources->project, relative);
        if (lstat(full, &info) != 0) continue;      // A link is not followed: it may go round
        if (S_ISDIR(info.st_mode)) {
            bool own = folder[0] != '\0';           // Only the sources at the root
            for (size_t i = 0; i < sizeof(not_own) / sizeof(not_own[0]); i++) if (strcmp(name, not_own[i]) == 0) own = false;
            if (own) KC_CheckScan(sources, relative, depth + 1);
            continue;
        }
        if (!KC_CheckEnds(name, ".c") && !KC_CheckEnds(name, ".h")) continue;
        if (sources->count == KC_CHECK_FILES) { sources->cut = true; break; }
        KC_CheckFile *file  = &sources->files[sources->count];
        char *text          = KC_ReadText(full, KC_CHECK_FILE_MAX);
        if (text == NULL) continue;
        KC_CheckNoComments(text);
        bool tests          = KC_CheckStarts(relative, "tst/") || KC_CheckStarts(relative, "tests/") || KC_CheckStarts(relative, "test/");
        *file = (KC_CheckFile){ .path = strdup(relative), .text = text, .test = tests || (strstr(relative, "tools/") != NULL && strstr(name, "test") != NULL) };
        if (file->path == NULL) { free(text); continue; }
        sources->count++;
    }
    closedir(handle);
}

static int KC_CheckFileCompare(const void *a, const void *b)
{
    return strcmp(((const KC_CheckFile *)a)->path, ((const KC_CheckFile *)b)->path);
}

static int KC_CheckFind(const KC_CheckSources *sources, const char *path)
{
    for (int i = 0; i < sources->count; i++)
        if (strcmp(sources->files[i].path, path) == 0) return i;
    return -1;
}

// The project's file an #include names: beside the one that includes it, then
// from src/ and the root, as the builds' -I
static int KC_CheckInclude(const KC_CheckSources *sources, const char *from, const char *name, int length)
{
    const char *slash = strrchr(from, '/');
    for (int i = 0; i < 3; i++) {
        char path[2 * KC_PATH_MAX], clean[2 * KC_PATH_MAX] = "";
        if (i == 0) snprintf(path, sizeof(path), "%.*s/%.*s", slash != NULL ? (int)(slash - from) : 0, from, length, name);
        else        snprintf(path, sizeof(path), "%s/%.*s", i == 1 ? "src" : "", length, name);
        // Without its "." and ".."
        size_t at = 0;
        for (char *part = strtok(path, "/"); part != NULL; part = strtok(NULL, "/")) {
            if (strcmp(part, ".") == 0) continue;
            if (strcmp(part, "..") == 0) {
                char *last = strrchr(clean, '/');
                at = last != NULL ? (size_t)(last - clean) : 0;
                clean[at] = '\0';
                continue;
            }
            at += (size_t)snprintf(clean + at, sizeof(clean) - at, "%s%s", at > 0 ? "/" : "", part);
        }
        int found = KC_CheckFind(sources, clean);
        if (found >= 0) return found;
    }
    return -1;
}

static void KC_CheckReach(KC_CheckSources *sources, int index)
{
    if (sources->files[index].reached) return;
    sources->files[index].reached = true;
    for (const char *p = sources->files[index].text; (p = strstr(p, "include")) != NULL;) {
        const char *hash = p;
        while (hash > sources->files[index].text && (hash[-1] == ' ' || hash[-1] == '\t')) hash--;
        p += strlen("include");
        if (hash == sources->files[index].text || hash[-1] != '#') continue;
        p += strspn(p, " \t");
        if (*p != '"') continue;
        int length = (int)strcspn(++p, "\"\n");
        int found = KC_CheckInclude(sources, sources->files[index].path, p, length);
        if (found >= 0) KC_CheckReach(sources, found);
        p += length;
    }
}
// < SOURCES

static void KC_CheckAdd(KC_Check *check, EKC_CheckGroup group, EKC_Check state, const char *title, const char *format, ...)
{
    if (check->count == KC_CHECK_MAX) return;
    KC_CheckItem *item = &check->items[check->count++];
    item->group = group;
    item->state = state;
    snprintf(item->title, sizeof(item->title), "%s", title);
    va_list args;
    va_start(args, format);
    vsnprintf(item->detail, sizeof(item->detail), format, args);
    va_end(args);
}

// A path at the end of a list of some of them: "a, b, c..."
static void KC_CheckList(char *list, size_t size, int index, const char *path)
{
    size_t at = strlen(list);
    if (index < 5)          snprintf(list + at, size - at, "%s%s", index > 0 ? ", " : "", path);
    else if (index == 5)    snprintf(list + at, size - at, "...");
}

// > AGENTS.MD
bool KC_AgentsPath(const char *project, char *out, size_t size)
{
    if (snprintf(out, size, "%s/AGENTS.md", project) < (int)size && access(out, R_OK) == 0) return true;
    if (snprintf(out, size, "%s/CLAUDE.md", project) < (int)size && access(out, R_OK) == 0) return true;
    snprintf(out, size, "%s/AGENTS.md", project);
    return false;
}

bool KC_BasePath(char *out, size_t size, bool *own)
{
    bool user = KC_ConfigPath(KC_BASE_NAME, out, size) && access(out, R_OK) == 0;
    if (own != NULL) *own = user;
    if (!user) snprintf(out, size, "%s", KC_BASE_FILE);
    return access(out, R_OK) == 0;
}

bool KC_BaseOwn(char *out, size_t size)
{
    if (!KC_ConfigPath(KC_BASE_NAME, out, size)) return false;
    if (access(out, F_OK) == 0) return true;
    char *text = KC_ReadText(KC_BASE_FILE, KC_BASE_MAX);
    bool ok = text != NULL && KC_WriteFileAtomic(out, text);
    free(text);
    return ok;
}

bool KC_AgentsCreate(const char *project)
{
    char path[KC_PATH_MAX], base[KC_PATH_MAX];
    if (KC_AgentsPath(project, path, sizeof(path)) || access(path, F_OK) == 0 || !KC_BasePath(base, sizeof(base), NULL)) return false;
    char *text = KC_ReadText(base, KC_BASE_MAX);
    bool ok = text != NULL && KC_WriteFileAtomic(path, text);
    free(text);
    return ok;
}

// The scripts of run/ it names that are not there
static int KC_CheckScripts(const char *project, const char *text, char *missing, size_t size)
{
    int count = 0;
    for (const char *p = text; (p = strstr(p, "run/")) != NULL;) {
        bool starts = p == text || !(KC_CheckWordChar(p[-1]) || strchr("/.-", p[-1]) != NULL);
        size_t length = 0;
        while (KC_CheckWordChar(p[length]) || (p[length] != '\0' && strchr("/.-", p[length]) != NULL)) length++;
        char name[128], path[KC_PATH_MAX + 136];
        snprintf(name, sizeof(name), "%.*s", (int)length, p);
        p += length;
        if (!starts || !(KC_CheckEnds(name, ".sh") || KC_CheckEnds(name, ".py") || KC_CheckEnds(name, ".bat"))) continue;
        snprintf(path, sizeof(path), "%s/%s", project, name);
        if (access(path, F_OK) == 0 || strstr(missing, name) != NULL) continue;
        KC_CheckList(missing, size, count++, name);
    }
    return count;
}

// What a ship needs to find in it, by the words that say it, in English or in Spanish
static void KC_CheckAgents(const char *project, KC_Check *check)
{
    static const struct { const char *title, *words; EKC_Check without; const char *why; } needs[] = {
        { "How to build",       "run/build|make|cmake|compil", EKC_Check_Missing, "the command that builds it (sh run/build-linux.sh)" },
        { "How to test",        "run/test|make test|tests.sh|prueba", EKC_Check_Missing, "the one command that runs every test (sh run/test-linux.sh), and when to run it" },
        { "Tests without a window", "headless|no window|never open a window|without a window|sin ventana|gamescope|xvfb", EKC_Check_Look, "that tests and scripted runs never open a window, take the focus or make sound" },
        { "Fast tests",         "fast|rápid|rapid|seconds|segundos", EKC_Check_Look, "that the suite stays fast and simple: no waits, no frameworks" },
        { "Branches",           "push|rama|branch", EKC_Check_Look, "which branch the work goes to, and who may push to it" },
        { "Commits",            "commit", EKC_Check_Look, "when to commit and how (small, one thing each)" },
        { "Worktrees",          "worktree|submodul|submódul", EKC_Check_Look, "that a ship works in its own git worktree, and what a new one lacks (submodules)" },
        { "Structure",          "unity build|translation unit|src/", EKC_Check_Look, "where things go: the modules in src/, what includes them, how they are named" },
        { "Libraries",          "lib/|imkairos|broky|raylib", EKC_Check_Look, "which libraries it uses and which are not to be edited" },
    };
    EKC_CheckGroup group = EKC_CheckGroup_Agents;
    char path[KC_PATH_MAX];
    bool there = KC_AgentsPath(project, path, sizeof(path));
    char *text = there ? KC_ReadText(path, KC_CHECK_FILE_MAX) : NULL;
    if (text == NULL) {
        KC_CheckAdd(check, group, EKC_Check_Missing, "AGENTS.md", "The project has none: its ships only have the base instructions");
        return;
    }
    bool claude = KC_CheckEnds(path, "/CLAUDE.md");
    KC_CheckAdd(check, group, claude ? EKC_Check_Look : EKC_Check_Ok, "AGENTS.md", claude ? "Only CLAUDE.md: other agents read AGENTS.md" : "It is there");
    for (size_t i = 0; i < sizeof(needs) / sizeof(needs[0]); i++) {
        bool has = KC_CheckHas(text, needs[i].words);
        KC_CheckAdd(check, group, has ? EKC_Check_Ok : needs[i].without, needs[i].title, "%s %s", has ? "It says" : "It does not say", needs[i].why);
    }
    char missing[256] = "";
    int count = KC_CheckScripts(project, text, missing, sizeof(missing)), lines = 1;
    KC_CheckAdd(check, group, count > 0 ? EKC_Check_Missing : EKC_Check_Ok, "Scripts it names", count > 0 ? "Not in the project: %s" : "They are in the project%s", missing);
    for (const char *p = text; *p != '\0'; p++) lines += p[0] == '\n' && p[1] != '\0';
    KC_CheckAdd(check, group, lines > KC_CHECK_LONG ? EKC_Check_Look : EKC_Check_Ok, "Length",
        lines > KC_CHECK_LONG ? "%d lines, and every ship reads them all: move the details to docs/" : "%d lines", lines);
    free(text);
}
// < AGENTS.MD

// > STRUCTURE
// The scripts of a folder whose name starts so, one after the other without
// their comments; their names in `names`. NULL without any
static char *KC_CheckShell(const char *project, const char *folder, const char *start, char *names, size_t size)
{
    char path[KC_PATH_MAX];
    snprintf(path, sizeof(path), "%s/%s", project, folder);
    DIR *handle = opendir(path);
    if (handle == NULL) return NULL;
    KC_Text out = { 0 };
    struct dirent *entry;
    int count = 0;
    while ((entry = readdir(handle)) != NULL) {
        if (!KC_CheckStarts(entry->d_name, start) || !KC_CheckEnds(entry->d_name, ".sh")) continue;
        char script[2 * KC_PATH_MAX], name[KC_PATH_MAX];
        snprintf(script, sizeof(script), "%s/%s", path, entry->d_name);
        char *text = KC_ReadText(script, KC_CHECK_FILE_MAX);
        if (text == NULL) continue;
        KC_CheckNoShellComments(text);
        KC_TextAdd(&out, "%s\n", text);
        free(text);
        snprintf(name, sizeof(name), "%s/%s", folder, entry->d_name);
        KC_CheckList(names, size, count++, name);
    }
    closedir(handle);
    return out.text;
}

static bool KC_CheckHasMain(const KC_CheckFile *file)
{
    return KC_CheckEnds(file->path, ".c") && KC_CheckCall(file->text, "main") != NULL;
}

static bool KC_CheckInSrc(const KC_CheckFile *file)
{
    return KC_CheckStarts(file->path, "src/");
}

// One program is one translation unit: what src/main.c includes, and nothing
// else is compiled. A .c with a main of its own is another program
static void KC_CheckUnity(KC_CheckSources *sources, KC_Check *check)
{
    EKC_CheckGroup group = EKC_CheckGroup_Structure;
    int main_file = KC_CheckFind(sources, "src/main.c"), sources_c = 0, headers = 0;
    for (int i = 0; i < sources->count; i++) {
        if (!KC_CheckInSrc(&sources->files[i])) continue;
        if (KC_CheckEnds(sources->files[i].path, ".c")) sources_c++;
        else headers++;
    }
    if (main_file < 0 && sources_c == 0 && headers > 0) {
        KC_CheckAdd(check, group, EKC_Check_Ok, "Unity build", "A library of headers: the program that includes it is its translation unit");
        return;
    }
    if (main_file < 0) {
        KC_CheckAdd(check, group, EKC_Check_Missing, "Unity build", "No src/main.c, the translation unit that includes the others");
        return;
    }
    for (int i = 0; i < sources->count; i++)
        if (KC_CheckInSrc(&sources->files[i]) && (i == main_file || KC_CheckHasMain(&sources->files[i]))) KC_CheckReach(sources, i);
    int apart = 0, unused = 0, modules = 0, included = 0;
    char apart_list[256] = "", unused_list[256] = "";
    for (int i = 0; i < sources->count; i++) {
        const KC_CheckFile *file = &sources->files[i];
        if (!KC_CheckInSrc(file)) continue;
        bool c = KC_CheckEnds(file->path, ".c");
        if (!file->reached && c)        KC_CheckList(apart_list, sizeof(apart_list), apart++, file->path);
        else if (!file->reached)        KC_CheckList(unused_list, sizeof(unused_list), unused++, file->path);
        else if (c && !KC_CheckHasMain(file)) included++;
        else if (!c && strstr(file->text, "IMPLEMENT_ALL") != NULL) modules++;
    }
    if (apart > 0)
        KC_CheckAdd(check, group, included + modules >= apart ? EKC_Check_Look : EKC_Check_Missing, "Unity build",
            "%d .c not included from src/main.c: %s", apart, apart_list);
    else
        KC_CheckAdd(check, group, EKC_Check_Ok, "Unity build", "src/main.c is the one translation unit");
    if (modules > 0 && included == 0)
        KC_CheckAdd(check, group, EKC_Check_Ok, "Modules", "%d headers with their implementation under IMPLEMENT_ALL, as ImKairos", modules);
    else if (included + modules > 0)
        KC_CheckAdd(check, group, EKC_Check_Ok, "Modules", "%d .c included and %d headers with their implementation; new modules go as ImKairos's, in a header", included, modules);
    else if (sources_c > 1)
        KC_CheckAdd(check, group, EKC_Check_Look, "Modules", "ImKairos's are headers in src/ with the implementation under #ifdef IMPLEMENT_ALL");
    if (unused > 0 && apart == 0) KC_CheckAdd(check, group, EKC_Check_Look, "Headers not used", "Nothing includes %s", unused_list);
}

static void KC_CheckStructure(KC_CheckSources *sources, KC_Check *check)
{
    static const struct { const char *title, *any; EKC_Check without; const char *why; } folders[] = {
        { "README.md",  "README.md",        EKC_Check_Missing,  "what it is, how to build, run and use it" },
        { "src/",       "src",              EKC_Check_Missing,  "the sources" },
        { "run/",       "run",              EKC_Check_Missing,  "the scripts that build, run and test it" },
        { "tst/",       "tst|tests",        EKC_Check_Look,     "the tests" },
        { "docs/",      "docs",             EKC_Check_Look,     "how it is built and why, for people and agents" },
    };
    EKC_CheckGroup group = EKC_CheckGroup_Structure;
    const char *project = sources->project;
    for (size_t i = 0; i < sizeof(folders) / sizeof(folders[0]); i++) {
        bool there = false;
        for (const char *name = folders[i].any; *name != '\0' && !there;) {
            char one[32];
            int length = (int)strcspn(name, "|");
            snprintf(one, sizeof(one), "%.*s", length, name);
            there = KC_ProjectHas(project, one);
            name += length + (name[length] == '|');
        }
        KC_CheckAdd(check, group, there ? EKC_Check_Ok : folders[i].without, folders[i].title, "%s%s", there ? "" : "Not there: ", folders[i].why);
    }
    char root[256] = "", names[256] = "";
    int at_root = 0;
    bool gui = false, raylib = false;
    for (int i = 0; i < sources->count; i++) {
        const KC_CheckFile *file = &sources->files[i];
        if (strchr(file->path, '/') == NULL) KC_CheckList(root, sizeof(root), at_root++, file->path);
        if (KC_CheckCall(file->text, "InitWindow") != NULL) raylib = true;
        if (KC_CheckCall(file->text, "GUI_BeginDraw") != NULL || strstr(file->text, "gui.h\"") != NULL) gui = true;
    }
    if (at_root > 0) KC_CheckAdd(check, group, EKC_Check_Look, "Sources at the root", "They go in src/: %s", root);
    KC_CheckUnity(sources, check);

    // The build: a script of one command, its standard and its warnings
    char *build = KC_CheckShell(project, "run", "build", names, sizeof(names));
    KC_CheckAdd(check, group, build != NULL ? EKC_Check_Ok : EKC_Check_Missing, "Build script", build != NULL ? "%s" : "No run/build-linux.sh%s", names);
    if (build != NULL) {
        const char *standard = NULL;        // The last one: a library may be built before
        for (const char *p = build; (p = strstr(p, "-std=")) != NULL; p++) standard = p;
        KC_CheckAdd(check, group, standard != NULL ? EKC_Check_Ok : EKC_Check_Look, "C standard", "%.*s",
            standard != NULL ? (int)strcspn(standard, " \t\n\"'\\") : 64, standard != NULL ? standard : "The build does not say which: -std=c99");
        bool wall = strstr(build, "-Wall") != NULL;
        KC_CheckAdd(check, group, wall ? EKC_Check_Ok : EKC_Check_Look, "Warnings", "%s", wall ? "-Wall" : "The build does not ask for them: -Wall -Wextra");
        free(build);
    }
    names[0] = '\0';
    char *run = KC_CheckShell(project, "run", "run", names, sizeof(names));
    if (KC_CheckFind(sources, "src/main.c") >= 0)
        KC_CheckAdd(check, group, run != NULL ? EKC_Check_Ok : EKC_Check_Look, "Run script", run != NULL ? "%s" : "No run/run-linux.sh%s", names);
    free(run);

    if (gui || raylib) {
        bool own = KC_ProjectHas(project, "src/gui.h") && KC_ProjectHas(project, "src/_grid.h"), there = own || KC_ProjectHas(project, "lib/imkairos") || KC_ProjectHas(project, "lib/broky") || KC_ProjectHas(project, "lib/gui");
        KC_CheckAdd(check, group, there ? EKC_Check_Ok : EKC_Check_Look, "ImKairos",
            own ? "This is the library" : there ? "In lib/" : "raylib without it: the interface goes on ImKairos, pinned in lib/imkairos");
    }
    char path[KC_PATH_MAX + 16];
    snprintf(path, sizeof(path), "%s/.gitignore", project);
    if (KC_ProjectHas(project, ".git")) {
        char *ignore = KC_ReadText(path, KC_CHECK_FILE_MAX);
        bool bin = false;
        for (char *line = ignore != NULL ? strtok(ignore, "\r\n") : NULL; line != NULL; line = strtok(NULL, "\r\n"))
            if (strcmp(line, "bin") == 0 || strcmp(line, "/bin") == 0 || strcmp(line, "bin/") == 0 || strcmp(line, "/bin/") == 0) bin = true;
        KC_CheckAdd(check, group, bin ? EKC_Check_Ok : EKC_Check_Look, "bin/ not in git", bin ? "In .gitignore" : "What is built goes in bin/, in .gitignore");
        free(ignore);
    }
    bool web = KC_ProjectHas(project, "package.json"), cmake = KC_ProjectHas(project, "CMakeLists.txt");
    if (web)    KC_CheckAdd(check, group, EKC_Check_Missing, "Only C", "package.json: no JavaScript, Electron nor webview in these projects");
    if (cmake)  KC_CheckAdd(check, group, EKC_Check_Look, "CMake", "CMakeLists.txt only for the editor: the build is run/build-linux.sh");
}
// < STRUCTURE

// > TESTS
// Where a call is in the tests' sources, NULL if nowhere
static const char *KC_CheckTestsCall(const KC_CheckSources *sources, const char *name)
{
    for (int i = 0; i < sources->count; i++)
        if (sources->files[i].test && KC_CheckCall(sources->files[i].text, name) != NULL) return sources->files[i].path;
    return NULL;
}

// "sleep 2" in a script: a word, then a whole second or more
static bool KC_CheckShellSleeps(const char *text)
{
    for (const char *p = text; (p = strstr(p, "sleep ")) != NULL; p += 6)
        if ((p == text || !KC_CheckWordChar(p[-1])) && p[6] >= '1' && p[6] <= '9') return true;
    return false;
}

static const char *KC_CheckFirst(const char *text, const char *const *words, size_t count)
{
    for (size_t i = 0; text != NULL && i < count; i++)
        for (const char *p = text; (p = strstr(p, words[i])) != NULL; p++)
            if ((p == text || !KC_CheckWordChar(p[-1])) && !KC_CheckWordChar(p[strlen(words[i])])) return words[i];
    return NULL;
}

static void KC_CheckTests(const KC_CheckSources *sources, KC_Check *check)
{
    static const char *const programs[]     = { "xdg-open", "x-www-browser", "firefox", "konsole", "gnome-terminal", "zenity", "kdialog", "notify-send" };
    static const char *const frameworks[]   = { "ctest", "gtest", "cmocka", "criterion", "pytest", "npm", "playwright", "selenium", "docker" };
    EKC_CheckGroup group = EKC_CheckGroup_Tests;
    const char *project = sources->project;
    char names[256] = "", other[256] = "";
    int tests = 0;
    for (int i = 0; i < sources->count; i++) tests += sources->files[i].test && KC_CheckEnds(sources->files[i].path, ".c");
    char *script = KC_CheckShell(project, "run", "test", names, sizeof(names));
    if (script == NULL) {
        char path[KC_PATH_MAX + 16];
        script = KC_CheckShell(project, "tst", "", other, sizeof(other));
        if (script == NULL) script = KC_CheckShell(project, "tests", "", other, sizeof(other));
        snprintf(path, sizeof(path), "%s/Makefile", project);
        char *make = KC_ReadText(path, KC_CHECK_FILE_MAX);
        bool target = make != NULL && strstr(make, "\ntest:") != NULL;
        free(make);
        if (script == NULL && !target && tests == 0) {
            KC_CheckAdd(check, group, EKC_Check_Missing, "Tests", "None found: tst/test_*.c and run/test-linux.sh, which builds and runs them all");
            return;
        }
        KC_CheckAdd(check, group, script != NULL || target ? EKC_Check_Look : EKC_Check_Missing, "One command",
            target ? "make test: the other projects have run/test-linux.sh" : script != NULL ? "%s: the other projects have run/test-linux.sh" : "No run/test-linux.sh builds and runs them%s", other);
    } else {
        KC_CheckAdd(check, group, EKC_Check_Ok, "One command", "%s", names);
    }
    if (tests > 0)  KC_CheckAdd(check, group, EKC_Check_Ok, "Tests in C", "%d sources", tests);
    else            KC_CheckAdd(check, group, EKC_Check_Look, "Tests in C", "No test sources: tst/test_<module>.c, a small program each");

    // A window: a test that opens one, or the program itself run as a test
    const char *window = KC_CheckTestsCall(sources, "InitWindow");
    bool program = false, hidden = false;
    for (int i = 0; i < sources->count; i++) {
        if (tests == 0 && KC_CheckCall(sources->files[i].text, "InitWindow") != NULL) program = true;
        if (sources->files[i].test && strstr(sources->files[i].text, "FLAG_WINDOW_HIDDEN") != NULL) hidden = true;
    }
    bool headless = KC_CheckHas(script, "headless|xvfb-run|kwin_wayland --virtual|PLATFORM_MEMORY") || hidden;
    if (window == NULL && !program)
        KC_CheckAdd(check, group, EKC_Check_Ok, "No window", "None of them opens one");
    else if (headless)
        KC_CheckAdd(check, group, EKC_Check_Ok, "No window", "%s", hidden ? "Hidden" : "They run headless, not on the desktop");
    else if (window != NULL)
        KC_CheckAdd(check, group, EKC_Check_Missing, "No window", "%s opens one on the desktop and takes the focus: run it in gamescope --backend headless, or xvfb-run", window);
    else
        KC_CheckAdd(check, group, EKC_Check_Look, "No window", "The program itself is the test and can open its window: run it headless, or test its modules apart");

    const char *opens = KC_CheckFirst(script, programs, sizeof(programs) / sizeof(programs[0]));
    if (opens == NULL) opens = KC_CheckTestsCall(sources, "OpenURL");
    KC_CheckAdd(check, group, opens != NULL ? EKC_Check_Missing : EKC_Check_Ok, "No other programs", opens != NULL ? "%s: the tests open another program's window" : "No browser, terminal nor dialog%s", opens != NULL ? opens : "");

    const char *sound = KC_CheckTestsCall(sources, "InitAudioDevice");
    KC_CheckAdd(check, group, sound != NULL ? EKC_Check_Missing : EKC_Check_Ok, "No sound", sound != NULL ? "%s opens the audio device" : "The audio device is not opened%s", sound != NULL ? sound : "");

    const char *waits = KC_CheckTestsCall(sources, "WaitTime");
    if (waits == NULL) waits = KC_CheckTestsCall(sources, "sleep");
    if (waits == NULL && script != NULL && KC_CheckShellSleeps(script)) waits = "The script";
    KC_CheckAdd(check, group, waits != NULL ? EKC_Check_Look : EKC_Check_Ok, "No fixed waits", waits != NULL ? "%s sleeps whole seconds: wait on a condition, with a limit" : "Nothing sleeps whole seconds%s", waits != NULL ? waits : "");
    if (window != NULL && script != NULL && !KC_CheckHas(script, "--wrap=GetTime"))
        KC_CheckAdd(check, group, EKC_Check_Look, "Their own clock", "Frames wait for the real one: wrap GetTime and SetTargetFPS, as ImKairos's tests (--wrap=GetTime)");

    const char *framework = KC_CheckFirst(script, frameworks, sizeof(frameworks) / sizeof(frameworks[0]));
    KC_CheckAdd(check, group, framework != NULL ? EKC_Check_Look : EKC_Check_Ok, "Simple", framework != NULL ? "%s: a C program that returns 1 when it fails is enough" : "No test framework%s", framework != NULL ? framework : "");
    if (script != NULL) {
        bool fails = KC_CheckHas(script, "set -e|exit 1|exec |exit $");
        KC_CheckAdd(check, group, fails ? EKC_Check_Ok : EKC_Check_Look, "Says when it fails", fails ? "The script ends with an error" : "The script goes on after a test that fails: set -eu");
    }
    free(script);
}
// < TESTS

void KC_CheckRun(const char *project, KC_Check *check)
{
    memset(check, 0, sizeof(*check));
    KC_CheckAgents(project, check);
    KC_CheckSources *sources = calloc(1, sizeof(*sources));
    if (sources == NULL) return;
    sources->project = project;
    static const char *const folders[] = { "", "src", "tst", "tests", "test" };
    for (size_t i = 0; i < sizeof(folders) / sizeof(folders[0]); i++) KC_CheckScan(sources, folders[i], 0);
    qsort(sources->files, (size_t)sources->count, sizeof(sources->files[0]), KC_CheckFileCompare);
    if (sources->count == 0) {
        KC_CheckAdd(check, EKC_CheckGroup_Structure, EKC_Check_None, "Not a C project", "No .c nor .h in src/, the tests or the root: these checks are not for it");
        KC_CheckAdd(check, EKC_CheckGroup_Tests, EKC_Check_None, "Not a C project", "These checks are not for it");
    } else {
        KC_CheckStructure(sources, check);
        KC_CheckTests(sources, check);
        if (sources->cut) KC_CheckAdd(check, EKC_CheckGroup_Structure, EKC_Check_Look, "Too many sources", "Only the first %d were read", KC_CHECK_FILES);
    }
    for (int i = 0; i < sources->count; i++) { free(sources->files[i].path); free(sources->files[i].text); }
    free(sources);
}

int KC_CheckCount(const KC_Check *check, EKC_CheckGroup group, EKC_Check state)
{
    int count = 0;
    for (int i = 0; i < check->count; i++) count += check->items[i].group == group && check->items[i].state == state;
    return count;
}

void KC_CheckFindings(const KC_Check *check, EKC_CheckGroup group, char *out, size_t size)
{
    size_t at = 0;
    if (size > 0) out[0] = '\0';
    for (int i = 0; i < check->count; i++) {
        const KC_CheckItem *item = &check->items[i];
        if (item->group != group || (item->state != EKC_Check_Look && item->state != EKC_Check_Missing)) continue;
        int written = snprintf(NULL, 0, "- %s: %s\n", item->title, item->detail);
        if (at + (size_t)written >= size) break;        // Whole lines only
        at += (size_t)snprintf(out + at, size - at, "- %s: %s\n", item->title, item->detail);
    }
}
#endif
// < MODULE: CHECK
