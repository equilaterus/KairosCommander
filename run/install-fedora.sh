#!/bin/sh
# Installs Kairos Commander on Fedora: the compiler and the headers raylib and
# dictation need, with dnf (asks for sudo), then install-linux.sh does the rest
# (its options: --no-voice, --no-claude). On an atomic desktop (Silverblue,
# Kinoite, Bazzite), whose system is read-only, as on SteamOS: install-steamos.sh.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

if [ -e /run/ostree-booted ]; then exec sh run/install-steamos.sh "$@"; fi

PACKAGES="gcc gcc-c++ make cmake git pkgconf-pkg-config curl xdg-user-dirs desktop-file-utils
    libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel libXext-devel mesa-libGL-devel
    glslc vulkan-headers vulkan-loader-devel"
# shellcheck disable=SC2086
if ! rpm -q $PACKAGES >/dev/null 2>&1; then
    echo "== Packages (dnf)"
    # shellcheck disable=SC2086
    sudo dnf install -y $PACKAGES
fi
exec sh run/install-linux.sh "$@"
