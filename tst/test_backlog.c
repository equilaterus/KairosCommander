// The backlog: tasks kept per project in a real backlog.ini of a temporary
// configuration, and which ship can take the next one
#define IMPLEMENT_ALL 1
#include "_backlog.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); failures++; } } while (0)

static char base[256];

static void TestList(void)
{
    KC_Backlog backlog;
    KC_BacklogLoad(&backlog);
    CHECK(backlog.count == 0);
    CHECK(!KC_BacklogAdd(&backlog, "/p/one", "  \n "));
    CHECK(KC_BacklogAdd(&backlog, "/p/one", "Fix the menu\nand its keys \\ too"));
    CHECK(KC_BacklogAdd(&backlog, "/p/one", "Second"));
    CHECK(KC_BacklogAdd(&backlog, "/p/two", "Other project"));
    CHECK(KC_BacklogMoveUp(&backlog, "/p/one", 1) && !KC_BacklogMoveUp(&backlog, "/p/one", 0));
    KC_BacklogProjectOf(&backlog, "/p/two", false)->manual = true;
    CHECK(KC_BacklogSave(&backlog));
    KC_BacklogFree(&backlog);

    // Read again, as the next start
    KC_BacklogLoad(&backlog);
    KC_BacklogProject *one = KC_BacklogProjectOf(&backlog, "/p/one", false), *two = KC_BacklogProjectOf(&backlog, "/p/two", false);
    CHECK(backlog.count == 2 && one != NULL && two != NULL);
    CHECK(one->count == 2 && strcmp(one->tasks[0], "Second") == 0 && strcmp(one->tasks[1], "Fix the menu\nand its keys \\ too") == 0);
    CHECK(!one->manual && two->manual && two->count == 1);
    char text[KC_BACKLOG_TEXT];
    CHECK(KC_BacklogTake(&backlog, "/p/one", 0, text, sizeof(text)) && strcmp(text, "Second") == 0 && one->count == 1);
    CHECK(!KC_BacklogTake(&backlog, "/p/none", 0, text, sizeof(text)) && !KC_BacklogTake(&backlog, "/p/one", 5, text, sizeof(text)));
    CHECK(KC_BacklogTake(&backlog, "/p/one", 0, NULL, 0) && one->count == 0);
    CHECK(KC_BacklogSave(&backlog));
    KC_BacklogFree(&backlog);
    // An empty list that goes by itself is not kept; one set to wait is
    KC_BacklogLoad(&backlog);
    CHECK(backlog.count == 1 && KC_BacklogProjectOf(&backlog, "/p/two", false) != NULL);
    KC_BacklogFree(&backlog);
}

static void TestDispatch(void)
{
    static KC_Session ships[3];
    long now = 1000000;
    memset(ships, 0, sizeof(ships));
    CHECK(KC_BacklogPlan(ships, 3) == NULL && KC_BacklogPlanRoom(NULL, now));
    ships[1].limit_hours = (KC_Limit){ true, 95, now + 60 };
    ships[1].limit_week  = (KC_Limit){ true, 20, now + 9999 };
    ships[1].limits_at   = 5;
    ships[2].limit_hours = (KC_Limit){ true, 10, now + 60 };
    ships[2].limits_at   = 2;
    const KC_Session *plan = KC_BacklogPlan(ships, 3);
    CHECK(plan == &ships[1]);
    CHECK(!KC_BacklogPlanRoom(plan, now));
    CHECK(KC_BacklogPlanRoom(plan, now + 60));          // The five hours started again
    ships[1].limit_hours.used = 50;
    ships[1].limit_week.used  = 99;
    CHECK(!KC_BacklogPlanRoom(plan, now));
    ships[1].limit_week.used  = 30;
    CHECK(KC_BacklogPlanRoom(plan, now));

    for (int i = 0; i < 3; i++) {
        snprintf(ships[i].repo, sizeof(ships[i].repo), "/p/one");
        ships[i].state      = EKC_Ship_Working;
        ships[i].git_ok     = true;
        ships[i].task_count = 1;
        snprintf(ships[i].tasks[0].text, sizeof(ships[i].tasks[0].text), "its task");
        ships[i].tasks[0].state = EKC_Task_Done;
    }
    CHECK(KC_BacklogFreeShip(ships, 3, "/p/one") == -1);    // All working
    ships[2].state = EKC_Ship_Waiting;
    CHECK(KC_BacklogFreeShip(ships, 3, "/p/one") == 2);
    CHECK(KC_BacklogFreeShip(ships, 3, "/p/two") == -1);
    ships[2].files = 1;
    CHECK(KC_BacklogFreeShip(ships, 3, "/p/one") == -1);    // Something uncommitted
    ships[2].files = 0;
    ships[2].tasks[0].state = EKC_Task_Active;
    CHECK(KC_BacklogFreeShip(ships, 3, "/p/one") == -1);    // A question halfway
    ships[2].tasks[0].state = EKC_Task_Done;
    ships[2].outbox_state = EKC_Outbox_Queued;
    CHECK(KC_BacklogFreeShip(ships, 3, "/p/one") == -1);    // One is on its way already
    ships[2].outbox_state = EKC_Outbox_Empty;
    ships[2].hangar = true;
    CHECK(KC_BacklogFreeShip(ships, 3, "/p/one") == -1);
    ships[2].hangar = false;
    ships[2].commander = true;
    CHECK(KC_BacklogFreeShip(ships, 3, "/p/one") == -1);
    ships[2].commander = false;
    ships[2].task_count = 0;
    CHECK(KC_BacklogFreeShip(ships, 3, "/p/one") == -1);    // Without tasks told, nothing says it ended
}

int main(void)
{
    snprintf(base, sizeof(base), "/tmp/kc-test-backlog-XXXXXX");
    if (mkdtemp(base) == NULL) return 1;
    char config[300], command[400];
    snprintf(config, sizeof(config), "%s/config", base);
    setenv("XDG_CONFIG_HOME", config, 1);
    TestList();
    TestDispatch();
    snprintf(command, sizeof(command), "rm -r '%s'", base);
    if (system(command) != 0) failures++;
    printf("%s backlog tests\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
