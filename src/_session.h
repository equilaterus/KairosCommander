#pragma once
// > MODULE: SESSION
// An agent session: Claude Code working on a project, in its own git
// worktree when the project is a repository. Each one is a ship in the
// Orbital view; this module only keeps its real state, nothing here draws.
//
// What a session knows comes from real events:
//
//   Claude Code's hooks       Kairos Commander starts `claude` with --settings
//                             adding hooks that write each event (the JSON on
//                             their stdin) to a file of its own in the
//                             session's events directory. KC_SessionPoll reads
//                             them in order, applies them and deletes them:
//                             prompts, tools, permission requests, the end of
//                             a turn with Claude's last message.
//   its task list             tasks.md, which every ship but a commander is
//                             told to keep (KC_SESSION_REPORT); a hook
//                             (report.sh) stops its tools until it has written
//                             it for the instruction it is on. Claude Code's
//                             own list (TodoWrite, TaskCreate, TaskUpdate),
//                             which not every version has, counts without it.
//   its status line           the context window, its cost and the account's limits.
//   its transcript            the tokens of every answer, read as it grows.
//   git                       `git status` and `git diff --numstat` in the
//                             worktree, run as child processes that are read
//                             without blocking.
//
//   $XDG_CONFIG_HOME/kairos-commander/
//       sessions.ini                    the sessions and what they knew
//       sessions/<id>/events/           events not read yet
//       sessions/<id>/tasks.md          its task list, written by its Claude Code
//       sessions/<id>/report.sh         the hook that makes it write it
//       sessions/<id>/integrate         what it does with its finished work, told by that hook
//       sessions/<id>/fleet.md          a commander's: every ship, as the IDE knows it
//       sessions/<id>/previous.md       and the end of the conversation of the one it relieved
//       sessions/<id>/orders/           a commander's orders not carried out yet
//       worktrees/<name>-<id8>/         the worktrees (branch kc/<name>-<id8>)
//
// Nothing is ever deleted from a worktree; dismissing a session keeps it.
#include <dirent.h>
#include <limits.h>
#include <strings.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include "_project.h"
#include "_check.h"

#define KC_MAX_ORBIT        24          // Ships out of the hangar
#define KC_MAX_SESSIONS     200         // Kept in all: those in the hangar do not count against the orbit's
#define KC_MAX_TASKS        64          // With their subtasks
#define KC_MAX_MESSAGES     8
#define KC_MAX_CHANGED      12
#define KC_SESSION_GIT_S    3.0         // Seconds between git checks of a session
#define KC_SESSION_POLL_S   0.25        // Seconds between reads of the events
#define KC_SESSION_ASLEEP   20          // Times less often, both, in the hangar without Claude Code
#define KC_USAGE_CHUNK      262144      // Of a transcript, read at a time
#define KC_CACHE_S          3600        // Claude Code's context is cached this long: later all of it is paid again
#define KC_USAGE_ID         64
#define KC_USAGE_NAME       160         // Of a subagent's transcript
#define KC_USAGE_LINE       67108864    // A longer line of it is not read
#define KC_TITLE_NAME       32          // A ship named by its title: at most this long
#define KC_OUTBOX_MAX       4096        // An instruction waiting to reach Claude Code
// Added to Claude Code's system prompt in a ship: how its images reach the user
#define KC_SESSION_SYSTEM   "You run inside Kairos Commander, an IDE that shows this session in a cockpit. " \
    "When you make or refer to an image (a screenshot, a diagram, a render), write its file path " \
    "(absolute, or relative to the working directory), for example as a markdown link: the cockpit " \
    "lists it and opens it in a window. To show how something looks, save a screenshot and give its path."
// In every ship but a commander: how the project is built is in its repository
#define KC_SESSION_RULES    "Before you change, build, run or test anything in this project, it is required that you read the " \
    "AGENTS.md at the root of your working directory (CLAUDE.md if there is none) and follow it: how to build and run " \
    "the project is there. Read it with the Read tool unless its whole text is already in your context, and again " \
    "after a merge that changes it. Do not work out another way to build before you try the one it gives."
// And in every ship but a commander: the report the user follows it by
#define KC_SESSION_REPORT   "The user follows your progress in that cockpit by the task list you keep in the file " \
    "{SESSION}/tasks.md, with the Write and Edit tools. It is required: at each new instruction, before you work " \
    "on it, rewrite the file for that instruction, and edit it the moment a task starts, ends or fails, never all " \
    "at the end. A line per task, in order, a few words in the user's language: `[ ] pending`, `[>] in progress`, " \
    "`[x] done`, `[!] failed: why`. Its first line is `# ` and a title, short and plain, in the user's language: at " \
    "most 5 words (about 30 characters), the thing it is about, so that someone who did not hear the instruction " \
    "knows it at a glance, as a headline does (\"Shorter task titles\", \"Terminal menu fixed\"). The user dictates: say " \
    "what was meant, not what the words sound like. No filler, no status, branch nor second clause in it. When your " \
    "turn ends, what was done, as short (\"Task titles shortened\"). The ship is named by it. Subtasks, only when they help, go under their task indented four spaces, with " \
    "the same marks. A small request is one task. When your turn ends it must say how things really are. " \
    "Do not talk about this file to the user."
// What its Integrate says, told with each instruction and when the user changes
// it. One line, without quotes nor backslashes: the hook puts it in JSON as it is
#define KC_INTEGRATE_ON     "Kairos Commander: Integrate is ON for this ship. When what the user asked for is finished " \
    "and its tests pass, integrate it without asking: commit on your branch, merge the development branch into it " \
    "(the one the project's rules name; else dev or develop, if there is one; else the repository's main branch), " \
    "solve the conflicts, test again, push to that development branch without forcing, and bring the project's main " \
    "checkout up to date with git pull --ff-only if nothing is in the way. Without a remote, git merge --ff-only your " \
    "branch in that checkout, if it is on the development branch. The project's rules come first, and before them what " \
    "the user says in this conversation. Do not integrate what is not finished."
#define KC_INTEGRATE_OFF    "Kairos Commander: Integrate is OFF for this ship. The user wants its work kept apart: commit on " \
    "your own branch and stop there. Do not merge it into any other branch nor push it to one, even if the project's " \
    "rules or an earlier message say so, until the user asks for it or turns Integrate on. When you finish, say that " \
    "it is not integrated."
// What the Orbit's buttons ask a commander
#define KC_COMMANDER_PROMPT "Fleet report"
#define KC_COMMANDER_CLEAN  "Clean up the fleet: hide the ships that are done"
// And in a commander: the protocol of this file, its directory for {SESSION}.
// The other, when the file is missing: enough to give orders
#define KC_COMMANDER_FILE   "assets/commander.md"
#define KC_COMMANDER_MAX    24576       // Of the file
#define KC_COMMANDER_SYSTEM "You are a COMMANDER: you watch over the other ships for the user, in short summaries. " \
    "They are in {SESSION}/fleet.md; you order with files {SESSION}/orders/<any name>.txt, a line each: " \
    "`hangar <id>`, `launch <id>` or `tell <id> <instruction>`."
#define KC_CLAUDE_ARGS_MAX  65536       // Room for the arguments of Claude Code
#define KC_FLEET_S          1.0         // Between writes of a commander's fleet.md, when it changed
#define KC_OUTBOX_ENTER_S   0.3         // From the text typed to its Enter
#define KC_OUTBOX_CONFIRM_S 8.0         // Claude Code idle and no UserPromptSubmit: Enter again, then failed
#define KC_CLAUDE_READY_S   15.0        // Running this long without SessionStart: taken as ready

// To a ship whose turn a restart of the IDE cut (KC_AppInterrupted)
#define KC_SESSION_GO_ON    "Kairos Commander restarted and cut what you were doing. Check what was left half done and go on."

// > TYPES
// A child process whose output (stdout and stderr) is read without blocking
typedef struct {
    pid_t           pid;            // -1 when none
    int             fd;
    char            *out;
    size_t          length, capacity;
    bool            running;
    int             exit_status;
} KC_Proc;

typedef enum {
    EKC_Task_Pending,
    EKC_Task_Active,
    EKC_Task_Done,
    EKC_Task_Failed,
} EKC_Task;

typedef struct {
    char            id[16];         // TaskCreate's number; empty for TodoWrite
    char            text[160];
    char            active[160];    // What Claude says while doing it
    EKC_Task        state;
    bool            sub;            // Of the last task before it that is not one
} KC_Task;

// A limit of the account's plan, as Claude Code's status line gives it
typedef struct {
    bool            known;
    float           used;           // 0..100
    long            resets;         // When it starts again, Unix time
} KC_Limit;

// What a session has used in all, its subagents too: the tokens from its
// transcript and theirs, the cost from its status line
typedef struct {
    long            offset;         // Of the transcript, read up to here
    char            last[KC_USAGE_ID];      // The last answer counted: each of its blocks is a line that repeats it
    long            fresh, cached, out;     // Tokens in, new or from the cache, and out
    double          cost_before, cost;      // Dollars: of its runs before, if the count began again, and of this one
    long            answered;       // When its last answer came (not a subagent's), Unix time; 0 not known
} KC_Usage;

typedef struct {
    char            name[KC_USAGE_NAME];    // Under the session's subagents/
    long            offset;
    char            last[KC_USAGE_ID];
} KC_UsageAgentFile;

typedef enum {
    EKC_Ship_Dormant,       // Claude Code is not running: it resumes when selected
    EKC_Ship_Launching,     // The worktree is being made, or Claude Code starting
    EKC_Ship_Ready,         // Claude Code started and waits for a first instruction
    EKC_Ship_Working,
    EKC_Ship_Permission,    // A tool waits for the user's authorization
    EKC_Ship_Waiting,       // A turn ended: waits for the user
    EKC_Ship_Failed,        // The worktree could not be made
    EKC_Ship_Count
} EKC_Ship;

typedef struct {
    bool            from_user;
    char            *text;          // Whole, on the heap (KC_SessionFree)
} KC_Message;

// An instruction on its way to Claude Code: typed into its prompt only when
// it has started (SessionStart) and shows no dialog, Enter a moment later,
// and kept until its UserPromptSubmit arrives. Nothing typed is lost.
typedef enum {
    EKC_Outbox_Empty,
    EKC_Outbox_Queued,      // Waits for Claude Code to be ready
    EKC_Outbox_Typed,       // In its prompt; Enter comes next
    EKC_Outbox_Sent,        // Enter pressed; waits for UserPromptSubmit
    EKC_Outbox_Failed,      // No UserPromptSubmit after two Enters
} EKC_Outbox;

typedef enum {
    EKC_OutboxStep_None,
    EKC_OutboxStep_Type,    // Its text into Claude Code's prompt, as a paste
    EKC_OutboxStep_Enter,
} EKC_OutboxStep;

typedef struct {
    char            id[40];                 // Claude Code's session id (a UUID)
    char            name[48];
    char            repo[KC_PATH_MAX];      // The project
    char            dir[KC_PATH_MAX];       // Where it works: its worktree, or the project
    char            branch[96];
    char            prompt[2048];           // The first instruction (lines)
    bool            worktree;
    bool            started;                // Claude Code ran once: it resumes, not starts
    int             hull;                   // Ship design
    bool            hangar;                 // Put away: not in the orbit, listed in the hangar
    long            hangar_at;              // When it got there, Unix time; 0 not known (before it was kept)
    bool            integrate;              // Its finished work goes to the development branch (KC_INTEGRATE_ON)
    bool            commander;              // Watches over the others: reads fleet.md, gives orders
    uint64_t        fleet_hash;             // Of its fleet.md as written
    double          next_fleet;
    char            orders_done[600];       // What became of its last orders, a line each
    EKC_Ship        state;
    char            activity[160];          // What it is doing now
    char            permission[200];        // The pending authorization, or question
    bool            question;               // It is a question of Claude Code (AskUserQuestion): answered in its screen
    char            error[200];
    KC_Task         tasks[KC_MAX_TASKS];
    int             task_count;
    long            tasks_mtime;            // Of its tasks.md as read, 0 without one
    char            summary[160];           // Its title (`# ` in tasks.md): what it is on, or did; "" without one
    KC_Message      messages[KC_MAX_MESSAGES];  // Oldest first
    int             message_count;
    int             events;                 // Events read since it opened
    bool            claude_ready;           // Its Claude Code reported SessionStart
    double          claude_since;           // When its Claude Code was started (the application's clock)
    // Its context window, from Claude Code's status line (status.json)
    bool            ctx_known;              // Claude Code said how full it is
    float           ctx_percent;            // 0..100
    long            ctx_tokens, ctx_size;
    char            model[48];
    KC_Usage        usage;
    KC_UsageAgentFile *agents;              // Its subagents' transcripts, on the heap (KC_SessionFree)
    int             agent_count, agent_room;
    long            status_mtime;           // Milliseconds
    KC_Limit        limit_hours, limit_week;        // The plan's five hours and its week
    long            limits_at;              // When they were told, milliseconds
    long            limit_stop;             // When its turn ended at the plan's limit (StopFailure rate_limit), Unix time; 0 not
    char            outbox[KC_OUTBOX_MAX];
    EKC_Outbox      outbox_state;
    int             outbox_enters;
    double          outbox_time;
    double          last_event;
    // git, in the worktree
    bool            git_ok;
    int             files, untracked, added, deleted;     // Files in `git status`, lines in the diff
    int             own;                    // Its commits not in the development branch (nor its upstream); -1 not known
    bool            parked;                 // Sent to the hangar once done: not again until it works again
    bool            unread;                 // Its turn ended with an answer the user has not looked at yet
    int             changed_count;
    char            changed[KC_MAX_CHANGED][128];   // "M src/a.c", as git status
    KC_Proc         git;
    double          next_git, next_poll;
    KC_Proc         setup;                  // git worktree add
    // The application's
    int             term;                   // Slot of its Claude Code terminal, -1 if none
    bool            dirty;                  // To be saved
} KC_Session;

// > INDEX
// JSON, enough to read Claude Code's hook events: `value` points at a value
const char *KC_JsonSkip(const char *value);
const char *KC_JsonGet(const char *object, const char *key);
const char *KC_JsonFirst(const char *array);
const char *KC_JsonNext(const char *item);
bool    KC_JsonString(const char *value, char *out, size_t cap);
bool    KC_JsonField(const char *object, const char *key, char *out, size_t cap);

