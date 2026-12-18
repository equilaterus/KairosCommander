#include <ctype.h>
// Session tests: Claude Code's hook events as they come (JSON), the hook
// command itself run by a real shell, a real git worktree and its status,
// and sessions.ini, on a temporary configuration and repository
#define IMPLEMENT_ALL 1
#include "_session.h"
#include "_sync.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); failures++; } } while (0)

static char base[256], repo[512];

static double Now(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

static int Run(const char *command)
{
    return system(command);
}

static void TestJson(void)
{
    const char *json = "{\"a\": 1, \"b\" : {\"c\":[1, {\"d\":\"x\"}], \"e\":\"q\\\"\\n\\u00f1\\ud83d\\ude80\"}, \"f\":\"tail\"}";
    char text[64];
    CHECK(KC_JsonField(json, "f", text, sizeof(text)) && strcmp(text, "tail") == 0);
    const char *b = KC_JsonGet(json, "b");
    CHECK(b != NULL && KC_JsonField(b, "e", text, sizeof(text)) && strcmp(text, "q\"\n\xc3\xb1\xf0\x9f\x9a\x80") == 0);
    const char *item = KC_JsonFirst(KC_JsonGet(b, "c"));
    CHECK(item != NULL && *item == '1');
    item = KC_JsonNext(item);
    CHECK(item != NULL && KC_JsonField(item, "d", text, sizeof(text)) && strcmp(text, "x") == 0);
    CHECK(KC_JsonNext(item) == NULL);
    CHECK(KC_JsonGet(json, "missing") == NULL);
    CHECK(KC_JsonGet(b, "f") == NULL);          // Not at that level
    // Cut to the buffer, whole characters only
    CHECK(KC_JsonString("\"\xc3\xb1\xc3\xb1\xc3\xb1\"", text, 6) && strcmp(text, "\xc3\xb1\xc3\xb1") == 0);
}

// An instruction reaches Claude Code only when it is up and without a dialog,
// its Enter apart from its text, and stays until UserPromptSubmit says it
// arrived
static void TestOutbox(void)
{
    KC_Session session;
    memset(&session, 0, sizeof(session));
    session.state = EKC_Ship_Launching;
    CHECK(KC_SessionOutboxPut(&session, "first line\nsecond"));
    CHECK(!KC_SessionOutboxPut(&session, "another"));                   // One at a time, nothing replaced
    CHECK(KC_SessionOutboxStep(&session, true, 1.0) == EKC_OutboxStep_None);   // Not started yet
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"SessionStart\",\"source\":\"resume\"}");
    CHECK(session.claude_ready);
    CHECK(KC_SessionOutboxStep(&session, true, 2.0) == EKC_OutboxStep_Type);
    CHECK(KC_SessionOutboxStep(&session, true, 2.1) == EKC_OutboxStep_None);   // Enter a moment later
    CHECK(KC_SessionOutboxStep(&session, true, 2.4) == EKC_OutboxStep_Enter);
    CHECK(session.outbox_state == EKC_Outbox_Sent);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"first line\\nsecond\"}");
    CHECK(session.outbox_state == EKC_Outbox_Empty && session.outbox[0] == '\0');
    CHECK(session.message_count == 1 && strcmp(session.messages[0].text, "first line\nsecond") == 0);

    // Not into an authorization dialog: it waits for the answer
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PermissionRequest\",\"tool_name\":\"Bash\",\"tool_input\":{\"command\":\"ls\"}}");
    CHECK(KC_SessionOutboxPut(&session, "next"));
    CHECK(KC_SessionOutboxStep(&session, true, 3.0) == EKC_OutboxStep_None);
    KC_SessionOutboxClear(&session);

    // Nor into a question of its (AskUserQuestion): the dialog would take it
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"AskUserQuestion\",\"tool_input\":{\"questions\":["
        "{\"question\":\"Which color?\",\"options\":[{\"label\":\"Red\"},{\"label\":\"Blue\"}]},{\"question\":\"Size?\"}]}}");
    CHECK(session.state == EKC_Ship_Permission && session.question && strcmp(session.permission, "Which color? (+1)") == 0);
    CHECK(KC_SessionWaitsForUser(&session));
    CHECK(KC_SessionOutboxPut(&session, "next"));
    CHECK(KC_SessionOutboxStep(&session, true, 3.0) == EKC_OutboxStep_None);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"Notification\",\"notification_type\":\"idle_prompt\",\"message\":\"waiting\"}");
    CHECK(session.question && KC_SessionOutboxStep(&session, true, 3.0) == EKC_OutboxStep_None);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PostToolUse\",\"tool_name\":\"AskUserQuestion\"}");
    CHECK(session.state == EKC_Ship_Working && !session.question && session.permission[0] == '\0');
    // Asked as an authorization it is still a question; another tool's is not
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PermissionRequest\",\"tool_name\":\"AskUserQuestion\",\"tool_input\":{}}");
    CHECK(session.question && strcmp(session.permission, "A question") == 0);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PermissionRequest\",\"tool_name\":\"Bash\",\"tool_input\":{\"command\":\"ls\"}}");
    CHECK(!session.question && strcmp(session.permission, "Bash ls") == 0);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"ok\"}");
    CHECK(KC_SessionOutboxStep(&session, true, 3.1) == EKC_OutboxStep_Type);
    CHECK(KC_SessionOutboxStep(&session, true, 3.5) == EKC_OutboxStep_Enter);
    // Idle and nothing arrived: Enter once more, then it failed, kept
    CHECK(KC_SessionOutboxStep(&session, true, 3.5 + KC_OUTBOX_CONFIRM_S + 0.1) == EKC_OutboxStep_Enter);
    CHECK(KC_SessionOutboxStep(&session, true, 3.6 + 2 * KC_OUTBOX_CONFIRM_S + 0.1) == EKC_OutboxStep_None);
    CHECK(session.outbox_state == EKC_Outbox_Failed && strcmp(session.outbox, "next") == 0);

    // No SessionStart (a hook missed): up after KC_CLAUDE_READY_S anyway
    KC_Session quiet;
    memset(&quiet, 0, sizeof(quiet));
    quiet.state = EKC_Ship_Launching;
    quiet.claude_since = 10;
    CHECK(KC_SessionOutboxPut(&quiet, "hello"));
    CHECK(KC_SessionOutboxStep(&quiet, true, 12) == EKC_OutboxStep_None);
    CHECK(KC_SessionOutboxStep(&quiet, true, 10 + KC_CLAUDE_READY_S + 1) == EKC_OutboxStep_Type);

    // Claude Code exits on the way: the instruction waits for the next one
    CHECK(KC_SessionOutboxPut(&session, "again"));
    CHECK(KC_SessionOutboxStep(&session, true, 50) == EKC_OutboxStep_Type);
    CHECK(KC_SessionOutboxStep(&session, false, 50.1) == EKC_OutboxStep_None);
    CHECK(session.outbox_state == EKC_Outbox_Queued && !session.claude_ready);

    // The images its messages name, that exist: newest first, each once
    char images[8][KC_PATH_MAX];
    snprintf(session.dir, sizeof(session.dir), "%s", base);
    char shot[700];
    snprintf(shot, sizeof(shot), "%s/shot.png", base);
    FILE *png = fopen(shot, "w");
    fputs("x", png);
    fclose(png);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"See [the shot](shot.png) and missing.png.\"}");
    char named[900], named_json[1200];
    snprintf(named, sizeof(named), "Again: `%s`, and /no/such.jpg", shot);
    snprintf(named_json, sizeof(named_json), "{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"%s\"}", named);
    KC_SessionApplyEvent(&session, named_json);
    CHECK(KC_SessionImages(&session, images, 8) == 1 && strcmp(images[0], shot) == 0);

    // A long answer, whole: never cut
    static char text[7000], json[7200];
    for (int i = 0; i < 6000; i++) text[i] = i % 100 == 99 ? 'x' : 'a' + i % 26;
    text[6000] = '\0';
    snprintf(json, sizeof(json), "{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"%s\"}", text);
    KC_SessionApplyEvent(&session, json);
    CHECK(strcmp(session.messages[session.message_count - 1].text, text) == 0);
    KC_SessionFree(&session);
}

