#!/bin/bash

# Usage:  ./release.sh X.Y.Z
# Before: build.yml must be green on main.
# After:  add notes on the Releases page.

# (do not create the release by hand)

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

die()     { echo "Error: $*" >&2; exit 1; }
confirm() { local a; read -rp "$1 [y/N] " a; [[ $a == [yY] ]]; }

V="${1:-}"
[[ $V =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "usage: $0 X.Y.Z"
TAG="v$V"

[[ $(git branch --show-current) == main ]] || die "switch to main first"
[[ -z $(git status --porcelain) ]]         || die "working tree is not clean"
git pull --ff-only
git rev-parse -q --verify "refs/tags/$TAG" >/dev/null && die "tag $TAG already exists"

nano CMakeLists.txt

FOUND=$(sed -n 's/^project(vitals VERSION \([0-9.]*\) .*/\1/p' CMakeLists.txt)
[[ $FOUND == "$V" ]] || die "CMakeLists.txt has version '$FOUND', expected '$V'"

git diff
confirm "Commit and push 'release: $V'?" || die "aborted (changes are kept)"
git diff --quiet || git commit -am "release: $V"
git push

echo
echo "Now run: Actions -> Release -> Run workflow"
confirm "Did build and verify pass? Push tag $TAG?" || die "tag not created; run the script again later"
git tag -a "$TAG" -m "$TAG"
git push origin "$TAG"
echo "Done. Wait for the publish job."
