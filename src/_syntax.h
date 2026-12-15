#pragma once
// > MODULE: SYNTAX
// Colors a line of source code: one class per byte.
//
// A line is colored with the state the previous line ended in (inside a C
// block comment, inside a Markdown code fence), so a document keeps that
// state per line (KC_DocSyntaxState).
#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// > TYPES
typedef enum {
    EKC_Lang_Text,
    EKC_Lang_C,
    EKC_Lang_Cpp,
    EKC_Lang_Json,
    EKC_Lang_Markdown,
    EKC_Lang_Shell,
    EKC_Lang_Config,
    EKC_Lang_Count
} KC_Language;

typedef enum {
    EKC_Syn_Text,
    EKC_Syn_Keyword,
    EKC_Syn_Type,
    EKC_Syn_String,
    EKC_Syn_Number,
    EKC_Syn_Comment,
    EKC_Syn_Preproc,
    EKC_Syn_Punct,
    EKC_Syn_Heading,        // Markdown heading, INI section
    EKC_Syn_Key,            // JSON / INI key, shell variable
    EKC_Syn_Function,       // C: a name followed by (
    EKC_Syn_Name,           // C: a type by its name (Capitalized)
    EKC_Syn_Operator,       // C: = + - * < > ! & | ...
    EKC_Syn_Count
} EKC_Syntax;

// Line states
#define KC_SYN_NORMAL       0
#define KC_SYN_IN_COMMENT   1   // C: inside /* */
#define KC_SYN_IN_FENCE     2   // Markdown: inside ``` ```

// > INDEX
KC_Language KC_LanguageForPath(const char *path);
const char *KC_LanguageName(KC_Language language);
// Colors `line` (`length` bytes, no new line) into `classes` (NULL to only
// get the state) and returns the state the next line starts in
int         KC_SyntaxLine(KC_Language language, const char *line, size_t length, int state, uint8_t *classes);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

static const char *KC_SYN_C_KEYWORDS[] = {
    "if", "else", "for", "while", "do", "switch", "case", "default", "break", "continue",
    "return", "goto", "sizeof", "typedef", "struct", "union", "enum", "static", "extern",
    "const", "volatile", "inline", "register", "restrict", "true", "false", "NULL", NULL
};
static const char *KC_SYN_CPP_KEYWORDS[] = {
    "class", "namespace", "template", "typename", "public", "private", "protected",
    "virtual", "override", "new", "delete", "this", "using", "try", "catch", "throw",
    "nullptr", "constexpr", "operator", "friend", "explicit", "mutable", "noexcept",
    "static_cast", "dynamic_cast", "reinterpret_cast", "const_cast", "decltype", "final", NULL
};
static const char *KC_SYN_C_TYPES[] = {
    "void", "char", "short", "int", "long", "float", "double", "signed", "unsigned",
    "bool", "auto", "_Bool",
    "Rectangle", "Vector2", "Color", "Texture2D", "Font", NULL
};
static const char *KC_SYN_SHELL_KEYWORDS[] = {
    "if", "then", "else", "elif", "fi", "for", "in", "do", "done", "while", "until",
    "case", "esac", "function", "return", "exit", "local", "export", "set", "unset",
    "shift", "break", "continue", "readonly", "exec", NULL
};
static const char *KC_SYN_VALUE_KEYWORDS[] = {
    "true", "false", "null", "yes", "no", "on", "off", NULL
};

static bool KC_SynIn(const char *const *words, const char *word, size_t length)
{
    for (int i = 0; words[i] != NULL; i++)
        if (strlen(words[i]) == length && strncmp(words[i], word, length) == 0) return true;
    return false;
}

static void KC_SynSet(uint8_t *classes, size_t from, size_t to, EKC_Syntax syntax)
{
    if (classes == NULL) return;
    for (size_t i = from; i < to; i++) classes[i] = (uint8_t)syntax;
}