bool    KC_ProcStart(KC_Proc *proc, const char *cwd, char *const argv[]);
bool    KC_ProcPoll(KC_Proc *proc);         // True once, when it ended
void    KC_ProcFree(KC_Proc *proc);

// A new session on `repo`: its worktree is made in the background
// (KC_SessionPoll); `prompt` may be empty
bool    KC_SessionNew(KC_Session *session, const char *repo, const char *name, const char *prompt);
// A commander in the place of another, in its same directory: it starts with
// `prompt` and an empty context, the end of the old conversation in previous.md
bool    KC_SessionRelieve(KC_Session *session, const KC_Session *old, const char *name, const char *prompt);
// It is doing nothing and its context has grown to `tokens`, or to `cold` when
// its last answer is older than KC_CACHE_S: time for another. 0 is never;
// without `tokens`, neither
bool    KC_SessionWorn(const KC_Session *session, long tokens, long cold, long now);
void    KC_SessionPoll(KC_Session *session, double now);
void    KC_SessionApplyEvent(KC_Session *session, const char *json);
bool    KC_SessionEventsDir(const KC_Session *session, char *out, size_t size);
// A tasks.md: `[x] a task` a line, its subtasks indented; other lines do not count
void    KC_SessionApplyTasks(KC_Session *session, const char *text);
// Claude Code's status line JSON (its context window, the plan's limits), as it gives it
void    KC_SessionApplyStatus(KC_Session *session, const char *json);
// The next piece of its transcript and its subagents' (KC_USAGE_CHUNK, or a whole line if longer)
// into its usage; false when there was nothing new
bool    KC_SessionReadUsage(KC_Session *session);
double  KC_SessionCost(const KC_Session *session);      // Dollars, as Claude Code estimates it at the API's prices
// Claude Code keeps its conversation: there is something to resume
bool    KC_SessionHasConversation(const KC_Session *session);
// The claude executable: KC_CLAUDE, the PATH, its installer's directories, or the
// one inside the newest VS Code / VSCodium extension; "claude" when there is none
const char *KC_ClaudePath(char *out, size_t size);
// Its work is on a branch of its own, which Integrate is about: not a
// commander's, nor without a worktree
bool    KC_SessionCanIntegrate(const KC_Session *session);
// Done: a ship (not a commander) in a worktree, not working, with a conversation,
// its tasks done, no instruction on its way, nothing uncommitted and its commits
// in the development branch. As git last told it
bool    KC_SessionDone(const KC_Session *session);
// It works again: a turn, an instruction, changes or commits of its own
bool    KC_SessionWorksAgain(const KC_Session *session);
// What its Integrate says, where its hook reads it: a Claude Code already running knows too
bool    KC_SessionTellIntegrate(const KC_Session *session);
// The argv to start Claude Code for it (resuming its conversation), in `store`
int     KC_SessionClaudeArgs(const KC_Session *session, char *store, size_t size, char *argv[], int max);
void    KC_SessionProgress(const KC_Session *session, int *done, int *total);   // Subtasks do not count
int     KC_SessionPercent(const KC_Session *session);       // Of its tasks, with what their subtasks add; -1 without any
float   KC_TaskPart(const KC_Session *session, int task);   // 0..1 done, by its subtasks while it is in progress
int     KC_TaskSubs(const KC_Session *session, int task, int *done);
const char *KC_TaskStateName(EKC_Task state);
const char *KC_SessionCurrentTask(const KC_Session *session);
// Something of the user's: an authorization, an answer not looked at yet, or
// a turn that ended with its work unfinished (tasks to do; a ship in a
// worktree not done). Not one with nothing to do or say: one that started
// and was told nothing, a commander or a done ship whose answer was read
bool    KC_SessionWaitsForUser(const KC_Session *session);
const char *KC_ShipStateName(EKC_Ship state);
void    KC_SessionFree(KC_Session *session);
void    KC_SessionAutoName(const char *prompt, const char *repo, char *out, size_t size);
// Whether its name is the one it got by itself, from its task, its first
// instruction or its project (numbered or not): not one the user gave it
bool    KC_SessionAutoNamed(const KC_Session *session);
// A ship's name from the title of its tasks.md: what comes before a " (" or
// ";", in whole words of up to KC_TITLE_NAME bytes, without a dangling ",:-"
void    KC_SessionNameFromTitle(const char *title, char *out, size_t size);
// What it was asked, in a line of up to `size`: its first instruction's first
// line, else the user's first message's; "" without either
void    KC_SessionAsked(const KC_Session *session, char *out, size_t size);
// What it did, in a line of up to `size`: the title of its tasks.md, else what it was asked
void    KC_SessionTitle(const KC_Session *session, char *out, size_t size);
// The ships that finished their work (parked once done, or done now) on
// `repo` (any if ""), the last to finish first: those in the orbit, then the
// hangar's by arrival. Their indexes in `out`, up to `max`; how many
int     KC_SessionsBuilt(const KC_Session *list, int count, const char *repo, int out[], int max);
// The images its messages name (paths, markdown links; relative to its
// directory), that exist: the newest first, each once; how many
int     KC_SessionImages(const KC_Session *session, char out[][KC_PATH_MAX], int max);
// The plan's limits as last told, by any of them; NULL if none told them
const KC_Session *KC_SessionPlan(const KC_Session *list, int count);
// When the limit that stopped it starts again, as `plan` tells it: the week's
// if that is used up, else the five hours'; 0 if no reset after its stop is known
long    KC_SessionLimitWake(const KC_Session *session, const KC_Session *plan);
bool    KC_SessionOutboxPut(KC_Session *session, const char *text);   // False while another is on its way
void    KC_SessionOutboxClear(KC_Session *session);
EKC_OutboxStep KC_SessionOutboxStep(KC_Session *session, bool running, double now);

// A commander's: the whole fleet to its fleet.md, when it changed; its oldest
// order file, read and deleted (false if there is none); a line for fleet.md
// about one. The ship an order names, by id (its start) or name: -1 if none
// or more than one.
bool    KC_SessionWriteFleet(KC_Session *commander, const KC_Session *list, int count);
bool    KC_SessionNextOrder(const KC_Session *commander, char *out, size_t size);
void    KC_SessionOrderDone(KC_Session *commander, const char *format, ...);
int     KC_SessionFind(const KC_Session *list, int count, const char *target);
// The user called it commander: its name, or the first line of its prompt, is
// just that. It is the commander then, also one from before there were any
bool    KC_SessionCalledCommander(const KC_Session *session);

bool    KC_SessionsLoad(KC_Session *list, int *count);
bool    KC_SessionsSave(const KC_Session *list, int count);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

// > JSON
static const char *KC_JsonSpace(const char *p)
{
    while (p != NULL && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    return p;
}

static const char *KC_JsonSkipString(const char *p)
{
    for (p++; *p != '\0' && *p != '"'; p++)
        if (*p == '\\' && p[1] != '\0') p++;
    return *p == '"' ? p + 1 : p;
}

// Past one value, and the spaces after it
const char *KC_JsonSkip(const char *value)
{
    const char *p = KC_JsonSpace(value);
    if (p == NULL || *p == '\0') return p;
    if (*p == '"') return KC_JsonSpace(KC_JsonSkipString(p));
    if (*p == '{' || *p == '[') {
        int depth = 0;
        while (*p != '\0') {
            if (*p == '"') { p = KC_JsonSkipString(p); continue; }
            if (*p == '{' || *p == '[') depth++;
            if (*p == '}' || *p == ']') depth--;
            p++;
            if (depth == 0) break;
        }
        return KC_JsonSpace(p);
    }
    while (*p != '\0' && *p != ',' && *p != '}' && *p != ']') p++;     // Number, true, false, null
    return KC_JsonSpace(p);
}

// The value of `key` in the object, NULL if it has none
const char *KC_JsonGet(const char *object, const char *key)
{
    const char *p = KC_JsonSpace(object);
    if (p == NULL || *p != '{') return NULL;
    size_t length = strlen(key);
    p = KC_JsonSpace(p + 1);
    while (*p == '"') {
        const char *name = p + 1;
        const char *end = KC_JsonSkipString(p);
        bool match = (size_t)(end - 1 - name) == length && strncmp(name, key, length) == 0;
        p = KC_JsonSpace(end);
        if (*p != ':') return NULL;
        p = KC_JsonSpace(p + 1);
        if (match) return p;
        p = KC_JsonSkip(p);
        if (*p == ',') p = KC_JsonSpace(p + 1);
    }
    return NULL;
}

const char *KC_JsonFirst(const char *array)
{
    const char *p = KC_JsonSpace(array);
    if (p == NULL || *p != '[') return NULL;
    p = KC_JsonSpace(p + 1);
    return *p == ']' || *p == '\0' ? NULL : p;
}

const char *KC_JsonNext(const char *item)
{
    const char *p = KC_JsonSkip(item);
    if (p == NULL || *p != ',') return NULL;
    return KC_JsonSpace(p + 1);
}

static void KC_Utf8Put(char *out, size_t cap, size_t *at, unsigned codepoint)
{
    char bytes[4];
    int count;
    if (codepoint < 0x80)       { bytes[0] = (char)codepoint; count = 1; }
    else if (codepoint < 0x800) { bytes[0] = (char)(0xC0 | (codepoint >> 6)); bytes[1] = (char)(0x80 | (codepoint & 0x3F)); count = 2; }
    else if (codepoint < 0x10000) {
        bytes[0] = (char)(0xE0 | (codepoint >> 12)); bytes[1] = (char)(0x80 | ((codepoint >> 6) & 0x3F));
        bytes[2] = (char)(0x80 | (codepoint & 0x3F)); count = 3;
    } else {
        bytes[0] = (char)(0xF0 | (codepoint >> 18)); bytes[1] = (char)(0x80 | ((codepoint >> 12) & 0x3F));
        bytes[2] = (char)(0x80 | ((codepoint >> 6) & 0x3F)); bytes[3] = (char)(0x80 | (codepoint & 0x3F)); count = 4;
    }
    if (*at + (size_t)count >= cap) return;
    memcpy(out + *at, bytes, (size_t)count);
    *at += (size_t)count;
}

// A string value, unescaped and cut to `cap` (whole characters); false if
// it is not a string
bool KC_JsonString(const char *value, char *out, size_t cap)
{
    const char *p = KC_JsonSpace(value);
    if (cap == 0) return false;
    out[0] = '\0';
    if (p == NULL || *p != '"') return false;
    size_t at = 0;
    for (p++; *p != '\0' && *p != '"'; p++) {
        if (*p != '\\') {
            unsigned char c = (unsigned char)*p;
            size_t bytes = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
            if (at + bytes >= cap) {    // Whole characters only
                while (*p != '\0' && *p != '"') { if (*p == '\\' && p[1]) p++; p++; }
                break;
            }
            out[at++] = *p;
            continue;
        }
        p++;
        switch (*p) {
        case 'n': KC_Utf8Put(out, cap, &at, '\n'); break;
        case 't': KC_Utf8Put(out, cap, &at, '\t'); break;
        case 'r': break;
        case 'b': case 'f': break;
        case 'u': {
            unsigned codepoint = 0;
            if (sscanf(p + 1, "%4x", &codepoint) != 1) break;
            p += 4;
            if (codepoint >= 0xD800 && codepoint < 0xDC00 && p[1] == '\\' && p[2] == 'u') {
                unsigned low = 0;
                if (sscanf(p + 3, "%4x", &low) == 1 && low >= 0xDC00 && low < 0xE000) {
                    codepoint = 0x10000 + ((codepoint - 0xD800) << 10) + (low - 0xDC00);
                    p += 6;
                }
            }
            KC_Utf8Put(out, cap, &at, codepoint);
            break;
        }
        case '\0': p--; break;
        default: KC_Utf8Put(out, cap, &at, (unsigned char)*p); break;
        }
    }
    out[at] = '\0';
    return true;
}

// A number value (not null, not a string)
static bool KC_JsonNumber(const char *value, double *out)
{
    const char *p = KC_JsonSpace(value);
    if (p == NULL || !(*p == '-' || (*p >= '0' && *p <= '9'))) return false;
    *out = strtod(p, NULL);
    return true;
}

bool KC_JsonField(const char *object, const char *key, char *out, size_t cap)
{
    const char *value = KC_JsonGet(object, key);
    if (value == NULL) { if (cap) out[0] = '\0'; return false; }
    return KC_JsonString(value, out, cap);
}
// < JSON

// > PROCESSES
bool KC_ProcStart(KC_Proc *proc, const char *cwd, char *const argv[])
{
    int pipe_fds[2];
    memset(proc, 0, sizeof(*proc));
    proc->pid = -1;
    proc->fd  = -1;
    if (pipe(pipe_fds) != 0) return false;
    pid_t pid = fork();
    if (pid < 0) { close(pipe_fds[0]); close(pipe_fds[1]); return false; }
    if (pid == 0) {
        int null = open("/dev/null", O_RDONLY);
        if (null >= 0) dup2(null, 0);
        dup2(pipe_fds[1], 1);
        dup2(pipe_fds[1], 2);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        if (cwd != NULL && chdir(cwd) != 0) _exit(126);
        execvp(argv[0], argv);
        _exit(127);
    }
    close(pipe_fds[1]);
    fcntl(pipe_fds[0], F_SETFL, fcntl(pipe_fds[0], F_GETFL) | O_NONBLOCK);
    fcntl(pipe_fds[0], F_SETFD, FD_CLOEXEC);
    proc->pid           = pid;
    proc->fd            = pipe_fds[0];
    proc->running       = true;
    proc->exit_status   = -1;
    return true;
}

bool KC_ProcPoll(KC_Proc *proc)
{
    if (!proc->running) return false;
    char buffer[4096];
    for (;;) {
        ssize_t count = read(proc->fd, buffer, sizeof(buffer));
        if (count <= 0) break;
        if (proc->length + (size_t)count + 1 > proc->capacity) {
            size_t capacity = proc->capacity ? proc->capacity * 2 : 8192;
            while (capacity < proc->length + (size_t)count + 1) capacity *= 2;
            char *grown = realloc(proc->out, capacity);
            if (grown == NULL) break;
            proc->out       = grown;
            proc->capacity  = capacity;
        }
        memcpy(proc->out + proc->length, buffer, (size_t)count);
        proc->length += (size_t)count;
        proc->out[proc->length] = '\0';
    }
    int status;
    if (waitpid(proc->pid, &status, WNOHANG) != proc->pid) return false;
    // The rest of its output, now that it ended
    ssize_t count;
    while ((count = read(proc->fd, buffer, sizeof(buffer))) > 0) {
        char *grown = realloc(proc->out, proc->length + (size_t)count + 1);
        if (grown == NULL) break;
        proc->out = grown;
        memcpy(proc->out + proc->length, buffer, (size_t)count);
        proc->length += (size_t)count;
        proc->out[proc->length] = '\0';
    }
    close(proc->fd);
    proc->fd            = -1;
    proc->running       = false;
    proc->pid           = -1;
    proc->exit_status   = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    if (proc->out == NULL) { proc->out = calloc(1, 1); proc->capacity = 1; }
    return true;
}

void KC_ProcFree(KC_Proc *proc)
{
    if (proc->running && proc->pid > 0) {
        kill(proc->pid, SIGTERM);
        waitpid(proc->pid, NULL, 0);
    }
    // Open only while it runs: one never started is all zeros, and 0 is not its
    // own (after a restart, it can be the X connection)
    if (proc->running && proc->fd >= 0) close(proc->fd);
    free(proc->out);
    memset(proc, 0, sizeof(*proc));
    proc->pid = -1;
    proc->fd  = -1;
}
// < PROCESSES

// > SESSION
const char *KC_ShipStateName(EKC_Ship state)
{
    static const char *names[EKC_Ship_Count] = {
        "DORMANT", "LAUNCHING", "READY", "WORKING", "AUTHORIZE", "WAITING", "FAILED"
    };
    return state < EKC_Ship_Count ? names[state] : "?";
}

bool KC_SessionWaitsForUser(const KC_Session *session)
{
    if (session->state == EKC_Ship_Permission) return true;
    if (session->state != EKC_Ship_Waiting) return false;
    if (session->unread) return true;
    int done, total;
    KC_SessionProgress(session, &done, &total);
    return done < total || (KC_SessionCanIntegrate(session) && !KC_SessionDone(session));
}

void KC_SessionProgress(const KC_Session *session, int *done, int *total)
{
    *done = *total = 0;
    for (int i = 0; i < session->task_count; i++) {
        if (session->tasks[i].sub) continue;
        *total += 1;
        *done  += session->tasks[i].state == EKC_Task_Done;
    }
}

int KC_TaskSubs(const KC_Session *session, int task, int *done)
{
    int count = 0;
    *done = 0;
    for (int i = task + 1; i < session->task_count && session->tasks[i].sub; i++, count++)
        *done += session->tasks[i].state == EKC_Task_Done;
    return count;
}

float KC_TaskPart(const KC_Session *session, int task)
{
    int done, count = KC_TaskSubs(session, task, &done);
    if (session->tasks[task].state == EKC_Task_Done) return 1;
    return session->tasks[task].state == EKC_Task_Active && count > 0 ? (float)done / count : 0;
}

int KC_SessionPercent(const KC_Session *session)
{
    int done, total;
    float parts = 0;
    KC_SessionProgress(session, &done, &total);
    if (total == 0) return -1;
    if (done == total) return 100;
    for (int i = 0; i < session->task_count; i++)
        if (!session->tasks[i].sub) parts += KC_TaskPart(session, i);
    int percent = (int)(100 * parts / total + 0.01f);
    return percent > 99 ? 99 : percent;
}

const char *KC_TaskStateName(EKC_Task state)
{
    static const char *names[] = { "PENDING", "IN PROGRESS", "OK", "FAILED" };
    return names[state];
}

const char *KC_SessionCurrentTask(const KC_Session *session)
{
    for (int i = 0; i < session->task_count; i++)
        if (session->tasks[i].state == EKC_Task_Active && !session->tasks[i].sub)
            return session->tasks[i].active[0] ? session->tasks[i].active : session->tasks[i].text;
    for (int i = 0; i < session->task_count; i++)
        if (session->tasks[i].state == EKC_Task_Pending && !session->tasks[i].sub) return session->tasks[i].text;
    return session->prompt;
}

static void KC_SessionUuid(char *out, size_t size)
{
    unsigned char bytes[16] = { 0 };
    FILE *file = fopen("/dev/urandom", "rb");
    if (file == NULL || fread(bytes, 1, sizeof(bytes), file) != sizeof(bytes)) {
        uint64_t seed = (uint64_t)time(NULL) ^ ((uint64_t)getpid() << 32) ^ (uint64_t)clock();
        for (int i = 0; i < 16; i++) { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; bytes[i] = (unsigned char)(seed >> 56); }
    }
    if (file != NULL) fclose(file);
    bytes[6] = (unsigned char)((bytes[6] & 0x0F) | 0x40);      // Version 4
    bytes[8] = (unsigned char)((bytes[8] & 0x3F) | 0x80);
    snprintf(out, size, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5], bytes[6], bytes[7],
        bytes[8], bytes[9], bytes[10], bytes[11], bytes[12], bytes[13], bytes[14], bytes[15]);
}

