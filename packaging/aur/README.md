# AUR packaging

Canonical copy of the AUR `PKGBUILD`. The AUR itself is a separate git
remote; to publish or update:

```sh
git clone ssh://aur@aur.archlinux.org/simplex-player.git aur-simplex-player
cp packaging/aur/PKGBUILD aur-simplex-player/
cd aur-simplex-player
updpkgsums
makepkg --printsrcinfo > .SRCINFO
git add PKGBUILD .SRCINFO
git commit -m "Update to <version>"
git push
```

The `PKGBUILD` here carries `sha256sums=('SKIP')` until the first release:
the sum is that of the tag tarball on GitHub, which nobody can download
while the repository is private. Publishing to the AUR therefore waits for
the repository to go public; `updpkgsums` then fills the sum in.

Until then, and for trying a build before tagging it:

```sh
scripts/mkpkg.sh          # builds simplex-player-<version>-<rel>-<arch>.pkg.tar.zst from this checkout
sudo pacman -U packaging/aur/simplex-player-*.pkg.tar.zst
```

On each release: `scripts/release.sh X.Y.Z` bumps the version in
`CMakeLists.txt` and here, commits and tags; `git push --follow-tags` then
lets the Release workflow build the package and attach it to a GitHub
release.