static bool KC_SynIdentStart(char c) { return isalpha((unsigned char)c) || c == '_'; }
static bool KC_SynIdent(char c)      { return isalnum((unsigned char)c) || c == '_'; }

// End of a string that starts at `i` (its quote), escapes skipped
static size_t KC_SynStringEnd(const char *line, size_t length, size_t i)
{
    char quote = line[i++];
    while (i < length && line[i] != quote) i += line[i] == '\\' ? 2 : 1;
    return i < length ? i + 1 : length;
}

static size_t KC_SynNumberEnd(const char *line, size_t length, size_t i)
{
    while (i < length && (isalnum((unsigned char)line[i]) || line[i] == '.' || line[i] == '_')) i++;
    return i;
}

static int KC_SynC(bool cpp, const char *line, size_t length, int state, uint8_t *classes)
{
    size_t i = 0;
    size_t first = 0;
    while (first < length && isspace((unsigned char)line[first])) first++;
    bool preproc = state == KC_SYN_NORMAL && first < length && line[first] == '#';
    bool include = false;
    i = preproc ? first : 0;
    while (i < length) {
        if (state == KC_SYN_IN_COMMENT) {
            size_t start = i;
            while (i < length && !(line[i] == '*' && i + 1 < length && line[i + 1] == '/')) i++;
            if (i < length) { i += 2; state = KC_SYN_NORMAL; }
            KC_SynSet(classes, start, i, EKC_Syn_Comment);
            continue;
        }
        char c = line[i];
        size_t start = i;
        if (c == '/' && i + 1 < length && line[i + 1] == '/') {
            KC_SynSet(classes, i, length, EKC_Syn_Comment);
            break;
        }
        if (c == '/' && i + 1 < length && line[i + 1] == '*') {
            state = KC_SYN_IN_COMMENT;
            KC_SynSet(classes, i, i + 2, EKC_Syn_Comment);
            i += 2;
            continue;
        }
        if (preproc) {
            // The # and its word; after #include, <file> is a string
            i++;
            while (i < length && (line[i] == ' ' || line[i] == '\t')) i++;
            while (i < length && KC_SynIdent(line[i])) i++;
            include = i - start > 7 && strncmp(line + i - 7, "include", 7) == 0;
            KC_SynSet(classes, start, i, EKC_Syn_Preproc);
            preproc = false;
            continue;
        }
        if (c == '"' || c == '\'' || (include && c == '<')) {
            if (c == '<') { while (i < length && line[i] != '>') i++; if (i < length) i++; }
            else i = KC_SynStringEnd(line, length, i);
            KC_SynSet(classes, start, i, EKC_Syn_String);
        } else if (isdigit((unsigned char)c) || (c == '.' && i + 1 < length && isdigit((unsigned char)line[i + 1]))) {
            i = KC_SynNumberEnd(line, length, i);
            KC_SynSet(classes, start, i, EKC_Syn_Number);
        } else if (KC_SynIdentStart(c)) {
            while (i < length && KC_SynIdent(line[i])) i++;
            size_t n = i - start, next = i;
            while (next < length && (line[next] == ' ' || line[next] == '\t')) next++;
            bool caps = n > 1;
            for (size_t k = start; k < i && caps; k++) caps = !islower((unsigned char)line[k]);
            EKC_Syntax syntax = EKC_Syn_Text;
            if (KC_SynIn(KC_SYN_C_KEYWORDS, line + start, n) || (cpp && KC_SynIn(KC_SYN_CPP_KEYWORDS, line + start, n)))
                syntax = EKC_Syn_Keyword;
            else if (KC_SynIn(KC_SYN_C_TYPES, line + start, n))
                syntax = EKC_Syn_Type;
            else if (next < length && line[next] == '(')
                syntax = EKC_Syn_Function;
            else if (caps)
                syntax = EKC_Syn_Keyword;   // A macro
            else if (isupper((unsigned char)c))
                syntax = EKC_Syn_Name;      // A type
            KC_SynSet(classes, start, i, syntax);
        } else if (c == '#') {
            // # in a macro's body, and its word
            i++;
            while (i < length && KC_SynIdent(line[i])) i++;
            KC_SynSet(classes, start, i, EKC_Syn_Preproc);
        } else {
            EKC_Syntax syntax = c != 0 && strchr("(){}[];,", c) ? EKC_Syn_Punct
                              : c != 0 && strchr("*&=+-<>!|?:/%^~.", c) ? EKC_Syn_Operator : EKC_Syn_Text;
            KC_SynSet(classes, i, i + 1, syntax);
            i++;
        }
    }
    return state;
}

