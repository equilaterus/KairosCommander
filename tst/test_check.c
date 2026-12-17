// The check of a project (_check.h) on projects written in /tmp, and on this
// one; the base instructions and a new AGENTS.md
#define IMPLEMENT_ALL 1
#include "_check.h"

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); failures++; } } while (0)

static char base[256], project[512];
static KC_Check check;

static void Write(const char *relative, const char *text)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", project, relative);
    for (char *slash = strchr(path + strlen(project) + 1, '/'); slash != NULL; slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        mkdir(path, 0755);
        *slash = '/';
    }
    FILE *file = fopen(path, "w");
    fputs(text, file);
    fclose(file);
}

static void Project(const char *name)
{
    snprintf(project, sizeof(project), "%s/%s", base, name);
    mkdir(project, 0755);
}

// The state of the item with this title; its detail has `text`
static EKC_Check State(EKC_CheckGroup group, const char *title, const char *text)
{
    for (int i = 0; i < check.count; i++) {
        const KC_CheckItem *item = &check.items[i];
        if (item->group != group || strcmp(item->title, title) != 0) continue;
        if (strstr(item->detail, text) == NULL) fprintf(stderr, "%s: %s\n", title, item->detail);
        CHECK(strstr(item->detail, text) != NULL);
        return item->state;
    }
    return EKC_Check_None;
}

static void TestThisProject(void)
{
    KC_CheckRun(".", &check);
    for (int i = 0; i < check.count; i++)
        if (check.items[i].state != EKC_Check_Ok) fprintf(stderr, "this project: %s: %s\n", check.items[i].title, check.items[i].detail);
    for (int group = 0; group < EKC_CheckGroup_Count; group++)
        CHECK(KC_CheckCount(&check, group, EKC_Check_Ok) > 5 && KC_CheckCount(&check, group, EKC_Check_Missing) == 0 && KC_CheckCount(&check, group, EKC_Check_Look) == 0);
}

// As the projects are: a unity build, tests that open a window in gamescope
static void TestGood(void)
{
    Project("good");
    Write("README.md", "Game\n");
    Write("docs/plan.md", "\n");
    Write("src/main.c", "#define IMPLEMENT_ALL\n#include \"_a.h\"\n  # include \"part/b.c\"\nint main(void) { InitWindow(1, 1, \"\"); return 0; }\n");
    Write("src/_a.h", "#include \"_c.h\"\n#ifdef IMPLEMENT_ALL\n#endif\n");
    Write("src/_c.h", "#ifdef IMPLEMENT_ALL\n#endif\n");
    Write("src/part/b.c", "#include \"../_c.h\"\n");
    Write("src/tools/editor.c", "int main(void) { return 0; }\n");     // Another program
    Write("lib/imkairos/src/gui.h", "\n");
    Write("run/build-linux.sh", "cc -std=gnu99 lib.c\ncc -std=c99 -Wall src/main.c   # with -std=c11\n");
    Write("run/run-linux.sh", "bin/game\n");
    Write("run/test-linux.sh", "set -eu\n# sleep 5, then firefox\ncc -Wl,--wrap=GetTime tst/test_a.c\ngamescope --backend headless -- bin/test_a\n");
    Write("tst/test_a.c", "// InitAudioDevice(); sleep(2)\nint main(void) { const char *s = \"sleep(1)\"; InitWindow(1, 1, s); usleep(100); return 0; }\n");
    KC_CheckRun(project, &check);
    CHECK(State(EKC_CheckGroup_Structure, "Unity build", "one translation unit") == EKC_Check_Ok);
    CHECK(State(EKC_CheckGroup_Structure, "Modules", "1 .c included and 2 headers") == EKC_Check_Ok);
    CHECK(State(EKC_CheckGroup_Structure, "C standard", "-std=c99") == EKC_Check_Ok);
    CHECK(State(EKC_CheckGroup_Tests, "No window", "headless") == EKC_Check_Ok);
    CHECK(KC_CheckCount(&check, EKC_CheckGroup_Structure, EKC_Check_Missing) == 0 && KC_CheckCount(&check, EKC_CheckGroup_Structure, EKC_Check_Look) == 0);
    CHECK(KC_CheckCount(&check, EKC_CheckGroup_Tests, EKC_Check_Missing) == 0 && KC_CheckCount(&check, EKC_CheckGroup_Tests, EKC_Check_Look) == 0);
}

