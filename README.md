# simplex

A small, fast desktop music player for Plex Media Server and servers
that speak its API. Albums first, gapless, about a hundred megabytes,
and nothing that is not about playing your own music.

> Choose a music player. Choose a web view. Choose eight hundred
> megabytes for a play button. Choose stations, mixes, moods and a
> sonic adventure for every Tuesday. Choose hoping somebody still ships
> the desktop app next year.
>
> I chose something else. I chose albums, start to finish.

<p>
<img src="docs/screenshots/now-playing.png" width="24%" alt="Now Playing">
<img src="docs/screenshots/library.png" width="24%" alt="The album grid">
<img src="docs/screenshots/album.png" width="24%" alt="An album">
<img src="docs/screenshots/now-playing-light.png" width="24%" alt="Now Playing, light theme">
</p>

[Why](#why) · [Install](#install) · [Features](#features) ·
[Keys](#keys) · [Settings](#settings) · [Headless](#headless-player) ·
[Building](#building-from-source) · [Status](#status-and-limits)

## Why

Linux has a great many music players and I could not live in any of
them. My library sits on a server, I listen to whole albums, and I want
the player to open at once, look good, and stay out of the way.

Plexamp does most of that and its layout is the model for this one: I
like it and say so. It is also a web view around a great deal I never
use, it weighed in at about 840 MB here, and the desktop is no longer
where its maker's attention is. I would rather not find out what
happens to my music setup when that changes, so the player is now
mine: C++, Qt Quick and libmpv, measured at around 130 MB while
playing, with only the features I miss when they are gone.

It is not affiliated with or endorsed by Plex. It uses no Plex code or
artwork; it signs in through plex.tv like any other client and talks to
the server over its HTTP API.

## Install

On Arch it is in the AUR as
[simplex-player](https://aur.archlinux.org/packages/simplex-player):

```sh
yay -S simplex-player
```

Each [release](https://github.com/crustovsky/simplex/releases) also
carries the package built on Arch:

```sh
sudo pacman -U simplex-player-*.pkg.tar.zst
```

`SHA256SUMS` on the release lists it: with it beside what you
downloaded, `sha256sum -c --ignore-missing SHA256SUMS` says whether the
file arrived whole.

The tray icon uses a part of Qt that is free to change between Qt's
minor versions (6.12 to 6.13). When Qt moves to a new one, build the
package again (`yay -S --rebuild simplex-player`) or take the next
release.

Anywhere else, [build it from source](#building-from-source).

Some things lean on what may not be installed; without it that one
thing is missing and nothing else changes.

| Package | Used for |
|---|---|
| qt6-wayland | running as a native Wayland window |
| vulkan-icd-loader | the Vulkan renderer, which takes less memory than OpenGL |
| xdg-desktop-portal | the desktop's own file dialog when importing a headphone correction |
| a tray host (waybar, a panel) | closing to the tray; without one, closing the window quits |

## Features

### Playing

| | What you get |
|---|---|
| **Gapless** | Albums play through without a seam; the next track is always loaded ahead. |
| **Original quality** | The file as the server has it, straight to mpv. No transcoding, no quality setting. |
| **Pre-caching** | Whole tracks are buffered to disk, not memory, so a flaky connection does not stop the music. |
| **Queue** | Play next, add, reorder by dragging, remove, shuffle, repeat one or all. It comes back after a restart, paused where you were. |
| **Loudness leveling** | Uses the ReplayGain values the server sends, album values first, so an album keeps its quiet tracks quiet. Off by default. |
| **Headphone correction** | Search [AutoEq](https://github.com/jaakkopasanen/AutoEq)'s results for your headphones, or import a `ParametricEQ.txt`. Kept per output device. |
| **Output device** | Pick it in Settings. |
| **Waveform seek bar** | The track's loudness along its length, where the server provides it. |

### Library

| | What you get |
|---|---|
| **Albums first** | The library opens on the album grid. Sort by date added, year, artist or title, either way round; type to filter. |
| **Artists** | Releases by year, grouped into albums, EPs, singles, live and compilations when the server tags them. |
| **Playlists** | Create, rename, reorder, add albums and tracks. Long ones load in parts. |
| **Search** | Artists, albums and tracks as you type. |
| **Home** | Recently played and recently added. |
| **The heart** | One rating, on Now Playing: loved or not. |
| **Several libraries** | A server with more than one music library lets you pick in Settings. |

### Fitting in

| | What you get |
|---|---|
| **Small window** | Opens at 340x580 and resizes; float it with a window rule (class `simplex-player`) on a tiling compositor. |
| **Cover colours** | The backdrop and the controls take their colours from the cover that is playing. Dark and light themes. |
| **MPRIS** | Media keys, `playerctl` and your bar see it: metadata, cover, play, pause, next, previous, seek. |
| **Tray** | Click to show or hide; closing the window hides it while the music goes on. |
| **One instance** | Starting it again shows the window that is already there, so a compositor key bound to `simplex-player` works as a hotkey. |
| **Light** | Around 110 MB with nothing queued and 130 MB while playing (PSS, default window, Vulkan). No web view, no database. |

Left out on purpose: stations, mixes, sonic anything, lyrics,
scrobbling, artist biographies, genre and mood browsing, a visualizer.

## Keys

| Key | Does |
|---|---|
| Space | Play or pause |
| Ctrl+Right, Ctrl+Left | Next, previous |
| Right, Left | Forward, back 10 seconds |
| Ctrl+P | Now Playing |
| Ctrl+L | Love the playing track |
| Ctrl+F or / | Search |
| Ctrl+1 to Ctrl+4 | Home, Library, Search, Settings |
| Esc | Back |
| Ctrl+Q | Quit |

## Settings

What has a switch is on the Settings page. The rest is a line in
`~/.config/simplex/settings.json`, read at startup. The file also holds
your tokens, so it is readable by you only; do not paste it anywhere.

| Key | Default | Meaning |
|---|---|---|
| `windowWidth`, `windowHeight` | 340, 580 | The size the window opens at |
| `font` | Iosevka | Font family; `system` leaves the system font |
| `fontScale` | 1 | Multiplies every text size |
| `coverSize` | 100 | Width of a cover in the grid and on Home |
| `remoteHost`, `remoteToken` | | A [headless player](#headless-player) to offer under "Play on" |

## Headless player

`simplexd` is the same player without a window, for a small machine
with a sound card and no screen. It keeps the queue and makes the
sound; remote controls tell it what to do.

```sh
simplexd --lan                       # on the machine with the speakers
simplexd --print-token               # what remote controls elsewhere need
```

It signs in with the app's `settings.json`: sign in on the desktop and
copy the file over. A systemd user unit is installed as
`simplexd.service`.

Four ways to control it:

- **The app.** Put `remoteHost` (and `remoteToken`) in the desktop's
  settings file and Settings offers "Play on". The queue, seeking and
  track changes then drive the other machine.
- **A browser.** The player serves a page at its own address,
  `http://pi.lan:32600/`: what is playing with its cover, play, pause,
  seek, next and previous, the queue, and search for artists, albums and tracks to play.
  From another machine it asks once for the token; opening
  `http://pi.lan:32600/#token=...` hands it over, and the browser
  keeps it.
- **`simplexctl`**, made for scripts and agents: JSON on standard
  output and exit code 0, or a JSON error on standard error and exit
  code 1.

  ```sh
  export SIMPLEX_HOST=pi.lan SIMPLEX_TOKEN=...
  simplexctl search "anthems to the welkin"
  simplexctl play album 2997
  simplexctl seek +30
  simplexctl status
  simplexctl events        # one line of JSON per change
  ```

- **HTTP**, which is all the three above use: `GET /status`, `POST
  /play?album=ID`, `GET /events` and the rest, listed in
  [`src/daemon/Control.h`](src/daemon/Control.h).

Without `--lan` it listens on its own machine only. The connection is
plain HTTP with a bearer token: fine on a home network or over a VPN,
not something to put on the internet.

## Building from source

Qt 6 (Core, Gui, Qml, Quick, Quick Controls, Network, Svg, DBus on
Linux), libmpv, CMake, Ninja and a C++20 compiler. On Arch:
`qt6-base qt6-declarative qt6-svg mpv cmake ninja`.

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build
build/simplex-player
```

`cmake --install build --prefix ~/.local` installs the three programs (`simplex-player`, `simplexd`, `simplexctl`),
the desktop entry and the icon. `scripts/mkpkg.sh` builds the pacman
package from a checkout.

## Status and limits

- Written for one person's setup and used daily there: Arch, Wayland
  (Hyprland). Other Linux desktops should work; macOS and Windows are
  not there yet.
- Developed against a Plex-compatible server of my own. Sign-in,
  discovery and the library use standard Plex endpoints, but a stock
  Plex Media Server has had little testing: reports are welcome.
- It only connects to servers over https (the `plex.direct` addresses
  plex.tv hands out). There is a manual address and token entry for
  when plex.tv is unreachable.
- Original quality only. Where the server cannot send the file as it
  is, there is nothing to fall back to.
- The headless player has not yet run on the Raspberry Pi it is meant
  for.

## Licence

MIT, see [LICENSE](LICENSE). The binary links Qt (LGPL-3.0) and libmpv
(GPL-2.0-or-later as most distributions build it), so a built package
is, as a whole, under the GPL.