// Letters, digits and '-' only: a name for the branch and the directory
// The plain letter of an accented one (UTF-8, two bytes), 0 for anything else
static char KC_PlainLetter(const char *p)
{
    static const char *from[] = { "á", "é", "í", "ó", "ú", "ü", "ñ", "Á", "É", "Í", "Ó", "Ú", "Ü", "Ñ" };
    for (int i = 0; i < 14; i++) if (strncmp(p, from[i], 2) == 0) return "aeiouunaeiouun"[i];
    return 0;
}

static void KC_SessionSlug(const char *name, char *out, size_t size)
{
    size_t at = 0;
    for (const char *p = name; *p != '\0' && at + 1 < size && at < 24; p++) {
        char c = (char)tolower((unsigned char)*p), plain = KC_PlainLetter(p);
        if (plain != 0) { c = plain; p++; }
        if (isalnum((unsigned char)c)) out[at++] = c;
        else if (at > 0 && out[at - 1] != '-') out[at++] = '-';
    }
    while (at > 0 && out[at - 1] == '-') at--;
    if (at == 0 && size > 4) { memcpy(out, "ship", 4); at = 4; }
    out[at] = '\0';
}

void KC_SessionAsked(const KC_Session *session, char *out, size_t size)
{
    const char *text = session->prompt;
    for (int i = 0; text[strspn(text, " \t\r\n")] == '\0' && i < session->message_count; i++)
        if (session->messages[i].from_user && session->messages[i].text != NULL) text = session->messages[i].text;
    text += strspn(text, " \t\r\n");
    size_t length = strcspn(text, "\r\n");
    if (size == 0) return;
    if (length < size) { memcpy(out, text, length); out[length] = '\0'; return; }
    // Cut at a whole character, with "..."
    size_t cut = size > 4 ? size - 4 : 0;
    while (cut > 0 && ((unsigned char)text[cut] & 0xC0) == 0x80) cut--;
    snprintf(out, size, "%.*s...", (int)cut, text);
}

void KC_SessionTitle(const KC_Session *session, char *out, size_t size)
{
    if (session->summary[0] == '\0') { KC_SessionAsked(session, out, size); return; }
    if (size == 0) return;
    size_t length = strlen(session->summary);
    if (length < size) { memcpy(out, session->summary, length + 1); return; }
    size_t cut = size > 4 ? size - 4 : 0;
    while (cut > 0 && ((unsigned char)session->summary[cut] & 0xC0) == 0x80) cut--;
    snprintf(out, size, "%.*s...", (int)cut, session->summary);
}

int KC_SessionsBuilt(const KC_Session *list, int count, const char *repo, int out[], int max)
{
    int found = 0;
    for (int i = 0; i < count; i++) {
        const KC_Session *ship = &list[i];
        if (ship->commander || !(ship->parked || KC_SessionDone(ship)) || (repo[0] != '\0' && strcmp(ship->repo, repo) != 0)) continue;
        // In order as it goes in: in the orbit first, then by arrival, the last first
        long at = ship->hangar ? ship->hangar_at : LONG_MAX;
        int place = found;
        while (place > 0) {
            const KC_Session *before = &list[out[place - 1]];
            long other = before->hangar ? before->hangar_at : LONG_MAX;
            if (other > at) break;     // Equal: the newer ship first
            place--;
        }
        if (place >= max) continue;
        if (found < max) found++;
        memmove(&out[place + 1], &out[place], (size_t)(found - 1 - place) * sizeof(out[0]));
        out[place] = i;
    }
    return found;
}

// A name for a ship without one: the first three words of its prompt that
// say something (Spanish or English), or the project's name
void KC_SessionAutoName(const char *prompt, const char *repo, char *out, size_t size)
{
    static const char *skip = " a al algo and ahi ahí an are as at aqui aquí be can con como cómo could de del el en es esa ese eso esta está "
        "este esto for from hay i if in is it la las le lo los me mi my necesito need of on or para please podrias podrías por porque "
        "favor puedes que qué quiero se si sí so su te that the there this to un una uno want we with y ya you your hola hello hi ";
    size_t at = 0;
    int words = 0;
    out[0] = '\0';
    for (const char *p = prompt; *p != '\0' && words < 3; ) {
        while (*p != '\0' && !isalnum((unsigned char)*p) && (unsigned char)*p < 0xC3) p++;
        const char *start = p;
        while (isalnum((unsigned char)*p) || (unsigned char)*p >= 0x80 || ((*p == '_' || *p == '-' || *p == '.') && isalnum((unsigned char)p[1]))) p++;
        size_t length = (size_t)(p - start);
        if (length == 0) { if (*p != '\0') p++; continue; }
        char word[40];
        if (length > sizeof(word) - 3 || length > 24) continue;
        snprintf(word, sizeof(word), " %.*s ", (int)length, start);
        for (char *c = word; *c != '\0'; c++) *c = (char)tolower((unsigned char)*c);
        if (strstr(skip, word) != NULL) continue;
        if (at + length + 2 > size || at + length > 32) break;
        at += (size_t)snprintf(out + at, size - at, "%s%.*s", at ? " " : "", (int)length, start);
        words++;
    }
    if (at == 0) snprintf(out, size, "%s", KC_Basename(repo));
    else out[0] = (char)toupper((unsigned char)out[0]);
}

bool KC_SessionAutoNamed(const KC_Session *session)
{
    if (session->commander) return false;
    const char *first = session->prompt;
    for (int i = 0; first[strspn(first, " \t\r\n")] == '\0' && i < session->message_count; i++)
        if (session->messages[i].from_user && session->messages[i].text != NULL) first = session->messages[i].text;
    char from[2][sizeof(session->name)];
    KC_SessionAutoName(first, session->repo, from[0], sizeof(from[0]) - 8);
    snprintf(from[1], sizeof(from[1]), "%s", KC_Basename(session->repo));
    for (int i = 0; i < 2; i++) {
        size_t length = strlen(from[i]);
        if (length == 0 || strncmp(session->name, from[i], length) != 0) continue;
        const char *rest = session->name + length;
        if (*rest == '\0') return true;
        if (*rest++ != ' ' || *rest == '\0') continue;
        while (isdigit((unsigned char)*rest)) rest++;
        if (*rest == '\0') return true;
    }
    return false;
}

void KC_SessionNameFromTitle(const char *title, char *out, size_t size)
{
    if (size == 0) return;
    title += strspn(title, " \t");
    size_t length = strcspn(title, ";\r\n");
    const char *aside = strstr(title, " (");
    if (aside != NULL && (size_t)(aside - title) < length) length = (size_t)(aside - title);
    size_t most = size - 1 < KC_TITLE_NAME ? size - 1 : KC_TITLE_NAME;
    if (length > most) {
        // Whole words: up to the last space that fits, else whole characters
        size_t cut = most;
        while (cut > 0 && title[cut] != ' ') cut--;
        if (cut == 0) { cut = most; while (cut > 0 && ((unsigned char)title[cut] & 0xC0) == 0x80) cut--; }
        length = cut;
    }
    while (length > 0 && strchr(" ,:-.", title[length - 1]) != NULL) length--;
    memcpy(out, title, length);
    out[length] = '\0';
}

bool KC_SessionEventsDir(const KC_Session *session, char *out, size_t size)
{
    char name[96];
    snprintf(name, sizeof(name), "sessions/%s", session->id);
    if (!KC_ConfigPath("sessions", out, size)) return false;
    mkdir(out, 0700);
    if (!KC_ConfigPath(name, out, size)) return false;
    mkdir(out, 0700);
    snprintf(name, sizeof(name), "sessions/%s/events", session->id);
    if (!KC_ConfigPath(name, out, size)) return false;
    mkdir(out, 0700);
    return true;
}

static void KC_SessionStartGit(KC_Session *session)
{
    // Then its commits not in the main checkout's branch (dev) nor in where that was pushed
    char *argv[] = { "sh", "-c", "git status --porcelain=v1 -b && echo '##KC##' && git diff --numstat HEAD || exit 1\n"
        "exec 2>/dev/null; base=$(git --git-dir=\"$(git rev-parse --path-format=absolute --git-common-dir)\" symbolic-ref --short -q HEAD) "
        "&& [ \"$base\" != \"$(git symbolic-ref --short -q HEAD)\" ] "
        "&& own=$(git rev-list --count HEAD --not \"$base\" $(git rev-parse -q --verify \"$base@{upstream}\") --) && echo \"##KC-OWN## $own\"\n"
        "exit 0", NULL };
    KC_ProcStart(&session->git, session->dir, argv);
}

static void KC_SessionInit(KC_Session *session, const char *repo, const char *name, const char *prompt)
{
    memset(session, 0, sizeof(*session));
    session->term       = -1;
    session->git.pid    = -1;
    session->setup.pid  = -1;
    session->integrate  = true;
    session->own        = -1;
    KC_SessionUuid(session->id, sizeof(session->id));
    snprintf(session->name, sizeof(session->name), "%s", name[0] ? name : KC_Basename(repo));
    snprintf(session->repo, sizeof(session->repo), "%s", repo);
    snprintf(session->prompt, sizeof(session->prompt), "%s", prompt);
    session->hull   = (int)(KC_Hash(session->id, strlen(session->id)) % 3);
    session->dirty  = true;
}