static void TestEvents(void)
{
    KC_Session session;
    memset(&session, 0, sizeof(session));
    session.state = EKC_Ship_Launching;
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"SessionStart\",\"source\":\"startup\"}");
    CHECK(session.state == EKC_Ship_Ready && session.started);
    CHECK(!KC_SessionWaitsForUser(&session));       // Told nothing: nothing to say
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"Add a test\"}");
    CHECK(session.state == EKC_Ship_Working && session.message_count == 1 && session.messages[0].from_user);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"TodoWrite\",\"tool_input\":{\"todos\":["
        "{\"content\":\"Write a.c\",\"status\":\"completed\",\"activeForm\":\"Writing a.c\"},"
        "{\"content\":\"Write b.c\",\"status\":\"in_progress\",\"activeForm\":\"Writing b.c\"},"
        "{\"content\":\"Run tests\",\"status\":\"pending\",\"activeForm\":\"Running tests\"}]}}");
    int done, total;
    KC_SessionProgress(&session, &done, &total);
    CHECK(total == 3 && done == 1);
    CHECK(strcmp(KC_SessionCurrentTask(&session), "Writing b.c") == 0);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"Edit\",\"tool_input\":{\"file_path\":\"/p/src/b.c\",\"old_string\":\"x\"}}");
    CHECK(strcmp(session.activity, "Edit b.c") == 0);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PermissionRequest\",\"tool_name\":\"Bash\",\"tool_input\":{\"command\":\"make test\"}}");
    CHECK(session.state == EKC_Ship_Permission && strcmp(session.permission, "Bash make test") == 0);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PostToolUse\",\"tool_name\":\"Bash\",\"tool_input\":{}}");
    CHECK(session.state == EKC_Ship_Working && session.permission[0] == '\0');
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"Done:\\nall green\"}");
    CHECK(session.state == EKC_Ship_Waiting && session.message_count == 2 && strcmp(session.messages[1].text, "Done:\nall green") == 0);
    // Waits for the user while its answer is not read, or its tasks are not done
    CHECK(session.unread && KC_SessionWaitsForUser(&session));
    session.unread = false;
    CHECK(KC_SessionWaitsForUser(&session));
    for (int i = 0; i < session.task_count; i++) session.tasks[i].state = EKC_Task_Done;
    CHECK(!KC_SessionWaitsForUser(&session));
    // A commander, read, and back after a restart: nothing to do or say
    session.commander = true;
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"SessionStart\",\"source\":\"resume\"}");
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"Notification\",\"notification_type\":\"idle_prompt\",\"message\":\"Claude is waiting\"}");
    CHECK(session.state == EKC_Ship_Waiting && !KC_SessionWaitsForUser(&session));
    // A ship in a worktree: until it is done
    session.commander = false;
    session.worktree  = true;
    CHECK(KC_SessionWaitsForUser(&session));
    session.git_ok = true;
    CHECK(!KC_SessionWaitsForUser(&session));
    session.commander = false;
    session.worktree  = false;
    session.git_ok    = false;

    // The task tools of interactive Claude Code: numbered from 1
    memset(&session, 0, sizeof(session));
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"TaskCreate\",\"tool_input\":{\"subject\":\"One\",\"activeForm\":\"Doing one\"}}");
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"TaskCreate\",\"tool_input\":{\"subject\":\"Two\"}}");
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"TaskUpdate\",\"tool_input\":{\"taskId\":\"1\",\"status\":\"completed\"}}");
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"TaskUpdate\",\"tool_input\":{\"taskId\":\"2\",\"status\":\"in_progress\"}}");
    KC_SessionProgress(&session, &done, &total);
    CHECK(total == 2 && done == 1 && session.tasks[1].state == EKC_Task_Active);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"Notification\",\"notification_type\":\"permission_prompt\",\"message\":\"Claude needs your permission to use Bash\"}");
    CHECK(session.state == EKC_Ship_Permission && strstr(session.permission, "Bash") != NULL);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"SessionEnd\",\"reason\":\"exit\"}");
    CHECK(session.state == EKC_Ship_Dormant);
}

// A turn the plan's limit stopped (StopFailure rate_limit) and when it may go
// on: only after a reset Claude Code's status line tells, of the limit used up
static void TestLimitStop(void)
{
    KC_Session session, plan;
    memset(&session, 0, sizeof(session));
    memset(&plan, 0, sizeof(plan));
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"Go\"}");
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"StopFailure\",\"error\":\"server_error\",\"last_assistant_message\":\"API Error: overloaded\"}");
    CHECK(session.state == EKC_Ship_Waiting && session.limit_stop == 0 && strcmp(session.activity, "Stopped: server_error") == 0);
    long before = (long)time(NULL);
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"StopFailure\",\"error\":\"rate_limit\",\"error_details\":\"429\",\"last_assistant_message\":\"API Error: Rate limit reached\"}");
    CHECK(session.state == EKC_Ship_Waiting && session.limit_stop >= before);
    CHECK(strcmp(session.messages[session.message_count - 1].text, "API Error: Rate limit reached") == 0);
    long stop = session.limit_stop;
    CHECK(KC_SessionLimitWake(&session, NULL) == 0);
    CHECK(KC_SessionPlan(&plan, 1) == NULL);
    plan.limit_hours = (KC_Limit){ true, 100, stop - 60 };
    CHECK(KC_SessionPlan(&plan, 1) == &plan);
    CHECK(KC_SessionLimitWake(&session, &plan) == 0);      // A window already over
    plan.limit_hours.resets = stop + 3600;
    CHECK(KC_SessionLimitWake(&session, &plan) == stop + 3600);
    plan.limit_week = (KC_Limit){ true, 100, stop + 86400 };
    CHECK(KC_SessionLimitWake(&session, &plan) == stop + 86400);   // The week's, used up
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"Go on\"}");
    CHECK(session.limit_stop == 0 && KC_SessionLimitWake(&session, &plan) == 0);
}

// Waits for the session's git commands (real processes) with a time limit
static void PollUntil(KC_Session *session, bool (*done)(KC_Session *), double seconds)
{
    double end = Now() + seconds;
    while (!done(session) && Now() < end) {
        KC_SessionPoll(session, Now());
        usleep(5000);
    }
}