// Every .c on its own, tests that disturb
static void TestBad(void)
{
    Project("bad");
    Write("src/main.c", "#include \"a.h\"\n/* #include \"a.c\" */\nint main(void) { return 0; }\n");
    Write("src/a.h", "\n");
    Write("src/a.c", "#include \"a.h\"\n");
    Write("src/b.c", "\n");
    Write("package.json", "{}\n");
    Write("run/test.sh", "cc tst/test_a.c\nbin/test_a\nsleep 2\nxdg-open shot.png\n");
    Write("tst/test_a.c", "int main(void) { InitAudioDevice(); InitWindow (1, 1, \"\"); return 0; }\n");
    KC_CheckRun(project, &check);
    CHECK(State(EKC_CheckGroup_Structure, "Unity build", "src/a.c, src/b.c") == EKC_Check_Missing);
    CHECK(State(EKC_CheckGroup_Structure, "Only C", "package.json") == EKC_Check_Missing);
    CHECK(State(EKC_CheckGroup_Structure, "Build script", "run/build-linux.sh") == EKC_Check_Missing);
    CHECK(State(EKC_CheckGroup_Tests, "No window", "tst/test_a.c") == EKC_Check_Missing);
    CHECK(State(EKC_CheckGroup_Tests, "No sound", "tst/test_a.c") == EKC_Check_Missing);
    CHECK(State(EKC_CheckGroup_Tests, "No other programs", "xdg-open") == EKC_Check_Missing);
    CHECK(State(EKC_CheckGroup_Tests, "No fixed waits", "The script") == EKC_Check_Look);
    CHECK(State(EKC_CheckGroup_Tests, "Says when it fails", "set -eu") == EKC_Check_Look);
    char found[1024], few[40];
    KC_CheckFindings(&check, EKC_CheckGroup_Tests, found, sizeof(found));
    CHECK(strstr(found, "- No sound: ") != NULL && strstr(found, "One command") == NULL);
    KC_CheckFindings(&check, EKC_CheckGroup_Tests, few, sizeof(few));
    CHECK(few[0] == '\0' || few[strlen(few) - 1] == '\n');     // Whole lines
}

static void TestAgents(void)
{
    Project("agents");
    Write("notes.txt", "\n");
    KC_CheckRun(project, &check);
    CHECK(State(EKC_CheckGroup_Agents, "AGENTS.md", "none") == EKC_Check_Missing);
    CHECK(KC_CheckCount(&check, EKC_CheckGroup_Structure, EKC_Check_None) == 1 && KC_CheckCount(&check, EKC_CheckGroup_Tests, EKC_Check_None) == 1);

    Write("CLAUDE.md", "Compila con run/build.sh; ../jeep/run/other.sh no es de aqui. Haz commit.\n");
    KC_CheckRun(project, &check);
    CHECK(State(EKC_CheckGroup_Agents, "AGENTS.md", "CLAUDE.md") == EKC_Check_Look);
    CHECK(State(EKC_CheckGroup_Agents, "Scripts it names", "project: run/build.sh") == EKC_Check_Missing);
    CHECK(State(EKC_CheckGroup_Agents, "How to test", "does not say") == EKC_Check_Missing);
    CHECK(State(EKC_CheckGroup_Agents, "Commits", "It says") == EKC_Check_Ok);
    CHECK(!KC_AgentsCreate(project));       // It has instructions

    // The base: the repository's, then the user's copy, which is not written over
    char path[KC_PATH_MAX], text[64];
    bool own = true;
    CHECK(KC_BasePath(path, sizeof(path), &own) && !own && strcmp(path, KC_BASE_FILE) == 0);
    CHECK(KC_BaseOwn(path, sizeof(path)) && KC_PathInside(base, path));
    CHECK(KC_WriteFileAtomic(path, "mine\n") && KC_BaseOwn(path, sizeof(path)));
    CHECK(KC_BasePath(path, sizeof(path), &own) && own);
    Project("new");
    CHECK(KC_AgentsCreate(project) && !KC_AgentsCreate(project) && KC_AgentsPath(project, path, sizeof(path)));
    char *made = KC_ReadText(path, sizeof(text));
    CHECK(made != NULL && strcmp(made, "mine\n") == 0);
    free(made);
}

// The base that comes with the IDE says what the check asks for
static void TestBase(void)
{
    Project("base");
    char *text = KC_ReadText(KC_BASE_FILE, KC_BASE_MAX);
    CHECK(text != NULL);
    if (text == NULL) return;
    Write("AGENTS.md", text);
    Write("run/build-linux.sh", "\n");
    Write("run/run-linux.sh", "\n");
    Write("run/test-linux.sh", "\n");
    free(text);
    KC_CheckRun(project, &check);
    CHECK(KC_CheckCount(&check, EKC_CheckGroup_Agents, EKC_Check_Missing) == 0 && KC_CheckCount(&check, EKC_CheckGroup_Agents, EKC_Check_Look) == 0);
}

int main(void)
{
    snprintf(base, sizeof(base), "/tmp/kc-check-XXXXXX");
    if (mkdtemp(base) == NULL) return 1;
    char config[300], command[400];
    snprintf(config, sizeof(config), "%s/config", base);
    setenv("XDG_CONFIG_HOME", config, 1);
    TestThisProject();
    TestGood();
    TestBad();
    TestAgents();
    TestBase();
    snprintf(command, sizeof(command), "rm -r '%s'", base);
    if (system(command) != 0) return 1;
    printf("check tests %s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
