# Technical plan

Kairos Commander, December 2026. ImKairos pinned at `b03d627`.

## What ImKairos gives, and what the IDE adds

ImKairos provides overlapping windows (move, resize, minimize, maximize, z-order),
the grid, buttons, text inputs, tabs, overlays and a focus model, all immediate
mode, drawn into one render texture, and docking (`_dock.h`): slot layouts,
drag-and-drop onto a slot's target, swaps, and edges between slots that resize
them. Its code editor is a multiline input with a highlighter callback and no
terminal exists (backlog items), so the IDE adds them on top of its public API
and its focus macros (`GUI_BASE_CONTROL_FOCUSED`), without changing the library:

- **Docking** (`_ui_desk.h`): ImKairos's, with the desk's own four-slot
  layout (`GUI_SetDockLayoutCustom`): two cockpit columns, the orbit over the
  project at the right. Its `dock_rects` come from `settings.ini` (`[space]`
  side_width, orbit_height, agents_split) and go back there as the edges are
  dragged; the editor's and the terminal's floating shapes are kept per
  project. Not in ImKairos yet: saving layouts (07-G: the IDE's workspace
  does it), docked windows behind floating ones (07-E), tabs of windows in one
  slot (07-F), Dock/Undock in the window menu (07-C). A hidden window leaves
  its slot empty on purpose: the other windows keep their place.
