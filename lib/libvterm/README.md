# libvterm 0.3.3 (vendored)

Terminal emulator library by Paul Evans, MIT license (`LICENSE`).
Source: the Fedora 44 source package `libvterm-0.3.3-7.fc44`, upstream
tarball `libvterm-0.3.3.tar.gz`, unmodified: only `include/`, `src/` and
`LICENSE` are kept.

Kairos Commander uses it to emulate the terminal of every PTY process
(`src/_terminal.h`). `run/build-libs.sh` builds it into `bin/lib/libvterm.a`.
It is vendored because `libvterm-devel` is not installed by default; do not
edit it here.
