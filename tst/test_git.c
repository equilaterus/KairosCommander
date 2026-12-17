// Git tests: the branch, its own commits apart from the base's, and what a
// commit or the work not committed changed, on a real repository in /tmp
#define IMPLEMENT_ALL 1
#include "_git.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); failures++; } } while (0)

static char base[256], repo[512], ship[512];

static double Now(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

static bool Run(const char *directory, const char *commands)
{
    char command[4096];
    snprintf(command, sizeof(command), "cd '%s' && { %s; }", directory, commands);
    return system(command) == 0;
}

static void Log(KC_GitLog *log, const char *directory)
{
    CHECK(KC_GitLogStart(log, directory));
    for (double end = Now() + 10; !KC_GitLogPoll(log) && Now() < end;) usleep(1000);
    CHECK(log->loaded);
}

static void Diff(KC_GitDiff *diff, const char *directory, const char *hash)
{
    KC_Proc proc;
    CHECK(KC_GitDiffStart(&proc, directory, hash));
    bool ended = false;
    for (double end = Now() + 10; !ended && Now() < end;) { ended = KC_ProcPoll(&proc); usleep(1000); }
    CHECK(ended);
    char *text = proc.out;
    proc.out = NULL;
    KC_ProcFree(&proc);
    CHECK(KC_GitDiffParse(diff, text));
}

static const KC_GitFile *File(const KC_GitDiff *diff, const char *path)
{
    static const KC_GitFile none = { .path = "" };
    for (int i = 0; i < diff->file_count; i++) if (strcmp(diff->files[i].path, path) == 0) return &diff->files[i];
    fprintf(stderr, "FAIL %s is not in the diff\n", path);
    failures++;
    return &none;
}

static void TestLog(void)
{
    static KC_GitLog log = { .proc = { .pid = -1, .fd = -1 } };
    Log(&log, base);
    CHECK(!log.repository);

    // Without a commit yet
    CHECK(Run(repo, "git init -q -b dev && git config user.email t@t && git config user.name 'Té Ster'"));
    Log(&log, repo);
    CHECK(log.repository && strcmp(log.branch, "dev") == 0 && log.count == 0 && log.changes == 0);
    CHECK(Run(repo, "printf 'one\\n' > a.txt && echo 'new' > 'a b.txt'"));
    KC_GitDiff diff;
    Diff(&diff, repo, "");
    CHECK(diff.file_count == 2 && File(&diff, "a b.txt")->state == 'A');
    KC_GitDiffFree(&diff);

    CHECK(Run(repo, "git add -A && git commit -qm 'feat: first' && echo two >> a.txt && git commit -qam 'feat: second'"));
    Log(&log, repo);
    CHECK(log.count == 2 && log.own == 0 && log.base[0] == '\0');
    CHECK(strcmp(log.commits[0].subject, "feat: second") == 0 && strcmp(log.commits[0].author, "Té Ster") == 0);
    CHECK(strlen(log.commits[0].hash) == 40 && log.commits[0].time > 1700000000);

    // A ship's worktree: its own commits apart, the merges out
    snprintf(ship, sizeof(ship), "%s/ship", base);
    CHECK(Run(repo, "git worktree add -q -b kc/ship ../ship && echo x > dev.txt && git add -A && git commit -qm 'feat: in dev'"));
    CHECK(Run(ship, "echo y > ship.txt && git add -A && git commit -qm 'fix: of the ship' && git merge -q --no-edit dev && echo z >> ship.txt && echo n > n.txt"));
    Log(&log, ship);
    CHECK(strcmp(log.branch, "kc/ship") == 0 && strcmp(log.base, "dev") == 0);
    CHECK(log.own == 1 && log.count == 4 && log.commits[0].own && !log.commits[1].own);
    CHECK(strcmp(log.commits[0].subject, "fix: of the ship") == 0 && strcmp(log.commits[1].subject, "feat: in dev") == 0);
    CHECK(log.changes == 2);

    // With a remote: what is not pushed
    CHECK(Run(repo, "git clone -q --bare . ../remote.git && git remote add origin ../remote.git && git fetch -q && git branch -qu origin/dev && "
        "echo p > p.txt && git add -A && git commit -qm 'feat: not pushed'"));
    Log(&log, repo);
    CHECK(strcmp(log.upstream, "origin/dev") == 0 && log.ahead == 1 && log.behind == 0 && log.own == 1);
    KC_GitLogFree(&log);
}

static void TestDiff(void)
{
    KC_GitDiff diff;
    CHECK(Run(repo, "printf 'int a;\\n-- sql\\nint value = 10;\\nkeep\\n' > c.c && printf 'old name\\nwith\\nsome\\nlines\\n' > old.txt && "
        "printf 'a\\0b' > bin.dat && echo gone > gone.txt && git add -A && git commit -qm base && "
        "printf 'int a;\\nint value = 20;\\nkeep\\nmore' > c.c && git mv old.txt 'ñ new.txt' && printf 'a\\0c' > bin.dat && git rm -q gone.txt && "
        "git add -A && git commit -qm 'feat: changes' -m 'Why it changed'"));
    Diff(&diff, repo, "HEAD");
    CHECK(strcmp(diff.subject, "feat: changes") == 0 && strncmp(diff.body, "Why it changed", 14) == 0 && diff.time > 0);
    CHECK(strstr(diff.root, "/repo") != NULL);
    CHECK(diff.file_count == 4 && !diff.cut);
    CHECK(File(&diff, "bin.dat")->binary);
    CHECK(File(&diff, "gone.txt")->state == 'D');
    const KC_GitFile *renamed = File(&diff, "ñ new.txt");
    CHECK(renamed->state == 'R' && renamed->old_path != NULL && strcmp(renamed->old_path, "old.txt") == 0);
    const KC_GitFile *c = File(&diff, "c.c");
    CHECK(c->state == 'M' && c->added == 2 && c->deleted == 2);     // "--- sql" is a line, not a header
    const KC_GitLine *lines = diff.lines + c->first;
    CHECK(lines[0].kind == '@' && lines[1].kind == ' ' && lines[1].old_line == 1 && lines[1].new_line == 1);
    CHECK(lines[2].kind == '-' && lines[2].old_line == 2 && lines[2].new_line == 0 && strncmp(lines[2].text, "-- sql", 6) == 0);
    CHECK(diff.lines[c->first + c->count - 1].kind == '\\');
    KC_GitDiffFree(&diff);

    // What changed inside a line
    CHECK(Run(repo, "printf 'int a;\\nint value = 35;\\nkeep\\nmore' > c.c"));
    Diff(&diff, repo, "");
    CHECK(diff.file_count == 1 && diff.subject[0] == '\0');
    lines = diff.lines + diff.files[0].first;
    CHECK(lines[2].kind == '-' && lines[3].kind == '+');
    CHECK(lines[3].mark_from == 12 && lines[3].mark_to == 14 && strncmp(lines[3].text + lines[3].mark_from, "35", 2) == 0);
    CHECK(lines[1].mark_from == lines[1].mark_to);
    KC_GitDiffFree(&diff);

    Diff(&diff, repo, "HEAD~50");       // No such commit
    CHECK(diff.file_count == 0);
    KC_GitDiffFree(&diff);
}

// A ship's work: committed or not, without what dev has; once there, its last commit
static void TestShip(void)
{
    KC_GitDiff diff;
    Diff(&diff, ship, KC_GIT_SHIP);
    CHECK(diff.author[0] == '\0' && strcmp(diff.subject, "dev") == 0 && diff.file_count == 2);
    CHECK(File(&diff, "ship.txt")->added == 2 && File(&diff, "n.txt")->state == 'A');
    KC_GitDiffFree(&diff);
    // In dev, and dev's newer work brought here by a merge and a fast forward
    CHECK(Run(ship, "git add -A && git commit -qm 'feat: the rest'"));
    CHECK(Run(repo, "git stash -q -u; git merge -q --no-edit kc/ship && echo later > later.txt && git add -A && git commit -qm 'feat: later'"));
    CHECK(Run(ship, "git merge -q --ff-only dev"));
    Diff(&diff, ship, KC_GIT_SHIP);
    CHECK(strcmp(diff.subject, "feat: the rest") == 0 && diff.author[0] != '\0' && diff.file_count == 2);
    KC_GitDiffFree(&diff);
    // Pushed to dev, the main checkout behind
    CHECK(Run(ship, "echo q > q.txt && git add -A && git commit -qm 'feat: pushed' && git push -q origin HEAD:dev"));
    Diff(&diff, ship, KC_GIT_SHIP);
    CHECK(strcmp(diff.subject, "feat: pushed") == 0 && diff.file_count == 1);
    KC_GitDiffFree(&diff);
    // One that has done nothing
    CHECK(Run(repo, "git worktree add -q -b kc/idle ../idle"));
    char idle[512];
    snprintf(idle, sizeof(idle), "%s/idle", base);
    Diff(&diff, idle, KC_GIT_SHIP);
    CHECK(diff.author[0] == '\0' && diff.file_count == 0);
    KC_GitDiffFree(&diff);
}

static void TestAge(void)
{
    char age[32];
    KC_GitAge(1000, 1030, age, sizeof(age));        CHECK(strcmp(age, "now") == 0);
    KC_GitAge(1000, 1000 + 300, age, sizeof(age));  CHECK(strcmp(age, "5 min ago") == 0);
    KC_GitAge(1000, 1000 + 7200, age, sizeof(age)); CHECK(strcmp(age, "2 h ago") == 0);
    KC_GitAge(86400 * 40, 86400 * 90, age, sizeof(age)); CHECK(strncmp(age, "1970-02-", 8) == 0);
}

int main(void)
{
    snprintf(base, sizeof(base), "/tmp/kc-test-git-XXXXXX");
    if (mkdtemp(base) == NULL) return 1;
    snprintf(repo, sizeof(repo), "%s/repo", base);
    mkdir(repo, 0755);
    TestLog();
    TestDiff();
    TestShip();
    TestAge();
    char command[400];
    snprintf(command, sizeof(command), "rm -rf '%s'", base);
    if (system(command) != 0) return 1;
    if (failures) { fprintf(stderr, "git: %d failure(s)\n", failures); return 1; }
    printf("git tests passed\n");
    return 0;
}
