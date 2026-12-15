// Document and syntax tests: editing, undo, search, files and disk changes
#define IMPLEMENT_ALL 1
#include "_document.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); failures++; } } while (0)

static char dir[256];

static void WriteFile(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");
    fputs(text, file);
    fclose(file);
}

static void ReadFile(const char *path, char *out, size_t cap)
{
    FILE *file = fopen(path, "rb");
    size_t n = fread(out, 1, cap - 1, file);
    out[n] = '\0';
    fclose(file);
}

// Mtime granularity is fine, but make sure a rewrite looks different
static void TouchLater(const char *path)
{
    struct timespec times[2];
    clock_gettime(CLOCK_REALTIME, &times[0]);
    times[0].tv_sec += 5;
    times[1] = times[0];
    utimensat(AT_FDCWD, path, times, 0);
}

static bool OpenText(KC_Document *doc, const char *name, const char *text)
{
    char path[512], error[128];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    WriteFile(path, text);
    return KC_DocOpen(doc, path, error, sizeof(error));
}

static void TestTypingAndUndo(void)
{
    KC_Document doc;
    CHECK(OpenText(&doc, "a.c", "int x;\n"));
    CHECK(doc.language == EKC_Lang_C);
    CHECK(doc.line_count == 2);
    KC_DocMove(&doc, EKC_Move_LineEnd, false);
    KC_DocInsert(&doc, " ", 0.0);
    KC_DocInsert(&doc, "/", 0.1);
    KC_DocInsert(&doc, "/", 0.2);
    KC_DocInsert(&doc, "a", 0.3);
    CHECK(strcmp(doc.text, "int x; //a\n") == 0);
    CHECK(doc.dirty);
    // Typing within a second is one step
    CHECK(KC_DocUndo(&doc));
    CHECK(strcmp(doc.text, "int x;\n") == 0);
    CHECK(!doc.dirty);
    CHECK(doc.cursor == 6);
    CHECK(KC_DocRedo(&doc));
    CHECK(strcmp(doc.text, "int x; //a\n") == 0);
    // A pause starts a new step
    KC_DocInsert(&doc, "b", 5.0);
    CHECK(KC_DocUndo(&doc));
    CHECK(strcmp(doc.text, "int x; //a\n") == 0);
    KC_DocClose(&doc);
}

static void TestSelectionAndClipboard(void)
{
    KC_Document doc;
    CHECK(OpenText(&doc, "b.txt", "hello world\nsecond line\n"));
    KC_DocSelectWord(&doc, 7);
    char *word = KC_DocCopySelection(&doc);
    CHECK(strcmp(word, "world") == 0);
    free(word);
    KC_DocInsert(&doc, "there", 0);
    CHECK(strncmp(doc.text, "hello there\n", 12) == 0);
    KC_DocMove(&doc, EKC_Move_DocStart, false);
    KC_DocMove(&doc, EKC_Move_Down, true);
    char *line = KC_DocCopySelection(&doc);
    CHECK(strcmp(line, "hello there\n") == 0);
    free(line);
    KC_DocSelectAll(&doc);
    KC_DocBackspace(&doc, false, 0);
    CHECK(doc.length == 0 && doc.line_count == 1);
    CHECK(KC_DocUndo(&doc));
    CHECK(strcmp(doc.text, "hello there\nsecond line\n") == 0);
    KC_DocClose(&doc);
}

