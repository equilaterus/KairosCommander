#pragma once
// > MODULE: BACKLOG
// The tasks the user keeps for later, per project, in backlog.ini of the
// configuration (never in the project): they stay when no plan is left. One
// becomes a ship's when the user launches it, or by itself, when the plan
// has room and a ship of that project is free (KC_BacklogFreeShip): its
// Claude Code gets it as an instruction.
//
//   [project]
//   repo = /path/to/project
//   auto = 1
//   task = Fix the menu\nand its keys
#include "_session.h"

#define KC_BACKLOG_PROJECTS 32
#define KC_BACKLOG_TASKS    64
#define KC_BACKLOG_TEXT     2048        // Of a task, as New ship's prompt
#define KC_BACKLOG_ROOM     90          // Used of a limit below which the plan has room, percent

typedef struct {
    char            repo[KC_PATH_MAX];
    bool            manual;             // Its tasks wait for the user: none goes by itself
    int             count;
    char            *tasks[KC_BACKLOG_TASKS];   // On the heap, the next first
} KC_BacklogProject;

typedef struct {
    KC_BacklogProject   projects[KC_BACKLOG_PROJECTS];
    int                 count;
} KC_Backlog;

// > INDEX
void    KC_BacklogLoad(KC_Backlog *backlog);    // An empty one without the file
bool    KC_BacklogSave(const KC_Backlog *backlog);
void    KC_BacklogFree(KC_Backlog *backlog);
// The project's list; made when `create`, NULL when not there or full
KC_BacklogProject *KC_BacklogProjectOf(KC_Backlog *backlog, const char *repo, bool create);
bool    KC_BacklogAdd(KC_Backlog *backlog, const char *repo, const char *text);     // At the end; false when empty or full
// The index-th task out of the list into `out`; false when there is none
bool    KC_BacklogTake(KC_Backlog *backlog, const char *repo, int index, char *out, size_t size);
bool    KC_BacklogMoveUp(KC_Backlog *backlog, const char *repo, int index);
// The ship that told the plan's limits last, NULL when none has
const KC_Session *KC_BacklogPlan(const KC_Session *list, int count);
// Both limits below KC_BACKLOG_ROOM, or started again; without limits told
// (no plan, the API's prices), there is room
bool    KC_BacklogPlanRoom(const KC_Session *plan, long now);
// A ship of `repo` that can take another task: in orbit, not a commander, its
// turn ended with the tasks it reported all done, nothing uncommitted and nothing on its way
// to its Claude Code. -1 when there is none
int     KC_BacklogFreeShip(const KC_Session *list, int count, const char *repo);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

KC_BacklogProject *KC_BacklogProjectOf(KC_Backlog *backlog, const char *repo, bool create)
{
    if (repo == NULL || repo[0] == '\0') return NULL;
    for (int i = 0; i < backlog->count; i++)
        if (strcmp(backlog->projects[i].repo, repo) == 0) return &backlog->projects[i];
    if (!create || backlog->count == KC_BACKLOG_PROJECTS) return NULL;
    KC_BacklogProject *project = &backlog->projects[backlog->count++];
    memset(project, 0, sizeof(*project));
    snprintf(project->repo, sizeof(project->repo), "%s", repo);
    return project;
}