static bool SetupDone(KC_Session *session) { return !session->setup.running && session->setup.pid <= 0; }
// Both changes: a git already running may have seen only one of them
static bool GitDone(KC_Session *session)   { return session->git_ok && session->files == 2; }
static bool GitRead(KC_Session *session)    { return session->next_git > 0 && !session->git.running; }
static bool EventsRead(KC_Session *session) { return session->events > 0; }

// A hook of report.sh as Claude Code runs it; its exit code
static int Report(const char *directory, const char *event, const char *json)
{
    char command[2 * KC_PATH_MAX + 600];
    snprintf(command, sizeof(command), "printf '%%s' '%s' | sh '%s/report.sh' %s >'%s/out' 2>&1", json, directory, event, base);
    int status = system(command);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// What the last hook said
static void Said(char *out, size_t size)
{
    char path[600];
    snprintf(path, sizeof(path), "%s/out", base);
    FILE *file = fopen(path, "r");
    size_t got = file != NULL ? fread(out, 1, size - 1, file) : 0;
    if (file != NULL) fclose(file);
    out[got] = '\0';
}

// A ship has to report its tasks: what it is told, the hook that refuses to
// go on without them, and the list it writes
static void TestReport(KC_Session *session, const char *settings, const char *system_prompt)
{
    char directory[KC_PATH_MAX], path[KC_PATH_MAX + 32], text[256], json[512];
    KC_SessionEventsDir(session, directory, sizeof(directory));
    *strrchr(directory, '/') = '\0';
    snprintf(path, sizeof(path), "%s/tasks.md", directory);
    CHECK(strstr(system_prompt, path) != NULL && strstr(system_prompt, "{SESSION}") == NULL);
    CHECK(*KC_JsonSkip(settings) == '\0' && strstr(settings, "report.sh' prompt") != NULL && strstr(settings, "report.sh' tool") != NULL);
    CHECK(KC_JsonString(KC_JsonFirst(KC_JsonGet(KC_JsonGet(settings, "permissions"), "allow")), text, sizeof(text)) && strstr(text, "/tasks.md)") != NULL);

    const char *edit = "{\"tool_name\":\"Edit\",\"tool_input\":{\"file_path\":\"/a.c\"}}", *bash = "{\"tool_name\":\"Bash\",\"tool_input\":{}}";
    CHECK(Report(directory, "tool", edit) == 0);        // No instruction yet
    CHECK(Report(directory, "prompt", "{}") == 0);
    CHECK(Report(directory, "tool", edit) == 2);        // Not without its list
    CHECK(Report(directory, "tool", bash) == 0);        // It may look around first
    CHECK(Report(directory, "tool", "{\"agent_id\":\"a1\",\"tool_name\":\"Edit\"}") == 0);
    snprintf(json, sizeof(json), "{\"tool_name\":\"Write\",\"tool_input\":{\"file_path\":\"%s\"}}", path);
    CHECK(Report(directory, "tool", json) == 0);        // The list itself
    FILE *file = fopen(path, "w");
    CHECK(file != NULL);
    fputs("# Plan\n[x] Leer\n- [>] Escribir el men\xc3\xba\n    [x] uno\n    [ ] dos\n[!] Probar: no compila\n[ ] Subir\n[ ]\n", file);
    fclose(file);
    CHECK(Report(directory, "tool", edit) == 0);
    session->next_poll = 0;
    KC_SessionPoll(session, 100.5);
    int done, total, subs;
    KC_SessionProgress(session, &done, &total);
    CHECK(session->task_count == 6 && total == 4 && done == 1 && KC_SessionPercent(session) == 37);     // 1.5 of 4
    CHECK(session->tasks[1].state == EKC_Task_Active && strcmp(session->tasks[1].text, "Escribir el men\xc3\xba") == 0);
    CHECK(KC_TaskSubs(session, 1, &subs) == 2 && subs == 1 && session->tasks[2].sub && !session->tasks[4].sub);
    CHECK(session->tasks[4].state == EKC_Task_Failed && strcmp(KC_TaskStateName(session->tasks[4].state), "FAILED") == 0);
    CHECK(strcmp(KC_SessionCurrentTask(session), "Escribir el men\xc3\xba") == 0);
    // The next instruction asks for it again; looking around has an end, and
    // refusing too
    usleep(20000);
    CHECK(Report(directory, "prompt", "{}") == 0);
    for (int i = 0; i < 7; i++) CHECK(Report(directory, "tool", bash) == 0);
    for (int i = 0; i < 3; i++) CHECK(Report(directory, "tool", bash) == 2);
    CHECK(Report(directory, "tool", edit) == 0);
    // Integrate: told with each instruction, and at the next tool when the
    // user changes it, once
    char said[4096], context[2048];
    CHECK(session->integrate && KC_SessionCanIntegrate(session));
    CHECK(Report(directory, "prompt", "{}") == 0);
    Said(said, sizeof(said));
    CHECK(strstr(said, KC_INTEGRATE_ON) != NULL);
    session->integrate = false;
    CHECK(KC_SessionTellIntegrate(session) && Report(directory, "after", bash) == 0);
    Said(said, sizeof(said));
    KC_JsonField(KC_JsonGet(said, "hookSpecificOutput"), "additionalContext", context, sizeof(context));
    CHECK(strstr(context, KC_INTEGRATE_OFF) != NULL);
    CHECK(Report(directory, "after", json) == 0);
    Said(said, sizeof(said));
    CHECK(said[0] == '\0');
}

static void TestWorktree(void)
{
    char command[2048];
    snprintf(command, sizeof(command),
        "cd '%s' && git init -q && git config user.email t@t && git config user.name t && "
        "printf 'one\\n' > a.txt && git add a.txt && git commit -qm init", repo);
    CHECK(Run(command) == 0);
    KC_Session session;
    CHECK(KC_SessionNew(&session, repo, "Fix the Parser!", "Make it parse"));
    CHECK(session.worktree && session.state == EKC_Ship_Launching);
    CHECK(strncmp(session.branch, "kc/fix-the-parser-", 18) == 0);
    PollUntil(&session, SetupDone, 10);
    snprintf(command, sizeof(command), "%s/a.txt", session.dir);
    CHECK(access(command, F_OK) == 0);
    CHECK(session.state == EKC_Ship_Launching && session.error[0] == '\0');

    // Changes in the worktree show in its status, not in the project's
    snprintf(command, sizeof(command), "cd '%s' && printf 'one\\ntwo\\nthree\\n' > a.txt && printf 'n\\n' > new.txt", session.dir);
    CHECK(Run(command) == 0);
    session.next_git = 0;
    PollUntil(&session, GitDone, 10);
    CHECK(session.files == 2 && session.untracked == 1 && session.added == 2 && session.deleted == 0);
    CHECK(session.changed_count == 2 && strstr(session.changed[0], "a.txt") != NULL);

    // The hook command from the argv, run as Claude Code runs it
    char store[16384];
    char *argv[16];
    int argc = KC_SessionClaudeArgs(&session, store, sizeof(store), argv, 16);
    CHECK(argc == 11 && strcmp(argv[5], "--session-id") == 0 && strcmp(argv[6], session.id) == 0);
    CHECK(strcmp(argv[7], "--append-system-prompt") == 0 && strstr(argv[8], "image") != NULL && strstr(argv[8], "read the AGENTS.md") != NULL);
    CHECK(strcmp(argv[10], "Make it parse") == 0);
    // Without an AGENTS.md it has the base instructions; with one, only that
    CHECK(strstr(argv[8], "This project has no AGENTS.md") != NULL && strstr(argv[8], "Never push to `main`") != NULL);
    static char other[16384];
    char *other_argv[16];
    snprintf(command, sizeof(command), "%s/AGENTS.md", session.dir);
    CHECK(KC_WriteFileAtomic(command, "make\n") && KC_SessionClaudeArgs(&session, other, sizeof(other), other_argv, 16) == argc);
    CHECK(strstr(other_argv[8], "This project has no AGENTS.md") == NULL && strcmp(other_argv[10], "Make it parse") == 0);
    unlink(command);
    const char *hook = strstr(argv[2], "\"command\":\"");
    CHECK(hook != NULL);
    char hook_command[4096];
    KC_JsonString(hook + 10, hook_command, sizeof(hook_command));
    char script[8192];
    snprintf(script, sizeof(script), "printf '%%s' '{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"hi\"}' | sh -c '%s'", hook_command);
    // The command has single quotes: run it from a file instead
    snprintf(command, sizeof(command), "%s/hook.sh", base);
    FILE *file = fopen(command, "w");
    fprintf(file, "%s\n", hook_command);
    fclose(file);
    snprintf(script, sizeof(script), "printf '%%s' '{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"hi\"}' | sh '%s'", command);
    CHECK(Run(script) == 0);
    session.next_poll = 0;
    PollUntil(&session, EventsRead, 5);
    CHECK(session.state == EKC_Ship_Waiting && session.message_count == 1 && strcmp(session.messages[0].text, "hi") == 0);
    char events[KC_PATH_MAX];
    KC_SessionEventsDir(&session, events, sizeof(events));
    snprintf(command, sizeof(command), "test -z \"$(ls -A '%s')\"", events);
    CHECK(Run(command) == 0);       // Read and deleted

    // Done only when its work is committed and in the development branch
    // (the main checkout's): it waits, it has a conversation, its tasks are done
    CHECK(!KC_SessionDone(&session) && KC_SessionWorksAgain(&session));     // Uncommitted
    snprintf(command, sizeof(command), "cd '%s' && git add -A && git -c user.email=t@t -c user.name=t commit -qm work", session.dir);
    CHECK(Run(command) == 0);
    session.next_git = 0;
    PollUntil(&session, GitRead, 10);
    CHECK(session.files == 0 && session.own == 1 && !KC_SessionDone(&session) && KC_SessionWorksAgain(&session));
    snprintf(command, sizeof(command), "cd '%s' && git merge -q --ff-only '%s'", repo, session.branch);
    CHECK(Run(command) == 0);
    session.next_git = 0;
    PollUntil(&session, GitRead, 10);
    CHECK(session.own == 0 && KC_SessionDone(&session) && !KC_SessionWorksAgain(&session));
    KC_SessionApplyTasks(&session, "[x] Parse\n[ ] Test it\n");
    CHECK(!KC_SessionDone(&session));
    KC_SessionApplyTasks(&session, "[x] Parse\n");
    session.commander = true;
    CHECK(!KC_SessionDone(&session));
    session.commander = false;
    CHECK(KC_SessionDone(&session));

    // The status line command, run as Claude Code runs it with its JSON:
    // the context window into the ship
    const char *status = strstr(argv[2], "\"statusLine\"");
    CHECK(status != NULL);
    char status_command[4096];
    KC_JsonField(KC_JsonGet(argv[2], "statusLine"), "command", status_command, sizeof(status_command));
    snprintf(command, sizeof(command), "%s/status.sh", base);
    file = fopen(command, "w");
    fprintf(file, "%s\n", status_command);
    fclose(file);
    snprintf(script, sizeof(script), "printf '%%s' '{\"model\":{\"display_name\":\"Opus\"},\"context_window\":{\"context_window_size\":1000000,"
        "\"current_usage\":{\"input_tokens\":10,\"cache_creation_input_tokens\":90,\"cache_read_input_tokens\":399900},\"used_percentage\":40}}' | sh '%s'", command);
    CHECK(Run(script) == 0);
    session.next_poll = 0;
    KC_SessionPoll(&session, 100);
    CHECK(session.ctx_known && session.ctx_percent == 40 && session.ctx_tokens == 400000 && session.ctx_size == 1000000 && strcmp(session.model, "Opus") == 0);
    // The limits of the plan, when it has them
    CHECK(!session.limit_hours.known && !session.limit_week.known);
    KC_SessionApplyStatus(&session, "{\"rate_limits\":{\"five_hour\":{\"used_percentage\":76,\"resets_at\":1797498000},\"seven_day\":{\"used_percentage\":12.5,\"resets_at\":1797746400}}}");
    CHECK(session.limit_hours.known && session.limit_hours.used == 76 && session.limit_hours.resets == 1797498000);
    CHECK(session.limit_week.known && session.limit_week.used == 12.5f && session.limit_week.resets == 1797746400);
    TestReport(&session, argv[2], argv[8]);
    // Before the first answer it says nothing: the ship keeps what it knew
    KC_SessionApplyStatus(&session, "{\"context_window\":{\"context_window_size\":1000000,\"current_usage\":null,\"used_percentage\":null}}");
    CHECK(session.ctx_known && session.ctx_percent == 40);
    // Resumed only when Claude Code keeps its conversation: started and
    // never prompted, it starts again with its id
    session.started = true;
    argc = KC_SessionClaudeArgs(&session, store, sizeof(store), argv, 16);
    CHECK(argc == 11 && strcmp(argv[5], "--session-id") == 0 && !KC_SessionHasConversation(&session));
    char transcript[2048], mangled[700];
    snprintf(command, sizeof(command), "%s/claude", base);
    setenv("CLAUDE_CONFIG_DIR", command, 1);
    size_t m = 0;
    for (; session.dir[m] && m + 1 < sizeof(mangled); m++) mangled[m] = isalnum((unsigned char)session.dir[m]) ? session.dir[m] : '-';
    mangled[m] = '\0';
    snprintf(transcript, sizeof(transcript), "mkdir -p '%s/projects/%s' && touch '%s/projects/%s/%s.jsonl'", command, mangled, command, mangled, session.id);
    CHECK(Run(transcript) == 0);
    CHECK(KC_SessionHasConversation(&session));
    argc = KC_SessionClaudeArgs(&session, store, sizeof(store), argv, 16);
    CHECK(argc == 9 && strcmp(argv[5], "--resume") == 0);

    // What it has used: the cost of its status line, which a new run may begin again
    KC_SessionApplyStatus(&session, "{\"cost\":{\"total_cost_usd\":1.5}}");
    KC_SessionApplyStatus(&session, "{\"cost\":{\"total_cost_usd\":2}}");
    KC_SessionApplyStatus(&session, "{\"cost\":{\"total_cost_usd\":0.1234567}}");
    CHECK(KC_SessionCost(&session) == 2 + 0.1234567);
    // and the tokens of its transcript, an answer of two blocks counted once; a
    // line longer than a chunk, and one not whole yet
    CHECK(!KC_SessionReadUsage(&session));
    snprintf(transcript, sizeof(transcript), "%s/projects/%s/%s.jsonl", command, mangled, session.id);
    file = fopen(transcript, "w");
    CHECK(file != NULL);
    if (file == NULL) return;
    #define ANSWER "{\"message\":{\"id\":\"%s\",\"content\":[{\"text\":\"the \\\"usage\\\" }\"}],\"usage\":{\"input_tokens\":2," \
        "\"cache_creation_input_tokens\":100,\"cache_read_input_tokens\":5000,\"output_tokens\":30}},\"type\":\"assistant\",\"timestamp\":\"2026-12-17T14:55:30.265Z\"}"
    fprintf(file, "{\"type\":\"user\",\"message\":{\"usage\":{\"output_tokens\":9}}}\n" ANSWER "\n" ANSWER "\n{\"type\":\"user\",\"x\":\"", "a", "a");
    for (int i = 0; i < KC_USAGE_CHUNK; i++) fputc('x', file);
    fprintf(file, "\"}\n" ANSWER, "b");
    fflush(file);
    while (KC_SessionReadUsage(&session)) { }
    CHECK(session.usage.out == 30 && session.usage.fresh == 102 && session.usage.cached == 5000);
    fputc('\n', file);
    fclose(file);
    while (KC_SessionReadUsage(&session)) { }
    CHECK(session.usage.out == 60 && session.usage.fresh == 204 && session.usage.cached == 10000 && strcmp(session.usage.last, "b") == 0);
    // Its subagents' count too, also those of a directory inside
    snprintf(transcript, sizeof(transcript), "mkdir -p '%s/projects/%s/%s/subagents/more'", command, mangled, session.id);
    CHECK(Run(transcript) == 0);
    static const char *agents[] = { "agent-1.jsonl", "more/agent-2.jsonl", "agent-1.meta.json" };
    for (int i = 0; i < 3; i++) {
        snprintf(transcript, sizeof(transcript), "%s/projects/%s/%s/subagents/%s", command, mangled, session.id, agents[i]);
        file = fopen(transcript, "w");
        CHECK(file != NULL);
        if (file == NULL) return;
        fprintf(file, ANSWER "\n" ANSWER "\n", "c", "c");
        fclose(file);
    }
    while (KC_SessionReadUsage(&session)) { }
    CHECK(session.agent_count == 2 && session.usage.out == 120 && session.usage.fresh == 408 && session.usage.cached == 20000);

    // Saved and loaded with what it knew
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"TodoWrite\",\"tool_input\":{\"todos\":["
        "{\"content\":\"ignored: it keeps its tasks.md\",\"status\":\"pending\",\"activeForm\":\"\"}]}}");
    KC_SessionApplyTasks(&session, "# Menú de la terminal arreglado\n[x] A | B\n    [!] Part\n");
    CHECK(strcmp(session.summary, "Menú de la terminal arreglado") == 0 && session.task_count == 2);
    // A long answer with lines (longer than any line buffer) and an
    // instruction that had not arrived: both whole the next time
    static char long_text[6100], long_json[6300];
    for (int i = 0; i < 6000; i++) long_text[i] = i % 80 == 79 ? '|' : 'a' + i % 26;
    long_text[6000] = '\0';
    snprintf(long_json, sizeof(long_json), "{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"%s\\nend\"}", long_text);
    KC_SessionApplyEvent(&session, long_json);
    CHECK(KC_SessionOutboxPut(&session, "do it\nnow"));
    session.hangar = true;
    session.limit_stop = 1700000000;
    CHECK(KC_SessionsSave(&session, 1));
    static KC_Session loaded[KC_MAX_SESSIONS];
    int count = 0;
    CHECK(KC_SessionsLoad(loaded, &count) && count == 1);
    CHECK(strcmp(loaded[0].id, session.id) == 0 && strcmp(loaded[0].dir, session.dir) == 0);
    CHECK(loaded[0].started && loaded[0].state == EKC_Ship_Dormant && loaded[0].term == -1);
    CHECK(loaded[0].task_count == 2 && loaded[0].tasks[0].state == EKC_Task_Done && strcmp(loaded[0].tasks[0].text, "A   B") == 0);
    CHECK(loaded[0].tasks[1].sub && !loaded[0].tasks[0].sub && loaded[0].tasks[1].state == EKC_Task_Failed);
    CHECK(strcmp(loaded[0].summary, "Menú de la terminal arreglado") == 0);
    CHECK(loaded[0].message_count == 2 && strcmp(loaded[0].messages[0].text, "hi") == 0);
    CHECK(strlen(loaded[0].messages[1].text) == 6004 && strncmp(loaded[0].messages[1].text, long_text, 6000) == 0
          && strcmp(loaded[0].messages[1].text + 6000, "\nend") == 0);
    CHECK(loaded[0].hangar && !loaded[0].integrate && loaded[0].limit_stop == 1700000000 && loaded[0].unread);
    CHECK(loaded[0].ctx_known && loaded[0].ctx_percent == 40 && loaded[0].ctx_size == 1000000);
    CHECK(loaded[0].outbox_state == EKC_Outbox_Queued && strcmp(loaded[0].outbox, "do it\nnow") == 0);
    CHECK(loaded[0].usage.answered == 1797519330);
    CHECK(loaded[0].usage.out == 120 && loaded[0].usage.cached == 20000 && loaded[0].agent_count == 2 && KC_SessionCost(&loaded[0]) == 2 + 0.1234567 && !KC_SessionReadUsage(&loaded[0]));
    // Told the same again after a restart of the IDE: not a run more
    KC_SessionApplyStatus(&loaded[0], "{\"cost\":{\"total_cost_usd\":0.1234567}}");
    CHECK(KC_SessionCost(&loaded[0]) == 2 + 0.1234567);
    KC_SessionFree(&loaded[0]);
    KC_SessionFree(&session);

    // Not a repository: it works in the project itself
    char plain[600];
    snprintf(plain, sizeof(plain), "%s/plain", base);
    mkdir(plain, 0755);
    CHECK(KC_SessionNew(&session, plain, "", ""));
    CHECK(!KC_SessionCanIntegrate(&session) && !session.worktree && strcmp(session.dir, plain) == 0 && strcmp(session.name, "plain") == 0);
    KC_SessionFree(&session);
}

