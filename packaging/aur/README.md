# AUR packaging

Canonical copy of the AUR `PKGBUILD`. The AUR itself is a separate git
remote; to publish or update:

```sh
git clone ssh://aur@aur.archlinux.org/simplex-player.git aur-simplex-player
cp packaging/aur/PKGBUILD aur-simplex-player/
cd aur-simplex-player
makepkg --printsrcinfo > .SRCINFO
git add PKGBUILD .SRCINFO
git commit -m "Update to <version>"
git push
```

The copy here and the one on the AUR are the same file, checksum included.
The checksum is that of the tag tarball on GitHub, so it can only be written
after the tag is pushed, and nobody can download the tarball while the
repository is private: until the first public release it says `SKIP`.

To try a build before tagging it:

```sh
scripts/mkpkg.sh          # builds simplex-player-<version>-<rel>-<arch>.pkg.tar.zst from this checkout
sudo pacman -U packaging/aur/simplex-player-*.pkg.tar.zst
```

A release is three steps (`scripts/release.sh` says the same):

1. `scripts/release.sh X.Y.Z` opens a pull request that bumps the version
   in `CMakeLists.txt` and here.
2. `scripts/release.sh --tag X.Y.Z`, after that is merged, tags main and
   pushes the tag; the Release workflow builds the package and attaches it
   to a GitHub release.
3. `scripts/release.sh --checksum X.Y.Z` opens a pull request with the tag
   tarball's checksum in the `PKGBUILD`. Once merged, publish as above.
