#!/bin/sh
# Brings the submodules the build and the tests need, where they are missing (a
# new worktree has none): lib/imkairos and, inside it, art/broky (fonts, icons).
# Not its raylib: the build uses pkg-config's. Their objects come from the main
# checkout when it has them. What is already there is never changed, only told
# when it is not at the commit this checkout pins.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

COMMON_DIR=$(git rev-parse --path-format=absolute --git-common-dir 2>/dev/null) || exit 0     # Not a clone: as it came
MODULES="$COMMON_DIR/modules/lib/imkairos"

# module <repository> <path in it> <its git directory in the main checkout>
module() {
    if [ ! -e "$1/$2/.git" ]; then
        echo "Submodule $2: not here yet, bringing it"
        if [ -d "$3" ]; then set -- "$1" "$2" --reference "$3"; else set -- "$1" "$2"; fi
        repository=$1; path=$2; shift 2
        git -C "$repository" submodule update -q --init "$@" "$path" || {
            echo "Submodule $path: it could not be brought (see above)" >&2
            exit 1
        }
    elif git -C "$1" submodule status "$2" | grep -q '^+'; then
        echo "WARNING: $2 is not at the pinned commit. Unless you changed it: git -C $1 submodule update $2" >&2
    fi
}
module . lib/imkairos "$MODULES"
module lib/imkairos art/broky "$MODULES/modules/art/broky"
