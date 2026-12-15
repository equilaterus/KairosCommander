# Manual tests

What `sh run/test-linux.sh` cannot check, because it needs a person, a real
keyboard layout, a microphone or a Claude account. Run them before a release, on
the real desktop, and note the date and result.

## Claude Code

1. Open a project, press **Claude**. The welcome screen shows the account and the
   model; the input box takes typing, Enter sends.
2. Ask Claude to edit a file that is open and clean: the editor reloads it, and
   Ctrl+Z in the editor brings the old text back.
3. Edit a file without saving, then ask Claude to change the same file: the tab
   shows `!` and the banner asks **Reload disk** / **Keep mine**; neither loses text.
4. A permission prompt: arrows and Enter choose, Esc cancels. Shift+Tab cycles the
   permission mode.
5. Quit with Ctrl+C twice, then **Continue**: the same conversation comes back.
   **Resume** lists the sessions.
6. **Voice**: type `/voice`, enable it, hold Space and speak. The text appears in
   the input. If it does not, check the microphone permission of the desktop
   session first: Claude Code records by itself, the terminal only sends keys.

Validated (headless, no microphone): items 1 and 5 start and quit; voice pending.

## Terminal

1. `vim`, `htop`, `less`: full-screen programs draw, resize with the window, and
   take the arrows; the wheel scrolls them.
2. Type `ñ`, `€`, `@` (AltGr on Spanish layouts) in the shell and the editor.
3. Select with the mouse, Ctrl+Shift+C, paste in the editor; Ctrl+Shift+V back.
4. `seq 1 10000`, then scroll back with the wheel and Shift+PgUp.

## Desktop

1. Drag each window out by its title, drop it on another place's target (they
   swap), then on its own; drag the edges between docked windows; restart and
   check the layout came back.
2. Close the IDE with windows floating and files open, start it again: same layout,
   same files, same cursor lines.
3. Text - / Text + on a high-resolution screen: text stays sharp.
