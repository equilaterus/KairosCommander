# Kairos Commander contributor notes

## Build and run

```sh
sh run/build-linux.sh       # bin/dbg-linux/kairos-commander
sh run/test-linux.sh        # the complete suite: after every behavior change
KC_SCRIPT='wait 2; shot /tmp/a.png; quit' sh run/run-linux.sh <project>    # the real IDE, headless: src/_script.h
```

- Run them as they are, from the root of your worktree. They find the compiler
  (SteamOS has none: VSCodium's Flatpak), raylib and gamescope, and bring the
  submodules a new worktree lacks: `lib/imkairos` and, inside it, `art/broky`.
  Do not install, copy or link any of it by hand.
- `lib/imkairos is not at the pinned commit` after a merge: run the command the
  warning gives.

## Rules

- C99, Linux first, raylib and ImKairos. No Electron, webview, JavaScript or
  server layer.
- Same structure as ImKairos: every module is a header in `src/` with its
  implementation under `#ifdef IMPLEMENT_ALL`, and `src/main.c` is the one
  translation unit that includes them all. Name things as ImKairos does
  (`KC_PascalCase` functions, `KC_Type` structs, `EKC_Enum` values), indent the
  code between Begin and End, and use aligned declarations where it reads better.
- ImKairos is pinned as `lib/imkairos`; do not edit the submodule from here. Use its
  grid for layout, act inside the control's `if`, take colors from its theme for
  chrome. Only generally reusable controls go upstream.
- `lib/libvterm` is vendored libvterm 0.3.3 (MIT), unmodified; `run/build-libs.sh`
  builds it. Do not edit it.
- `_keyboard.h` and `_keyboard_input.h` (the on-screen keyboard) will move to
  ImKairos: only raylib and the GUI in them, nothing of the IDE.
- Modules that do not draw (`_project.h`, `_explorer.h`, `_terminal.h`,
  `_session.h`, `_git.h`, `_sync.h`, `_check.h`, `_backlog.h`, `_gamepad.h`) have
  tests in `tst/` that use real files and
  processes. Behavior of the windows goes in `tst/test_gui.c`, which drives the
  real IDE with scripted input (ImKairos's `tests/input.h`); add a check there.
- Keep the suite fast (about 2.5 s; the GUI test about 1.5 s). As in ImKairos
  #85, `test_gui` runs on the tests' clock: `GetTime`, `GetFrameTime` and
  `SetTargetFPS` are wrapped, each frame is 1/60 s and frames do not wait, so
  count frames for GUI timing (double clicks, polls, blinks). Use `RealTime()`
  or `FramesFor()` only to wait on real processes or the disk, always with a
  condition and a time limit, never a fixed sleep. A new raylib function the
  tests replace goes in the `--wrap` list of `run/test-linux.sh`. The builds
  run in parallel; do not add steps that serialize them.
- Dictation (whisper.cpp) is installed once, apart from the project, in
  `~/.local/share/kairos-commander/voice`: never build it in a worktree; the tests
  use stand-ins (`KC_VOICE`). `run/build-voice.sh` does nothing when it is there.
- `KC_SCRIPT` (`src/_script.h`) drives the real application headless, for
  screenshots and workflow checks. It starts itself in a headless gamescope.
- Tests and scripted runs never open a window on the desktop: it takes the
  user's focus. `TEST_VISIBLE=1` and `KC_VISIBLE=1` show it, only when the user
  asks. What needs a real window manager (fullscreen, focus) is checked in
  `kwin_wayland --virtual --xwayland`, under `dbus-run-session`; a dock, with
  `kscreen-doctor` there (another mode, an output disabled).
- Tests and scripted runs never make sound: the music does not start under
  `KC_SCRIPT` or `KC_SILENT`, and the tests do not open the audio device.
- Deleting is limited to one file or one empty directory, confirmed in the UI.
  Never delete a project tree recursively.
- The PTY terminal is the one process substrate for shells, Claude Code and the
  project commands. Keep the inherited environment and the project directory.
- Sessions (ships) know what Claude Code does only from real events: the hooks
  added with `--settings` (`_session.h`), git, the processes. Never make up
  progress. `KC_CLAUDE` replaces the `claude` executable (the GUI test's
  stand-in). Git and other helpers run as `KC_Proc`, never blocking a frame.
- A restart hands the running terminals to the next executable across `exec`
  (`KC_AppHandOver`, `KC_TermSave`). New lines in the `handover` file are fine;
  when what there is changes meaning (also the values of `EKC_Ship`, `EKC_Outbox`
  and `EKC_Cmd`), raise the number in `KC_HANDOVER`.
- The Orbital and Cockpit views are pixel art at about 640x480, whole-factor
  nearest-neighbor scaling; the art comes from `run/build-art.sh` (`docs/art.md`),
  text and data on it are drawn by the program. A session's worktree is never
  removed by the IDE.
- A commander's protocol is `assets/commander.md`, read when its Claude Code
  starts (`KC_CommanderSystem`). What a commander learns that serves every user
  goes there, not in code nor in a memory of one machine; nothing in it of this
  project or of one user. A new order goes in `KC_AppPollCommander`, that file and
  the tests. Keep in it the texts of the Orbit's buttons (`KC_COMMANDER_*`).
- What every C project of the user must be (folders, unity build, tests) is
  checked by `_check.h`, and told to ships by `assets/project.md`: when one
  changes, the other too. This project passes its own check (`tst/test_check.c`).
- Unsaved text must survive anything: keep the `unsaved/` copies working.
- Configuration is human-readable INI outside the project. A project never needs
  a workspace file; `.kairos-commander.ini` is optional and only holds commands.
- Commit coherent increments on the checked-out development branch; never push
  to `main`; YES push to `dev`.
- After pushing to `dev` from a ship's worktree, sync the main checkout (the
  first of `git worktree list`, on `dev`): `git -C <checkout> pull --ff-only`.
  File > Build and restart builds that one. If it has local changes in the way
  or is on another branch, leave it as it is and say so.
