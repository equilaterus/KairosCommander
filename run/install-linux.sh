#!/bin/sh
# Installs Kairos Commander from this checkout, once its compiler is there
# (install-steamos.sh and install-fedora.sh bring it, then call this): raylib
# (build-raylib.sh), the IDE (build-linux.sh), dictation (build-voice.sh, unless
# --no-voice), Claude Code when it is missing (unless --no-claude), and the
# launcher: the applications menu's entry and a shortcut on the desktop, that
# run bin/dbg-linux/kairos-commander from here. Running it again builds what
# changed and writes them again. Nothing of the project is removed.
#   KC_APPLICATIONS_DIR, KC_DESKTOP_DIR   where to write them (the XDG ones)
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

VOICE=1 CLAUDE=1
for ARG in "$@"; do
    case $ARG in
        --no-voice)  VOICE=0 ;;
        --no-claude) CLAUDE=0 ;;
        *) echo "usage: $0 [--no-voice] [--no-claude]" >&2; exit 2 ;;
    esac
done
step() { printf '\n== %s\n' "$*"; }

if git rev-parse --is-inside-work-tree >/dev/null 2>&1 \
    && [ "$(git rev-parse --path-format=absolute --git-common-dir)" != "$(git rev-parse --path-format=absolute --git-dir)" ]; then
    echo "WARNING: $ROOT_DIR is a worktree; the shortcut will run this one, and File > Build and restart builds the main checkout." >&2
fi

step "raylib"
sh run/build-raylib.sh
step "Kairos Commander"
sh run/build-linux.sh
BIN="$ROOT_DIR/bin/dbg-linux/kairos-commander"
# Built with another system's C library (a Flatpak's newer one): it would not start
if command -v ldd >/dev/null 2>&1 && ldd "$BIN" 2>&1 | grep -q 'not found'; then
    ldd "$BIN" 2>&1 | grep 'not found' >&2
    echo "The program was built against libraries this system does not have (above): it would not start." >&2
    exit 1
fi

if [ "$VOICE" = 1 ]; then
    step "Dictation (whisper.cpp; --no-voice skips it)"
    sh run/build-voice.sh || echo "WARNING: dictation was not installed (above); everything else works. Again: sh run/build-voice.sh" >&2
fi

# Where the IDE looks for it (KC_ClaudePath): the PATH or its installer's directories
if [ "$CLAUDE" = 1 ]; then
    step "Claude Code"
    if command -v claude >/dev/null 2>&1 || [ -x "$HOME/.local/bin/claude" ] || [ -x "$HOME/.claude/local/claude" ]; then
        echo "Already installed"
    else
        echo "Not found: installing it with its official installer (https://claude.ai/install.sh)"
        curl -fsSL https://claude.ai/install.sh | bash
    fi
fi

step "Launcher"
APPLICATIONS=${KC_APPLICATIONS_DIR:-${XDG_DATA_HOME:-$HOME/.local/share}/applications}
DESKTOP=${KC_DESKTOP_DIR:-$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")}
# entry <file>: the .desktop entry, written whole and then put in place
entry() {
    cat > "$1.new" <<EOF
[Desktop Entry]
Type=Application
Name=Kairos Commander
GenericName=IDE
Comment=IDE para Claude Code
Exec="$BIN"
Path=$ROOT_DIR
Icon=applications-development
Terminal=false
Categories=Development;IDE;
EOF
    chmod +x "$1.new"
    mv -f "$1.new" "$1"
    echo "$1"
}
mkdir -p "$APPLICATIONS"
entry "$APPLICATIONS/kairos-commander.desktop"
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q "$APPLICATIONS" 2>/dev/null || true
# The desktop: KDE wants it executable, GNOME's desktop icons trusted
if [ -d "$DESKTOP" ] && [ "$DESKTOP" != "$HOME" ]; then
    entry "$DESKTOP/KairosCommander.desktop"
    command -v gio >/dev/null 2>&1 && gio set "$DESKTOP/KairosCommander.desktop" metadata::trusted true 2>/dev/null || true
fi

step "Done"
echo "Double-click Kairos Commander on the desktop or in the menu (Development), or: sh run/run-linux.sh [project]"