static void WriteOrder(const KC_Session *commander, const char *name, const char *text)
{
    char path[KC_PATH_MAX], file_name[96];
    snprintf(file_name, sizeof(file_name), "sessions/%s/orders/%s", commander->id, name);
    KC_ConfigPath(file_name, path, sizeof(path));
    FILE *file = fopen(path, "w");
    CHECK(file != NULL);
    if (file == NULL) return;
    fputs(text, file);
    fclose(file);
}

// A commander: what it is told, its fleet.md and its orders
static void TestCommander(void)
{
    static KC_Session ships[2];
    static char store[KC_CLAUDE_ARGS_MAX];
    char plain[600], text[4096], path[KC_PATH_MAX], name[96];
    char *argv[16];
    snprintf(plain, sizeof(plain), "%s/commander", base);
    mkdir(plain, 0755);
    CHECK(KC_SessionNew(&ships[0], plain, "Boss", "") && KC_SessionNew(&ships[1], plain, "Fix | menu", "Arregla\nel menú"));
    CHECK(KC_SessionClaudeArgs(&ships[0], store, sizeof(store), argv, 16) == 9 && strstr(argv[8], "COMMANDER") == NULL
          && strstr(argv[8], "/tasks.md") != NULL && strstr(argv[2], "report.sh") != NULL && strstr(argv[2], "/tasks.md)") != NULL);
    ships[0].commander = true;
    CHECK(KC_SessionClaudeArgs(&ships[0], store, sizeof(store), argv, 16) == 9);
    CHECK(strstr(argv[2], "report.sh") == NULL && strstr(argv[8], "tasks.md") == NULL);     // It gives orders, it has no list
    snprintf(name, sizeof(name), "sessions/%s/orders/", ships[0].id);
    CHECK(strstr(argv[8], "COMMANDER") != NULL && strstr(argv[8], name) != NULL && strstr(argv[8], "image") != NULL);
    // The protocol of the repository, whole: its orders, the buttons, its directory
    CHECK(strstr(argv[8], "{SESSION}") == NULL && strstr(argv[8], "# You are a COMMANDER") != NULL && strstr(argv[8], "`tell <id> <instruction>`") != NULL);
    CHECK(strstr(argv[8], "`" KC_COMMANDER_PROMPT "`") != NULL && strstr(argv[8], "`" KC_COMMANDER_CLEAN "`") != NULL);
    // Without the file, what it needs to give orders
    char here[KC_PATH_MAX];
    CHECK(getcwd(here, sizeof(here)) != NULL && chdir(base) == 0);
    CHECK(KC_SessionClaudeArgs(&ships[0], store, sizeof(store), argv, 16) == 9 && strstr(argv[8], "COMMANDER") != NULL && strstr(argv[8], name) != NULL);
    CHECK(chdir(here) == 0 && KC_SessionClaudeArgs(&ships[0], store, sizeof(store), argv, 16) == 9);
    // Its permissions are part of the same JSON, whole
    const char *permissions = KC_JsonGet(argv[2], "permissions");
    CHECK(permissions != NULL && KC_JsonGet(argv[2], "statusLine") != NULL && *KC_JsonSkip(argv[2]) == '\0');
    CHECK(KC_JsonString(KC_JsonFirst(KC_JsonGet(permissions, "allow")), text, sizeof(text)) && strncmp(text, "Edit(//", 7) == 0);

    CHECK(KC_SessionWriteFleet(&ships[0], ships, 2));
    snprintf(name, sizeof(name), "sessions/%s/fleet.md", ships[0].id);
    KC_ConfigPath(name, path, sizeof(path));
    FILE *file = fopen(path, "r");
    CHECK(file != NULL);
    size_t got = file ? fread(text, 1, sizeof(text) - 1, file) : 0;
    if (file) fclose(file);
    text[got] = '\0';
    CHECK(strstr(text, "Boss (you)") != NULL && strstr(text, "| Fix   menu | LAUNCHING, no conversation yet | no |") != NULL
          && strstr(text, "| Arregla el menú |") != NULL);
    // Written again only when something changed
    unlink(path);
    CHECK(KC_SessionWriteFleet(&ships[0], ships, 2) && access(path, F_OK) != 0);
    ships[1].hangar = true;
    CHECK(KC_SessionWriteFleet(&ships[0], ships, 2) && access(path, F_OK) == 0);

    // Orders: read once; one without its line's end may be half written
    CHECK(!KC_SessionNextOrder(&ships[0], text, sizeof(text)));
    WriteOrder(&ships[0], "a.txt", "hangar");
    CHECK(!KC_SessionNextOrder(&ships[0], text, sizeof(text)));
    WriteOrder(&ships[0], "a.txt", "hangar Fix | menu\n");
    CHECK(KC_SessionNextOrder(&ships[0], text, sizeof(text)) && strcmp(text, "hangar Fix | menu\n") == 0);
    CHECK(!KC_SessionNextOrder(&ships[0], text, sizeof(text)));

    snprintf(text, sizeof(text), "%.8s", ships[1].id);
    CHECK(KC_SessionFind(ships, 2, text) == 1 && KC_SessionFind(ships, 2, "boss") == 0);
    CHECK(KC_SessionFind(ships, 2, "") == -1 && KC_SessionFind(ships, 2, "nobody") == -1);
    snprintf(ships[1].name, sizeof(ships[1].name), "Boss");
    CHECK(KC_SessionFind(ships, 2, "Boss") == -1);
    // The last results, whole lines
    for (int i = 0; i < 100; i++) KC_SessionOrderDone(&ships[0], "done: hangar number %d", i);
    CHECK(strncmp(ships[0].orders_done, "- done", 6) == 0 && strstr(ships[0].orders_done, "number 99\n") != NULL);

    static KC_Session loaded[KC_MAX_SESSIONS];
    int count = 0;
    CHECK(KC_SessionsSave(ships, 2) && KC_SessionsLoad(loaded, &count) && count == 2 && loaded[0].commander && !loaded[1].commander);
    // One from before there were commanders, called so by the user, is one
    snprintf(ships[1].name, sizeof(ships[1].name), "Commandante eres comandante");
    snprintf(ships[1].prompt, sizeof(ships[1].prompt), "Commandante\n\neres el comandante");
    for (int i = 0; i < count; i++) KC_SessionFree(&loaded[i]);
    CHECK(KC_SessionsSave(ships, 2) && KC_SessionsLoad(loaded, &count) && count == 2 && loaded[1].commander);
    snprintf(ships[1].name, sizeof(ships[1].name), "Commander button");
    snprintf(ships[1].prompt, sizeof(ships[1].prompt), "Commander button does not open");
    CHECK(!KC_SessionCalledCommander(&ships[1]));
    // Time for another: its context grown, or half that when its cache is gone
    KC_Session *worn = &ships[0];
    snprintf(worn->dir, sizeof(worn->dir), "/tmp");
    worn->state = EKC_Ship_Waiting; worn->ctx_known = true; worn->ctx_tokens = 60000; worn->usage.answered = 1000000;
    KC_ProcFree(&worn->setup);
    KC_SessionOutboxClear(worn);
    for (int i = 0; i < 2; i++) KC_SessionApplyEvent(worn, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"status\"}");
    worn->state = EKC_Ship_Waiting;
    CHECK(!KC_SessionWorn(worn, 100000, 50000, 1000000 + KC_CACHE_S));
    CHECK(KC_SessionWorn(worn, 100000, 50000, 1000001 + KC_CACHE_S));
    CHECK(!KC_SessionWorn(worn, 100000, 0, 9000000) && !KC_SessionWorn(worn, 0, 50000, 9000000) && !KC_SessionWorn(worn, 100000, 70000, 9000000));
    CHECK(KC_SessionWorn(worn, 60000, 50000, 1000001));
    worn->usage.answered = 0;
    CHECK(!KC_SessionWorn(worn, 100000, 50000, 9000000));
    for (int i = 0; i < 2; i++) { KC_SessionFree(&ships[i]); KC_SessionFree(&loaded[i]); }
}