static void TestCursorMoves(void)
{
    KC_Document doc;
    CHECK(OpenText(&doc, "c.c", "    int long_name;\n\tx\nend"));
    KC_DocMove(&doc, EKC_Move_LineStart, false);
    CHECK(doc.cursor == 4);                         // First non-blank
    KC_DocMove(&doc, EKC_Move_LineStart, false);
    CHECK(doc.cursor == 0);                         // Then column 0
    KC_DocSetCursor(&doc, 4, false);
    KC_DocMove(&doc, EKC_Move_WordRight, false);
    CHECK(doc.cursor == 8);
    KC_DocMove(&doc, EKC_Move_WordRight, false);
    CHECK(doc.cursor == 17);                        // long_name is one word
    // Columns count tabs to the next stop; Up/Down keep the column
    KC_DocSetCursor(&doc, KC_DocLineStart(&doc, 1) + 1, false);
    CHECK(KC_DocColumnOf(&doc, doc.cursor) == 4);
    KC_DocMove(&doc, EKC_Move_Up, false);
    CHECK(doc.cursor == 4);
    KC_DocMove(&doc, EKC_Move_Down, false);
    KC_DocMove(&doc, EKC_Move_Down, false);
    CHECK(KC_DocLineOf(&doc, doc.cursor) == 2 && KC_DocColumnOf(&doc, doc.cursor) == 3);
    KC_DocMove(&doc, EKC_Move_DocEnd, false);
    CHECK(doc.cursor == doc.length);
    KC_DocClose(&doc);
}

static void TestUtf8(void)
{
    KC_Document doc;
    CHECK(OpenText(&doc, "u.txt", "añb"));
    KC_DocSetCursor(&doc, 1, false);
    KC_DocMove(&doc, EKC_Move_Right, false);
    CHECK(doc.cursor == 3);                         // ñ is two bytes
    CHECK(KC_DocColumnOf(&doc, doc.cursor) == 2);
    KC_DocBackspace(&doc, false, 0);
    CHECK(strcmp(doc.text, "ab") == 0);
    KC_DocClose(&doc);
}

static void TestIndentation(void)
{
    KC_Document doc;
    CHECK(OpenText(&doc, "d.c", "void f(void) {\n    x();\n}\n"));
    KC_DocSetCursor(&doc, 14, false);               // After {
    KC_DocNewline(&doc, 0);
    CHECK(strncmp(doc.text, "void f(void) {\n    \n", 20) == 0);
    KC_DocBackspace(&doc, false, 0);                // Back a whole level
    CHECK(strncmp(doc.text, "void f(void) {\n\n", 16) == 0);
    KC_DocTab(&doc, false, 0);
    CHECK(strncmp(doc.text, "void f(void) {\n    \n", 20) == 0);
    // Indent and outdent a block of lines
    KC_DocSelectAll(&doc);
    KC_DocTab(&doc, false, 0);
    CHECK(strncmp(doc.text, "    void f(void) {", 18) == 0);
    KC_DocTab(&doc, true, 0);
    KC_DocTab(&doc, true, 0);
    CHECK(strncmp(doc.text, "void f(void) {\n\nx();\n}", 22) == 0);
    KC_DocClose(&doc);

    // Makefiles indent with tabs
    CHECK(OpenText(&doc, "Makefile", "all:\n"));
    CHECK(doc.use_tabs);
    KC_DocMove(&doc, EKC_Move_DocEnd, false);
    KC_DocTab(&doc, false, 0);
    CHECK(strcmp(doc.text, "all:\n\t") == 0);
    KC_DocClose(&doc);
}

static void TestFind(void)
{
    KC_Document doc;
    CHECK(OpenText(&doc, "e.txt", "foo bar Foo bar foo"));
    CHECK(KC_DocCountMatches(&doc, "foo", false) == 3);
    CHECK(KC_DocCountMatches(&doc, "foo", true) == 2);
    CHECK(KC_DocFind(&doc, "foo", true, false) && doc.anchor == 0);     // At the cursor
    CHECK(KC_DocFind(&doc, "foo", true, false) && doc.anchor == 8);
    CHECK(KC_DocFind(&doc, "foo", true, false) && doc.anchor == 16);
    CHECK(KC_DocFind(&doc, "foo", true, false) && doc.anchor == 0);     // Wraps
    CHECK(KC_DocFind(&doc, "foo", false, false) && doc.anchor == 16);   // Backward wraps
    CHECK(!KC_DocFind(&doc, "nothing", true, false));
    KC_DocClose(&doc);
}

