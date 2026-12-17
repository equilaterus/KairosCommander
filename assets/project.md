# Contributor notes

## Build and run

```sh
sh run/build-linux.sh       # builds into bin/
sh run/test-linux.sh        # the complete suite: after every behavior change
sh run/run-linux.sh
```

- Run them as they are, from the root of your worktree; do not work out another
  way to build before. One that is missing is written there, in `run/`.

## How we work

- Each ship works in its own git worktree and branch. A new worktree lacks the
  submodules: the build brings them (`git submodule update --init`).
- Simple and direct: what is asked, with what the project already has. No
  frameworks, layers nor options for later. Fix the cause, not the symptom.
- Commit coherent increments, one thing each, with a message that says why.
- To integrate: merge the development branch into yours (`dev`, or the main one
  if there is no other), solve the conflicts keeping both sides, run every test
  again and push there without forcing. Never push to `main` when there is a `dev`.
- Then bring the main checkout (the first of `git worktree list`) up to date with
  `git pull --ff-only`; with changes in the way, leave it as it is and say so.
- Never delete a project tree, a worktree or work that is not yours.
- When how something works changes, its document in `docs/` changes too.

## Structure (C projects)

- C99, Linux first, raylib and ImKairos. No Electron, webview nor JavaScript.
- Unity build: `src/main.c` is the one translation unit and includes every module,
  a header in `src/` with its implementation under `#ifdef IMPLEMENT_ALL`.
- `src/` sources, `run/` scripts, `tst/` tests, `docs/` documents, `assets/` or
  `art/` resources, `lib/` libraries as pinned submodules, not edited from here,
  `bin/` what is built, never in git.
- Builds without warnings: `-std=c99 -Wall -Wextra`.

## Tests

- Small C programs, no framework: they return 1 when something fails.
- They never open a window on the desktop, take the focus, make sound nor open
  another program. What needs a window runs headless (`gamescope --backend
  headless`, or `xvfb-run`).
- The suite is fast, a few seconds: simulated time, never a fixed sleep; a real
  process is waited for on a condition, with a limit.
