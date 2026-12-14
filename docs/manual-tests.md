# Manual integration checklist

## Launcher and editor

- Start with an empty config directory; open a project, close the app, and verify the
  last project, open documents, selected tab, and panel geometry return.
- Expand directories; create a file and directory; confirm rename and deletion; make
  sure a non-empty directory cannot be deleted.
- Open several text files, edit, search, undo/redo, save/save-all, and inspect the
  language-aware highlight view.
- Modify a clean open file externally and verify automatic reload. Repeat while it is
  dirty and verify that reload/overwrite requires an explicit choice.

## Terminal and processes

- Open two shells with different working directories. Verify ANSI colors, keyboard
  input, scrollback, copy, resize, exit status, and Stop terminating child processes.
- Run Build, Run, and Test from a project with configured commands. Verify the UI
  remains responsive and reports the final exit status.

## Claude Code

Requires a host with `claude` installed and authenticated.

- Start Claude in a project containing CLAUDE.md, skills, MCP servers, and hooks.
- Approve and reject an interactive permission request; verify changed files refresh.
- Exit, choose Continue, and verify the previous project session resumes.
- Run `/voice`, focus the terminal input, hold Space, and verify microphone permission,
  live transcription, and submission. Record the Claude Code version and audio stack.