static void TestSaveKeepsLineEndingsAndMode(void)
{
    KC_Document doc;
    char path[512], error[128], text[256];
    CHECK(OpenText(&doc, "crlf.sh", "a\r\nb\r\n"));
    CHECK(doc.crlf && strcmp(doc.text, "a\nb\n") == 0);
    snprintf(path, sizeof(path), "%s/crlf.sh", dir);
    chmod(path, 0755);
    KC_DocInsert(&doc, "x", 0);
    CHECK(KC_DocSave(&doc, error, sizeof(error)));
    CHECK(!doc.dirty);
    ReadFile(path, text, sizeof(text));
    CHECK(strcmp(text, "xa\r\nb\r\n") == 0);
    struct stat info;
    stat(path, &info);
    CHECK((info.st_mode & 0777) == 0755);
    KC_DocClose(&doc);

    // Binary files are not opened
    snprintf(path, sizeof(path), "%s/binary", dir);
    FILE *file = fopen(path, "wb");
    fwrite("a\0b", 1, 3, file);
    fclose(file);
    CHECK(!KC_DocOpen(&doc, path, error, sizeof(error)));
    CHECK(strcmp(error, "Binary file") == 0);
}

static void TestExternalChanges(void)
{
    KC_Document doc;
    char path[512];
    CHECK(OpenText(&doc, "ext.c", "one\ntwo\nthree\n"));
    snprintf(path, sizeof(path), "%s/ext.c", dir);
    KC_DocSetCursor(&doc, KC_DocLineStart(&doc, 2) + 2, false);
    CHECK(KC_DocPollDisk(&doc, 0) == EKC_Disk_Same);

    // Clean: reloaded, cursor on the same line and column
    WriteFile(path, "one\nTWO changed\nthree\n");
    TouchLater(path);
    CHECK(KC_DocPollDisk(&doc, 0) == EKC_Disk_Reloaded);
    CHECK(strcmp(doc.text, "one\nTWO changed\nthree\n") == 0);
    CHECK(!doc.dirty);
    CHECK(KC_DocLineOf(&doc, doc.cursor) == 2 && KC_DocColumnOf(&doc, doc.cursor) == 2);

    // Dirty: a conflict, nothing lost
    KC_DocInsert(&doc, "MINE", 10);
    WriteFile(path, "theirs\n");
    TouchLater(path);
    TouchLater(path);
    CHECK(KC_DocPollDisk(&doc, 0) == EKC_Disk_Conflict);
    CHECK(doc.conflict && doc.dirty);
    CHECK(strstr(doc.text, "MINE") != NULL);
    CHECK(KC_DocPollDisk(&doc, 0) == EKC_Disk_Same);        // Reported once

    // Reload takes theirs, and undo brings mine back
    CHECK(KC_DocReload(&doc, 20));
    CHECK(strcmp(doc.text, "theirs\n") == 0 && !doc.conflict && !doc.dirty);
    CHECK(KC_DocUndo(&doc));
    CHECK(strstr(doc.text, "MINE") != NULL && doc.dirty);

    // Deleted on disk
    unlink(path);
    CHECK(KC_DocPollDisk(&doc, 0) == EKC_Disk_Deleted);
    CHECK(doc.missing);
    KC_DocClose(&doc);
}