bool KC_BacklogAdd(KC_Backlog *backlog, const char *repo, const char *text)
{
    // Not only spaces
    const char *p = text;
    while (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') p++;
    if (*p == '\0') return false;
    KC_BacklogProject *project = KC_BacklogProjectOf(backlog, repo, true);
    if (project == NULL || project->count == KC_BACKLOG_TASKS) return false;
    size_t length = strlen(text);
    if (length >= KC_BACKLOG_TEXT) length = KC_BACKLOG_TEXT - 1;
    char *task = malloc(length + 1);
    if (task == NULL) return false;
    memcpy(task, text, length);
    task[length] = '\0';
    project->tasks[project->count++] = task;
    return true;
}

bool KC_BacklogTake(KC_Backlog *backlog, const char *repo, int index, char *out, size_t size)
{
    KC_BacklogProject *project = KC_BacklogProjectOf(backlog, repo, false);
    if (project == NULL || index < 0 || index >= project->count) return false;
    if (out != NULL) snprintf(out, size, "%s", project->tasks[index]);
    free(project->tasks[index]);
    memmove(&project->tasks[index], &project->tasks[index + 1], (size_t)(project->count - index - 1) * sizeof(char *));
    project->count--;
    return true;
}

bool KC_BacklogMoveUp(KC_Backlog *backlog, const char *repo, int index)
{
    KC_BacklogProject *project = KC_BacklogProjectOf(backlog, repo, false);
    if (project == NULL || index < 1 || index >= project->count) return false;
    char *task = project->tasks[index];
    project->tasks[index]       = project->tasks[index - 1];
    project->tasks[index - 1]   = task;
    return true;
}

void KC_BacklogFree(KC_Backlog *backlog)
{
    for (int i = 0; i < backlog->count; i++)
        for (int t = 0; t < backlog->projects[i].count; t++) free(backlog->projects[i].tasks[t]);
    memset(backlog, 0, sizeof(*backlog));
}

// > STORAGE
typedef struct {
    KC_Backlog          *backlog;
    KC_BacklogProject   *project;       // Of the last repo read
} KC_BacklogReading;

static void KC_BacklogEntry(const char *section, const char *key, const char *value, void *user)
{
    KC_BacklogReading *reading = user;
    if (strcmp(section, "project") != 0) return;
    if (strcmp(key, "repo") == 0) {
        reading->project = KC_BacklogProjectOf(reading->backlog, value, true);
    } else if (reading->project == NULL) {
        return;
    } else if (strcmp(key, "auto") == 0) {
        reading->project->manual = atoi(value) == 0;
    } else if (strcmp(key, "task") == 0) {
        char text[KC_BACKLOG_TEXT];
        KC_IniUnescape(value, text, sizeof(text));
        KC_BacklogAdd(reading->backlog, reading->project->repo, text);
    }
}

void KC_BacklogLoad(KC_Backlog *backlog)
{
    char path[KC_PATH_MAX];
    memset(backlog, 0, sizeof(*backlog));
    KC_BacklogReading reading = { backlog, NULL };
    if (KC_ConfigPath("backlog.ini", path, sizeof(path))) KC_IniRead(path, KC_BacklogEntry, &reading);
}

bool KC_BacklogSave(const KC_Backlog *backlog)
{
    char path[KC_PATH_MAX];
    if (!KC_ConfigPath("backlog.ini", path, sizeof(path))) return false;
    KC_Text out = { 0 };
    KC_TextAdd(&out, "# Kairos Commander: the tasks kept for later, per project\n");
    for (int i = 0; i < backlog->count; i++) {
        const KC_BacklogProject *project = &backlog->projects[i];
        if (project->count == 0 && !project->manual) continue;
        KC_TextAdd(&out, "\n[project]\nrepo = %s\nauto = %d\n", project->repo, !project->manual);
        for (int t = 0; t < project->count; t++) {
            char *text = KC_IniEscapeDup(project->tasks[t]);
            if (text != NULL) KC_TextAdd(&out, "task = %s\n", text);
            free(text);
        }
    }
    bool ok = out.text != NULL && KC_WriteFileAtomic(path, out.text);
    free(out.text);
    return ok;
}
// < STORAGE

// > DISPATCH
const KC_Session *KC_BacklogPlan(const KC_Session *list, int count)
{
    const KC_Session *best = NULL;
    for (int i = 0; i < count; i++)
        if ((list[i].limit_hours.known || list[i].limit_week.known) && (best == NULL || list[i].limits_at > best->limits_at)) best = &list[i];
    return best;
}

static bool KC_BacklogLimitRoom(const KC_Limit *limit, long now)
{
    if (!limit->known) return true;
    if (limit->resets > 0 && now >= limit->resets) return true;
    return limit->used < KC_BACKLOG_ROOM;
}

bool KC_BacklogPlanRoom(const KC_Session *plan, long now)
{
    return plan == NULL || (KC_BacklogLimitRoom(&plan->limit_hours, now) && KC_BacklogLimitRoom(&plan->limit_week, now));
}

int KC_BacklogFreeShip(const KC_Session *list, int count, const char *repo)
{
    for (int i = 0; i < count; i++) {
        const KC_Session *session = &list[i];
        if (session->commander || session->hangar || strcmp(session->repo, repo) != 0) continue;
        if (session->state != EKC_Ship_Waiting || session->outbox_state != EKC_Outbox_Empty) continue;
        if (!session->git_ok || session->files > 0) continue;
        int done, total;
        KC_SessionProgress(session, &done, &total);
        if (total == 0 || done < total) continue;     // Its own task first; a question is not the end of it
        return i;
    }
    return -1;
}
// < DISPATCH

#endif // IMPLEMENT_ALL
// < MODULE: BACKLOG
