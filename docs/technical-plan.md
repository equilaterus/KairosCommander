# Technical plan

Audit date: 2026-12-14. ImKairos was reviewed at commit
`b2aea7eb21a7818a6956cc1e6d43b82a62268264` together with its integration guide,
current behavior, examples, tests, and backlog.

## Findings

- ImKairos is a C unity build over raylib 5.5. It currently provides overlapping
  windows, tabs, grids, overlays, selectable UTF-8 multiline input, clipboard,
  horizontal/vertical input scrolling, and window scrolling.
- ImKairos docking and built-in workspace persistence are still backlog items.
  Kairos Commander therefore keeps IDE tiling and persistence at application level,
  without modifying the GUI library.
- `libvterm` is not installed on the development host. Linux `forkpty(3)` provides
  the smallest viable shared transport. The first terminal implementation handles
  common SGR colors, line editing, resize, bounded scrollback, and process groups;
  libvterm remains an optional future upgrade for full-screen terminal programs.
- The Claude Code executable is not installed on the development host. Integration
  is an ordinary inherited-environment PTY launched in the project directory, so an
  existing login, CLAUDE.md, skills, MCP, hooks, subagents, permission prompts, and
  session files remain Claude Code's responsibility.
- The ACP adapter is feature-rich but introduces a second protocol client and a
  distributed executable. Streaming JSON is intended for print-mode automation.
  Both are less faithful to the existing interactive CLI than a PTY for this MVP.
- Claude Code voice dictation is enabled with `/voice` and uses the local microphone.
  A real validation is pending a host with Claude Code, a Claude.ai login, microphone
  access, and an interactive audio session. No speech dependency is added.

## Increments

1. Pin ImKairos; add launcher, recent-project persistence, explorer, and saved window
   geometry.
2. Add bounded multi-file documents, tabs, line numbers, editing, search, undo/redo,
   language-aware highlight view, atomic saves, and external-change conflict handling.
3. Add the reusable non-blocking PTY terminal and launch Claude Code in exactly the
   same substrate, including continue/resume paths.
4. Parse optional project commands; connect Build, Run, Test, and Stop to PTYs and
   persist the open files and layout.
5. Test non-GUI modules automatically; record manual terminal/Claude checks and
   startup/RSS measurements.

## Storage

Global history and the per-project workspace index live below
`$XDG_CONFIG_HOME/kairos-commander` (or `~/.config/kairos-commander`). Project roots
are hashed into filenames, so opening a project never writes metadata into it.
Command configuration is optional `.kairos-commander.ini` in the project root.