- **Editor** (`_ui_editor.h`): ImKairos's `GUI_Document` and `GUI_FileEditor`
  (they came from this editor, ImKairos #91): one UTF-8 buffer with a line
  index, operation-based undo (typing grouped by second), a per-line
  highlighter (`_highlight.h`) with the state carried between lines, the disk
  checked for changes. Here: the tabs, the find bar, the banners, the unsaved
  copies and the text zoom (`doc->zoom`, Text +/-). Tree-sitter is not needed
  for six languages: it would add a library and a generated grammar per
  language.
- **Look**: ShareTech for the chrome; dark title bars with white text; Gray
  windows and bars, the editor and
  terminal windows in Abstractica, Green/Red/Abstractica for actions, over
  a land wallpaper (`_wallpaper.h`: the splash's land seen from a still wooden pavilion as in Budokan, drawn as early-1990s DOS golf simulators drew their courses, in 256 sober colors, at a third of the size, its clouds, water, birds and a ship moving; Options > Wallpaper gives the Voronoi plates instead; art in `assets/land`, [art.md](art.md#land)); no
  shadows or window outlines (`GUI_SHADOWS`, `GUI_BORDERS`). The text areas
  are charcoal: the editor in ImKairos's KairosEditor theme, highlighted by
  `_highlight.h`.
- **Text** (`_ui_text.h`): Unifont, ImKairos's own font, loaded with about 4,000
  glyphs (box drawing, blocks, braille, dingbats) and drawn in cells at whole
  scales, with a codepoint index instead of raylib's linear glyph search.

## Terminal

`_terminal.h` runs every process on `forkpty(3)` and emulates the terminal with
libvterm 0.3.3: cursor addressing, alternate screen, 256 and true colors,
scrollback with reflow, mouse modes, bracketed paste. Reads and writes never
block: output is read with a per-frame budget, input waits in an outbox until the
PTY takes it. Stop sends SIGTERM to the process group, then SIGKILL after two
seconds, so children (a game started by `make run`) go too. The 16 ANSI colors
are the file editor's syntax colors, and so is the Monokai text of Claude Code's
diffs (exact true colors, replaced as cells are read). libvterm is vendored
because its development package is not installed by default; it is about 6,000
lines of C99 and builds in a second.

A ship's cockpit draws its Claude Code's terminal with the Terminal window's
control (`KC_TerminalScreen`), so nothing of its output is drawn again by the
IDE: the hooks only give the last message of each turn, as text. Each terminal
has its own focus (`KC_TERMINAL_FOCUS(slot)`) and is drawn in one window at a
time: two sizes would resize its process every frame.

## Claude Code

The three integrations in the brief were compared:

1. **Interactive CLI on a PTY** (chosen). Claude Code runs exactly as in any
   terminal, in the project directory with the user's environment: existing login
   and subscription, `CLAUDE.md`, skills, MCP servers, hooks, subagents,
   permission prompts, `--continue` / `--resume` and `/voice` all stay Claude
   Code's own. Verified: v2.1.346 starts in the embedded terminal, shows the
   account and model, and exits cleanly (screenshots in a headless gamescope).
2. **ACP via claude-agent-acp**: needs Node.js and a second protocol client, and
   the IDE would have to rebuild the chat, permission and session UI. More code,
   less faithful.
3. **Streaming JSON** (`claude -p --input-format stream-json --output-format
   stream-json`): print mode, meant for automation; again the IDE would own the
   conversation UI.

No private API is used; nothing reads or stores credentials.

**Voice dictation**: `/voice` records from the microphone itself (no terminal
involvement) and is activated from the keyboard; holding Space in the embedded
terminal sends repeated spaces exactly as a terminal emulator does. It needs a
person with a microphone to confirm: see [manual-tests.md](manual-tests.md).

## Files changed by Claude Code

Open documents are checked every half second (mtime and size, then content hash).
A clean document reloads as an undoable edit; a dirty one gets a conflict banner
(Reload disk, also undoable, or Keep mine). The explorer rescans the expanded
directories every second.

## Git

`_git.h` (no drawing, `tst/test_git.c`) runs git as `KC_Proc` and only reads:
`GIT_OPTIONAL_LOCKS=0`, so it never takes the index's lock from Claude Code. The
log's base is the main checkout's branch in a worktree, the upstream otherwise;
merges are left out. A diff is one `git show` (or `git diff HEAD` and each new
file against `/dev/null`), up to 8 MB, parsed once into files and lines that
point into git's output. `_ui_diff.h` wraps and draws only the rows in sight, with
ImKairos's `GUI_HighlightLine`.

## Checks of a project

`_check.h` (no drawing, `tst/test_check.c`) reads the sources under `src/`, `tst/`
and `tests/`, takes out their comments, and follows the `#include`s from
`src/main.c` (and any other file of `src/` with a `main`): a `.c` it does not reach is
compiled apart, so it is not a unity build. The tests are judged by the calls in
their sources (`InitWindow`, `InitAudioDevice`, `sleep`) and by their script.
AGENTS.md is searched for words, in English and in Spanish: judging what it says is
a ship's work, launched by the user. `KC_SessionClaudeArgs` adds the base
instructions to a ship whose worktree has no AGENTS.md nor CLAUDE.md.

## Storage

Outside the project, in `$XDG_CONFIG_HOME/kairos-commander`: `settings.ini`,
`history.ini`, `workspaces/<hash>.ini` and `unsaved/<hash>.txt` (unsaved text,
kept every two seconds), and an optional `gui.ini` with ImKairos's own
settings (`GUI_LoadSettings`: shadows, borders, scroll speed, the editor's tab
width and disk poll...; its keys in ImKairos's `examples/gui.ini`). In the project, only the optional
`.kairos-commander.ini` with the commands.

## Tests

`tst/` holds tests for the modules that do not draw, with real files and real
processes, and `tst/test_gui.c`, which runs the whole IDE in a real raylib window
(headless in gamescope) with scripted mouse and keyboard: explorer, editor,
clipboard, saving, a real shell, Ctrl+C, build and test commands, docking.

## Ships: sessions, Orbital and Cockpit (December 2026)

The unit of work is the agent session, not the file. `_session.h` (no drawing,
`tst/test_session.c`) keeps each session's real state: its worktree (`git worktree
add -b kc/<name>-<id8>` under the configuration directory, made by a child process
read without blocking), its Claude Code session id (`--session-id` the first time,
`--resume` after), and what Claude Code reports through hooks added with
`--settings`: each hook writes its event's JSON to a file of its own (written to a
temporary name, then renamed), the IDE reads them in order and deletes them.
SessionStart, UserPromptSubmit, PreToolUse (activity, and TodoWrite / TaskCreate /
TaskUpdate in the versions that have them), PostToolUse, PermissionRequest and Notification (pending
authorizations), Stop (end of turn, Claude's last message) and SessionEnd. Git
status and `git diff --numstat` run every three seconds the same way. The
streaming JSON and ACP alternatives were not needed: the interactive CLI stays
Claude Code's own, and the hooks give structured events.

Progress is a file, `sessions/<id>/tasks.md`, because the task tools are not in
every version of Claude Code. The system prompt asks for it (`KC_SESSION_REPORT`)
and a second hook, `report.sh`, makes sure: UserPromptSubmit marks the turn and
reminds, PreToolUse refuses (exit 2) edits, or any tool from the eighth call, while
the file is older than the turn, three times at most; PostToolUse reminds every 40
calls without a change. The end of a turn is never blocked: that would replace
Claude's last message. Percentages are tasks done over tasks, one in progress
adding its subtasks' part. The plan's limits come in the status line's
`rate_limits`; they are the account's, so the newest one any ship told counts.

Terminals belong to a project directory (`term_owner`): every session's Claude
Code and commands keep running while another project, or none, is open; the
Terminal window lists the open project's. Entering a cockpit opens the ship's
worktree as the project.

`_ui_space.h` draws each view into its window's logical canvas (the window
divided by a whole factor), shown with nearest-neighbor scaling; behind the
ImKairos windows there is only the land wallpaper. The orbit is a panel per
ship (`KC_LaneRect`), its tasks a map of blocks (`KC_TaskBlocks`, the cockpits'
too). The art and its pipeline are in
[art.md](art.md).