bool KC_SessionNew(KC_Session *session, const char *repo, const char *name, const char *prompt)
{
    char slug[32], git_dir[KC_PATH_MAX + 8];
    KC_SessionInit(session, repo, name, prompt);
    KC_SessionSlug(session->name, slug, sizeof(slug));
    snprintf(git_dir, sizeof(git_dir), "%s/.git", repo);
    session->worktree = access(git_dir, F_OK) == 0;
    if (!session->worktree) {
        // Not a repository: it works in the project itself
        snprintf(session->dir, sizeof(session->dir), "%s", repo);
        session->state = EKC_Ship_Launching;
        return true;
    }
    char relative[96];
    snprintf(relative, sizeof(relative), "worktrees/%s-%.8s", slug, session->id);
    if (!KC_ConfigPath("worktrees", session->dir, sizeof(session->dir))) return false;
    mkdir(session->dir, 0700);
    if (!KC_ConfigPath(relative, session->dir, sizeof(session->dir))) return false;
    snprintf(session->branch, sizeof(session->branch), "kc/%s-%.8s", slug, session->id);
    char *argv[] = { "git", "worktree", "add", "-b", session->branch, session->dir, NULL };
    if (!KC_ProcStart(&session->setup, repo, argv)) return false;
    session->state = EKC_Ship_Launching;
    snprintf(session->activity, sizeof(session->activity), "Making worktree %s", session->branch);
    return true;
}

// > EVENTS
static void KC_SessionMessage(KC_Session *session, bool from_user, const char *text)
{
    if (text == NULL || text[0] == '\0') return;
    if (session->message_count == KC_MAX_MESSAGES) {
        free(session->messages[0].text);
        memmove(&session->messages[0], &session->messages[1], (KC_MAX_MESSAGES - 1) * sizeof(KC_Message));
        session->message_count--;
    }
    KC_Message *message = &session->messages[session->message_count++];
    message->from_user = from_user;
    message->text      = strdup(text);
    if (message->text == NULL) session->message_count--;
}

// A string field of the event, whole, on the heap; NULL if it has none
static char *KC_JsonFieldDup(const char *object, const char *key)
{
    const char *value = KC_JsonGet(object, key);
    if (value == NULL) return NULL;
    size_t cap = strlen(value) + 1;
    char *out = malloc(cap);
    if (out != NULL && !KC_JsonString(value, out, cap)) { free(out); out = NULL; }
    return out;
}

static EKC_Task KC_TaskState(const char *status)
{
    if (strcmp(status, "completed") == 0)   return EKC_Task_Done;
    if (strcmp(status, "in_progress") == 0) return EKC_Task_Active;
    return EKC_Task_Pending;
}

// What a tool does, in a few words: "Edit main.c", "Bash make test"
static void KC_SessionToolSummary(const char *tool, const char *input, char *out, size_t size)
{
    static const char *keys[] = { "file_path", "command", "pattern", "url", "description", "query", "path", "prompt" };
    char detail[160] = "";
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]) && detail[0] == '\0'; i++)
        KC_JsonField(input, keys[i], detail, sizeof(detail));
    for (char *p = detail; *p; p++) if (*p == '\n' || *p == '\t') *p = ' ';
    const char *shown = strchr(detail, '/') != NULL && strchr(detail, ' ') == NULL ? KC_Basename(detail) : detail;
    snprintf(out, size, "%s%s%s", tool, shown[0] ? " " : "", shown);
}

// What it asks: its first question, and how many more
static void KC_SessionQuestion(const char *input, char *out, size_t size)
{
    char text[180] = "";
    int count = 0;
    const char *first = input != NULL ? KC_JsonFirst(KC_JsonGet(input, "questions")) : NULL;
    for (const char *item = first; item != NULL; item = KC_JsonNext(item)) count++;
    if (first != NULL) KC_JsonField(first, "question", text, sizeof(text));
    for (char *p = text; *p; p++) if (*p == '\n' || *p == '\t') *p = ' ';
    if (count > 1)  snprintf(out, size, "%s (+%d)", text[0] ? text : "A question", count - 1);
    else            snprintf(out, size, "%s", text[0] ? text : "A question");
}

static void KC_SessionTasks(KC_Session *session, const char *tool, const char *input)
{
    char text[160], status[32], id[16];
    if (session->tasks_mtime != 0) return;      // It keeps its tasks.md: that one
    if (strcmp(tool, "TodoWrite") == 0) {
        session->task_count = 0;
        for (const char *item = KC_JsonFirst(KC_JsonGet(input, "todos")); item != NULL && session->task_count < KC_MAX_TASKS; item = KC_JsonNext(item)) {
            KC_Task *task = &session->tasks[session->task_count++];
            memset(task, 0, sizeof(*task));
            KC_JsonField(item, "content", task->text, sizeof(task->text));
            KC_JsonField(item, "activeForm", task->active, sizeof(task->active));
            KC_JsonField(item, "status", status, sizeof(status));
            task->state = KC_TaskState(status);
        }
    } else if (strcmp(tool, "TaskCreate") == 0 && session->task_count < KC_MAX_TASKS) {
        // Claude Code numbers its tasks from 1, in the order they are made
        KC_Task *task = &session->tasks[session->task_count];
        memset(task, 0, sizeof(*task));
        snprintf(task->id, sizeof(task->id), "%d", session->task_count + 1);
        KC_JsonField(input, "subject", task->text, sizeof(task->text));
        KC_JsonField(input, "activeForm", task->active, sizeof(task->active));
        session->task_count++;
    } else if (strcmp(tool, "TaskUpdate") == 0) {
        KC_JsonField(input, "taskId", id, sizeof(id));
        for (int i = 0; i < session->task_count; i++) {
            KC_Task *task = &session->tasks[i];
            if (strcmp(task->id, id) != 0) continue;
            if (KC_JsonField(input, "status", status, sizeof(status))) {
                if (strcmp(status, "deleted") == 0) {
                    memmove(task, task + 1, (size_t)(session->task_count - i - 1) * sizeof(KC_Task));
                    session->task_count--;
                    break;
                }
                task->state = KC_TaskState(status);
            }
            if (KC_JsonField(input, "subject", text, sizeof(text))) snprintf(task->text, sizeof(task->text), "%s", text);
            if (KC_JsonField(input, "activeForm", text, sizeof(text))) snprintf(task->active, sizeof(task->active), "%s", text);
            break;
        }
    }
}

// One hook event of Claude Code (the JSON it gives the hook)
void KC_SessionApplyEvent(KC_Session *session, const char *json)
{
    char event[48], tool[64], text[1024];
    if (!KC_JsonField(json, "hook_event_name", event, sizeof(event))) return;
    session->events++;
    session->dirty = true;
    KC_JsonField(json, "tool_name", tool, sizeof(tool));
    const char *input = KC_JsonGet(json, "tool_input");
    if (strcmp(event, "SessionStart") == 0) {
        session->started        = true;
        session->claude_ready   = true;
        if (session->state == EKC_Ship_Launching || session->state == EKC_Ship_Dormant) {
            session->state = session->message_count > 0 ? EKC_Ship_Waiting : EKC_Ship_Ready;
            snprintf(session->activity, sizeof(session->activity), "Claude Code ready");
        }
    } else if (strcmp(event, "UserPromptSubmit") == 0) {
        char *prompt = KC_JsonFieldDup(json, "prompt");
        KC_SessionMessage(session, true, prompt);
        free(prompt);
        // The instruction on its way arrived
        if (session->outbox_state == EKC_Outbox_Sent || session->outbox_state == EKC_Outbox_Failed) KC_SessionOutboxClear(session);
        session->limit_stop = 0;    // It goes on: not waiting for the limit any more
        session->unread = false;
        session->state = EKC_Ship_Working;
        session->permission[0] = '\0';
        snprintf(session->activity, sizeof(session->activity), "Thinking");
    } else if (strcmp(event, "PreToolUse") == 0 && strcmp(tool, "AskUserQuestion") == 0) {
        // Its dialog takes what is typed: nothing goes to it until answered
        session->state      = EKC_Ship_Permission;
        session->question   = true;
        KC_SessionQuestion(input, session->permission, sizeof(session->permission));
        snprintf(session->activity, sizeof(session->activity), "Asks you something");
    } else if (strcmp(event, "PreToolUse") == 0) {
        session->state = EKC_Ship_Working;
        session->permission[0] = '\0';
        if (input != NULL) KC_SessionTasks(session, tool, input);
        // Its report is not what it is doing
        char file[KC_PATH_MAX] = "";
        if (input != NULL) KC_JsonField(input, "file_path", file, sizeof(file));
        bool report = strstr(file, session->id) != NULL && strcmp(KC_Basename(file), "tasks.md") == 0;
        if (input != NULL && !report) KC_SessionToolSummary(tool, input, session->activity, sizeof(session->activity));
    } else if (strcmp(event, "PostToolUse") == 0 || strcmp(event, "PostToolUseFailure") == 0) {
        if (session->state == EKC_Ship_Permission) session->state = EKC_Ship_Working;
        session->permission[0] = '\0';
    } else if (strcmp(event, "PermissionRequest") == 0 && strcmp(tool, "AskUserQuestion") == 0) {
        session->state      = EKC_Ship_Permission;
        session->question   = true;
        KC_SessionQuestion(input, session->permission, sizeof(session->permission));
    } else if (strcmp(event, "PermissionRequest") == 0) {
        session->state      = EKC_Ship_Permission;
        session->question   = false;
        if (input != NULL) KC_SessionToolSummary(tool, input, session->permission, sizeof(session->permission));
        else snprintf(session->permission, sizeof(session->permission), "%s", tool);
    } else if (strcmp(event, "Notification") == 0) {
        char type[48];
        KC_JsonField(json, "notification_type", type, sizeof(type));
        KC_JsonField(json, "message", text, sizeof(text));
        if (strcmp(type, "permission_prompt") == 0) {
            session->state = EKC_Ship_Permission;
            if (session->permission[0] == '\0') snprintf(session->permission, sizeof(session->permission), "%s", text);
        } else if (strcmp(type, "idle_prompt") == 0 && session->state != EKC_Ship_Permission) {
            session->state = session->message_count > 0 ? EKC_Ship_Waiting : EKC_Ship_Ready;
        }
    } else if (strcmp(event, "Stop") == 0) {
        char *answer = KC_JsonFieldDup(json, "last_assistant_message");
        KC_SessionMessage(session, false, answer);
        free(answer);
        session->state  = EKC_Ship_Waiting;
        session->unread = true;
        session->permission[0] = '\0';
        snprintf(session->activity, sizeof(session->activity), "Turn ended");
    } else if (strcmp(event, "StopFailure") == 0) {
        // The turn ended at an error of the API: Claude Code says which
        char error[48] = "";
        KC_JsonField(json, "error", error, sizeof(error));
        char *answer = KC_JsonFieldDup(json, "last_assistant_message");
        KC_SessionMessage(session, false, answer);
        free(answer);
        session->state  = EKC_Ship_Waiting;
        session->unread = true;
        session->permission[0] = '\0';
        if (strcmp(error, "rate_limit") == 0) {
            session->limit_stop = (long)time(NULL);
            snprintf(session->activity, sizeof(session->activity), "Stopped at the plan's limit");
        } else {
            snprintf(session->activity, sizeof(session->activity), "Stopped: %s", error[0] ? error : "an error of the API");
        }
    } else if (strcmp(event, "SessionEnd") == 0) {
        session->state          = EKC_Ship_Dormant;
        session->claude_ready   = false;
        session->permission[0]  = '\0';
        snprintf(session->activity, sizeof(session->activity), "Claude Code exited");
    }
    if (session->state != EKC_Ship_Permission) session->question = false;
}

static int KC_NameCompare2(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

// Reads the events written since the last poll, oldest first, then deletes
// each file (a hook writes `.e.*` first and renames it when complete)
static void KC_SessionReadEvents(KC_Session *session, double now)
{
    char directory[KC_PATH_MAX];
    if (!KC_SessionEventsDir(session, directory, sizeof(directory))) return;
    DIR *dir = opendir(directory);
    if (dir == NULL) return;
    char *names[256];
    int count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && count < 256) {
        size_t length = strlen(entry->d_name);
        if (entry->d_name[0] == '.' || length < 6 || strcmp(entry->d_name + length - 5, ".json") != 0) continue;
        names[count] = strdup(entry->d_name);
        if (names[count] != NULL) count++;
    }
    closedir(dir);
    qsort(names, (size_t)count, sizeof(char *), KC_NameCompare2);
    for (int i = 0; i < count; i++) {
        char path[KC_PATH_MAX + 300];
        snprintf(path, sizeof(path), "%s/%s", directory, names[i]);
        FILE *file = fopen(path, "rb");
        if (file != NULL) {
            fseek(file, 0, SEEK_END);
            long size = ftell(file);
            fseek(file, 0, SEEK_SET);
            char *json = size >= 0 ? malloc((size_t)size + 1) : NULL;
            if (json != NULL) {
                size_t got = fread(json, 1, (size_t)size, file);
                json[got] = '\0';
                KC_SessionApplyEvent(session, json);
                session->last_event = now;
            }
            free(json);
            fclose(file);
        }
        unlink(path);
        free(names[i]);
    }
}

static void KC_SessionReadGit(KC_Session *session)
{
    session->git_ok         = session->git.exit_status == 0;
    session->changed_count  = 0;
    session->files          = 0;
    session->untracked      = 0;
    session->added          = 0;
    session->deleted        = 0;
    session->own            = -1;
    if (!session->git_ok) return;
    bool numstat = false;
    for (char *line = strtok(session->git.out, "\n"); line != NULL; line = strtok(NULL, "\n")) {
        if (strcmp(line, "##KC##") == 0) { numstat = true; continue; }
        if (strncmp(line, "##KC-OWN## ", 11) == 0) { session->own = atoi(line + 11); continue; }
        if (numstat) {
            int added = 0, deleted = 0;
            if (sscanf(line, "%d %d", &added, &deleted) >= 1) { session->added += added; session->deleted += deleted; }
        } else if (strncmp(line, "## ", 3) == 0) {
            if (session->branch[0] == '\0') {
                char *dots = strstr(line + 3, "...");
                snprintf(session->branch, sizeof(session->branch), "%.*s", dots ? (int)(dots - line - 3) : (int)strlen(line + 3), line + 3);
            }
        } else if (strlen(line) > 3) {
            session->files++;
            if (line[0] == '?') session->untracked++;
            if (session->changed_count < KC_MAX_CHANGED)
                snprintf(session->changed[session->changed_count++], sizeof(session->changed[0]), "%.2s %s", line, line + 3);
        }
    }
}

