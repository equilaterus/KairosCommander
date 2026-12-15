# Kairos Commander contributor notes

- Build and test with `sh run/build-linux.sh` and `sh run/test-linux.sh`; run the
  complete suite after every behavior change.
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
- Modules that do not draw (`_syntax.h`, `_document.h`, `_project.h`,
  `_explorer.h`, `_terminal.h`) have tests in `tst/` that use real files and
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
- `KC_SCRIPT` (`src/_script.h`) drives the real application headless, for
  screenshots and workflow checks: `gamescope --backend headless -- ...`.
- Deleting is limited to one file or one empty directory, confirmed in the UI.
  Never delete a project tree recursively.
- The PTY terminal is the one process substrate for shells, Claude Code and the
  project commands. Keep the inherited environment and the project directory.
- Unsaved text must survive anything: keep the `unsaved/` copies working.
- Configuration is human-readable INI outside the project. A project never needs
  a workspace file; `.kairos-commander.ini` is optional and only holds commands.
- Commit coherent increments on the checked-out development branch; never push
  to `main`.