static void TestAutoName(void)
{
    char name[40], slug[32];
    KC_SessionAutoName("Hola, quiero que arregles el menú de la terminal por favor", "/p/game", name, sizeof(name));
    CHECK(strcmp(name, "Arregles menú terminal") == 0);
    KC_SessionSlug(name, slug, sizeof(slug));
    CHECK(strcmp(slug, "arregles-menu-terminal") == 0);
    KC_SessionAutoName("Please fix src/main.c: it crashes", "/p/game", name, sizeof(name));
    CHECK(strcmp(name, "Fix src main.c") == 0);
    KC_SessionAutoName("  ¿por qué?\n", "/p/game", name, sizeof(name));
    CHECK(strcmp(name, "game") == 0);
    KC_SessionAutoName("", "/p/game", name, sizeof(name));
    CHECK(strcmp(name, "game") == 0);
    // Named by itself, numbered or not; not by the user
    static KC_Session ship;
    snprintf(ship.repo, sizeof(ship.repo), "/p/game");
    snprintf(ship.prompt, sizeof(ship.prompt), "Hoy sí mejora darlo de escoger los títulos");
    snprintf(ship.name, sizeof(ship.name), "Hoy mejora darlo");
    CHECK(KC_SessionAutoNamed(&ship));
    snprintf(ship.name, sizeof(ship.name), "Hoy mejora darlo 2");
    CHECK(KC_SessionAutoNamed(&ship));
    snprintf(ship.name, sizeof(ship.name), "Hoy mejora darlo x");
    CHECK(!KC_SessionAutoNamed(&ship));
    snprintf(ship.name, sizeof(ship.name), "Titles");
    CHECK(!KC_SessionAutoNamed(&ship));
    ship.prompt[0] = '\0';
    snprintf(ship.name, sizeof(ship.name), "game 3");
    CHECK(KC_SessionAutoNamed(&ship));
    // A ship's name from its title: short, in whole words
    KC_SessionNameFromTitle("Títulos de tareas más cortos", name, sizeof(name));
    CHECK(strcmp(name, "Títulos de tareas más cortos") == 0);
    KC_SessionNameFromTitle("Dictado: pregunta si añadir (hecho, en dev)", name, sizeof(name));
    CHECK(strcmp(name, "Dictado: pregunta si añadir") == 0);
    KC_SessionNameFromTitle("Proyectos recientes en una ventanita; File en rojo", name, sizeof(name));
    CHECK(strcmp(name, "Proyectos recientes en una") == 0);
    KC_SessionNameFromTitle("Menú, de la terminal arreglado y más cosas", name, 12);
    CHECK(strcmp(name, "Menú, de") == 0);
    KC_SessionNameFromTitle("Ññññññññññññññññññññññññññññññ", name, sizeof(name));
    CHECK(strlen(name) <= KC_TITLE_NAME && strncmp(name, "Ññ", 4) == 0 && ((unsigned char)name[strlen(name) - 1] & 0xC0) == 0x80);
}