// > TASKS
void KC_SessionApplyTasks(KC_Session *session, const char *text)
{
    session->task_count = 0;
    session->dirty      = true;
    session->summary[0] = '\0';
    for (const char *line = text; *line != '\0' && session->task_count < KC_MAX_TASKS; ) {
        const char *end = line + strcspn(line, "\r\n"), *p = line;
        int indent = 0;
        for (; *p == ' ' || *p == '\t'; p++) indent += *p == '\t' ? 4 : 1;
        // Its title, the first: `# what it is about`
        if (*p == '#' && session->summary[0] == '\0') {
            while (p < end && (*p == '#' || *p == ' ')) p++;
            size_t length = (size_t)(end - p);
            if (length >= sizeof(session->summary)) {
                length = sizeof(session->summary) - 1;
                while (length > 0 && ((unsigned char)p[length] & 0xC0) == 0x80) length--;
            }
            memcpy(session->summary, p, length);
            session->summary[length] = '\0';
        }
        if ((*p == '-' || *p == '*') && p[1] == ' ') p += 2;        // As a Markdown list
        if (end - p > 3 && p[0] == '[' && p[2] == ']') {
            KC_Task *task = &session->tasks[session->task_count];
            memset(task, 0, sizeof(*task));
            task->sub   = indent >= 2 && session->task_count > 0;
            task->state = p[1] == 'x' || p[1] == 'X' ? EKC_Task_Done : p[1] == '>' ? EKC_Task_Active
                        : p[1] == '!' ? EKC_Task_Failed : EKC_Task_Pending;
            for (p += 3; p < end && *p == ' '; p++) { }
            size_t length = (size_t)(end - p);
            if (length >= sizeof(task->text)) {
                length = sizeof(task->text) - 1;
                while (length > 0 && ((unsigned char)p[length] & 0xC0) == 0x80) length--;      // Whole characters
            }
            memcpy(task->text, p, length);
            if (length > 0) session->task_count++;
        }
        line = end + strspn(end, "\r\n");
    }
}

static long KC_FileMs(const struct stat *info)
{
    return (long)info->st_mtime * 1000 + info->st_mtim.tv_nsec / 1000000;
}

static void KC_SessionReadTasks(KC_Session *session)
{
    char name[96], path[KC_PATH_MAX], text[32768];
    struct stat info;
    snprintf(name, sizeof(name), "sessions/%s/tasks.md", session->id);
    if (!KC_ConfigPath(name, path, sizeof(path)) || stat(path, &info) != 0 || KC_FileMs(&info) == session->tasks_mtime) return;
    FILE *file = fopen(path, "r");
    if (file == NULL) return;
    size_t got = fread(text, 1, sizeof(text) - 1, file);
    fclose(file);
    text[got] = '\0';
    session->tasks_mtime = KC_FileMs(&info);
    KC_SessionApplyTasks(session, text);
}

// The hook that makes a ship report: `report.sh prompt|tool|after`, with the
// hook's JSON on its stdin. From an instruction (.turn) until tasks.md is
// written, what changes files is refused, and any tool from the eighth call;
// three times at most, so that a ship that cannot write it still works. A
// list that gets old in a long turn is reminded every 40 calls. Subagents
// (agent_id) do not report.
static const char *KC_REPORT_HOOK =
    "#!/bin/sh\n"
    "# Written by Kairos Commander: makes Claude Code report its tasks\n"
    "cd \"$(dirname \"$0\")\" || exit 0\n"
    "input=$(cat)\n"
    "own=\"$(basename \"$PWD\")/tasks.md\"\n"
    "case $input in *'\"agent_id\":\"'*) exit 0 ;; esac\n"
    "count() { echo x >> \"$1\"; wc -l < \"$1\"; }\n"
    "case $1 in\n"
    "prompt)\n"
    "    : > .turn; rm -f .calls .refused .since\n"
    "    [ -f integrate ] && cat integrate && cp integrate .told\n"
    "    echo \"Kairos Commander: first write the task list of this instruction in $PWD/tasks.md, and keep it current as you go.\" ;;\n"
    "tool)\n"
    "    case $input in *\"$own\"*) exit 0 ;; esac\n"
    "    [ -f .turn ] || exit 0\n"
    "    [ tasks.md -nt .turn ] && exit 0\n"
    "    calls=$(count .calls)\n"
    "    case $input in\n"
    "    *'\"tool_name\":\"Edit\"'*|*'\"tool_name\":\"Write\"'*|*'\"tool_name\":\"NotebookEdit\"'*) ;;\n"
    "    *) [ \"$calls\" -ge 8 ] || exit 0 ;;\n"
    "    esac\n"
    "    [ \"$(count .refused)\" -le 3 ] || exit 0\n"
    "    echo \"Report first: write your task list for this instruction in $PWD/tasks.md (a line per task: [ ] pending, [>] in progress, [x] done, [!] failed), then do this again.\" >&2\n"
    "    exit 2 ;;\n"
    "after)\n"
    "    if [ -f integrate ] && [ \"$(cat integrate)\" != \"$(cat .told 2>/dev/null)\" ]; then\n"
    "        cp integrate .told\n"
    "        printf '{\"hookSpecificOutput\":{\"hookEventName\":\"PostToolUse\",\"additionalContext\":\"The user changed it now. %s\"}}' \"$(cat .told)\"\n"
    "        exit 0\n"
    "    fi\n"
    "    case $input in *\"$own\"*) rm -f .since; exit 0 ;; esac\n"
    "    [ -f .turn ] || exit 0\n"
    "    [ $(($(count .since) % 40)) -eq 0 ] || exit 0\n"
    "    echo '{\"hookSpecificOutput\":{\"hookEventName\":\"PostToolUse\",\"additionalContext\":\"Kairos Commander: your tasks.md has not changed for a while. If it no longer says how things are, update it.\"}}' ;;\n"
    "esac\n"
    "exit 0\n";
// < TASKS

// Claude Code's transcript: $CLAUDE_CONFIG_DIR (or ~/.claude)/projects/
// <the directory, every character but letters and digits as '-'>/<id>.jsonl
static bool KC_SessionTranscript(const KC_Session *session, char *out, size_t size)
{
    char base[KC_PATH_MAX], mangled[KC_PATH_MAX];
    const char *config = getenv("CLAUDE_CONFIG_DIR"), *home = getenv("HOME");
    if (config != NULL && config[0] != '\0') snprintf(base, sizeof(base), "%s", config);
    else if (home != NULL) snprintf(base, sizeof(base), "%s/.claude", home);
    else return false;
    size_t i = 0;
    for (; session->dir[i] != '\0' && i + 1 < sizeof(mangled); i++) {
        char c = session->dir[i];
        mangled[i] = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : '-';
    }
    mangled[i] = '\0';
    snprintf(out, size, "%s/projects/%s/%s.jsonl", base, mangled, session->id);
    return true;
}

// > CONTEXT
// The status line command of Claude Code gets, as JSON, the limits of the
// account's plan (rate_limits, in a subscription) and its context window:
// context_window_size, used_percentage (null before the first answer) and
// current_usage (the tokens of the last request). It writes it to
// sessions/<id>/status.json; the ship is drawn from it.
static void KC_LimitRead(const char *limits, const char *key, KC_Limit *out)
{
    const char *limit = limits != NULL ? KC_JsonGet(limits, key) : NULL;
    double used = 0, resets = 0;
    if (limit == NULL || !KC_JsonNumber(KC_JsonGet(limit, "used_percentage"), &used)) return;
    KC_JsonNumber(KC_JsonGet(limit, "resets_at"), &resets);
    *out = (KC_Limit){ true, used < 0 ? 0 : used > 100 ? 100 : (float)used, (long)resets };
}

void KC_SessionApplyStatus(KC_Session *session, const char *json)
{
    const char *limits = KC_JsonGet(json, "rate_limits");
    KC_LimitRead(limits, "five_hour", &session->limit_hours);
    KC_LimitRead(limits, "seven_day", &session->limit_week);
    if (limits != NULL) session->limits_at = session->status_mtime;
    double cost = 0;
    const char *costs = KC_JsonGet(json, "cost");
    if (costs != NULL && KC_JsonNumber(KC_JsonGet(costs, "total_cost_usd"), &cost) && cost != session->usage.cost) {
        if (cost < session->usage.cost) session->usage.cost_before += session->usage.cost;
        session->usage.cost = cost;
        session->dirty      = true;
    }
    const char *window = KC_JsonGet(json, "context_window");
    double size = 0, percent = 0, tokens = 0, part;
    if (window == NULL) return;
    KC_JsonNumber(KC_JsonGet(window, "context_window_size"), &size);
    const char *usage = KC_JsonGet(window, "current_usage");
    static const char *parts[] = { "input_tokens", "cache_creation_input_tokens", "cache_read_input_tokens" };
    for (int i = 0; usage != NULL && i < 3; i++)
        if (KC_JsonNumber(KC_JsonGet(usage, parts[i]), &part)) tokens += part;
    bool known = KC_JsonNumber(KC_JsonGet(window, "used_percentage"), &percent);
    if (!known && tokens > 0 && size > 0) { percent = 100 * tokens / size; known = true; }
    if (size > 0) session->ctx_size = (long)size;
    if (known) {
        session->ctx_known      = true;
        session->ctx_percent    = percent < 0 ? 0 : percent > 100 ? 100 : (float)percent;
        session->ctx_tokens     = tokens > 0 ? (long)tokens : (long)(percent / 100 * size);
        session->dirty          = true;
    }
    const char *model = KC_JsonGet(json, "model");
    if (model != NULL) KC_JsonField(model, "display_name", session->model, sizeof(session->model));
}

static bool KC_SessionStatusPath(const KC_Session *session, char *out, size_t size)
{
    char name[96];
    snprintf(name, sizeof(name), "sessions/%s/status.json", session->id);
    return KC_ConfigPath(name, out, size);
}

static void KC_SessionReadStatus(KC_Session *session)
{
    char path[KC_PATH_MAX];
    struct stat info;
    if (!KC_SessionStatusPath(session, path, sizeof(path)) || stat(path, &info) != 0) return;
    if (KC_FileMs(&info) == session->status_mtime) return;
    session->status_mtime = KC_FileMs(&info);
    FILE *file = fopen(path, "r");
    if (file == NULL) return;
    char json[16384];
    size_t got = fread(json, 1, sizeof(json) - 1, file);
    fclose(file);
    json[got] = '\0';
    KC_SessionApplyStatus(session, json);
}

double KC_SessionCost(const KC_Session *session)
{
    return session->usage.cost_before + session->usage.cost;
}

// Its place is good until the next one is added
static KC_UsageAgentFile *KC_UsageAddAgent(KC_Session *session, const char *name)
{
    if (session->agent_count == session->agent_room) {
        int room = session->agent_room > 0 ? 2 * session->agent_room : 8;
        KC_UsageAgentFile *agents = realloc(session->agents, (size_t)room * sizeof(*agents));
        if (agents == NULL) return NULL;
        session->agents     = agents;
        session->agent_room = room;
    }
    KC_UsageAgentFile *agent = &session->agents[session->agent_count++];
    *agent = (KC_UsageAgentFile){ 0 };
    snprintf(agent->name, sizeof(agent->name), "%s", name);
    return agent;
}

// A line of the transcript: an answer of Claude's has the tokens it took
static void KC_UsageLine(KC_Usage *usage, char last[KC_USAGE_ID], const char *line)
{
    char text[KC_USAGE_ID];
    if (strstr(line, "\"usage\"") == NULL || !KC_JsonField(line, "type", text, sizeof(text)) || strcmp(text, "assistant") != 0) return;
    const char *message = KC_JsonGet(line, "message");
    const char *tokens  = message != NULL ? KC_JsonGet(message, "usage") : NULL;
    if (tokens == NULL || !KC_JsonField(message, "id", text, sizeof(text)) || strcmp(text, last) == 0) return;
    snprintf(last, KC_USAGE_ID, "%s", text);
    struct tm when = { 0 };
    if (last == usage->last && KC_JsonField(line, "timestamp", text, sizeof(text))      // 2026-12-17T14:55:30.265Z
        && sscanf(text, "%d-%d-%dT%d:%d:%d", &when.tm_year, &when.tm_mon, &when.tm_mday, &when.tm_hour, &when.tm_min, &when.tm_sec) == 6) {
        when.tm_year -= 1900;
        when.tm_mon  -= 1;
        usage->answered = (long)timegm(&when);
    }
    double value;
    if (KC_JsonNumber(KC_JsonGet(tokens, "input_tokens"), &value))                  usage->fresh  += (long)value;
    if (KC_JsonNumber(KC_JsonGet(tokens, "cache_creation_input_tokens"), &value))   usage->fresh  += (long)value;
    if (KC_JsonNumber(KC_JsonGet(tokens, "cache_read_input_tokens"), &value))       usage->cached += (long)value;
    if (KC_JsonNumber(KC_JsonGet(tokens, "output_tokens"), &value))                 usage->out    += (long)value;
}