static int KC_SynJson(const char *line, size_t length, uint8_t *classes)
{
    size_t i = 0;
    while (i < length) {
        size_t start = i;
        char c = line[i];
        if (c == '"') {
            i = KC_SynStringEnd(line, length, i);
            size_t after = i;
            while (after < length && isspace((unsigned char)line[after])) after++;
            KC_SynSet(classes, start, i, after < length && line[after] == ':' ? EKC_Syn_Key : EKC_Syn_String);
        } else if (isdigit((unsigned char)c) || c == '-') {
            i = KC_SynNumberEnd(line, length, i + 1);
            KC_SynSet(classes, start, i, EKC_Syn_Number);
        } else if (isalpha((unsigned char)c)) {
            while (i < length && isalpha((unsigned char)line[i])) i++;
            KC_SynSet(classes, start, i, KC_SynIn(KC_SYN_VALUE_KEYWORDS, line + start, i - start) ? EKC_Syn_Keyword : EKC_Syn_Text);
        } else {
            KC_SynSet(classes, i, i + 1, ispunct((unsigned char)c) ? EKC_Syn_Punct : EKC_Syn_Text);
            i++;
        }
    }
    return KC_SYN_NORMAL;
}

static int KC_SynMarkdown(const char *line, size_t length, int state, uint8_t *classes)
{
    size_t first = 0;
    while (first < length && line[first] == ' ') first++;
    if (length - first >= 3 && strncmp(line + first, "```", 3) == 0) {
        KC_SynSet(classes, 0, length, EKC_Syn_Preproc);
        return state == KC_SYN_IN_FENCE ? KC_SYN_NORMAL : KC_SYN_IN_FENCE;
    }
    if (state == KC_SYN_IN_FENCE) {
        KC_SynSet(classes, 0, length, EKC_Syn_String);
        return state;
    }
    if (first < length && line[first] == '#') {
        KC_SynSet(classes, 0, length, EKC_Syn_Heading);
        return state;
    }
    if (first < length && line[first] == '>') {
        KC_SynSet(classes, 0, length, EKC_Syn_Comment);
        return state;
    }
    // List markers
    if (first + 1 < length && (line[first] == '-' || line[first] == '*' || line[first] == '+') && line[first + 1] == ' ')
        KC_SynSet(classes, first, first + 1, EKC_Syn_Punct);
    for (size_t i = first; i < length; i++) {
        if (line[i] == '`') {
            size_t end = i + 1;
            while (end < length && line[end] != '`') end++;
            if (end < length) end++;
            KC_SynSet(classes, i, end, EKC_Syn_String);
            i = end - 1;
        } else if (line[i] == '*' && i + 1 < length && line[i + 1] == '*') {
            const char *close = NULL;
            for (size_t j = i + 2; j + 1 < length; j++)
                if (line[j] == '*' && line[j + 1] == '*') { close = line + j; break; }
            if (close == NULL) continue;
            size_t end = (size_t)(close - line) + 2;
            KC_SynSet(classes, i, end, EKC_Syn_Keyword);
            i = end - 1;
        } else if (line[i] == '[') {
            size_t end = i + 1;
            while (end < length && line[end] != ']') end++;
            if (end + 1 < length && line[end + 1] == '(') {
                while (end < length && line[end] != ')') end++;
                if (end < length) end++;
                KC_SynSet(classes, i, end, EKC_Syn_Key);
                i = end - 1;
            }
        }
    }
    return state;
}