static void TestSyntax(void)
{
    uint8_t classes[128];
    const char *line = "static int x = 42; // note";
    int state = KC_SyntaxLine(EKC_Lang_C, line, strlen(line), 0, classes);
    CHECK(state == KC_SYN_NORMAL);
    CHECK(classes[0] == EKC_Syn_Keyword);           // static
    CHECK(classes[7] == EKC_Syn_Type);              // int
    CHECK(classes[11] == EKC_Syn_Text);             // x
    CHECK(classes[15] == EKC_Syn_Number);           // 42
    CHECK(classes[19] == EKC_Syn_Comment);
    line = "a /* open";
    CHECK(KC_SyntaxLine(EKC_Lang_C, line, strlen(line), 0, classes) == KC_SYN_IN_COMMENT);
    line = "still */ b";
    CHECK(KC_SyntaxLine(EKC_Lang_C, line, strlen(line), KC_SYN_IN_COMMENT, classes) == KC_SYN_NORMAL);
    CHECK(classes[0] == EKC_Syn_Comment && classes[9] == EKC_Syn_Text);
    line = "#include <stdio.h>";
    KC_SyntaxLine(EKC_Lang_C, line, strlen(line), 0, classes);
    CHECK(classes[0] == EKC_Syn_Preproc && classes[7] == EKC_Syn_Preproc && classes[10] == EKC_Syn_String);
    line = "#define MAX(a) GUI_Box(a) * 2";
    KC_SyntaxLine(EKC_Lang_C, line, strlen(line), 0, classes);
    CHECK(classes[0] == EKC_Syn_Preproc && classes[8] == EKC_Syn_Function && classes[11] == EKC_Syn_Punct);
    CHECK(classes[15] == EKC_Syn_Function && classes[26] == EKC_Syn_Operator && classes[28] == EKC_Syn_Number);
    line = "Rectangle r = KC_MAX; size_t n; if (a < b) {}";
    KC_SyntaxLine(EKC_Lang_C, line, strlen(line), 0, classes);
    CHECK(classes[0] == EKC_Syn_Type && classes[10] == EKC_Syn_Text && classes[12] == EKC_Syn_Operator);
    CHECK(classes[14] == EKC_Syn_Keyword && classes[22] == EKC_Syn_Text && classes[32] == EKC_Syn_Keyword);
    CHECK(classes[35] == EKC_Syn_Punct && classes[38] == EKC_Syn_Operator);
    line = "GUI_Box b = #a \\";
    KC_SyntaxLine(EKC_Lang_C, line, strlen(line), 0, classes);
    CHECK(classes[0] == EKC_Syn_Name && classes[10] == EKC_Syn_Operator);
    CHECK(classes[12] == EKC_Syn_Preproc && classes[13] == EKC_Syn_Preproc && classes[15] == EKC_Syn_Text);
    line = "{\"key\": \"value\", \"n\": 1}";
    KC_SyntaxLine(EKC_Lang_Json, line, strlen(line), 0, classes);
    CHECK(classes[1] == EKC_Syn_Key && classes[9] == EKC_Syn_String && classes[22] == EKC_Syn_Number);
    line = "```c";
    CHECK(KC_SyntaxLine(EKC_Lang_Markdown, line, strlen(line), 0, classes) == KC_SYN_IN_FENCE);
    line = "# Title";
    KC_SyntaxLine(EKC_Lang_Markdown, line, strlen(line), 0, classes);
    CHECK(classes[2] == EKC_Syn_Heading);
    line = "echo \"$HOME\" # comment";
    KC_SyntaxLine(EKC_Lang_Shell, line, strlen(line), 0, classes);
    CHECK(classes[0] == EKC_Syn_Text && classes[5] == EKC_Syn_String && classes[14] == EKC_Syn_Comment);
    line = "build = make";
    KC_SyntaxLine(EKC_Lang_Config, line, strlen(line), 0, classes);
    CHECK(classes[0] == EKC_Syn_Key && classes[6] == EKC_Syn_Punct);
    CHECK(KC_LanguageForPath("/x/Makefile") == EKC_Lang_Config);
    CHECK(KC_LanguageForPath("a.hpp") == EKC_Lang_Cpp);
    CHECK(KC_LanguageForPath("README.md") == EKC_Lang_Markdown);
}

int main(void)
{
    snprintf(dir, sizeof(dir), "/tmp/kc-test-document-XXXXXX");
    if (mkdtemp(dir) == NULL) return 1;
    TestTypingAndUndo();
    TestSelectionAndClipboard();
    TestCursorMoves();
    TestUtf8();
    TestIndentation();
    TestFind();
    TestSaveKeepsLineEndingsAndMode();
    TestExternalChanges();
    TestSyntax();
    char command[300];
    snprintf(command, sizeof(command), "rm -r '%s'", dir);
    if (system(command) != 0) return 1;
    if (failures) { fprintf(stderr, "document: %d failure(s)\n", failures); return 1; }
    printf("document tests passed\n");
    return 0;
}
