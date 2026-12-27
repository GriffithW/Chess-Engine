#!/bin/bash
# Build any commit, branch or tag into versions/<name>.exe without touching your working folder.
#
#   tools/build_version.sh <commit|branch|tag> <name>
#   e.g. tools/build_version.sh main engine_v13
#        tools/build_version.sh 2daac33 engine_v12_capthist
#
# Run from the repo root in Git Bash. Uncommitted changes are NOT included:
# it builds exactly what the commit contains.
set -e

if [ $# -ne 2 ]; then
    echo "usage: $0 <commit|branch|tag> <name>"
    exit 1
fi
ref=$1
name=$2
root=$(git rev-parse --show-toplevel)
out="$root/versions/$name.exe"

if [ -e "$out" ]; then
    echo "versions/$name.exe already exists, pick another name"
    exit 1
fi

export PATH=/c/msys64/ucrt64/bin:$PATH        # Git's own DLLs break g++

sha=$(git rev-parse --short "$ref^{commit}")
dir="$root/build-versions/$name"
git worktree add --detach "$dir" "$sha" > /dev/null

trap 'git -C "$root" worktree remove --force "$dir"' EXIT

echo "building $ref ($sha) -> versions/$name.exe"
(cd "$dir" && cmake -S . -B b -G Ninja -DCMAKE_BUILD_TYPE=Release > /dev/null && cmake --build b > /dev/null && cp b/engine.exe "$out")

echo "bench:"
"$out" bench | grep -E 'Nodes|NPS'