// The next piece of a transcript from `offset`; `last` is the last answer counted in it
static bool KC_UsageRead(KC_Usage *usage, const char *path, long *offset, char last[KC_USAGE_ID])
{
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    char *text = NULL, *end = NULL;
    ssize_t got = 0;
    for (size_t size = KC_USAGE_CHUNK; ; size *= 2) {
        char *bigger = realloc(text, size + 1);
        if (bigger == NULL) { got = 0; break; }
        text = bigger;
        got  = pread(fd, text, size, *offset);
        if (got <= 0) break;
        for (end = text + got - 1; end >= text && *end != '\n'; end--) { }
        if (end < text) end = NULL;
        // No end of line in all of it: it is longer, or not whole yet
        if (end != NULL || (size_t)got < size) break;
        if (size >= KC_USAGE_LINE) { end = text + got - 1; break; }
    }
    close(fd);
    bool read = got > 0 && end != NULL;
    if (read) {
        *end = '\0';
        for (char *line = text, *next; line != NULL; line = next) {
            next = strchr(line, '\n');
            if (next != NULL) *next++ = '\0';
            KC_UsageLine(usage, last, line);
        }
        *offset += end + 1 - text;
    }
    free(text);
    return read;
}

// Another file than the one it read: all of them again, from their start
static void KC_UsageAgain(KC_Session *session)
{
    KC_Usage *usage = &session->usage;
    *usage = (KC_Usage){ .cost_before = usage->cost_before, .cost = usage->cost };
    session->agent_count = 0;
}

// The transcript of one of its subagents, `name` under their directory: from
// where it was left, from its start when it is new
static bool KC_UsageAgent(KC_Session *session, const char *path, const char *name, long size)
{
    KC_UsageAgentFile *agent = NULL;
    for (int i = 0; i < session->agent_count && agent == NULL; i++)
        if (strcmp(session->agents[i].name, name) == 0) agent = &session->agents[i];
    if (agent == NULL) agent = KC_UsageAddAgent(session, name);
    if (agent == NULL || size == agent->offset) return false;
    if (size < agent->offset) { KC_UsageAgain(session); return true; }
    return KC_UsageRead(&session->usage, path, &agent->offset, agent->last);
}

static bool KC_UsageAgents(KC_Session *session, const char *directory, const char *under, int depth)
{
    DIR *dir = opendir(directory);
    if (dir == NULL) return false;
    bool read = false;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        char path[4 * KC_PATH_MAX], name[KC_USAGE_NAME];
        struct stat info;
        size_t length = strlen(entry->d_name);
        if (entry->d_name[0] == '.' || snprintf(name, sizeof(name), "%s%s", under, entry->d_name) >= (int)sizeof(name)
            || snprintf(path, sizeof(path), "%s/%s", directory, entry->d_name) >= (int)sizeof(path) || lstat(path, &info) != 0) continue;
        if (S_ISDIR(info.st_mode) && depth > 0 && length + strlen(under) + 1 < sizeof(name)) {
            strcat(name, "/");
            read |= KC_UsageAgents(session, path, name, depth - 1);
        } else if (S_ISREG(info.st_mode) && length > 6 && strcmp(entry->d_name + length - 6, ".jsonl") == 0)
            read |= KC_UsageAgent(session, path, name, (long)info.st_size);
    }
    closedir(dir);
    return read;
}

bool KC_SessionReadUsage(KC_Session *session)
{
    char path[3 * KC_PATH_MAX + 16];
    struct stat info;
    KC_Usage *usage = &session->usage;
    if (!KC_SessionTranscript(session, path, 3 * KC_PATH_MAX) || stat(path, &info) != 0) return false;
    if (info.st_size < usage->offset) KC_UsageAgain(session);
    bool read = info.st_size != usage->offset && KC_UsageRead(usage, path, &usage->offset, usage->last);
    // <id>/subagents/, beside <id>.jsonl
    char *extension = strrchr(path, '.');
    snprintf(extension, (size_t)(path + sizeof(path) - extension), "/subagents");
    read |= KC_UsageAgents(session, path, "", 3);
    session->dirty |= read;
    return read;
}
// < CONTEXT

void KC_SessionPoll(KC_Session *session, double now)
{
    double rest = session->hangar && session->state == EKC_Ship_Dormant ? KC_SESSION_ASLEEP : 1;
    if (session->setup.running && KC_ProcPoll(&session->setup)) {
        if (session->setup.exit_status != 0) {
            session->state = EKC_Ship_Failed;
            snprintf(session->error, sizeof(session->error), "git worktree add: %.150s", session->setup.out);
            for (char *p = session->error; *p; p++) if (*p == '\n') *p = ' ';
            snprintf(session->activity, sizeof(session->activity), "Worktree failed");
        } else {
            snprintf(session->activity, sizeof(session->activity), "Worktree ready on %s", session->branch);
        }
        KC_ProcFree(&session->setup);
        session->dirty = true;
    }
    if (now >= session->next_poll) {
        session->next_poll = now + KC_SESSION_POLL_S * rest;
        KC_SessionReadEvents(session, now);
        KC_SessionReadStatus(session);
        KC_SessionReadTasks(session);
        KC_SessionReadUsage(session);
    }
    if (session->git.running) {
        if (KC_ProcPoll(&session->git)) {
            KC_SessionReadGit(session);
            KC_ProcFree(&session->git);
        }
    } else if (now >= session->next_git && session->state != EKC_Ship_Failed && access(session->dir, F_OK) == 0) {
        session->next_git = now + KC_SESSION_GIT_S * rest;
        KC_SessionStartGit(session);
    }
}

// The hook command: the event's JSON to a file of its own, renamed when complete
static void KC_SessionHookCommand(const char *events, char *out, size_t size)
{
    snprintf(out, size, "d='%s'; t=$(mktemp \"$d/.e.XXXXXX\") && cat > \"$t\" && mv \"$t\" \"$d/$(date +%%s%%N)-$$.json\"", events);
}

static void KC_JsonEscape(const char *text, char *out, size_t size)
{
    size_t at = 0;
    for (const char *p = text; *p != '\0' && at + 3 < size; p++) {
        if (*p == '"' || *p == '\\') out[at++] = '\\';
        out[at++] = *p;
    }
    out[at] = '\0';
}

bool KC_SessionHasConversation(const KC_Session *session)
{
    char path[3 * KC_PATH_MAX];
    return KC_SessionTranscript(session, path, sizeof(path)) && access(path, F_OK) == 0;
}

static bool KC_IsProgram(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 && S_ISREG(info.st_mode) && access(path, X_OK) == 0;
}

const char *KC_ClaudePath(char *out, size_t size)
{
    // KC_CLAUDE: another program in its place (the tests' stand-in)
    const char *claude = getenv("KC_CLAUDE");
    if (claude != NULL && claude[0] != '\0') {
        snprintf(out, size, "%s", claude);
        return out;
    }
    const char *path = getenv("PATH");
    while (path != NULL && *path != '\0') {
        size_t length = strcspn(path, ":");
        snprintf(out, size, "%.*s/claude", (int)length, path);
        if (length > 0 && KC_IsProgram(out)) return out;
        path += length + (path[length] == ':');
    }
    const char *home = getenv("HOME");
    if (home != NULL && home[0] != '\0') {
        static const char *places[] = { ".local/bin/claude", ".claude/local/claude" };
        for (size_t i = 0; i < sizeof(places) / sizeof(places[0]); i++) {
            snprintf(out, size, "%s/%s", home, places[i]);
            if (KC_IsProgram(out)) return out;
        }
        // The editors' extension brings its own; an update leaves the old
        // version's directory for a while, so the newest
        static const char *editors[] = {
            ".vscode/extensions", ".vscode-oss/extensions",
            ".var/app/com.vscodium.codium/data/codium/extensions",
            ".var/app/com.visualstudio.code/data/vscode/extensions",
        };
        char best[KC_PATH_MAX] = "";
        int newest[3] = { -1, -1, -1 };
        for (size_t i = 0; i < sizeof(editors) / sizeof(editors[0]); i++) {
            char directory[KC_PATH_MAX], found[KC_PATH_MAX];
            snprintf(directory, sizeof(directory), "%s/%s", home, editors[i]);
            DIR *dir = opendir(directory);
            if (dir == NULL) continue;
            struct dirent *entry;
            while ((entry = readdir(dir)) != NULL) {
                int v[3];
                if (sscanf(entry->d_name, "anthropic.claude-code-%d.%d.%d", &v[0], &v[1], &v[2]) != 3) continue;
                int order = 0;
                for (int n = 0; n < 3 && order == 0; n++) order = (v[n] > newest[n]) - (v[n] < newest[n]);
                if (order <= 0) continue;
                snprintf(found, sizeof(found), "%s/%s/resources/native-binary/claude", directory, entry->d_name);
                if (!KC_IsProgram(found)) continue;
                memcpy(newest, v, sizeof(newest));
                snprintf(best, sizeof(best), "%s", found);
            }
            closedir(dir);
        }
        if (best[0] != '\0') {
            snprintf(out, size, "%s", best);
            return out;
        }
    }
    snprintf(out, size, "claude");
    return out;
}

// A text with the session's directory for each {SESSION}. Its length, as snprintf
static size_t KC_WithDirectory(const char *text, const char *directory, char *out, size_t size)
{
    const char *mark = "{SESSION}", *next;
    size_t at = 0;
    for (const char *p = text; *p != '\0' && at < size; p = next != NULL ? next + strlen(mark) : "") {
        next = strstr(p, mark);
        int length = next != NULL ? (int)(next - p) : (int)strlen(p);
        at += (size_t)snprintf(out + at, size - at, "%.*s%s", length, p, next != NULL ? directory : "");
    }
    return at;
}

// A commander's system prompt: the ships' own, then its protocol
static size_t KC_CommanderSystem(const char *directory, char *out, size_t size)
{
    static char protocol[KC_COMMANDER_MAX];
    size_t got = 0;
    FILE *file = fopen(KC_COMMANDER_FILE, "r");
    if (file != NULL) {
        got = fread(protocol, 1, sizeof(protocol) - 1, file);
        fclose(file);
    }
    protocol[got] = '\0';
    if (got == 0) snprintf(protocol, sizeof(protocol), "%s", KC_COMMANDER_SYSTEM);
    size_t at = (size_t)snprintf(out, size, "%s\n\n", KC_SESSION_SYSTEM);
    return at < size ? at + KC_WithDirectory(protocol, directory, out + at, size - at) : at;
}

bool KC_SessionCanIntegrate(const KC_Session *session)
{
    return session->worktree && !session->commander;
}

bool KC_SessionDone(const KC_Session *session)
{
    int done, total;
    KC_SessionProgress(session, &done, &total);
    bool idle = session->state == EKC_Ship_Dormant || session->state == EKC_Ship_Ready || session->state == EKC_Ship_Waiting;
    return session->worktree && !session->commander && idle && session->message_count > 0 && done == total
        && session->limit_stop <= 0
        && session->outbox_state == EKC_Outbox_Empty && session->git_ok && session->files == 0 && session->own == 0;
}

bool KC_SessionWorksAgain(const KC_Session *session)
{
    return session->state == EKC_Ship_Working || session->state == EKC_Ship_Permission
        || session->outbox_state != EKC_Outbox_Empty || (session->git_ok && (session->files > 0 || session->own > 0));
}

bool KC_SessionTellIntegrate(const KC_Session *session)
{
    char path[KC_PATH_MAX], file[KC_PATH_MAX + 16];
    if (!KC_SessionCanIntegrate(session) || !KC_SessionEventsDir(session, path, sizeof(path))) return false;
    *strrchr(path, '/') = '\0';
    snprintf(file, sizeof(file), "%s/integrate", path);
    if (!KC_WriteFileAtomic(file, session->integrate ? KC_INTEGRATE_ON "\n" : KC_INTEGRATE_OFF "\n")) return false;
    // The hook of a Claude Code started by an earlier version did not read it
    snprintf(file, sizeof(file), "%s/report.sh", path);
    return KC_WriteFileAtomic(file, KC_REPORT_HOOK);
}

