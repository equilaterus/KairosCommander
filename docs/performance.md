# Performance

Measured on 2026-12-14, debug build (`-g`, no optimization), Fedora 44, inside
`gamescope --backend headless`, a 1440x900 window, with a small C project open, one
shell tab and one file in the editor. The IDE prints `KC_METRICS` lines to stderr.

| Measure | Value |
| --- | --- |
| Process start to first frame | 510 to 650 ms |
| of which creating the raylib window (GL context) | about 510 ms |
| of which the splash image (2.5 MB PNG) | about 90 ms |
| of which fonts, GUI setup, project, shell | about 50 ms |
| Resident memory, idle | 91 to 96 MiB |
| CPU, idle (10 s sample) | about 5 % of one core |

Most of the memory is the GL driver and the GUI's render texture (the size of the
largest monitor); the IDE's own data is a few MiB (5,000 lines of scrollback per
terminal at most, the open files).

Idle means no input and no process output for 1.5 s: the IDE then runs at 15
frames per second and redraws the GUI twice a second, showing the last frame in
between. Gamescope's presentation dominates what remains; on a desktop compositor
expect less.

To measure again:

```sh
sh run/build-linux.sh
bin/dbg-linux/kairos-commander /path/to/project 2>&1 | grep KC_METRICS
```