// What a ship was asked, in a line; the finished ones, the last first
static void TestBuilt(void)
{
    static KC_Session ships[5];
    char asked[16];
    KC_SessionAsked(&ships[0], asked, sizeof(asked));
    CHECK(asked[0] == '\0');
    snprintf(ships[0].prompt, sizeof(ships[0].prompt), "\n  Fix the menu\nand more");
    KC_SessionAsked(&ships[0], asked, sizeof(asked));
    CHECK(strcmp(asked, "Fix the menu") == 0);
    snprintf(ships[0].prompt, sizeof(ships[0].prompt), "Arregla el menú de la terminal");
    KC_SessionAsked(&ships[0], asked, sizeof(asked));
    CHECK(strcmp(asked, "Arregla el m...") == 0);
    snprintf(ships[0].prompt, sizeof(ships[0].prompt), "Arregla menú de todo");
    KC_SessionAsked(&ships[0], asked, sizeof(asked));
    CHECK(strcmp(asked, "Arregla men...") == 0);    // Not half of a character
    ships[1].messages[0] = (KC_Message){ false, "hello" };
    ships[1].messages[1] = (KC_Message){ true, "Write the docs" };
    ships[1].message_count = 2;
    KC_SessionAsked(&ships[1], asked, sizeof(asked));
    CHECK(strcmp(asked, "Write the docs") == 0);    // Without a first instruction, the user's first message
    // What it did: the title of its tasks.md, over what it was asked
    KC_SessionTitle(&ships[1], asked, sizeof(asked));
    CHECK(strcmp(asked, "Write the docs") == 0);
    KC_SessionApplyTasks(&ships[1], "\n## Docs written\n[x] Docs\n# Not this one\n");
    KC_SessionTitle(&ships[1], asked, sizeof(asked));
    CHECK(strcmp(asked, "Docs written") == 0 && ships[1].task_count == 1);
    KC_SessionApplyTasks(&ships[1], "[x] Docs\n");      // A list without one: what it was asked
    KC_SessionTitle(&ships[1], asked, sizeof(asked));
    CHECK(strcmp(asked, "Write the docs") == 0);
    KC_SessionApplyTasks(&ships[1], "# Menú de la terminal\n");
    KC_SessionTitle(&ships[1], asked, sizeof(asked));
    CHECK(strcmp(asked, "Menú de la ...") == 0);   // Not half of a character
    ships[1].message_count = 0;
    ships[1].task_count = 0;

    long at[5] = { 100, 300, 0, 200, 500 };
    for (int i = 0; i < 5; i++) {
        snprintf(ships[i].repo, sizeof(ships[i].repo), "%s", i == 4 ? "/p/other" : "/p/game");
        ships[i].parked = ships[i].hangar = true;
        ships[i].hangar_at = at[i];
    }
    ships[2].hangar = false;                        // Brought back to the orbit
    ships[3].parked = false;                        // In the hangar, not done
    int out[5];
    int count = KC_SessionsBuilt(ships, 5, "/p/game", out, 5);
    CHECK(count == 3 && out[0] == 2 && out[1] == 1 && out[2] == 0);
    count = KC_SessionsBuilt(ships, 5, "", out, 2);
    CHECK(count == 2 && out[0] == 2 && out[1] == 4);
    ships[1].commander = true;                      // Not a commander's
    count = KC_SessionsBuilt(ships, 5, "/p/game", out, 5);
    CHECK(count == 2 && out[0] == 2 && out[1] == 0);
}

