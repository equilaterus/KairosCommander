# Kairos Commander contributor notes

- Build and test with `sh run/build-linux.sh` and `sh run/test-linux.sh`.
- The application is C99/POSIX and targets Linux first. Keep platform code in small,
  explicit modules and do not add an Electron, webview, JavaScript, or server layer.
- ImKairos is pinned as `lib/imkairos`. Do not edit the submodule from this project.
  Follow its immediate-mode conventions: act inside the control's `if`, use its grid
  for layout, and keep Begin/End contents indented.
- Keep IDE-specific behavior in `src/`; only contribute generally reusable controls
  upstream to ImKairos.
- Non-GUI behavior belongs in testable modules. Add coverage in `tst/` and run the
  complete suite after behavior changes.
- File deletion is deliberately limited to a single file or an empty directory and
  must be confirmed in the UI. Never recursively delete a project tree.
- The PTY is the shared process substrate for shells, Claude Code, and project
  commands. Preserve the inherited environment and project working directory.
- Configuration is human-readable INI. A project never requires a proprietary
  workspace file; `.kairos-commander.ini` is optional and only supplies commands.
- Commit coherent increments on the checked-out development branch and never push
  directly to `main`.

