# Baseline performance

Measured on 2026-12-14 with the debug build, raylib 5.6-dev/GLFW, X11,
Mesa 26.2.8 and a 1920x1080 display. The application opened this repository,
restored its windows, indexed the tree, and ran idle for 60 frames.

| Metric | Debug baseline |
| --- | ---: |
| Process start to first rendered frame | 487.9 ms |
| Idle resident set after 60 frames | 109,160 KiB |

The executable reports the same `KAIROS_METRICS` line after frame 60 so release
builds and later dependency revisions can be compared under identical conditions.
The resident figure includes the OpenGL driver, the full-monitor render texture,
loaded ImKairos fonts/icons, the project index, and terminal scrollback.