static void MakeProgram(const char *home, const char *relative)
{
    char command[1200];
    snprintf(command, sizeof(command), "f='%s/%s'; mkdir -p \"$(dirname \"$f\")\" && : > \"$f\" && chmod +x \"$f\"", home, relative);
    CHECK(Run(command) == 0);
}

// Where claude is looked for, from the last place to the first
static void TestClaudePath(void)
{
    char home[300], bin[320], found[KC_PATH_MAX], expected[KC_PATH_MAX];
    char *old_home = strdup(getenv("HOME") ? getenv("HOME") : "");
    char *old_path = strdup(getenv("PATH") ? getenv("PATH") : "");
    char *old_claude = getenv("KC_CLAUDE") ? strdup(getenv("KC_CLAUDE")) : NULL;
    snprintf(home, sizeof(home), "%s/home", base);
    snprintf(bin, sizeof(bin), "%s/bin", home);
    unsetenv("KC_CLAUDE");
    setenv("HOME", home, 1);
#define FOUND(path_value) (setenv("PATH", path_value, 1), KC_ClaudePath(found, sizeof(found)), setenv("PATH", old_path, 1), found)
    CHECK(strcmp(FOUND("/nowhere"), "claude") == 0);
    // The newest version by number (2.1.100 after 2.1.99), only with its binary
#define EXTENSIONS ".var/app/com.vscodium.codium/data/codium/extensions/anthropic.claude-code-"
    MakeProgram(home, ".vscode/extensions/anthropic.claude-code-2.1.99-linux-x64/resources/native-binary/claude");
    MakeProgram(home, EXTENSIONS "2.1.100-linux-x64/resources/native-binary/claude");
    MakeProgram(home, EXTENSIONS "2.2.0-linux-x64/package.json");
    snprintf(expected, sizeof(expected), "%s/%s", home, EXTENSIONS "2.1.100-linux-x64/resources/native-binary/claude");
    CHECK(strcmp(FOUND("/nowhere"), expected) == 0);
    MakeProgram(home, ".local/bin/claude");
    snprintf(expected, sizeof(expected), "%s/.local/bin/claude", home);
    CHECK(strcmp(FOUND("/nowhere"), expected) == 0);
    MakeProgram(home, "bin/claude");
    snprintf(expected, sizeof(expected), "%s/claude", bin);
    CHECK(strcmp(FOUND(bin), expected) == 0);
    setenv("KC_CLAUDE", "/my/claude", 1);
    CHECK(strcmp(FOUND(bin), "/my/claude") == 0);
#undef EXTENSIONS
#undef FOUND
    if (old_claude != NULL) setenv("KC_CLAUDE", old_claude, 1);
    else unsetenv("KC_CLAUDE");
    setenv("HOME", old_home, 1);
    free(old_home);
    free(old_path);
    free(old_claude);
}

