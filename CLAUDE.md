# CLAUDE.md

**Simplex** is a desktop music player for Plex Media Server and servers that speak its API. It replaces Plexamp for the author's setup, a self-hosted, audio-only, Plex-compatible server: same snappiness and look, a fraction of the memory, only the features that matter. The repo and the project are `simplex`; the program, its desktop entry, window class and the pacman and AUR package are `simplex-player` (SimpleX Chat already goes by `simplex-*`). The settings, data and cache folders stay `simplex`, as do `simplexd` and `simplexctl`. In a build folder the program is `build/simplex-player`.

**Why it exists:** Plex as a company is moving towards video streaming services and neglects its desktop and music apps. Simplex removes the dependency on Plexamp, which is still maintained today but may not stay that way. The aim is a music setup that keeps working whatever Plex does.

## Principles

- **Less is more.** Smallest solution that works. No speculative abstractions, no feature flags, no plugin systems.
- **Right tool for the job.** If something is easier and cleaner on the server, and the server is ours to change, change it there instead of working around it here.
- **Snappy beats clever.** The UI thread never waits on the network or disk. Every view paints immediately from what is already known, then fills in.
- **Lean.** Memory is a feature. See the budget below.
- The user is an album listener. Albums are the primary unit, not tracks, not discovery.

## Stack

| Part | Choice |
|---|---|
| Language | C++20 |
| UI | Qt 6 Quick (QML), Qt Quick Controls with the Basic style, customised |
| Audio | libmpv (audio only), behind a small `Player` interface |
| Network | QtNetwork (`QNetworkAccessManager`), JSON responses |
| Image cache | `QNetworkDiskCache` plus QML `Image` with `sourceSize` |
| Linux integration | MPRIS2 via QtDBus |
| macOS integration | `MPNowPlayingInfoCenter` / `MPRemoteCommandCenter` in one Objective-C++ file |
| Persistence | JSON files under the Qt app data location (queue, settings). No database in phase 1 |
| Build | CMake, libmpv via pkg-config |

**Not allowed:** QtWebEngine, QtMultimedia, Electron, Tauri, any embedded browser, Boost, large third-party UI kits. Ask before adding any dependency.

Platforms: Linux (Arch, Wayland/Hyprland) is primary and must always work. macOS is second. Windows: keep it buildable, do not invest in it.

Arch build deps: `qt6-base qt6-declarative qt6-svg mpv cmake ninja`.

## Layout

```
CMakeLists.txt
src/
  main.cpp
  daemon/     simplexd (the headless player), Control (what a remote control can ask), HttpServer, simplexctl (the command line remote)
  api/        PlexSession (plex.tv sign-in, discovery, connection probing), PlexParse and DuplexParse (JSON into plain structs), Library (what the library views show), ArtNetwork (cover requests with the token header), Headphones (corrections looked up in AutoEq's results)
  models/     QAbstractListModel subclasses: Artists, Albums, Tracks, Search, Queue, Playlists
  player/     Player (interface), MpvPlayer, Playback (queue, timeline reports, save and restore)
  platform/   Mpris (Linux), Tray (the platform theme's tray icon)
  util/       Settings (JSON file, user-only), ArtColors (dominant colours and the blurred backdrop from cover art), Theme (colours, dark or light, window size), small helpers
qml/
  Main.qml
  views/      Home, Library (its parts), Albums, Artists, Playlists, Search, Settings, Headphones, Album, Artist, Playlist, NowPlaying (with the queue), SignIn
  components/ reusable controls: Cover, Icon and IconButton, PageHeader, SectionHeader, ListRow, TrackRow (a reorderable track, for the queue and playlists), PlayerBar, NavBar, Marquee, Backdrop
  style/      the Basic style, customised: our own Button, ScrollBar and TextField; everything else falls back to Basic
tests/        Qt Test: API parsing, session flow and the library against fake servers (FakeHttp.h), queue logic, player state machine (fake backend)
tests/fixtures/  recorded JSON responses from the server, scrubbed
web/             index.html, the page simplexd serves to control it from a browser
packaging/aur/   the AUR PKGBUILD
scripts/         memcheck.sh, mkpkg.sh (pacman package from the checkout), checksums.sh (SHA256SUMS for the release files), release.sh (three steps), protect.sh (the rules on GitHub)
```

