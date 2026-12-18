# Kairos Commander

![Kairos Commander](https://raw.githubusercontent.com/Broky-s-Toolkit/art/d7a5c408a4a687809a93c6fa30de0682166ada74/ai/commander.png)

A small native IDE for agent-assisted development, in C99 on raylib and
[ImKairos](https://github.com/equilaterus/imKairos). Claude Code is the coding
agent: it runs, unchanged, in the IDE's terminal, next to an editor that follows
the files it changes. No Electron, webview, JavaScript or server.

## Install

From the clone, one command builds everything (raylib 5.5 when the system has
none, the IDE, dictation, Claude Code when it is missing) and writes the
launcher: an entry in the applications menu and a shortcut on the desktop. Then
a double click opens it.

```sh
sh run/install-steamos.sh       # SteamOS (and Fedora Silverblue, Kinoite, Bazzite): the compiler of VSCodium's Flatpak, no sudo
sh run/install-fedora.sh        # Fedora: its packages with dnf (sudo)
```

`--no-voice` skips dictation, `--no-claude` Claude Code. Run it again to build
what changed. The shortcut runs `bin/dbg-linux/kairos-commander` of that clone.

## Build and run

Requirements: a C compiler, raylib 5.5 (`pkg-config raylib`), Linux PTYs, and the
submodules (the build brings the ones that are missing).

```sh
sh run/build-linux.sh                   # also builds the vendored libvterm once
sh run/test-linux.sh                    # module tests and the GUI test
sh run/run-linux.sh [project-directory]
```

Without an argument it reopens the last project, or shows the launcher.

## Using it

Kairos Commander looks like a 1993 PC space simulator, over
a dark Voronoi wallpaper; the desk has three columns: two ship cockpits side by side, and
at the right the **Orbit** over the **Project** (the files of the focused
ship's worktree). Every one is an ImKairos window: drag a title to undock it,
drop it on a slot's target to dock it, drag the edges to resize the columns
(kept in `settings.ini`); the editor, the terminal and the diff float over
them.

- **Orbit**: a panel per agent session, a ship, in its own window. A session is Claude Code
  working on a project in its own git worktree (`kc/<name>-<id>` branch; a project
  that is not a repository is worked on directly). **NEW SHIP** (or `N`) asks for
  the project, a name and an optional first prompt (several lines: Enter or **Launch** sends it, Shift+Enter is a new line).
  A panel has the ship, its name, the **map of its tasks** in blocks, as a disk
  tool's, with their percentage (solid: OK; yellow, with a moving head: in
  progress; a red cross: failed; hollow: pending), its state and what it is on,
  and its **gas**: what is left of its context window. All of it as its Claude
  Code reports it; without news, nothing is made up. At the top, always, what is
  left of your **plan**: the five hours and the week. A ship that waits for you
  (a permission, the end of a turn) bobs. One click on a panel (or
  `1`-`9`) opens its cockpit; the wheel moves them when they do not fit. Sessions are kept: a dormant ship resumes its own
  Claude Code conversation (`claude --resume <id>`) when you enter it.
- **Cockpit**: an ImKairos window per ship. Opened, it docks in a free cockpit
  column, or takes the place of the one in front less recently (that session
  goes on); maximize one for the full view. In a column it is compact: the
  buttons in two rows, the ship's progress under the conversation, big: its
  percentage, its tasks OK (and failed), their blocks and the tasks themselves.
  Its **View** button picks how it looks: **Auto** (the default) paints the
  cockpit art when the window is big enough for its monitors to read well and
  only ImKairos controls on the grid when it is not, changing as you resize;
  **Art** always the art; **Compact** always the controls. Its main monitor is
  **Claude Code's own screen**, the terminal it runs in: its colors, its
  markdown, its tools and its dialogs. Click it and write there; Escape is
  Claude Code's while it has the keyboard. Over it are the ship's state, its
  gas, the map of its tasks and a row for each, `3 [IN PROGRESS] its text` (OK, FAILED,
  PENDING); a click on one with subtasks (`+ 2/4`) shows them. Under it, the images. The **Screen** button changes it to the
  conversation (**Chat**) and back; without Claude Code running, without room
  (48 columns) or over the art it is the conversation at first. A terminal shows
  in one place: the Terminal window says when a cockpit has it, and
  **Terminal** opens a shell of the worktree then. The conversation shows the ship's
  tasks and progress, what it is doing, Claude's answers, pending
  authorizations (**Allow** / **Deny**), the instruction field (Enter or
  **Send** sends it to Claude Code: it waits, shown in the conversation, until
  Claude Code is up and without a dialog, and stays there until Claude Code
  says it arrived; if it does not, it comes back to the field), the worktree (branch, changed files, lines
  added and deleted) and the systems (build, test, run, running processes, the
  run's output). The buttons, in two rows, act on that ship's worktree:
  **Integrate** · **Run** · **Stop**, then **Terminal** · **Diff** · **Rename** · **Hangar**.
  **Run** runs its worktree with **Integrate** off, or with it on the main checkout,
  where its work goes, built first; on a ship of Kairos Commander itself it is
  **Build and restart**, without **Stop**: with Integrate on the IDE restarts with
  the main checkout, with it off with the ship's version (below); **Stop**
  (its build, run or test; never Claude Code),
  **Diff** (the ship's work: what its branch has and the
  development branch does not, committed or not, new files too; once integrated,
  its last commit), **Terminal** (Claude Code's own screen and the
  shells); F7 builds and F6 tests. **Integrate: on** (at first) has the ship take
  its finished work to the development branch by itself (the one the project's
  rules name, else `dev`, else the main one); a click turns it **off** and the work
  stays committed on the ship's branch. Claude Code is told with each instruction,
  and in the middle of one when it changes; a ship without a worktree, or a
  commander, has no such button (a commander has only **Hangar**). The cockpit brought to the front is the
  selected ship: the Project window shows its worktree. **Hangar** sends
  the ship to the hangar and puts its cockpit away (**Launch** there brings it
  back to the orbit); Escape only puts the cockpit away. **Rename** changes the
  ship's name (not its branch nor its worktree; Claude Code's own list of
  conversations has the new one the next time the ship starts). Every session keeps
  running in the background. Up to 24 ships in
  orbit (`KC_MAX_ORBIT`); those in the hangar do not count.
- **Orbit and Project**: the right column is part of the desk: no title bar,
  they are not closed nor moved. The Orbit has three tabs: **Active** (the panels
  of the ships not in the hangar) and **Hangar**: the plan in detail (used, left,
  when each limit starts again, who told it and when), then every ship in a row
  with its state, its tasks done, its gas and **Open**, scrolled with the wheel
  when they do not fit; its cockpit has
  **Hangar** and **Launch**. **Stats**: what each ship has used in all, the one
  that cost most first: its cost (Claude Code's own estimate, at the API's
  prices; a plan does not bill it), its tokens out, in and read from the cache, from its
  conversation's file and its subagents'.
- **Commander**: a ship that watches over the others. **Commander**,
  under the Orbit's tabs Active, Hangar and Stats (or `C`), launches one on the
  selected ship's project and it reports on the fleet; then the button is **Talk
  to commander**: its cockpit, with the keyboard in it. There, before **Hangar**,
  **Status** asks it how every ship is, **Clean up** to send those that are done
  to the hangar. While there is one, these buttons use it, and launch no other until its
  context grows to 100K tokens (`renew_at` in `settings.ini`, in thousands; 0
  never), or to 50K when it has not answered for an hour (`renew_cold_at`: its
  context is no longer cached, and going on would pay all of it again): then your next instruction, from those buttons or the cockpit's Send,
  starts a new one with a clean context, in the same worktree, and the old one goes
  to the hangar. Nothing is launched by itself, only by an instruction of yours; the new one can
  read the end of the old conversation (`sessions/<id>/previous.md`). What you type
  straight in Claude Code's screen goes to the one there is. A
  ship whose name or prompt's first line is just "Commander" (or "Comandante")
  is one too. **Commander** in New ship launches another, with the
  prompt written there. It speaks in summaries (the overview first, in a table;
  details when asked) and can send ships to the hangar and bring them back (ask
  it to hide those that are done), and pass your instructions to them, waking
  up those that are not running. In the Orbit it flies first, twice as big and
  outlined in gold; its cockpit's title bar is gold too. The IDE keeps every ship's state for it in
  `sessions/<id>/fleet.md` and carries out the files it writes in
  `sessions/<id>/orders/` (`hangar <ship>`, `launch <ship>`,
  `tell <id> <instruction>`, `new <task>`: a new ship with that task, making room
  in a full orbit with the ships that are done). A ship that is done (not working,
  with a conversation, its tasks done, nothing uncommitted and its commits in the
  development branch) goes to the hangar by itself, unless it is the selected one;
  brought back, it stays until it works again. Its worktree and branch are kept.
  Its protocol (what it may do, when a ship is done, how the work is integrated,
  how it speaks) is [`assets/commander.md`](assets/commander.md): it comes with
  the repository, every commander loads it when its Claude Code starts, and you
  change how yours works by editing it. It follows each project's own rules
  (AGENTS.md, CLAUDE.md) first.
- **Images**: when a ship's messages name image files (paths or markdown
  links, relative to its worktree), the cockpit lists them over the
  instruction field; one opens in the **Image** window (fitted, read again when
  the file changes, the others with Older / Newer). Claude Code in a ship is
  told to give the paths of the images it makes, so "show me how it looks"
  works. An image clicked in the Project window opens there too.
- **Menu bar**: **File** (New ship, Change project: any project in the Project
  window and the editor, Build and restart, Exit), **Recent** (the projects
  opened before), **Options** (fullscreen: on
  by default and kept in `settings.ini`, music, the GUI font: ShareTech or
  Unifont, the text font: Unifont or pixel, the text size: 1x, 1.5x, 2x, 3x
  or 4x with **-** and **+**, **Reset layout**: the three columns as at first), and at the right
  the **clock**: a click on its AM/PM changes it to 24 hours (kept in
  `settings.ini`), on its 24H back. **Build and restart** saves the open files,
  syncs the IDE's main checkout (fetch, and its upstream merged), builds it (`run/build-linux.sh`; on SteamOS with the
  compiler of VSCodium's Flatpak), then closes as Exit does and starts the new
  executable in the same process; if the build fails the IDE goes on, with the
  first error at the top and all of them in `bin/restart-build.log`. The ships and the terminals **go on meanwhile**: their
  processes are the same ones after it, with their screens, and their cockpits
  open again. A version of the IDE from before this cannot take them: it asks
  before cutting a ship in the middle of a turn, and tells it to go on once
  back. The same if the new version falls before it is up.
- **Project** (menu bar): **Run dev** builds and runs the project's main checkout
  (the item says its branch), also from a ship's worktree; when the project is
  Kairos Commander itself the IDE restarts with it, as Build and restart, instead
  of opening a second one. The rest opens the **Instructions** window: what agents are told,
  and whether the project in the Project window is ready for them. What is missing
  comes first, then what is to look at, then what is OK.
  **AGENTS.md**: the project's own (or its CLAUDE.md), and whether it says how to
  build, test, commit, integrate and where things go; **Edit** opens it in the editor,
  **Create from Base** writes one where there is none. **Structure**: the usual
  folders, `src/main.c` as the one translation unit, modules as ImKairos's,
  the scripts in `run/`. **Tests**: one command, small C programs, that open no window
  on the desktop nor other programs, make no sound and do not sleep. It only
  reads text (words and names: a hint, not a verdict) and runs nothing; **Review** or
  **Fix with a ship** opens New ship with the prompt and what was found written, for you to
  launch. **Base**: the instructions of a ship whose project has no AGENTS.md,
  also what a new one starts from ([`assets/project.md`](assets/project.md));
  **Edit** makes your copy, `project.md` in the configuration directory (delete it
  to go back). **Commander**: its protocol, only to read.
- **Build and restart on a ship** (the cockpit's button, instead of Run, on ships of Kairos Commander
  itself; with **Integrate** on it restarts with `dev`: integrated work is there already) with it off tries that ship's version **without merging it to `dev`**: it merges
  `dev` (the main checkout's branch) and its upstream into the ship's branch,
  builds its worktree, uncommitted changes too, and restarts with it. `dev` does
  not change and nothing is pushed. The menu bar says which version is being
  tried; **File > Build and restart: back to dev** returns. When there are
  conflicts (or changes not committed in the way) nothing is merged nor
  restarted: a window tells the files, and **Send to a new ship** launches one
  that solves them in its own worktree and brings them to the first if it can.
  Needs git 2.38.

How Claude Code reports: it runs unchanged in a terminal, started with
`--settings` hooks that write each event (prompt, tool, task list, permission,
end of turn) to `~/.config/kairos-commander/sessions/<id>/events/`, read and
deleted by the IDE, and a status line command that writes its context window
and the plan's limits to `sessions/<id>/status.json` (in these sessions it replaces your own status
line). Every ship but a commander has to keep its task list in
`sessions/<id>/tasks.md` (`[ ]`, `[>]`, `[x]`, `[!]`, subtasks indented): it is
told to, reminded at each instruction, and a hook (`report.sh`) refuses its edits,
and any tool from the eighth call, until the list of that instruction is written
(three times at most: a ship that cannot write it still works). A ship already
running has it from its next start. Nothing is changed in your Claude Code configuration. `claude` is taken
from the `PATH`, `~/.local/bin`, `~/.claude/local` or, without those, the newest
Claude Code extension of VS Code or VSCodium; `KC_CLAUDE` names another one.

- **Fullscreen** (F11 or Options): the window manager's real one, over panels and
  title bars; on by default and kept for the next start. **Fullscreen keeps focus** (on by
  default) takes the focus back when another window opens by itself and says so;
  Alt+Tab goes to that window. `[window] fullscreen, keep_focus` in `settings.ini`.
- **Steam Deck mode** (Options, off by default): a see-through keyboard on the
  screen while a text field, the editor or a terminal is written. It goes to the
  top when the field is at the bottom (**Move** changes it, **Hide** puts it away
  until the next click), has ñ, accents, Ctrl and symbols, and goes away when a
  real keyboard types (until another field is written). **R1** turns it on and
  off, and so does a click on the input's state in the menu bar, beside the
  clock: the mode, and what is between the gamepad and the IDE, read from the
  system (Steam Input's Desktop layout, Steam Input with a game's layout, a
  gamepad without Steam Input, no gamepad). `[steam_deck] mode, keyboard_opacity`
  in `settings.ini`.
- **On a Steam Deck, Steam Input**: the IDE started from the desktop gets Steam's
  **Desktop layout**, which turns the buttons into keys: A Enter, **B Esc**,
  **X opens Steam's own keyboard** (B closes it), Y Space, L1 Ctrl, **R1 Alt**,
  R2 a click. The IDE takes an Alt pressed and released alone as R1 there. To
  keep X and the others from doing that, add the IDE to Steam as a non-Steam
  game, start it from Steam, and give it a layout where X sends nothing (or the
  gamepad's X) and R1 the gamepad's R1: the bar then says "game layout".
- **Tasks** (a tab of the Orbit): tasks kept for later, per project, which stay
  when no plan is left (`backlog.ini` in the configuration, never in the
  project). **Keep** (or Enter) adds one, **^** moves it up, **Edit** takes it back
  into the field, **Launch** makes a new ship with it. With **Auto: on**, while
  the plan has room (both limits under 90%), the next one goes to a free ship of
  the project: its turn ended with its tasks done and nothing uncommitted.
- **Wake ships when the limit resets** (Options, off by default): a ship whose
  turn ended at the plan's limit (Claude Code's `StopFailure` hook, `rate_limit`)
  is told to go on with its task a minute after the reset its status line gave.
  Not one in the hangar; nothing happens before that reset is known.
  `[plan] wake_after_limit` in `settings.ini`.
- **Talk** (New ship, every cockpit and the Tasks tab): dictates instead of typing; a second
  click (**Stop**) writes it: in New ship's prompt, in the conversation's field or,
  with **Screen: Claude**, in Claude Code's own prompt. Nothing is sent until you
  do: **Launch**, or the **Send** beside Talk at the bottom of the cockpit.
  whisper.cpp does it on this computer, in the language spoken; install it once
  with `sh run/build-voice.sh` (190 MB), in `~/.local/share/kairos-commander/voice`
  for every checkout and ship, apart from the project's build; with Vulkan it runs on the GPU, about
  2 s instead of 10 on a Steam Deck. Recording needs PipeWire's `pw-record`.
  The light on the button is green while the microphone hears you; **No sound**
  there when nothing has been heard at all: the microphone does not hear you
  (SteamOS silences what it does not take for a near voice); speak nearer or
  choose another one in the system's sound settings.
- A ship launched without a name takes one from its prompt.
- **Music**: Broky's *Drift Over D* (`art/broky/ai/mus`) plays repeating in the
  background; a file in `assets/music/` (the first by name: mp3, ogg, wav, flac,
  xm, mod) or `[sound] music = path` in `settings.ini` replaces it, `volume`
  sets it. **Music / Silent** in the Orbit window or `M` there silence it.
- **More settings** (`settings.ini`, `[space]`): `ship_speed` (1 default, 0 still),
  `cockpit_art` (how cockpits open: `compact`, the default, or `art`), `whole_scale`
  (1: the art only at whole factors, pixel-exact), `side_width`, `orbit_height`,
  `agents_split` (the desk's columns, as fractions).
- **Fonts**: the terminals, the explorer and the monitors use Unifont, or
  raylib's pixel font by choice: **Pixel / Unifont** in the Orbit window, `F`
  there, or the button in the Terminal window (`font = unifont | pixel` in
  `settings.ini`).
- **Project window**, three tabs. **Home**, the one at the start: the welcome,
  with the picture of Kairos Commander. **Git**: the branch, what is to push or pull, what
  is not committed and the latest commits (no merges), the ones only in this
  branch apart from the history. A click on one opens the **Diff** window beside
  it: the files it changed at the left; at the right the selected one's lines,
  numbered, with what was deleted in red, what was added in green and the changed
  part of each line marked. **Open** shows the file as it is now. What is not
  committed is read again by itself. It only reads the repository. **Files**:
  click a directory to expand it, a file to open it. **+File**,
  **+Dir**, **Rename** and **Delete** ask first; Delete removes one file or one empty
  directory, never a tree. The tree follows changes made outside the IDE.
- **Editor**: tabs (right-click closes one), Ctrl+S save, Ctrl+Shift+S save all,
  Ctrl+Z / Ctrl+Y undo and redo, Ctrl+C / X / V, Ctrl+A, Ctrl+F find (F3 next),
  Ctrl+W close, Ctrl+Tab next file, Tab / Shift+Tab indent. When a file changes
  on disk (Claude Code editing it) a clean file reloads by itself, and Ctrl+Z brings
  the previous text back; a file with unsaved changes asks: **Reload disk** or
  **Keep mine**.
- **Terminal**: **Shell**, **Claude**, **Continue** and **Resume** open tabs in the
  ship's worktree, with your environment. While the terminal has the focus every
  key goes to it. Ctrl+Shift+C / Ctrl+Shift+V copy and paste, so does the right
  button; Shift+PgUp and Shift+PgDn or the wheel scroll back. Ctrl+` switches
  between editor and terminal.
- **Build F7**, **Run F5**, **Test F6**, **Stop** (Shift+F5) also work as keys.
  The commands come from an optional `.kairos-commander.ini` in the project;
  without it they are guessed from `run/*-linux.sh`, a Makefile, CMake, Cargo or
  npm.

```ini
[commands]
build = make
run = ./bin/game
test = make test
clean = make clean
```

- Ctrl+- / Ctrl+= scale the editor and terminal text.
- Unsaved text is never lost: it is kept every few seconds and comes back, still
  unsaved, when the file opens again, also after a crash.

What the IDE remembers lives in `~/.config/kairos-commander/` (or
`$XDG_CONFIG_HOME`): `settings.ini`, `history.ini`, `sessions.ini` (the ships),
`project.md` (your base instructions, if you edited them), `sessions/` (hook events not read yet), `worktrees/` (the ships' worktrees, never
deleted by the IDE), `workspaces/` (open files, layout, expanded directories per
project) and `unsaved/`. An optional
`gui.ini` there changes ImKairos's settings (shadows, borders, scroll speed,
tab width...; every key is in `lib/imkairos/examples/gui.ini`).

## Documentation

| Topic | Document |
| --- | --- |
| How it is built, and why | [docs/technical-plan.md](docs/technical-plan.md) |
| Checks that need a person | [docs/manual-tests.md](docs/manual-tests.md) |
| Startup time and memory | [docs/performance.md](docs/performance.md) |
| The pixel art and its pipeline | [docs/art.md](docs/art.md) |
| Contributing | [AGENTS.md](AGENTS.md) |
