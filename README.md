# Kairos Commander

![Kairos Commander](https://raw.githubusercontent.com/Broky-s-Toolkit/art/d7a5c408a4a687809a93c6fa30de0682166ada74/ai/commander.png)

A small native IDE for agent-assisted development, in C99 on raylib and
[ImKairos](https://github.com/equilaterus/imKairos). Claude Code is the coding
agent: it runs, unchanged, in the IDE's terminal, next to an editor that follows
the files it changes. No Electron, webview, JavaScript or server.

## Build and run

Requirements: a C compiler, raylib 5.5 (`pkg-config raylib`), Linux PTYs, and the
submodules.

```sh
git submodule update --init --recursive
sh run/build-linux.sh                   # also builds the vendored libvterm once
sh run/test-linux.sh                    # module tests and the GUI test
sh run/run-linux.sh [project-directory]
```

Without an argument it reopens the last project, or shows the launcher.

## Using it

The screen has three windows, docked: **Project** (left), **Editor** and
**Terminal**. Drag a window by its title to float it; while dragging, each place
shows a target in its middle: drop the window there to dock it (a window already
there swaps with it; hold Shift to keep it floating). Drag the edge between docked
windows to resize them. **Dock all** puts each window back in its own place.
The toolbar buttons **Project**, **Editor** and **Terminal** hide and show them.

- **Projects** (Ctrl+O): open a directory, reopen or remove recent ones, or browse
  for one. A project is just a directory; nothing is written into it.
- **Project window**: click a directory to expand it, a file to open it. **+File**,
  **+Dir**, **Rename** and **Delete** ask first; Delete removes one file or one empty
  directory, never a tree. The tree follows changes made outside the IDE.
- **Editor**: tabs (right-click closes one), Ctrl+S save, Ctrl+Shift+S save all,
  Ctrl+Z / Ctrl+Y undo and redo, Ctrl+C / X / V, Ctrl+A, Ctrl+F find (F3 next),
  Ctrl+W close, Ctrl+Tab next file, Tab / Shift+Tab indent. When a file changes
  on disk (Claude Code editing it) a clean file reloads by itself, and Ctrl+Z brings
  the previous text back; a file with unsaved changes asks: **Reload disk** or
  **Keep mine**.
- **Terminal**: **Shell**, **Claude**, **Continue** (`claude --continue`) and
  **Resume** (`claude --resume`) open tabs in the project directory, with your
  environment. While the terminal has the focus every key goes to it.
  Ctrl+Shift+C / Ctrl+Shift+V copy and paste, so does the right button; Shift+PgUp
  and Shift+PgDn or the wheel scroll back. Ctrl+` switches between editor and
  terminal.
- **Build F7**, **Run F5**, **Test F6**, **Stop** (Shift+F5) run the project's
  commands in their own tabs, after saving, and show how they ended. The commands
  come from an optional `.kairos-commander.ini` in the project (the **Commands**
  button creates it); without it they are guessed from `run/*-linux.sh`, a
  Makefile, CMake, Cargo or npm.

```ini
[commands]
build = make
run = ./bin/game
test = make test
clean = make clean
```

- **Text - / Text +** (Ctrl+- / Ctrl+=) scale the editor and terminal text.
- Unsaved text is never lost: it is kept every few seconds and comes back, still
  unsaved, when the file opens again, also after a crash.

What the IDE remembers lives in `~/.config/kairos-commander/` (or
`$XDG_CONFIG_HOME`): `settings.ini`, `history.ini`, `workspaces/` (open files,
layout, expanded directories per project) and `unsaved/`. An optional
`gui.ini` there changes ImKairos's settings (shadows, borders, scroll speed,
tab width...; every key is in `lib/imkairos/examples/gui.ini`).

## Documentation

| Topic | Document |
| --- | --- |
| How it is built, and why | [docs/technical-plan.md](docs/technical-plan.md) |
| Checks that need a person | [docs/manual-tests.md](docs/manual-tests.md) |
| Startup time and memory | [docs/performance.md](docs/performance.md) |
| Contributing | [AGENTS.md](AGENTS.md) |