Keep C++ for logic and data; QML for layout and animation only. No business logic in QML JavaScript. Never load the whole library into JS arrays.

## Server

- Talks to the server over the Plex HTTP API with `X-Plex-Token` and `Accept: application/json`.
- Sign-in and server discovery go through plex.tv, see the next section. Only https addresses are used (the `plex.direct` URLs plex.tv hands out): the token goes with every request. Manual URL and token entry exists only as the fallback.
- **Do not guess Plex behaviour.** Before using an endpoint or a field, check what the server actually sends (the fixtures, a real answer). What the author's own server implements is in `CLAUDE.local.md`, which is not part of the repository.
- A server may say where an album or track comes from: `duplexSource` (`local` or `tidal`), not a Plex attribute. It was first called `source`, which is one: Plexamp reads it as where an item lives, and with `local` or `tidal` in it showed albums without covers or tracks, so the server renamed it. The client treats the items the same and only says so in words: "Tidal" after the year on the artist page and at the end of the album page's summary line. Nothing is shown for local files or when the attribute is absent.
- **Plex compatibility is a default, not a requirement.** Prefer standard Plex endpoints and fields, so Simplex also works against a stock Plex Media Server. The moment that goes against "less is more" or "right tool for the job", the principles win; note in the commit message that it breaks compatibility.
- Request cover art at display size via the server's image transcode endpoint. Never fetch full-resolution art for lists.
- QML `Image` cannot set request headers. Install a `QQmlNetworkAccessManagerFactory` whose manager adds the token header and uses the disk cache, so no token ends up in image URLs. MPRIS gets a local cached file as its art URL, never a server URL with a token.

## Sign-in and server discovery (first milestone)

Built and proven before anything else: a token the server accepts and a working connection are the foundation for every other feature. The same flow works against a stock Plex Media Server.

1. **Client identity.** Generate a UUID once and store it as `X-Plex-Client-Identifier`. Send it with `X-Plex-Product: Simplex`, `X-Plex-Version`, `X-Plex-Platform` and `Accept: application/json` on every plex.tv and server request.
2. **Sign-in: one button, one fallback.** Before building it, check developer.plex.tv for the currently recommended auth flow (Plex has been adding JWT tokens in 2026); use whichever works, the PIN flow below is the known-good baseline.
   - **Sign in with Plex (primary):** `POST https://plex.tv/api/v2/pins?strong=true` returns an `id` and a `code`. Open `https://app.plex.tv/auth#?clientID=<identifier>&code=<code>&context[device][product]=Simplex` with `QDesktopServices::openUrl`, and show the same link as selectable text in case no browser opens. Poll `GET https://plex.tv/api/v2/pins/<id>` every 2 s until it carries an `authToken`. When the PIN expires, create a new one on the next click. Cancel button; never block the UI. Back off on errors, plex.tv rate-limits PIN creation.
   - **Manual entry (the one fallback):** a small "enter server address and token" link under the button, taking a `plex.direct` URL and a Plex token. It skips steps 3 and 5 and is the way in when plex.tv is down or changes its sign-in.

   No link code, no QR code, no QR library.
3. **Discover servers.** `GET https://plex.tv/api/v2/resources?includeHttps=1` with the account token. Do not ask for relay connections: a relay may tunnel to something that answers but has no library. Keep resources whose `provides` includes `server`. One server: pick it silently. Several: a simple picker, remembered.
4. **Use the server's own `accessToken`** from its resource for every server request, not the account token.
5. **Pick a connection.** Probe all of the server's `connections` in parallel with `GET /library/sections` and the server token (short timeout). A connection is good only if it answers 200 with a music library (a section of type `artist`). `/identity` is not enough: an address can answer it, with the right machine identifier and without a token, and still have no library behind it. Take the first good connection and remember it; no local-over-remote preference. On startup try the remembered one first; if it fails, run discovery again in the background.
6. **Errors worth a clear message:** 401 from the server (token not accepted: sign in again), no connection answers (show which addresses were tried), `plex.direct` names not resolving (DNS rebinding protection in a resolver such as AdGuard Home blocks them; say so and suggest allowing `plex.direct`).
7. **Storage.** Account token, server token, chosen server and connection go in the settings file, readable by the user only (`0600`). No keyring dependency in phase 1. Sign-out clears all of it.

