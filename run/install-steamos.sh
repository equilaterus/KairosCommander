#!/bin/sh
# Installs Kairos Commander on SteamOS, whose system is read-only and has no
# compiler: the build uses the one of VSCodium's Flatpak (com.vscodium.codium:
# cc, cmake, the X11, OpenGL and Vulkan headers), installed here for this user
# from Flathub when it is missing. Without sudo. Then install-linux.sh does the
# rest (its options: --no-voice, --no-claude). Also for Fedora's atomic desktops
# (Silverblue, Kinoite, Bazzite), through install-fedora.sh.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

if ! command -v flatpak >/dev/null 2>&1; then
    echo "flatpak is required (SteamOS has it in Desktop Mode)." >&2
    exit 1
fi
if ! flatpak info com.vscodium.codium >/dev/null 2>&1; then
    echo "== The compiler: VSCodium's Flatpak, from Flathub, for this user"
    flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
    flatpak install --user -y --noninteractive flathub com.vscodium.codium
fi
exec sh run/install-linux.sh "$@"
