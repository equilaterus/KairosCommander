// Session tests: Claude Code's hook events as they come (JSON), the hook
// command itself run by a real shell, a real git worktree and its status,
// and sessions.ini, on a temporary configuration and repository
#define IMPLEMENT_ALL 1
#include "_session.h"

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

static void TestEvents(void)
{
    KC_Session session;
    memset(&session, 0, sizeof(session));
    session.state = EKC_Ship_Launching;
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"SessionStart\",\"source\":\"startup\"}");
    CHECK(session.state == EKC_Ship_Ready && session.started);
    CHECK(KC_SessionWaitsForUser(&session));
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
static bool GitDone(KC_Session *session)   { return session->git_ok && session->files > 0; }
static bool EventsRead(KC_Session *session) { return session->events > 0; }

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
    CHECK(argc == 9 && strcmp(argv[5], "--session-id") == 0 && strcmp(argv[6], session.id) == 0);
    CHECK(strcmp(argv[8], "Make it parse") == 0);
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
    session.started = true;
    argc = KC_SessionClaudeArgs(&session, store, sizeof(store), argv, 16);
    CHECK(argc == 7 && strcmp(argv[5], "--resume") == 0);

    // Saved and loaded with what it knew
    KC_SessionApplyEvent(&session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"TodoWrite\",\"tool_input\":{\"todos\":["
        "{\"content\":\"A | B\",\"status\":\"completed\",\"activeForm\":\"Doing A\"}]}}");
    CHECK(KC_SessionsSave(&session, 1));
    KC_Session loaded[KC_MAX_SESSIONS];
    int count = 0;
    CHECK(KC_SessionsLoad(loaded, &count) && count == 1);
    CHECK(strcmp(loaded[0].id, session.id) == 0 && strcmp(loaded[0].dir, session.dir) == 0);
    CHECK(loaded[0].started && loaded[0].state == EKC_Ship_Dormant && loaded[0].term == -1);
    CHECK(loaded[0].task_count == 1 && loaded[0].tasks[0].state == EKC_Task_Done && strcmp(loaded[0].tasks[0].active, "Doing A") == 0);
    CHECK(loaded[0].message_count == 1 && strcmp(loaded[0].messages[0].text, "hi") == 0);
    KC_SessionFree(&session);

    // Not a repository: it works in the project itself
    char plain[600];
    snprintf(plain, sizeof(plain), "%s/plain", base);
    mkdir(plain, 0755);
    CHECK(KC_SessionNew(&session, plain, "", ""));
    CHECK(!session.worktree && strcmp(session.dir, plain) == 0 && strcmp(session.name, "plain") == 0);
    KC_SessionFree(&session);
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
    TestWorktree();

    char command[400];
    snprintf(command, sizeof(command), "rm -rf '%s'", base);
    if (Run(command) != 0) return 1;
    printf("%s session tests\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