Done when: a fresh install signs in through the browser, finds the server, connects over its `plex.direct` address on the LAN and over a VPN, and fetches the library sections with a 200; and the manual entry reaches the same state with plex.tv unreachable.

## Audio (libmpv)

- Audio only: `vid=no`, no video output, no OSC, no config files (`config=no`).
- Gapless: `gapless-audio=weak` (mpv's default: gapless when the format matches, reopen the device when it changes; `yes` would resample everything to the first file's format), `prefetch-playlist=yes`. The play queue is mirrored into mpv's playlist so the next track is always preloaded.
- Pre-caching: `cache=yes` with `cache-on-disk=yes` and `demuxer-cache-dir` under the app cache location, so whole tracks can be buffered against a flaky connection without counting towards RSS. mpv's default `demuxer-max-bytes` is 150 MiB of RAM, the whole memory budget, so never leave the cache in memory at defaults.
- The first play of a track can block for a few seconds while the server fetches it from elsewhere. Use generous request timeouts and show a buffering state; this is not an error.
- Quality: Original only. Stream the file part directly. No transcoding and no quality setting (paused, see the later phases).
- Output device selection via `audio-device`; list devices from `audio-device-list`.
- Report playback progress to the server (timeline) so recently played works.
- Updating the queue in mpv (`MpvPlayer::update`): mpv reads a list (`loadlist`) on a thread of its own, so a command sent after one answers before the list has taken effect. The update counts the answers of its own commands and lets no position through until all are in; a position is asked of mpv (`reportIndex`) when it is passed on, never taken from the event, which may carry one from a list half rebuilt. `Playback::go` moves its own index at once, and `update` finds the playing track again when mpv has moved on unannounced. Waiting for one marker command sent last was the cause of a test that failed now and then on CI (issue 37).
- Everything mpv-specific stays in `MpvPlayer`. The rest of the app only sees `Player`. mpv stays (decided 2026-12-10), but the interface keeps the tests and the headless player simple.

## Look and feel