static int KC_SynShell(const char *line, size_t length, uint8_t *classes)
{
    size_t i = 0;
    while (i < length) {
        size_t start = i;
        char c = line[i];
        bool word_start = i == 0 || isspace((unsigned char)line[i - 1]) || line[i - 1] == ';';
        if (c == '#' && word_start) {
            KC_SynSet(classes, i, length, EKC_Syn_Comment);
            break;
        }
        if (c == '"' || c == '\'') {
            i = KC_SynStringEnd(line, length, i);
            KC_SynSet(classes, start, i, EKC_Syn_String);
        } else if (c == '$') {
            i++;
            if (i < length && line[i] == '{') {
                while (i < length && line[i] != '}') i++;
                if (i < length) i++;
            } else if (i < length && line[i] == '(') {
                i++;
            } else {
                while (i < length && (KC_SynIdent(line[i]) || (i == start + 1 && strchr("#?@*!$-", line[i]) && line[i]))) i++;
            }
            KC_SynSet(classes, start, i, EKC_Syn_Key);
        } else if (isdigit((unsigned char)c) && word_start) {
            i = KC_SynNumberEnd(line, length, i);
            KC_SynSet(classes, start, i, EKC_Syn_Number);
        } else if (KC_SynIdentStart(c)) {
            while (i < length && (KC_SynIdent(line[i]) || line[i] == '-')) i++;
            bool keyword = word_start && KC_SynIn(KC_SYN_SHELL_KEYWORDS, line + start, i - start);
            KC_SynSet(classes, start, i, keyword ? EKC_Syn_Keyword : EKC_Syn_Text);
        } else {
            KC_SynSet(classes, i, i + 1, strchr("|&;<>(){}[]=", c) && c ? EKC_Syn_Punct : EKC_Syn_Text);
            i++;
        }
    }
    return KC_SYN_NORMAL;
}

// INI, TOML, YAML, Makefiles, .gitignore...
static int KC_SynConfig(const char *line, size_t length, uint8_t *classes)
{
    size_t first = 0;
    while (first < length && isspace((unsigned char)line[first])) first++;
    if (first == length) return KC_SYN_NORMAL;
    if (line[first] == '#' || line[first] == ';') {
        KC_SynSet(classes, 0, length, EKC_Syn_Comment);
        return KC_SYN_NORMAL;
    }
    if (line[first] == '[') {
        KC_SynSet(classes, 0, length, EKC_Syn_Heading);
        return KC_SYN_NORMAL;
    }
    size_t i = first;
    // Key, up to = or : (not a Makefile recipe, which starts with a tab)
    if (line[0] != '\t') {
        size_t end = first;
        while (end < length && line[end] != '=' && line[end] != ':' && line[end] != '"' && line[end] != ' ') end++;
        size_t separator = end;
        while (separator < length && line[separator] == ' ') separator++;
        if (separator < length && (line[separator] == '=' || line[separator] == ':') && end > first) {
            KC_SynSet(classes, first, end, EKC_Syn_Key);
            KC_SynSet(classes, separator, separator + 1, EKC_Syn_Punct);
            i = separator + 1;
        }
    }
    while (i < length) {
        size_t start = i;
        char c = line[i];
        if (c == '#' && isspace((unsigned char)line[i - (i > 0)])) {
            KC_SynSet(classes, i, length, EKC_Syn_Comment);
            break;
        }
        if (c == '"' || c == '\'') {
            i = KC_SynStringEnd(line, length, i);
            KC_SynSet(classes, start, i, EKC_Syn_String);
        } else if (c == '$' && i + 1 < length && (line[i + 1] == '(' || line[i + 1] == '{')) {
            char close = line[i + 1] == '(' ? ')' : '}';
            while (i < length && line[i] != close) i++;
            if (i < length) i++;
            KC_SynSet(classes, start, i, EKC_Syn_Key);
        } else if (isdigit((unsigned char)c) && (start == 0 || !isalpha((unsigned char)line[start - 1]))) {
            i = KC_SynNumberEnd(line, length, i);
            KC_SynSet(classes, start, i, EKC_Syn_Number);
        } else if (isalpha((unsigned char)c)) {
            while (i < length && KC_SynIdent(line[i])) i++;
            KC_SynSet(classes, start, i, KC_SynIn(KC_SYN_VALUE_KEYWORDS, line + start, i - start) ? EKC_Syn_Keyword : EKC_Syn_Text);
        } else {
            KC_SynSet(classes, i, i + 1, EKC_Syn_Text);
            i++;
        }
    }
    return KC_SYN_NORMAL;
}