int KC_SessionClaudeArgs(const KC_Session *session, char *store, size_t size, char *argv[], int max)
{
    static const char *events_names[] = {
        "SessionStart", "SessionEnd", "UserPromptSubmit", "PreToolUse", "PostToolUse",
        "PermissionRequest", "Notification", "Stop", "StopFailure",
    };
    char events[KC_PATH_MAX], command[KC_PATH_MAX + 200], escaped[2 * KC_PATH_MAX + 400];
    if (!KC_SessionEventsDir(session, events, sizeof(events)) || max < 12) return 0;
    KC_SessionHookCommand(events, command, sizeof(command));
    KC_JsonEscape(command, escaped, sizeof(escaped));
    char status[KC_PATH_MAX];       // Its directory
    snprintf(status, sizeof(status), "%s", events);
    char *slash = strrchr(status, '/');
    if (slash != NULL) *slash = '\0';
    // The hook that makes it report its tasks, on these events; a commander does not
    static const char *report_on[] = { NULL, NULL, "prompt", "tool", "after" };
    char report[KC_PATH_MAX + 32];
    snprintf(report, sizeof(report), "%s/report.sh", status);
    bool reports = !session->commander && KC_WriteFileAtomic(report, KC_REPORT_HOOK);
    KC_SessionTellIntegrate(session);
    // store: the settings JSON, then the name, then the prompt
    size_t at = 0;
    int written = snprintf(store, size, "{\"hooks\":{");
    at = (size_t)written;
    for (size_t i = 0; i < sizeof(events_names) / sizeof(events_names[0]) && at < size; i++)
    {
        char also[2 * KC_PATH_MAX + 200] = "";
        if (reports && i < sizeof(report_on) / sizeof(report_on[0]) && report_on[i] != NULL) {
            char line[KC_PATH_MAX + 64], line_escaped[2 * KC_PATH_MAX + 128];
            snprintf(line, sizeof(line), "sh '%s' %s", report, report_on[i]);
            KC_JsonEscape(line, line_escaped, sizeof(line_escaped));
            snprintf(also, sizeof(also), ",{\"type\":\"command\",\"command\":\"%s\"}", line_escaped);
        }
        at += (size_t)snprintf(store + at, size - at, "%s\"%s\":[{\"matcher\":\"\",\"hooks\":[{\"type\":\"command\",\"command\":\"%s\"}%s]}]",
            i ? "," : "", events_names[i], escaped, also);
    }
    // The status line: its JSON (the context window, the plan's limits) into status.json; it shows nothing
    char status_command[KC_PATH_MAX + 200], status_escaped[2 * KC_PATH_MAX + 400];
    snprintf(status_command, sizeof(status_command), "d='%s'; t=$(mktemp \"$d/.s.XXXXXX\") && cat > \"$t\" && mv \"$t\" \"$d/status.json\"", status);
    KC_JsonEscape(status_command, status_escaped, sizeof(status_escaped));
    if (at + 3 >= size) return 0;
    at += (size_t)snprintf(store + at, size - at, "},\"statusLine\":{\"type\":\"command\",\"command\":\"%s\"}", status_escaped);
    // A ship writes its tasks.md, a commander reads its fleet.md and writes
    // its orders, without asking
    char own[2 * KC_PATH_MAX];
    KC_JsonEscape(status, own, sizeof(own));
    if (at < size)
        at += (size_t)snprintf(store + at, size - at, ",\"permissions\":{\"additionalDirectories\":[\"%s\"],\"allow\":[\"Edit(/%s/%s)\"]}",
            own, own, session->commander ? "orders/**" : "tasks.md");
    if (at + 2 >= size) return 0;
    at += (size_t)snprintf(store + at, size - at, "}") + 1;
    char *settings = store;
    char *name = store + at;
    at += (size_t)snprintf(name, size - at, "%s", session->name) + 1;
    char *id = store + at;
    at += (size_t)snprintf(id, size - at, "%s", session->id) + 1;
    if (at >= size) return 0;
    char *system = store + at;
    if (session->commander) {
        char orders[KC_PATH_MAX + 16];
        snprintf(orders, sizeof(orders), "%s/orders", status);
        mkdir(orders, 0700);
        at += KC_CommanderSystem(status, system, size - at) + 1;
    } else {
        at += KC_WithDirectory(KC_SESSION_SYSTEM "\n\n" KC_SESSION_RULES "\n\n" KC_SESSION_REPORT, status, system, size - at);
        // A project without its own instructions: the base ones
        char path[KC_PATH_MAX];
        char *base = !KC_AgentsPath(session->dir, path, sizeof(path)) && KC_BasePath(path, sizeof(path), NULL) ? KC_ReadText(path, KC_BASE_MAX) : NULL;
        if (base != NULL && at < size)
            at += (size_t)snprintf(store + at, size - at, "\n\nThis project has no AGENTS.md. The user's base instructions for their projects, until it has one:\n\n%s", base);
        free(base);
        at++;
    }
    if (at >= size) return 0;
    char *claude = store + at;
    KC_ClaudePath(claude, size - at);
    int count = 0;
    argv[count++] = claude;
    argv[count++] = "--settings";
    argv[count++] = settings;
    argv[count++] = "-n";
    argv[count++] = name;
    // Resumed only when its conversation exists: a session that never got a
    // prompt has none, and --resume would end at once
    bool resume = session->started && KC_SessionHasConversation(session);
    argv[count++] = resume ? "--resume" : "--session-id";
    argv[count++] = id;
    argv[count++] = "--append-system-prompt";
    argv[count++] = system;
    if (!resume && session->prompt[0] != '\0') {
        argv[count++] = "--";
        argv[count++] = (char *)session->prompt;
    }
    argv[count] = NULL;
    return count;
}

void KC_SessionFree(KC_Session *session)
{
    free(session->agents);
    session->agents = NULL;
    session->agent_count = session->agent_room = 0;
    KC_ProcFree(&session->git);
    KC_ProcFree(&session->setup);
    for (int m = 0; m < session->message_count; m++) free(session->messages[m].text);
    session->message_count = 0;
}

// > IMAGES
static bool KC_IsImageName(const char *name, size_t length)
{
    static const char *extensions[] = { ".png", ".jpg", ".jpeg", ".bmp", ".gif", ".qoi", ".tga" };
    for (size_t i = 0; i < sizeof(extensions) / sizeof(extensions[0]); i++) {
        size_t n = strlen(extensions[i]);
        if (length > n && strncasecmp(name + length - n, extensions[i], n) == 0) return true;
    }
    return false;
}

static bool KC_PathStop(char c)
{
    return c == '\0' || c == ' ' || c == '\n' || c == '\t' || c == '(' || c == ')' || c == '[' || c == ']'
        || c == '`' || c == '"' || c == '\'' || c == '<' || c == '>' || c == ',';
}

int KC_SessionImages(const KC_Session *session, char out[][KC_PATH_MAX], int max)
{
    int count = 0;
    for (int m = session->message_count - 1; m >= 0 && count < max; m--) {
        const char *text = session->messages[m].text;
        // The paths of this message in order, then the next older message
        for (const char *p = text; *p != '\0' && count < max; ) {
            if (KC_PathStop(*p)) { p++; continue; }
            const char *start = p;
            while (!KC_PathStop(*p)) p++;
            size_t length = (size_t)(p - start);
            while (length > 0 && (start[length - 1] == '.' || start[length - 1] == ':')) length--;
            if (!KC_IsImageName(start, length) || length >= KC_PATH_MAX - 8) continue;
            if (length > 7 && strncmp(start, "file://", 7) == 0) { start += 7; length -= 7; }
            char path[2 * KC_PATH_MAX];
            if (start[0] == '/') snprintf(path, sizeof(path), "%.*s", (int)length, start);
            else snprintf(path, sizeof(path), "%s/%.*s", session->dir, (int)length, start);
            if (strlen(path) >= KC_PATH_MAX || access(path, R_OK) != 0) continue;
            bool seen = false;
            for (int i = 0; i < count && !seen; i++) seen = strcmp(out[i], path) == 0;
            if (!seen) snprintf(out[count++], KC_PATH_MAX, "%s", path);
        }
    }
    return count;
}
// < IMAGES

// > OUTBOX
const KC_Session *KC_SessionPlan(const KC_Session *list, int count)
{
    const KC_Session *best = NULL;
    for (int i = 0; i < count; i++) {
        if (!list[i].limit_hours.known && !list[i].limit_week.known) continue;
        if (best == NULL || list[i].limits_at > best->limits_at) best = &list[i];
    }
    return best;
}

long KC_SessionLimitWake(const KC_Session *session, const KC_Session *plan)
{
    if (session->limit_stop <= 0 || plan == NULL) return 0;
    const KC_Limit *limit = plan->limit_week.known && plan->limit_week.used >= 99.5f ? &plan->limit_week : &plan->limit_hours;
    // A reset from before the stop is of a window already over: not this one
    return limit->known && limit->resets > session->limit_stop ? limit->resets : 0;
}

bool KC_SessionOutboxPut(KC_Session *session, const char *text)
{
    if (session->outbox_state != EKC_Outbox_Empty && session->outbox_state != EKC_Outbox_Failed) return false;
    if (text[0] == '\0' || strlen(text) >= sizeof(session->outbox)) return false;
    snprintf(session->outbox, sizeof(session->outbox), "%s", text);
    session->outbox_state   = EKC_Outbox_Queued;
    session->outbox_enters  = 0;
    session->dirty          = true;
    return true;
}

void KC_SessionOutboxClear(KC_Session *session)
{
    session->outbox[0]      = '\0';
    session->outbox_state   = EKC_Outbox_Empty;
    session->outbox_enters  = 0;
    session->dirty          = true;
}

// What to do with the instruction now: type it, press Enter, or nothing
EKC_OutboxStep KC_SessionOutboxStep(KC_Session *session, bool running, double now)
{
    if (!running) {
        // Claude Code gone: the instruction waits whole for the next one
        if (session->outbox_state == EKC_Outbox_Typed || session->outbox_state == EKC_Outbox_Sent) session->outbox_state = EKC_Outbox_Queued;
        session->claude_ready = false;
        session->claude_since = 0;
        return EKC_OutboxStep_None;
    }
    bool idle = session->state == EKC_Ship_Ready || session->state == EKC_Ship_Waiting;
    switch (session->outbox_state) {
    case EKC_Outbox_Queued: {
        // Not into a dialog (an authorization) nor before Claude Code is up;
        // its SessionStart missed, it is up after a while anyway
        bool up = session->claude_ready || (session->claude_since > 0 && now - session->claude_since > KC_CLAUDE_READY_S);
        if (!up || session->state == EKC_Ship_Permission) return EKC_OutboxStep_None;
        session->outbox_state   = EKC_Outbox_Typed;
        session->outbox_time    = now;
        return EKC_OutboxStep_Type;
    }
    case EKC_Outbox_Typed:
        if (now - session->outbox_time < KC_OUTBOX_ENTER_S) return EKC_OutboxStep_None;
        session->outbox_state   = EKC_Outbox_Sent;
        session->outbox_time    = now;
        session->outbox_enters++;
        return EKC_OutboxStep_Enter;
    case EKC_Outbox_Sent:
        // While Claude Code works it takes it at its pace; idle, it should
        // have arrived: one more Enter (the text may still be in the
        // prompt), then it failed, kept for the user
        if (!idle || now - session->outbox_time < KC_OUTBOX_CONFIRM_S) return EKC_OutboxStep_None;
        if (session->outbox_enters >= 2) { session->outbox_state = EKC_Outbox_Failed; return EKC_OutboxStep_None; }
        session->outbox_time = now;
        session->outbox_enters++;
        return EKC_OutboxStep_Enter;
    default:
        return EKC_OutboxStep_None;
    }
}
// < OUTBOX
// < EVENTS

// > COMMANDER
// The directory of a session: events/, status.json, and a commander's files
static bool KC_SessionOwnPath(const KC_Session *session, const char *file, char *out, size_t size)
{
    char name[96];
    snprintf(name, sizeof(name), "sessions/%s/%s", session->id, file);
    return KC_ConfigPath(name, out, size);
}

// A cell of fleet.md: one line, without the table's bars, cut to whole characters
static void KC_FleetCell(const char *text, char *out, size_t size)
{
    size_t at = 0;
    for (const char *p = text; *p != '\0' && at + 1 < size; p++) out[at++] = *p == '|' || *p == '\n' || *p == '\r' ? ' ' : *p;
    if (at + 1 == size) while (at > 0 && ((unsigned char)out[at - 1] & 0xC0) == 0x80) at--;
    if (at > 0 && (unsigned char)out[at - 1] >= 0xC0) at--;
    out[at] = '\0';
}

bool KC_SessionWriteFleet(KC_Session *commander, const KC_Session *list, int count)
{
    char path[KC_PATH_MAX];
    if (!KC_SessionOwnPath(commander, "fleet.md", path, sizeof(path))) return false;
    KC_Text out = { 0 };
    KC_TextAdd(&out, "# The fleet, as Kairos Commander knows it\n\n"
        "| id | name | state | hangar | context | tasks | uncommitted | integrate | branch | directory | task |\n|---|---|---|---|---|---|---|---|---|---|---|\n");
    for (int i = 0; i < count; i++) {
        const KC_Session *ship = &list[i];
        char name[48], task[160], context[16] = "?", tasks[32] = "?", changes[64] = "?";
        int done, total;
        KC_FleetCell(ship->name, name, sizeof(name));
        KC_FleetCell(ship->prompt, task, sizeof(task));
        if (ship->ctx_known) snprintf(context, sizeof(context), "%d%%", (int)ship->ctx_percent);
        KC_SessionProgress(ship, &done, &total);
        if (total > 0) snprintf(tasks, sizeof(tasks), "%d/%d OK, %d%%", done, total, KC_SessionPercent(ship));
        if (ship->git_ok) snprintf(changes, sizeof(changes), "%d files +%d -%d", ship->files, ship->added, ship->deleted);
        KC_TextAdd(&out, "| %.8s | %s%s | %s%s | %s | %s | %s | %s | %s | %s | %s | %s |\n", ship->id, name,
            strcmp(ship->id, commander->id) == 0 ? " (you)" : ship->commander ? " (commander)" : "",
            KC_ShipStateName(ship->state), ship->message_count == 0 ? ", no conversation yet" : "",
            ship->hangar ? "yes" : "no", context, tasks, changes,
            !KC_SessionCanIntegrate(ship) ? "-" : ship->integrate ? "on" : "off", ship->branch, ship->dir, task);
    }
    KC_TextAdd(&out, "\n## Orders\n\n%s", commander->orders_done[0] ? commander->orders_done : "None yet\n");
    if (out.text == NULL) return false;
    uint64_t hash = KC_Hash(out.text, out.length);
    bool ok = hash == commander->fleet_hash || KC_WriteFileAtomic(path, out.text);
    if (ok) commander->fleet_hash = hash;
    free(out.text);
    return ok;
}

bool KC_SessionNextOrder(const KC_Session *commander, char *out, size_t size)
{
    char directory[KC_PATH_MAX], path[KC_PATH_MAX + 300], first[256] = "";
    if (!KC_SessionOwnPath(commander, "orders", directory, sizeof(directory))) return false;
    DIR *dir = opendir(directory);
    if (dir == NULL) return false;
    struct stat info;
    struct timespec oldest = { 0 };
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.') continue;
        snprintf(path, sizeof(path), "%s/%s", directory, entry->d_name);
        if (stat(path, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size == 0) continue;
        if (first[0] != '\0' && (info.st_mtim.tv_sec > oldest.tv_sec
            || (info.st_mtim.tv_sec == oldest.tv_sec && info.st_mtim.tv_nsec >= oldest.tv_nsec))) continue;
        oldest = info.st_mtim;
        snprintf(first, sizeof(first), "%s", entry->d_name);
    }
    closedir(dir);
    if (first[0] == '\0') return false;
    snprintf(path, sizeof(path), "%s/%s", directory, first);
    FILE *file = fopen(path, "r");
    if (file == NULL) return false;
    size_t got = fread(out, 1, size - 1, file);
    fclose(file);
    out[got] = '\0';
    // Without its last line's end it may be half written: a second later it is whole
    if (got == 0 || (out[got - 1] != '\n' && time(NULL) - oldest.tv_sec < 2)) return false;
    return unlink(path) == 0;
}

void KC_SessionOrderDone(KC_Session *commander, const char *format, ...)
{
    char line[160];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    // The oldest lines make room
    while (strlen(commander->orders_done) + strlen(line) + 4 > sizeof(commander->orders_done)) {
        char *next = strchr(commander->orders_done, '\n');
        if (next == NULL) { commander->orders_done[0] = '\0'; break; }
        memmove(commander->orders_done, next + 1, strlen(next + 1) + 1);
    }
    size_t length = strlen(commander->orders_done);
    snprintf(commander->orders_done + length, sizeof(commander->orders_done) - length, "- %s\n", line);
    commander->next_fleet = 0;
}