- **UltraBlur, cheaply:** the backdrop is one 512x512 image made once per cover on the CPU, off the UI thread (`blurredBackdrop` in `ArtColors`): a 64x64 copy of the cover is blurred and the dark or light scrim laid over it in floating point, then dithered when rounded to 8 bits. The GPU only stretches it over the window. No blur shaders, no `MultiEffect`, and nothing translucent over the backdrop. Tried and dropped, both banded badly on a large window: a 16x16 image stretched by the GPU, and an 8-bit blur under a scrim and a grain layer blended on the GPU (each blend rounds to 8 bits again, and grain added after rounding only masks the steps).
- **8-bit window surface:** `main.cpp` asks for 8 bits per colour channel through `QSurfaceFormat`. Left to its default, Qt on Wayland with OpenGL (Hyprland, AMD) got a 16-bit 5-6-5 window, which banded every gradient and was the real cause of the bad-looking backdrop. When a gradient looks wrong, check what is actually rendered first: `SIMPLEX_SCREENSHOT=<folder>` without `QT_QPA_PLATFORM=offscreen` saves the GPU-rendered frames.
- **Art-tinted controls:** `ArtColors` takes the same small copy of the cover, picks a dominant and an accent colour, and `Theme` exposes them to QML. Seek bar and buttons use them. Colour changes are animated (around 300 ms).
- Dark and light themes; both follow the art tint.
- **Structure follows Plexamp** (the user's reference screenshots, 2026-12-10): four places along the bottom (Home, Library, Search, Settings), a player strip above them tinted by the cover with artist over a bold title, pages with a centred title and a back chevron, section headings in capitals over a thin rule. Album page: cover on the left, one round play button, shuffle and a more menu, tracks with the length under the title. The artist's name on it leads to the artist page (back to it, if the album was opened from there). So does the artist's name on Now Playing, which closes over the page. Artist page: square picture like a cover (round ones were dropped at the user's word, 2026-12-10), releases as a list with years, grouped into albums, EPs, singles, live and compilations. Left out on purpose: stations, sonic features, downloads, star ratings (there is only the heart on Now Playing), visualizer.
- **Library page:** opens on the album grid, with a switch along the top (Artists, Albums, Playlists) that swaps the part shown in place; the last part looked at is kept for the session. A page of three rows that each opened their own page was dropped: it put two taps between the user and their albums.
- **Icons** are our own line drawings in `data/icons/*.svg`, shown in one colour by `Icon` (Qt's `ColorImage`). No icon font, no icon library.
- **Covers are loaded at the pixels they cover**, using `Theme.pixelRatio` (the window's real scale). `Screen.devicePixelRatio` says 2 under fractional scaling, which loaded covers with 2.5 times the pixels needed at 1.25. Round corners come from a `Shape` filled with the picture (`fillItem`), which also depends on that exact size; a `Rectangle`'s radius does not clip its children.
- Now Playing view: large art, minimal controls, nothing else competing for attention. Text that does not fit scrolls round (`Marquee`): always on Now Playing, the player strip and page titles, and while the pointer is on the row or cover everywhere else, so only one thing in a list moves at a time. At rest it is cut off with an ellipsis.
- **Small window:** the window opens small (340x580 by default; `windowWidth` and `windowHeight` in `settings.json` change it), like Plexamp, and is resizable. There is no compact switch: a fixed-size mode was tried and dropped as redundant. A tiling window manager tiles it unless told otherwise, so floating is a window rule on the user's side (class `simplex-player`), as with Plexamp. A larger library layout is optional, not required in phase 1.
- **Dense album views:** Home rows and the album grid use small covers (about 100 px, three across in the default window) so more albums fit; the large cover belongs to the album page and Now Playing.
- **Font:** `font` in `settings.json` names the family, Iosevka by default; a family that is not installed, or `system`, leaves the system font. Read at startup, no picker. The style name is cleared when the family is set: the system font can carry one ("Regular"), and with it bold text silently stops being bold.
- **Taps:** every `TapHandler` sets `gesturePolicy: TapHandler.ReleaseWithinBounds`. With the default policy a tap also reaches the handlers around and underneath (a button in a row triggered the row too, and Now Playing's buttons pressed the navigation hidden under it).
- **Keyboard:** `Shortcut` items in `Main.qml` (space, Ctrl+arrows for next and previous, arrows to seek 10 s, Ctrl+P Now Playing, Ctrl+L the heart, Ctrl+F or / for search, Ctrl+1 to 4 for the places, Esc back, Ctrl+Q quit), listed on the Settings page; keep the two in step. No global hotkey of our own: on Wayland those belong to the compositor, media keys arrive through MPRIS, and a compositor bind that runs `simplex-player` shows the window (single instance).
- Animations short (150 to 250 ms), never blocking input. No animation that waits for data.
- Grid and list views with sort (date added, year, artist, title; ascending or descending, each key starting in the order that suits it) and a simple text filter. The same menu narrows the albums to one source (all, local only, Tidal only). Sort and source are kept in settings (`albumSort`, `albumSortDescending`, `albumSource`). The menu button is lit while only one source shows. Artists go A to Z or, with the button beside their filter lit, Z to A (`artistsDescending`).

## Snappiness rules

1. All network and disk I/O is async. Nothing on the UI thread can take longer than a frame.
2. `Image { asynchronous: true; sourceSize: ... }` everywhere. Show a tinted placeholder instantly.
3. Lists use `ListView`/`GridView` with C++ models. Artists and albums are loaded whole into the model in one request (the full album list is about 61 kB gzipped), so sort and the text filter run locally and instantly. A playlist's tracks arrive in parts of 500, each added to the list as it comes (a playlist can be the whole library).
4. Keep the last responses for visited views in memory (small LRU) so going back is instant; refresh in the background.
5. Search is debounced (around 150 ms) and cancels the previous request.
6. Startup shows the last view and the restored queue before the first network reply arrives.

## Memory budget

- Target: **under 150 MB PSS** while playing, after browsing a large library for a while. Tighten once real numbers exist. PSS, not RSS: RSS counts shared libraries in full, and Mesa with LLVM alone puts about 50 MB into the RSS of any Qt Quick window. The bare sign-in screen measured 49 MB PSS and 134 MB RSS on 2026-12-09.
- Baseline to beat: Plexamp 4.50 (Tauri, Flatpak) measured on 2026-12-08, 27 minutes after start, playing an album: about 840 MB PSS summed over its processes (web process 546 MB, main process 224 MB, network process 46 MB), 1.07 GB summed RSS.
- Where it goes, measured 2026-12-09 in a window tiled to 1261x1396 at 1.5 scale, 117 MB PSS in all: about 50 MB is the Qt Quick window itself, about 30 MB is libmpv idle, about 20 MB more once a stream is loaded (the cache is on disk; in memory it would be 40 MB more), and about 15 MB is the library and its covers. The renderer makes little difference (software rendering saves about 15 MB).
- The window size turned out not to be a lever. The compact window (380x640, same scale, same day, with the art-tinted look) measured 101 MB PSS with nothing queued and about 125 MB paused with a track loaded, against about 133 MB tiled large. Software rendering (`QT_QUICK_BACKEND=software`) brought the compact window with nothing queued down to 76 MB, so the GPU driver is the largest single part that could still be cut.
- Measured 2026-12-10 with the Plexamp-style screens, default window (340x580 at 1.25), no other instance running, 16 s after start: 110 MB PSS with nothing queued, 138 MB with a restored queue paused on a loaded track (FLAC 44.1/16). The loaded track costs about 27 MB, and no mpv setting tried moved it by more than a few MB (cache off: 130; no prefetch of the next track: 135). The rounded-cover shapes cost about 1 MB.
- Measured 2026-12-10 after the Phase 2 features (headphone correction and search, waveform, leveling, heart), alone, Vulkan, default window: 127 MB PSS idle with a restored queue paused on a loaded track. A walk through every page (the capture walk, visible window) ended at 221 MB, and all of the excess was one page: a playlist of the whole library (8609 tracks) read in one answer cost 76 MB to parse, which the process kept. Playlists now load in parts of 500 (`Library::loadPlaylistPart`) and their tracks are let go when the page closes (`closePlaylist`, with `malloc_trim`); the same walk ends at 151 MB, of which the long playlist is about 5 MB while open. Lesson: sample PSS per page (`/proc/<pid>/smaps_rollup` each second against the capture times), not only idle; one large JSON answer can cost more than everything else together.
- **Renderer: Vulkan on Linux** when the Vulkan loader is there (`main.cpp`), OpenGL otherwise; `QSG_RHI_BACKEND` or `QT_QUICK_BACKEND` in the environment override it. Measured 2026-12-10 with a queue loaded: Vulkan 136 MB, OpenGL 151 MB (another track earlier: 127 against 139), software 112 MB. Gradients come out the same as on the 8-bit OpenGL surface (the same count of distinct colours in the captures). If Vulkan cannot draw (no usable device), the scene graph reports an error and the app starts itself again with OpenGL. No build dependency: the check does not need the Vulkan headers.
- **Measure alone.** PSS divides shared pages among the processes using them, so a second Simplex running at the same time (a test run beside the real one) makes both look about 15 MB lighter. A figure of 97 MB with nothing queued came from that and was wrong.
- Qt writes its warnings to the system journal when stderr is not a terminal, so a piped or redirected run looks clean when it is not. Set `QT_FORCE_STDERR_LOGGING=1` when checking a run for QML warnings.
- Capture walks that only check layout and warnings run with `QT_QPA_PLATFORM=offscreen`, so no window comes up on the desktop (a visible one once started playing by itself, most likely from a key press or click meant for the real app). Covers come out white there (the software renderer does not fill a `Shape` with a picture), so a visible run is still needed for covers and for checking what the GPU draws.
- The README's pictures (`docs/screenshots`) come from a visible capture walk: `SIMPLEX_SCREENSHOT_ALBUM=<album id>` picks the album page, `SIMPLEX_SCREENSHOT_FILTER=<text>` narrows the grid, and the queue for Now Playing is made by playing an album on a silent `simplexd --null-audio` and copying its `daemon-queue.json` to the walk's `queue.json`. The user picks what is shown (classics, good artwork, nothing marked Tidal).
- Measure with `scripts/memcheck.sh`, which launches the app, samples `/proc/<pid>/smaps_rollup` while it is used (or for a given number of seconds) and prints peak PSS and peak RSS.
- Every phase ends with a memory check. A regression over budget is a bug.
- Levers: cap `QQuickImageProvider`/pixmap cache, small `sourceSize`, page lists, keep mpv cache moderate, no duplicate copies of model data in QML.

## Phase 1 scope (desktop)

Must have, nothing else:

- Sign-in and server discovery through plex.tv (first milestone, see above).
- Playback: gapless, pre-caching, original quality, output device choice, resume queue and position after restart.
- Library: artist page (releases by year, grouped by type), album page (big art, tracklist, year, label, disc grouping), grid/list with sort and filter, search across artists/albums/tracks, recently added and recently played.
- Queue and playlists: play next, add to queue, reorder, remove, shuffle, repeat one/all, playlists create/edit/reorder.
- Look and feel: UltraBlur, art-tinted controls, dark/light themes, Now Playing view, compact window.
- Integration: MPRIS on Linux (metadata, art, play/pause/next/prev/seek), media keys. macOS Now Playing once Linux is solid.
- One instance: a second launch asks the running one to show its window and exits (a local socket named after the data folder, so a run with its own `XDG_DATA_HOME` stands apart).
- Tray icon: click shows or hides the window, closing the window hides to tray while playback continues, menu with play/pause, next, previous and quit, tooltip with the current track. Built on the tray of Qt's platform theme (`QPlatformSystemTrayIcon` through the QPA headers, `Qt6::GuiPrivate`), which is a StatusNotifierItem over D-Bus on Linux and needs no QtWidgets; `SystemTrayIcon` from `Qt.labs.platform` links QtWidgets and was not used. Without a tray host, closing the window quits as usual.

## Later phases (do not build yet)

- Phase 2, decided 2026-12-10. **Dropped:** Sweet Fades (it needs another engine, and mpv gives too much to trade for something barely heard) and with it soft transitions of our own. **Paused:** transcoded quality (networks are fast and allowances large), collections, smart playlists, the macOS port and its Now Playing. Sample rate matching needed nothing: mpv plays at the track's rate.
- Phase 2, several libraries: **built.** A server's music libraries (sections of type `artist`) are kept by the session; Settings' Source row offers them when there is more than one (`PlexSession::pickLibrary`), the choice is remembered (`libraryKey`) and the library is emptied and loaded again. The queue is left alone.
- Phase 2, sizes: **built.** `coverSize` in `settings.json` is the cover width in the album grid and the Home rows (100), `fontScale` multiplies every text size (1). Read at startup, no pickers. Every `font.pixelSize` in QML is written `N * Theme.fontScale`; keep new ones that way.
- Phase 2, headphone correction with AutoEq profiles: **built.** Settings imports a `ParametricEQ.txt` from https://github.com/jaakkopasanen/AutoEq; `parseParametricEq` (`util/Eq`) turns it into a preamp and a list of filters (type, frequency, gain, Q); the file's text and an on/off flag are kept per output device in settings (`eq:<device>`, `eqOn:<device>`). `Player::setEq` takes the parsed list; `MpvPlayer` turns it into an mpv `af` chain (`volume`, `equalizer`, `lowshelf`, `highshelf`), so a later engine can apply the same data. Off by default; no bundled database, no EQ editor, no other equalizer. The Headphones page looks a model up online instead: `Headphones` (`src/api`) fetches AutoEq's `results/INDEX.md` from raw.githubusercontent.com (about 110 kB compressed, 8850 entries, kept in a disk cache), searches it locally, and downloads the picked model's `ParametricEQ.txt`. That is the one place the app talks to a host other than plex.tv and the server; the requests carry only the path. The file picker is `FileDialog` from QtQuick.Dialogs, no QtWidgets. On Linux `main.cpp` sets `QT_QPA_PLATFORMTHEME=xdgdesktopportal` so that it is the desktop's own dialog through the portal: with qt6ct or no theme, Qt has no native dialog for an app without QtWidgets and draws a tiny one of its own inside the window. The tray still registers under that theme.
- Phase 2, artist page grouped by release type: **built.** the server sends the type on albums the way a Plex server does: `Format` (Album, EP, Single) and `Subformat` (Live, Compilation, ..) tags. `Album::kind` puts each album in one group (live and compilation win over the format; no tag counts as an album) and the artist page lists the groups as sections in that order, each newest first (`AlbumsModel::ByKind`).
- Phase 2, ratings as a heart: **built.** Now Playing has a heart for the current track: on is the top rating (`PUT /:/rate?key=<id>&rating=10`, Plex's endpoint), off takes the rating away (`rating=0`). A track counts as loved when its `userRating` is 10. No stars, no album or artist ratings, no heart in lists. After a start the restored queue is brought up to date from the server (`Library::fetchTracks`, `Playback::refresh`): the heart, the gain, the stream id and the format of its tracks, so a queue saved by an older build or before a track was loved or measured is not left behind.
- Phase 2, loudness leveling: **built.** the server sends ReplayGain on each track's audio stream (`gain`, `peak`, and `albumGain`, `albumPeak` once the whole album is measured; they may arrive as text; reference -18 LUFS). A `Track` keeps the album's values when they are there, so an album keeps its quiet tracks quiet, else the track's own. `levelingGain` holds the gain back to the peak's headroom; `Playback` gives it to `Player::setGain` when the current track changes (mpv's `volume-gain`, which does not rebuild the filter chain). Within an album the gain does not change; between albums played gaplessly it changes a moment after the seam. One switch in Settings (`leveling` in settings.json), off by default. A track the server has not measured plays as it is.
- Phase 2, waveform seek bar: **built.** the server serves a track's loudness along its length at `/library/streams/<stream id>/levels?subsample=<n>` (the Plex endpoint; values in dB under `Level[].v`). It works them out when first asked, so the first answer can be empty: `Library::showLevels` asks again after 3, 6, 12 and 24 s. 240 values are fetched for the playing track and turned into amplitude relative to the track's loudest moment (6 dB less is half the height; heights in step with the dB made loud tracks a solid block); `SeekBar` draws them as one filled outline mirrored about a thin middle line (a `Shape` with the curve renderer; separate bars were tried and looked untidy), twice (faint, and the played part clipped at the position in the accent colour), and falls back to the plain line without them. Tracks carry `streamId`; a queue saved before this has none and shows the plain line until it is replaced.
- Phase 3, mobile: an iOS app (offline, downloads, CarPlay) is its own project. To be discussed in detail with the user before anything is planned or built.
- Phase 4, headless player: **first part built.** `simplexd` (`src/daemon`) is Simplex without a window, for a Raspberry Pi 4 on Pi OS Lite with a sound card: the same session, library and `Playback` over mpv, linked against Qt Core, Network and Qml only (no Gui, no Quick; `simplexbase` in CMake is the part of the core that needs no images). It owns the queue and plays it; remote controls ask over HTTP with JSON answers (`Control`: `/status`, `/queue`, `/search`, `/play`, `/add`, `/seek`, `/next` and the rest, listed in `Control.h`; `GET /events` streams the status as server-sent events). Our own small interface and not Plex Companion, by "less is more": every client is ours. `simplexctl` is the remote control on the command line, made for scripts and agents: JSON on stdout, exit 0, or a JSON error on stderr and exit 1 (2 for bad usage). It listens on this machine only unless started with `--lan` (the systemd unit does). Requests from the same machine need nothing; from elsewhere, or from a page in a browser (anything with an `Origin`, or a `Host` that is not this machine), they carry `controlToken` from settings.json (`simplexd --print-token`) as a bearer token. The app and the daemon share `settings.json`: `Settings::save` writes only the keys changed in that process over the file as it is then. Port 32600 (`controlPort`). It signs in with the app's `settings.json` copied over; its queue is `daemon-queue.json`. `data/simplexd.service` is a systemd user unit. Measured 2026-12-10 on the desktop, playing with `--null-audio`: 88 MB PSS. The app is a remote control too: with `remoteHost` (and `remoteToken`) in `settings.json`, Settings offers "Play on". `RemotePlayer` is the daemon as a `Player` (commands out over HTTP, the status stream back as the Player's signals) and `PlayerSwitch` puts it and mpv behind the one Player `Playback` knows. The queue crosses as `Playback::saved()` (`POST /state`, taken with `Playback::adopt`); the status carries a `revision` that moves when another remote control changes the queue, and the app then fetches the whole state. A daemon that already has a queue keeps it and the app takes it over; an idle one gets the app's. The daemon also serves a page that controls it from a browser (`web/index.html`, at `/`): one static file compiled into `simplexd`, no build step, no framework, dark only. It shows what plays with its cover, play, pause, seek, next, previous, shuffle and repeat, the next 100 tracks of the queue (`/queue?from=&count=`; a queue can be the whole library), and search to play or add an album or a track; an artist found there lists its albums (`GET /albums?artist=ID`, the server's children of the artist), added at the user's word on 2026-12-14. No other library browsing, no playback in the browser. The page itself goes to anyone and holds no secret; everything it asks needs the token as any remote control's does, which it takes once from the address (`http://host:32600/#token=...`) or a field and keeps in the browser's storage. It reads `/events` with `fetch`, since an `EventSource` cannot send the token; no cookies. Opened on the daemon's own machine it needs no token: a request from this machine whose `Origin` is the very address asked counts as local. Covers come through the daemon (`GET /cover?size=N`, the playing track's), so the music server's token never reaches the browser. Still to do: sign-in on the device itself and building on Pi OS.

## Out of scope (Won't)

Popular tracks, artist bios/photos/reviews, genre/style/mood browsing, mixes and mix builders, Guest DJ, sonic analysis features (similar, Sonic Adventure), LLM playlists (done outside the player), autoplay, lyrics, NFC, scrobbling. Do not add them, do not leave hooks for them.

## Packaging and releases

Same pattern as the user's superfar and C64UV. MIT (`LICENSE`). MIT is allowed by what the app links: Qt is used under LGPL-3.0 (dynamically linked, which puts no condition on our licence) and libmpv as Arch builds it is GPL-2.0-or-later, with which MIT is compatible. The built binary, linked against a GPL libmpv, is in effect under GPL-3.0-or-later as a whole; the source stays MIT. Checked against the package licences on 2026-12-10; not legal advice.

- `packaging/aur/PKGBUILD` is the canonical copy of the AUR package; its README says how to publish. The AUR needs the tag tarball from GitHub, so publishing waits for the repository to go public; until then the checksum is `SKIP`.
- `scripts/mkpkg.sh` builds the pacman package from the checkout (works untagged and private); install with `sudo pacman -U packaging/aur/simplex-player-*.pkg.tar.zst`. The package's `check()` runs the tests offscreen.
- A release is three steps, because main only takes pull requests: `scripts/release.sh X.Y.Z` opens the pull request that bumps `CMakeLists.txt` (the one source of the version) and the PKGBUILD; `scripts/release.sh --tag X.Y.Z` tags main after the merge and pushes the tag, which starts the Release workflow (it attaches the package and `SHA256SUMS`, written by `scripts/checksums.sh`, to a GitHub release; CI makes both on every push too); `scripts/release.sh --checksum X.Y.Z` opens the pull request with the tag tarball's checksum in the PKGBUILD, which is then copied to the AUR. Never tag by hand and never move a tag.
- The rules on GitHub are files: `.github/rulesets/main.json` (no deletion, no force-push, pull requests only, `build-test` and `package` must pass) and `tags.json` (`v*` tags cannot be deleted or moved). `scripts/protect.sh` applies them and the repository settings that go with them; it needs the repository to be public. The user's superfar and C64UV carry the same files and scripts: change all three together.
- CI (`.github/workflows/ci.yml`) builds and tests in an Arch container and builds the package, on pushes to main and on pull requests.
- namcap's remaining warnings are expected: `qt6-svg` is used through Qt's image plugin, not linked.

## Working style

- Small, reviewable commits. Build and tests pass on every commit.
- Test logic, not pixels: API parsing against fixtures, queue operations, player state transitions with a fake `Player`.
- Verify against a real server before calling a feature done.
- When a choice is unclear, pick the smaller option and note it in the commit message. Ask only when the decision is hard to undo.