// The sync of a checkout; what its process exits with, its output in `out`
static int Sync(const char *root, char *out, size_t size)
{
    KC_Proc proc;
    CHECK(KC_SyncStart(&proc, root));
    for (int i = 0; i < 2000 && !KC_ProcPoll(&proc); i++) usleep(5000);
    snprintf(out, size, "%s", proc.out ? proc.out : "");
    int status = proc.exit_status;
    KC_ProcFree(&proc);
    return status;
}

// A ship's worktree synced before a restart: the remote's and the main
// checkout's work merged; what cannot be leaves everything as it was
static void TestSync(void)
{
    char main[500], ship[500], out[1024], text[KC_PATH_MAX], command[4096];
    snprintf(main, sizeof(main), "%s/sync/main", base);
    snprintf(ship, sizeof(ship), "%s/sync/ship", base);
    #define GIT_AS "git config user.email t@t && git config user.name t"
    snprintf(command, sizeof(command), "mkdir -p '%s/sync' && cd '%s/sync' && git init -q -b dev main && cd main && " GIT_AS " && echo a > a && echo b > b && "
        "git add -A && git commit -qm init && git clone -q --bare . ../remote && git remote add origin ../remote && git fetch -q && git branch -q -u origin/dev && "
        "git worktree add -q -b kc/ship ../ship && git clone -q ../remote ../other && cd ../other && " GIT_AS " && echo far > far && git add far && "
        "git commit -qm far && git push -q 2>/dev/null && cd ../main && echo near > near && git add near && git commit -qm near", base, base);
    CHECK(Run(command) == 0);
    KC_SyncMainCheckout(ship, text, sizeof(text));
    CHECK(strcmp(text, main) == 0);
    KC_SyncMainCheckout(main, text, sizeof(text));
    CHECK(strcmp(text, main) == 0);
    CHECK(KC_SyncBranch(ship, text, sizeof(text)) && strcmp(text, "kc/ship") == 0);

    CHECK(Sync(ship, out, sizeof(out)) == 0 && strcmp(out, "Merged dev, origin/dev\n") == 0);
    snprintf(command, sizeof(command), "cd '%s' && test -f far -a -f near && test ! -e '%s/far'", ship, main);
    CHECK(Run(command) == 0);
    CHECK(Sync(ship, out, sizeof(out)) == 0 && strcmp(out, "Up to date\n") == 0);
    CHECK(Sync(main, out, sizeof(out)) == 0 && strcmp(out, "Merged origin/dev\n") == 0);

    // Uncommitted changes git would overwrite: not merged, kept
    snprintf(command, sizeof(command), "cd '%s' && echo main > a && git commit -qam a && echo mine > '%s/a'", main, ship);
    CHECK(Run(command) == 0);
    CHECK(Sync(ship, out, sizeof(out)) == KC_SYNC_BLOCKED && strncmp(out, "dev\n", 4) == 0 && strstr(out, "overwritten") != NULL);
    snprintf(command, sizeof(command), "cd '%s' && test \"$(cat a)\" = mine && git commit -qam mine", ship);
    CHECK(Run(command) == 0);
    // Committed: a conflict, and no merge is started
    CHECK(Sync(ship, out, sizeof(out)) == KC_SYNC_CONFLICTS && strcmp(out, "dev\na\n") == 0);
    snprintf(command, sizeof(command), "cd '%s' && test -z \"$(git status --porcelain)\" && test \"$(cat a)\" = mine", ship);
    CHECK(Run(command) == 0);
    // A merge the ship is in the middle of is not touched
    snprintf(command, sizeof(command), "cd '%s' && ! git merge -q dev >/dev/null 2>&1", ship);
    CHECK(Run(command) == 0);
    CHECK(Sync(ship, out, sizeof(out)) == KC_SYNC_BLOCKED && strstr(out, "not finished") != NULL);
    snprintf(command, sizeof(command), "cd '%s' && test -e \"$(git rev-parse --git-dir)/MERGE_HEAD\" && git merge --abort", ship);
    CHECK(Run(command) == 0);
    // The remote away: what there is here
    snprintf(command, sizeof(command), "cd '%s' && git reset -q --hard dev && mv ../remote ../gone", ship);
    CHECK(Run(command) == 0);
    CHECK(Sync(ship, out, sizeof(out)) == 0 && strstr(out, "Up to date (the remote") != NULL);
    #undef GIT_AS
}

int main(void)
{
    snprintf(base, sizeof(base), "/tmp/kc-test-session-XXXXXX");
    if (mkdtemp(base) == NULL) return 1;
    char config[300];
    snprintf(config, sizeof(config), "%s/config", base);
    snprintf(repo, sizeof(repo), "%s/repo", base);
    mkdir(repo, 0755);
    setenv("XDG_CONFIG_HOME", config, 1);
    setenv("GIT_CONFIG_NOSYSTEM", "1", 1);

    TestJson();
    TestEvents();
    TestLimitStop();
    TestOutbox();
    TestAutoName();
    TestBuilt();
    TestClaudePath();
    TestWorktree();
    TestCommander();
    TestSync();
    // One never started closes nothing of others
    KC_Proc never = { 0 };
    int input = open("/dev/null", O_RDONLY);
    dup2(input, 0);
    KC_ProcFree(&never);
    CHECK(fcntl(0, F_GETFD) != -1);
    close(input);

    char command[400];
    snprintf(command, sizeof(command), "rm -rf '%s'", base);
    if (Run(command) != 0) return 1;
    printf("%s session tests\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
