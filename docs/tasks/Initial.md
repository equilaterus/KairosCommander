# Kairos Commander

Build a lightweight, native IDE for agent-assisted software development using C99, raylib and ImKairos.

The goal is to create a practical alternative to Electron-based IDEs, with a particular focus on simplicity, performance, human-readable source code and integration with Claude Code.

## 1. Core principles

- C99 and raylib.
- Use ImKairos as the GUI library: https://github.com/equilaterus/imKairos
- Commit and push as you progress. Add to AGENTS.md.
- Use same structure as ImKairos.
- No Electron, webviews, Chromium, JavaScript frontend or web server.
- Prefer native libraries with small footprints and straightforward C APIs.
- Keep the architecture simple, explicit and almost handmade.
- Avoid premature abstractions, unnecessary design patterns and speculative functionality.
- Target Linux first.
- Review ImKairos's current API, examples, coding conventions and supported widgets before implementing anything.
- Keep IDE-specific functionality outside ImKairos unless a genuinely reusable GUI improvement is required.

## 2. Workspace and projects

Implement a project launcher with:

- Open an existing project directory.
- Recent projects, including project name and path.
- Remove projects from the recent list.
- Reopen the last project.
- Persist project history between application restarts.

A project is simply a directory. Do not introduce mandatory project formats or proprietary workspace files.

Support persistent window layouts and restore the last opened files.

## 3. File explorer

Implement a dockable project explorer:

- Expandable directory tree.
- Open source code and plain-text files.
- Create, rename and delete files and directories.
- Refresh when external processes modify the project.
- Respect common ignored directories such as `.git`, build artifacts and dependency directories.

File modifications and deletions must require appropriate confirmation.

## 4. Source code editor

Implement a practical multi-file editor:

- File tabs.
- Monospaced font.
- Line numbers.
- Horizontal and vertical scrolling.
- Cursor navigation and text selection.
- Copy, cut and paste.
- Undo and redo.
- Search within a file.
- Save and save all.
- Unsaved modification indicator.
- Basic syntax highlighting for C, C++, JSON, Markdown, shell scripts and configuration files.

Consider Tree-sitter if appropriate, but do not introduce unnecessary complexity for the initial implementation.

Detect when Claude Code or another external process modifies an open file. Reload clean buffers automatically and handle conflicts with unsaved local changes without losing user data.

Do not implement LSP, debugging or advanced refactoring in the MVP.

## 5. Claude Code integration

Claude Code must remain the actual coding agent.

Do not implement a custom AI agent, replicate Claude's orchestration logic or introduce a separate LLM API dependency.

Investigate and validate these integration approaches:

1. Embedded interactive Claude Code CLI using a pseudoterminal (PTY).
2. Agent Client Protocol (ACP) through the existing Claude adapter: https://github.com/agentclientprotocol/claude-agent-acp
3. Claude Code's documented streaming JSON interface.

Prioritize the simplest working solution that preserves the existing Claude Code experience and subscription authentication.

The integration must preserve, wherever supported:

- Existing Claude authentication.
- Project context and working directory.
- CLAUDE.md.
- Skills, MCP servers, hooks and subagents.
- Interactive permission requests.
- Session continuation.
- Native Claude Code voice dictation.

For the initial version, an embedded interactive Claude Code terminal is acceptable and preferable to building an incomplete custom chat interface.

Investigate whether Claude Code's built-in voice dictation works through the embedded PTY. Validate microphone access and keyboard activation before introducing any external speech-to-text dependency.

Do not reverse-engineer undocumented private APIs.

## 6. Integrated terminal

Implement a reusable, dockable terminal component.

Investigate using libvterm and Linux PTYs for proper terminal emulation.

Requirements:

- Interactive shell.
- ANSI colors.
- Keyboard input.
- Scrollback.
- Copy and paste.
- Terminal resizing.
- Multiple terminal instances.
- Independent working directories.
- Non-blocking subprocess communication.

Claude Code and normal shell terminals should use the same underlying terminal infrastructure where practical.

## 7. Build and run

Allow the user to build, execute and test the current project directly from the IDE.

Provide configurable project commands, for example:

```ini
[commands]
build = make
run = ./bin/game
test = make test
clean = make clean
```

Requirements:

- Build, Run, Test and Stop buttons.
- Execute commands from the project root.
- Display output in an integrated terminal.
- Show execution status and exit codes.
- Prevent the GUI from freezing during builds or application execution.
- Allow stopping running processes and their child processes appropriately.

Do not assume every project uses the same build system.

## 8. Visual direction

The application should resemble a classic PC development workstation from 1993–1998, adapted for modern high-resolution displays.

Draw inspiration from:

- MS-DOS programming tools.
- Borland development environments.
- Deluxe Paint.
- Origin Systems.
- Classic military simulators.
- Early Windows and workstation software.

Use the existing ImKairos aesthetic.

Prefer compact toolbars, beveled controls, functional icons, monospaced text, dense information layouts and dockable windows.

Avoid modern dashboard aesthetics, oversized controls, excessive rounded corners, decorative cards and unnecessary whitespace.

## 9. Project structure

Follow this general structure, adapting it to actual requirements:

```text
kairos-commander/
    src/
    lib/
    bin/
    tst/
    run/
    data/
    docs/
    ai/
    AGENTS.md
    README.md
    Makefile
```

Keep dependencies minimal and document their purpose.

Follow the coding style and formatting conventions present in ImKairos.

## 10. Implementation milestones

### Milestone 1 — Native application

- ImKairos integration.
- Main window and docking.
- Project launcher.
- Recent projects.
- File explorer.

### Milestone 2 — Editor

- Open, edit and save source files.
- Multiple tabs.
- Basic text editing and syntax highlighting.
- External file modification detection.

### Milestone 3 — Terminal and Claude

- Working interactive PTY terminal.
- Claude Code integration.
- Authentication and permissions.
- Session continuation.
- Voice dictation validation.

### Milestone 4 — Build and execution

- Configurable commands.
- Build, Run, Test and Stop controls.
- Process output and exit status.
- Persistent workspace configuration.

## 11. Acceptance criteria

The MVP is complete when a user can:

1. Launch Kairos Commander.
2. Open an existing C project or select a recent project.
3. Browse and edit its source code.
4. Launch Claude Code inside the IDE.
5. Interact with Claude and approve its actions.
6. See files changed by Claude reflected in the editor.
7. Build, run and test the project without leaving the IDE.
8. Close and reopen the application with the workspace restored.

Validate these workflows with real execution, not just mocked GUI components.

Add automated tests for non-GUI functionality and manual integration tests for the editor, terminal and Claude workflows. Measure startup time and idle memory consumption.

Before implementation, inspect the available ImKairos components, verify third-party integration capabilities and produce a short technical plan.

Then implement incrementally, compiling and testing after each milestone. Do not stop at scaffolding or visual placeholders. Deliver a working application.