#!/bin/sh
# One illustration with Codex's image generation, signed in with the user's
# ChatGPT account (no API key):
#   sh run/illustrate.sh OUT.png PROMPT.txt [REFERENCE.png ...]
# The prompt names the references in order (Image 1, Image 2...). Never
# overwrites OUT. One at a time: the image is the newest one that appears in
# ~/.codex/generated_images. Takes 30 s to 2 min.
set -e
[ $# -ge 2 ] || { sed -n '2,7s/^# \{0,1\}//p' "$0"; exit 1; }
out=$1 prompt=$2; shift 2
[ ! -e "$out" ] || { echo "illustrate.sh: $out exists" >&2; exit 1; }
[ -f "$prompt" ] || { echo "illustrate.sh: no $prompt" >&2; exit 1; }
# On the PATH or inside the VS Code / VSCodium extension (also the Flatpak's)
CODEX=${CODEX:-$(command -v codex || ls -d "$HOME"/.vscode*/extensions/openai.chatgpt-*/bin/*/codex \
    "$HOME"/.var/app/com.vscodium.codium/data/codium/extensions/openai.chatgpt-*/bin/*/codex 2>/dev/null | tail -1)}
[ -x "$CODEX" ] || { echo "illustrate.sh: no codex found (CODEX=/path/codex)" >&2; exit 1; }
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
n=0
for ref in "$@"; do     # Copies with neutral names: Codex's working directory is only this one
    n=$((n + 1))
    cp "$ref" "$tmp/ref$n.png"
    set -- "$@" -i "$tmp/ref$n.png"
done
shift $n
{ echo "Use the built-in image_gen tool to generate exactly ONE image. Do not run shell commands or write files; just generate it and stop."
  cat "$prompt"; } > "$tmp/prompt.txt"
touch "$tmp/before"; sleep 1
timeout 400 "$CODEX" exec --skip-git-repo-check -C "$tmp" -s read-only "$@" - < "$tmp/prompt.txt" > "$tmp/log" 2>&1 || true
img=$(find "$HOME/.codex/generated_images" -newer "$tmp/before" -name '*.png' 2>/dev/null | tail -1)
[ -n "$img" ] || { echo "illustrate.sh: no image came out" >&2; tail -8 "$tmp/log" >&2; exit 1; }
cp "$img" "$out"
echo "$out"
