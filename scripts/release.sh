#!/bin/sh
# Cuts a release: bumps the version in CMakeLists.txt (the one source; the
# binary reads it) and the PKGBUILD, commits and tags vX.Y.Z. Then
# `git push --follow-tags`: the Release workflow builds the pacman package
# and attaches it to a GitHub release.
set -eu
ver="${1:?usage: scripts/release.sh X.Y.Z}"
cd "$(dirname "$0")/.."
[ "$(git branch --show-current)" = main ] || { echo "not on main" >&2; exit 1; }
[ -z "$(git status --porcelain)" ] || { echo "working tree not clean" >&2; exit 1; }
[ -z "$(git tag -l "v$ver")" ] || { echo "v$ver already exists" >&2; exit 1; }
sed -i "s/^project(simplex VERSION [0-9.]*/project(simplex VERSION $ver/" CMakeLists.txt
sed -i "s/^pkgver=.*/pkgver=$ver/; s/^pkgrel=.*/pkgrel=1/" packaging/aur/PKGBUILD
# The first release of a version already in the files has nothing to
# commit; the tag still goes on HEAD.
if ! git diff --quiet; then
    git add CMakeLists.txt packaging/aur/PKGBUILD
    git commit -q -m "Release v$ver"
fi
git tag -a "v$ver" -m "simplex v$ver"
echo "tagged v$ver; now: git push --follow-tags"