int KC_SyntaxLine(KC_Language language, const char *line, size_t length, int state, uint8_t *classes)
{
    KC_SynSet(classes, 0, length, EKC_Syn_Text);
    switch (language) {
    case EKC_Lang_C:        return KC_SynC(false, line, length, state, classes);
    case EKC_Lang_Cpp:      return KC_SynC(true, line, length, state, classes);
    case EKC_Lang_Json:     return KC_SynJson(line, length, classes);
    case EKC_Lang_Markdown: return KC_SynMarkdown(line, length, state, classes);
    case EKC_Lang_Shell:    return KC_SynShell(line, length, classes);
    case EKC_Lang_Config:   return KC_SynConfig(line, length, classes);
    default:                return KC_SYN_NORMAL;
    }
}

static bool KC_SynExtension(const char *dot, const char *const *list)
{
    for (int i = 0; list[i] != NULL; i++)
        if (strcmp(dot, list[i]) == 0) return true;
    return false;
}

KC_Language KC_LanguageForPath(const char *path)
{
    static const char *c[]      = { ".c", ".h", NULL };
    static const char *cpp[]    = { ".cc", ".cpp", ".cxx", ".hh", ".hpp", ".hxx", ".inl", NULL };
    static const char *json[]   = { ".json", NULL };
    static const char *md[]     = { ".md", ".markdown", NULL };
    static const char *shell[]  = { ".sh", ".bash", ".zsh", ".bashrc", ".zshrc", ".profile", NULL };
    static const char *config[] = { ".ini", ".cfg", ".conf", ".toml", ".yaml", ".yml", ".desktop",
                                    ".gitignore", ".gitmodules", ".editorconfig", ".mk", ".cmake", NULL };
    const char *slash   = strrchr(path, '/');
    const char *name    = slash ? slash + 1 : path;
    const char *dot     = strrchr(name, '.');
    if (strcmp(name, "Makefile") == 0 || strcmp(name, "makefile") == 0 || strcmp(name, "GNUmakefile") == 0 ||
        strcmp(name, "CMakeLists.txt") == 0 || strcmp(name, "Dockerfile") == 0)
        return EKC_Lang_Config;
    if (dot == NULL)                    return EKC_Lang_Text;
    if (KC_SynExtension(dot, c))        return EKC_Lang_C;
    if (KC_SynExtension(dot, cpp))      return EKC_Lang_Cpp;
    if (KC_SynExtension(dot, json))     return EKC_Lang_Json;
    if (KC_SynExtension(dot, md))       return EKC_Lang_Markdown;
    if (KC_SynExtension(dot, shell))    return EKC_Lang_Shell;
    if (KC_SynExtension(dot, config))   return EKC_Lang_Config;
    return EKC_Lang_Text;
}

const char *KC_LanguageName(KC_Language language)
{
    static const char *names[EKC_Lang_Count] = { "Text", "C", "C++", "JSON", "Markdown", "Shell", "Config" };
    return language >= 0 && language < EKC_Lang_Count ? names[language] : "Text";
}
#endif
// < MODULE: SYNTAX