bool KC_SessionWorn(const KC_Session *session, long tokens, long cold, long now)
{
    if (tokens > 0 && cold > 0 && cold < tokens && session->usage.answered > 0 && now - session->usage.answered > KC_CACHE_S) tokens = cold;
    // Two instructions at least: one whose context starts that big is not relieved at each
    int told = 0;
    for (int m = 0; m < session->message_count; m++) told += session->messages[m].from_user;
    return session->commander && tokens > 0 && session->ctx_known && session->ctx_tokens >= tokens && told >= 2
        && session->outbox_state == EKC_Outbox_Empty && !session->setup.running && access(session->dir, F_OK) == 0
        && (session->state == EKC_Ship_Waiting || session->state == EKC_Ship_Ready || session->state == EKC_Ship_Dormant || session->state == EKC_Ship_Launching);
}

bool KC_SessionRelieve(KC_Session *session, const KC_Session *old, const char *name, const char *prompt)
{
    char path[KC_PATH_MAX];
    KC_SessionInit(session, old->repo, name, prompt);
    session->commander  = true;
    session->worktree   = old->worktree;
    session->state      = EKC_Ship_Launching;
    snprintf(session->dir, sizeof(session->dir), "%s", old->dir);
    snprintf(session->branch, sizeof(session->branch), "%s", old->branch);
    // Its events directory makes the session's
    if (!KC_SessionEventsDir(session, path, sizeof(path)) || !KC_SessionOwnPath(session, "previous.md", path, sizeof(path))) return false;
    KC_Text out = { 0 };
    KC_TextAdd(&out, "# The end of the conversation of %s, the commander before you\n", old->name);
    for (int m = 0; m < old->message_count; m++)
        KC_TextAdd(&out, "\n## %s\n\n%s\n", old->messages[m].from_user ? "The user" : "The commander", old->messages[m].text);
    bool ok = out.text != NULL && KC_WriteFileAtomic(path, out.text);
    free(out.text);
    return ok;
}

int KC_SessionFind(const KC_Session *list, int count, const char *target)
{
    int found = -1;
    size_t length = strlen(target);
    if (length == 0) return -1;
    for (int i = 0; i < count; i++) {
        bool match = strcasecmp(list[i].name, target) == 0 || (length >= 4 && strncasecmp(list[i].id, target, length) == 0);
        if (match && found >= 0) return -1;
        if (match) found = i;
    }
    return found;
}

bool KC_SessionCalledCommander(const KC_Session *session)
{
    static const char *words[] = { "commander", "comandante", "commandante" };
    const char *line = session->prompt + strspn(session->prompt, " \n");
    size_t length = strcspn(line, "\n");
    while (length > 0 && strchr(" .,:!", line[length - 1]) != NULL) length--;
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++)
        if (strcasecmp(session->name, words[i]) == 0 || (length == strlen(words[i]) && strncasecmp(line, words[i], length) == 0)) return true;
    return false;
}
// < COMMANDER

// > STORAGE
// sessions.ini: a [session N] section per session. Line breaks in the
// messages are kept as "\n".
static void KC_IniEscape(const char *text, char *out, size_t size)
{
    size_t at = 0;
    for (const char *p = text; *p != '\0' && at + 3 < size; p++) {
        if (*p == '\n')         { out[at++] = '\\'; out[at++] = 'n'; }
        else if (*p == '\\')    { out[at++] = '\\'; out[at++] = '\\'; }
        else if (*p != '\r')    out[at++] = *p;
    }
    out[at] = '\0';
}

// The escaped text on the heap: at most twice as long
static char *KC_IniEscapeDup(const char *text)
{
    size_t size = 2 * strlen(text) + 1;
    char *out = malloc(size);
    if (out != NULL) KC_IniEscape(text, out, size);
    return out;
}

static void KC_IniUnescape(const char *text, char *out, size_t size)
{
    size_t at = 0;
    for (const char *p = text; *p != '\0' && at + 1 < size; p++) {
        if (*p == '\\' && p[1] == 'n')       { out[at++] = '\n'; p++; }
        else if (*p == '\\' && p[1] == '\\') { out[at++] = '\\'; p++; }
        else out[at++] = *p;
    }
    out[at] = '\0';
}

typedef struct {
    KC_Session      *list;
    int             count;
    char            section[64];
} KC_SessionsReading;

static void KC_SessionsEntry(const char *section, const char *key, const char *value, void *user)
{
    KC_SessionsReading *reading = user;
    if (strncmp(section, "session", 7) != 0) return;
    if (strcmp(section, reading->section) != 0) {
        if (reading->count == KC_MAX_SESSIONS) return;
        snprintf(reading->section, sizeof(reading->section), "%s", section);
        KC_Session *session = &reading->list[reading->count++];
        memset(session, 0, sizeof(*session));
        session->term       = -1;
        session->git.pid    = -1;
        session->setup.pid  = -1;
        session->git.fd     = -1;
        session->setup.fd   = -1;
        session->state      = EKC_Ship_Dormant;
        session->integrate  = true;
        session->own        = -1;
    }
    KC_Session *session = &reading->list[reading->count - 1];
    size_t size = strlen(value) + 1;
    char *text = malloc(size);
    if (text == NULL) return;
    KC_IniUnescape(value, text, size);
    if (strcmp(key, "id") == 0)             snprintf(session->id, sizeof(session->id), "%s", text);
    else if (strcmp(key, "name") == 0)      snprintf(session->name, sizeof(session->name), "%s", text);
    else if (strcmp(key, "repo") == 0)      snprintf(session->repo, sizeof(session->repo), "%s", text);
    else if (strcmp(key, "dir") == 0)       snprintf(session->dir, sizeof(session->dir), "%s", text);
    else if (strcmp(key, "branch") == 0)    snprintf(session->branch, sizeof(session->branch), "%s", text);
    else if (strcmp(key, "prompt") == 0 || strcmp(key, "mission") == 0) snprintf(session->prompt, sizeof(session->prompt), "%s", text);
    else if (strcmp(key, "worktree") == 0)  session->worktree = atoi(text) != 0;
    else if (strcmp(key, "started") == 0)   session->started = atoi(text) != 0;
    else if (strcmp(key, "hull") == 0)      session->hull = atoi(text) % 3;
    else if (strcmp(key, "hangar") == 0)    session->hangar = atoi(text) != 0;
    else if (strcmp(key, "hangar_at") == 0) session->hangar_at = atol(text);
    else if (strcmp(key, "integrate") == 0) session->integrate = atoi(text) != 0;
    else if (strcmp(key, "commander") == 0) session->commander = atoi(text) != 0;
    else if (strcmp(key, "parked") == 0)    session->parked = atoi(text) != 0;
    else if (strcmp(key, "unread") == 0)    session->unread = atoi(text) != 0;
    else if (strcmp(key, "limit_stop") == 0) session->limit_stop = atol(text);
    else if (strcmp(key, "summary") == 0)   snprintf(session->summary, sizeof(session->summary), "%s", text);
    else if ((strcmp(key, "task") == 0 || strcmp(key, "subtask") == 0) && session->task_count < KC_MAX_TASKS) {
        // state|id|text|active
        KC_Task *task = &session->tasks[session->task_count++];
        char *fields[4] = { text, NULL, NULL, NULL };
        for (int i = 1; i < 4; i++) {
            fields[i] = fields[i - 1] ? strchr(fields[i - 1], '|') : NULL;
            if (fields[i] != NULL) *fields[i]++ = '\0';
        }
        int state = atoi(fields[0]);
        task->state = state >= EKC_Task_Pending && state <= EKC_Task_Failed ? (EKC_Task)state : EKC_Task_Pending;
        task->sub   = key[0] == 's';
        snprintf(task->id, sizeof(task->id), "%s", fields[1] ? fields[1] : "");
        snprintf(task->text, sizeof(task->text), "%s", fields[2] ? fields[2] : "");
        snprintf(task->active, sizeof(task->active), "%s", fields[3] ? fields[3] : "");
    } else if (strcmp(key, "message") == 0 && strlen(text) > 2) {
        KC_SessionMessage(session, text[0] == 'u', text + 2);
    } else if (strcmp(key, "context") == 0) {
        // percent|tokens|size
        float percent = 0;
        long tokens = 0, size = 0;
        if (sscanf(text, "%f|%ld|%ld", &percent, &tokens, &size) == 3) {
            session->ctx_known = true; session->ctx_percent = percent; session->ctx_tokens = tokens; session->ctx_size = size;
        }
    } else if (strcmp(key, "usage") == 0) {
        // offset|new|cached|out|cost before|cost|the last answer
        KC_Usage usage = { 0 };
        if (sscanf(text, "%ld|%ld|%ld|%ld|%lf|%lf|%63s", &usage.offset, &usage.fresh, &usage.cached, &usage.out,
                &usage.cost_before, &usage.cost, usage.last) >= 6) session->usage = usage;
    } else if (strcmp(key, "answered") == 0) {
        session->usage.answered = atol(text);      // After usage
    } else if (strcmp(key, "subagent") == 0) {
        // offset|the last answer (- without one)|file
        long offset;
        char last[KC_USAGE_ID], name[KC_USAGE_NAME];
        if (sscanf(text, "%ld|%63[^|]|%159[^\n]", &offset, last, name) == 3) {
            KC_UsageAgentFile *agent = KC_UsageAddAgent(session, name);
            if (agent != NULL) {
                agent->offset = offset;
                if (strcmp(last, "-") != 0) snprintf(agent->last, sizeof(agent->last), "%s", last);
            }
        }
    } else if (strcmp(key, "outbox") == 0 && text[0] != '\0') {
        // An instruction that had not arrived: it goes the next time
        KC_SessionOutboxPut(session, text);
    }
    free(text);
}

bool KC_SessionsLoad(KC_Session *list, int *count)
{
    char path[KC_PATH_MAX];
    KC_SessionsReading reading = { list, 0, "" };
    *count = 0;
    if (!KC_ConfigPath("sessions.ini", path, sizeof(path))) return false;
    bool ok = KC_IniRead(path, KC_SessionsEntry, &reading);
    // A session without its directory cannot go on
    *count = 0;
    for (int i = 0; i < reading.count; i++) {
        if (list[i].id[0] == '\0' || list[i].dir[0] == '\0') continue;
        list[i].commander |= KC_SessionCalledCommander(&list[i]);
        if (*count != i) list[*count] = list[i];
        (*count)++;
    }
    return ok;
}

bool KC_SessionsSave(const KC_Session *list, int count)
{
    char path[KC_PATH_MAX];
    if (!KC_ConfigPath("sessions.ini", path, sizeof(path))) return false;
    KC_Text out = { 0 };
    KC_TextAdd(&out, "# Kairos Commander sessions: each one a Claude Code session and its worktree\n");
    for (int i = 0; i < count; i++) {
        const KC_Session *session = &list[i];
        char *text = KC_IniEscapeDup(session->prompt);
        KC_TextAdd(&out, "\n[session %d]\nid = %s\nname = %s\nrepo = %s\ndir = %s\nbranch = %s\nprompt = %s\nworktree = %d\nstarted = %d\nhull = %d\nhangar = %d\nintegrate = %d\ncommander = %d\nparked = %d\nhangar_at = %ld\n",
            i, session->id, session->name, session->repo, session->dir, session->branch, text ? text : "",
            session->worktree, session->started, session->hull, session->hangar, session->integrate, session->commander, session->parked, session->hangar_at);
        free(text);
        for (int t = 0; t < session->task_count; t++) {
            const KC_Task *task = &session->tasks[t];
            char task_text[400];
            snprintf(task_text, sizeof(task_text), "%s", task->text);
            for (char *p = task_text; *p; p++) if (*p == '|' || *p == '\n') *p = ' ';
            size_t length = strlen(task_text);
            snprintf(task_text + length, sizeof(task_text) - length, "|%s", task->active);
            for (char *p = task_text + length + 1; *p; p++) if (*p == '|' || *p == '\n') *p = ' ';
            KC_TextAdd(&out, "%s = %d|%s|%s\n", task->sub ? "subtask" : "task", (int)task->state, task->id, task_text);
        }
        for (int m = 0; m < session->message_count; m++) {
            text = KC_IniEscapeDup(session->messages[m].text);
            if (text != NULL) KC_TextAdd(&out, "message = %c|%s\n", session->messages[m].from_user ? 'u' : 'a', text);
            free(text);
        }
        if (session->limit_stop > 0) KC_TextAdd(&out, "limit_stop = %ld\n", session->limit_stop);
        if (session->unread) KC_TextAdd(&out, "unread = 1\n");
        if (session->summary[0] != '\0') {
            text = KC_IniEscapeDup(session->summary);
            if (text != NULL) KC_TextAdd(&out, "summary = %s\n", text);
            free(text);
        }
        if (session->ctx_known)
            KC_TextAdd(&out, "context = %.1f|%ld|%ld\n", session->ctx_percent, session->ctx_tokens, session->ctx_size);
        const KC_Usage *usage = &session->usage;
        if (usage->offset > 0 || KC_SessionCost(session) > 0)
            KC_TextAdd(&out, "usage = %ld|%ld|%ld|%ld|%.17g|%.17g|%s\n", usage->offset, usage->fresh, usage->cached, usage->out,
                usage->cost_before, usage->cost, usage->last);
        if (usage->answered > 0) KC_TextAdd(&out, "answered = %ld\n", usage->answered);
        for (int a = 0; a < session->agent_count; a++) {
            const KC_UsageAgentFile *agent = &session->agents[a];
            KC_TextAdd(&out, "subagent = %ld|%s|%s\n", agent->offset, agent->last[0] ? agent->last : "-", agent->name);
        }
        if (session->outbox_state != EKC_Outbox_Empty) {
            text = KC_IniEscapeDup(session->outbox);
            if (text != NULL) KC_TextAdd(&out, "outbox = %s\n", text);
            free(text);
        }
    }
    bool ok = out.text != NULL && KC_WriteFileAtomic(path, out.text);
    free(out.text);
    return ok;
}
// < STORAGE
// < SESSION
#endif
// < MODULE: SESSION
