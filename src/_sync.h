#pragma once
// > MODULE: SYNC
// A checkout of Kairos Commander brought up to date before it is built to
// restart: the remote fetched, its branch's upstream merged and, in a ship's
// worktree, the branch of the main checkout (dev) too. Nothing is pushed, dev
// does not change because of a ship, and a merge with conflicts is never
// started: the files are told, for a ship to solve them.
#include "_session.h"

// What the sync's process exits with; another status is an error
#define KC_SYNC_CONFLICTS   3       // Output: the branch, then the files in conflict
#define KC_SYNC_BLOCKED     4       // Output: the branch, then why git does not merge it

// > INDEX
bool    KC_SyncStart(KC_Proc *proc, const char *root);
// The main checkout of a ship's worktree; `root` itself when it is not one
void    KC_SyncMainCheckout(const char *root, char *out, size_t size);
bool    KC_SyncBranch(const char *root, char *out, size_t size);    // The branch checked out in it
// The instruction for the ship that solves what stopped the sync of `root`
void    KC_SyncPrompt(const char *root, const char *branch, const char *ref, const char *detail, char *out, size_t size);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

// Needs git 2.38 (merge-tree --write-tree: the conflicts without touching the
// files). A new worktree has no submodules: the ones the build needs, taken
// from the main checkout's
static const char KC_SYNC_SCRIPT[] =
    "export LC_ALL=C GIT_TERMINAL_PROMPT=0\n"
    "dir=$(git rev-parse --absolute-git-dir 2>/dev/null) || { echo 'Not a git repository'; exit 0; }\n"
    "common=$(git rev-parse --path-format=absolute --git-common-dir)\n"
    "modules() { git ls-tree -r HEAD | grep '^160000'; }\n"
    "upstream() { git for-each-ref --format='%(upstream:short)' \"refs/heads/$1\"; }\n"
    "before=$(modules); merged=; note=\n"
    "if [ -n \"$(git remote)\" ]; then\n"
    "    timeout 30 git fetch -q >/dev/null 2>&1 || note=' (the remote does not answer: not fetched)'\n"
    "fi\n"
    "refs=$(upstream \"$(git symbolic-ref --short -q HEAD)\")\n"
    "if [ \"$dir\" != \"$common\" ]; then\n"
    "    base=$(git --git-dir=\"$common\" symbolic-ref --short -q HEAD) || base=$(git --git-dir=\"$common\" rev-parse HEAD)\n"
    "    refs=\"$refs $base $(upstream \"$base\")\"\n"
    "fi\n"
    "for ref in $refs; do\n"
    "    git rev-parse -q --verify \"$ref^{commit}\" >/dev/null || continue\n"
    "    git merge-base --is-ancestor \"$ref\" HEAD && continue\n"
    "    for state in MERGE_HEAD CHERRY_PICK_HEAD REVERT_HEAD rebase-merge rebase-apply; do\n"
    "        [ ! -e \"$dir/$state\" ] || { echo \"$ref\"; echo 'A merge or a rebase is not finished there'; exit 4; }\n"
    "    done\n"
    "    out=$(git merge-tree --write-tree --name-only --no-messages HEAD \"$ref\" 2>&1); code=$?\n"
    "    if [ $code = 1 ]; then echo \"$ref\"; printf '%s\\n' \"$out\" | tail -n +2; exit 3; fi\n"
    "    [ $code = 0 ] && out=$(git merge -q --no-edit \"$ref\" 2>&1) || {\n"
    "        [ ! -e \"$dir/MERGE_HEAD\" ] || git merge --abort >/dev/null 2>&1\n"
    "        echo \"$ref\"; printf '%s\\n' \"$out\"; exit 4\n"
    "    }\n"
    "    merged=\"$merged${merged:+, }$ref\"\n"
    "done\n"
    "sub() {\n"
    "    if [ -d \"$3\" ]; then git -C \"$1\" submodule update -q --init --reference \"$3\" \"$2\" 2>&1\n"
    "    else git -C \"$1\" submodule update -q --init \"$2\" 2>&1; fi\n"
    "}\n"
    "kairos=$common/modules/lib/imkairos\n"
    "if [ -f .gitmodules ] && { [ \"$before\" != \"$(modules)\" ] || [ ! -e lib/imkairos/.git ] || [ ! -e lib/imkairos/art/broky/.git ]; }; then\n"
    "    sub . lib/imkairos \"$kairos\" && sub lib/imkairos art/broky \"$kairos/modules/art/broky\" || exit 1\n"
    "fi\n"
    "[ -n \"$merged\" ] && echo \"Merged $merged$note\" || echo \"Up to date$note\"\n";

bool KC_SyncStart(KC_Proc *proc, const char *root)
{
    char *argv[] = { "/bin/sh", "-c", (char *)KC_SYNC_SCRIPT, NULL };
    return KC_ProcStart(proc, root, argv);
}

// The git directory of `root`: in a worktree .git is a file that names it
static void KC_SyncGitDir(const char *root, char *out, size_t size)
{
    char path[KC_PATH_MAX + 8], line[KC_PATH_MAX + 16] = "";
    snprintf(path, sizeof(path), "%s/.git", root);
    snprintf(out, size, "%s", path);
    struct stat info;
    if (stat(path, &info) != 0 || !S_ISREG(info.st_mode)) return;
    FILE *file = fopen(path, "r");
    if (file == NULL) return;
    if (fgets(line, sizeof(line), file) != NULL && strncmp(line, "gitdir: /", 9) == 0) {
        line[strcspn(line, "\n")] = '\0';
        snprintf(out, size, "%s", line + 8);
    }
    fclose(file);
}

void KC_SyncMainCheckout(const char *root, char *out, size_t size)
{
    char directory[KC_PATH_MAX];
    KC_SyncGitDir(root, directory, sizeof(directory));
    char *worktrees = strstr(directory, "/.git/worktrees/");
    if (worktrees != NULL) *worktrees = '\0';
    snprintf(out, size, "%s", worktrees != NULL ? directory : root);
}

bool KC_SyncBranch(const char *root, char *out, size_t size)
{
    char directory[KC_PATH_MAX], path[KC_PATH_MAX + 8], line[256] = "";
    out[0] = '\0';
    KC_SyncGitDir(root, directory, sizeof(directory));
    snprintf(path, sizeof(path), "%s/HEAD", directory);
    FILE *file = fopen(path, "r");
    if (file == NULL) return false;
    if (fgets(line, sizeof(line), file) != NULL && strncmp(line, "ref: refs/heads/", 16) == 0) {
        line[strcspn(line, "\n")] = '\0';
        snprintf(out, size, "%s", line + 16);
    }
    fclose(file);
    return out[0] != '\0';
}

void KC_SyncPrompt(const char *root, const char *branch, const char *ref, const char *detail, char *out, size_t size)
{
    // The files last: a long list is what is cut
    snprintf(out, size,
        "Solve the merge of %s into %s.\n\n"
        "Kairos Commander could not sync the checkout %s (branch %s) with %s before building it. Nothing was merged there.\n\n"
        "1. Here, in your own worktree: git merge %s, then git merge %s. Solve the conflicts keeping what both sides want.\n"
        "2. If that checkout has uncommitted changes (git status and git diff HEAD there), bring them here too; do not change them there.\n"
        "3. Build, run the tests and commit on your branch.\n"
        "4. If that checkout is clean, run there: git merge --ff-only <your branch>. If git refuses, leave it as it is and say so.\n"
        "Do not push and do not merge into any other branch. Say how each conflict was solved.\n\n"
        "What stopped the sync:\n%s", ref, branch, root, branch, ref, ref, branch, detail);
}
#endif
// < MODULE: SYNC
