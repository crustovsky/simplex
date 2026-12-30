cmake_minimum_required(VERSION 3.21)
project(simplex VERSION 0.6.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 Test)
# The tray icon goes through Qt's platform theme, whose headers are the private (QPA) ones.
# Qt warns about that at every configure; it is known and wanted. What it means: the
# program is built against one Qt and is to be built again when Qt moves to a new minor
# version (see the README).
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
qt_standard_project_setup(REQUIRES 6.8)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

# Logic without QML, so tests can link it.
# Parsing, models and settings: no window, no images. The headless player builds on this alone.
add_library(simplexbase STATIC
    src/api/DuplexParse.cpp src/api/DuplexParse.h
    src/api/PlexParse.cpp src/api/PlexParse.h
    src/models/AlbumsModel.cpp src/models/AlbumsModel.h
    src/models/ArtistsModel.cpp src/models/ArtistsModel.h
    src/models/SearchModel.cpp src/models/SearchModel.h
    src/models/PlaylistsModel.h
    src/models/QueueModel.cpp src/models/QueueModel.h
    src/models/TracksModel.cpp src/models/TracksModel.h
    src/util/Eq.cpp src/util/Eq.h
    src/util/Settings.cpp src/util/Settings.h)
target_include_directories(simplexbase PUBLIC src/api src/models src/util)
target_link_libraries(simplexbase PUBLIC Qt6::Core)
# With the cover colours, which need images: what the app and its tests build on.
add_library(simplexcore STATIC src/util/ArtColors.cpp src/util/ArtColors.h)
target_link_libraries(simplexcore PUBLIC simplexbase Qt6::Gui)

qt_add_executable(simplex src/main.cpp)
qt_add_qml_module(simplex
    URI Simplex
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/components/AlbumGrid.qml
        qml/components/AlbumRow.qml
        qml/components/Backdrop.qml
        qml/components/Cover.qml
        qml/components/Icon.qml
        qml/components/IconButton.qml
        qml/components/ListRow.qml
        qml/components/Marquee.qml
        qml/components/NavBar.qml
        qml/components/PageHeader.qml
        qml/components/PlayerBar.qml
        qml/components/SectionHeader.qml
        qml/components/TrackRow.qml
        qml/components/SeekBar.qml
        qml/views/AlbumView.qml
        qml/views/AlbumsView.qml
        qml/views/ArtistView.qml
        qml/views/ArtistsView.qml
        qml/views/HeadphonesView.qml
        qml/views/HomeView.qml
        qml/views/LibraryView.qml
        qml/views/NowPlayingView.qml
        qml/views/PlaylistView.qml
        qml/views/PlaylistsView.qml
        qml/views/SearchView.qml
        qml/views/SettingsView.qml
        qml/views/SignIn.qml
    SOURCES
        src/api/ArtNetwork.cpp src/api/ArtNetwork.h
        src/api/Headphones.cpp src/api/Headphones.h
        src/api/Library.cpp src/api/Library.h
        src/api/PlexSession.cpp src/api/PlexSession.h
        src/player/MpvPlayer.cpp src/player/MpvPlayer.h
        src/player/Playback.cpp src/player/Playback.h
        src/player/Player.h
        src/player/RemotePlayer.cpp src/player/RemotePlayer.h
        src/platform/Tray.cpp src/platform/Tray.h
        src/util/Theme.cpp src/util/Theme.h)
# The Basic style, customised: a style module that replaces a few controls and falls
# back to Basic for the rest. They take their colours from the window's palette.
set(style_files qml/style/Button.qml qml/style/ScrollBar.qml qml/style/TextField.qml)
foreach(file ${style_files})
    get_filename_component(name ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
# A QML module's folder in the build is named after it, or qmllint cannot find it.
qt_add_qml_module(simplexstyle URI SimplexStyle VERSION 1.0 STATIC
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/SimplexStyle QML_FILES ${style_files})
target_link_libraries(simplex PRIVATE simplexstyleplugin)

file(GLOB icon_files CONFIGURE_DEPENDS data/icons/*.svg)
qt_add_resources(simplex "icon" PREFIX "/" BASE data FILES data/simplex.svg ${icon_files})
target_compile_definitions(simplex PRIVATE SIMPLEX_VERSION="${PROJECT_VERSION}")
target_include_directories(simplex PRIVATE src/player src/platform)
target_link_libraries(simplex PRIVATE simplexcore PkgConfig::MPV
    Qt6::Gui Qt6::GuiPrivate Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2)

# MPRIS is the Linux desktop's media control interface.
if(UNIX AND NOT APPLE)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    target_sources(simplex PRIVATE src/platform/Mpris.cpp src/platform/Mpris.h)
    target_include_directories(simplex PRIVATE src/platform)
    target_compile_definitions(simplex PRIVATE SIMPLEX_MPRIS)
    target_link_libraries(simplex PRIVATE Qt6::DBus)
endif()

# The headless player and its remote control: no graphical Qt at all.
set(daemon_sources
    src/daemon/Control.cpp src/daemon/Control.h
    src/api/PlexSession.cpp src/api/PlexSession.h
    src/player/Playback.cpp src/player/Playback.h src/player/Player.h)
qt_add_executable(simplexd src/daemon/simplexd.cpp src/daemon/HttpServer.cpp src/daemon/HttpServer.h
    src/player/MpvPlayer.cpp src/player/MpvPlayer.h ${daemon_sources})
target_compile_definitions(simplexd PRIVATE SIMPLEX_VERSION="${PROJECT_VERSION}")
target_include_directories(simplexd PRIVATE src/player src/daemon)
target_link_libraries(simplexd PRIVATE simplexbase PkgConfig::MPV Qt6::Network Qt6::Qml)
qt_add_executable(simplexctl src/daemon/simplexctl.cpp)
target_link_libraries(simplexctl PRIVATE Qt6::Core Qt6::Network)

enable_testing()
qt_add_executable(tst_core tests/tst_core.cpp)
target_compile_definitions(tst_core PRIVATE FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures")
target_link_libraries(tst_core PRIVATE simplexcore Qt6::Test)
add_test(NAME tst_core COMMAND tst_core)

# The session against fake plex.tv and servers on localhost.
qt_add_executable(tst_session tests/tst_session.cpp src/api/PlexSession.cpp src/api/PlexSession.h)
target_compile_definitions(tst_session PRIVATE FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures")
target_link_libraries(tst_session PRIVATE simplexcore Qt6::Network Qt6::Qml Qt6::Test)
add_test(NAME tst_session COMMAND tst_session)

# The library against a fake server on localhost.
qt_add_executable(tst_library tests/tst_library.cpp src/api/Library.cpp src/api/Library.h
    src/api/Headphones.cpp src/api/Headphones.h src/util/Eq.cpp src/util/Eq.h
    src/api/PlexSession.cpp src/api/PlexSession.h src/api/ArtNetwork.cpp src/api/ArtNetwork.h)
target_compile_definitions(tst_library PRIVATE FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures")
target_link_libraries(tst_library PRIVATE simplexcore Qt6::Network Qt6::Qml Qt6::Test)
add_test(NAME tst_library COMMAND tst_library)

# The remote control's requests against a fake player and a fake music server.
qt_add_executable(tst_control tests/tst_control.cpp src/daemon/HttpServer.cpp src/daemon/HttpServer.h
    src/player/RemotePlayer.cpp src/player/RemotePlayer.h ${daemon_sources})
target_compile_definitions(tst_control PRIVATE FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures")
target_include_directories(tst_control PRIVATE src/player src/daemon)
target_link_libraries(tst_control PRIVATE simplexbase Qt6::Network Qt6::Qml Qt6::Test)
add_test(NAME tst_control COMMAND tst_control)
# The page the headless player serves to browsers.
foreach(target simplexd tst_control)
    qt_add_resources(${target} "web" PREFIX "/" FILES web/index.html)
endforeach()

include(GNUInstallDirs)
# Installed, and built, as simplex-player: "simplex" alone is also SimpleX Chat's name.
set_target_properties(simplex PROPERTIES OUTPUT_NAME simplex-player)
install(TARGETS simplex simplexd simplexctl RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/simplexd.service DESTINATION lib/systemd/user)
install(FILES data/simplex-player.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/simplex.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME simplex-player.svg)

# The queue against a fake player, and mpv itself against generated files.
qt_add_executable(tst_playback tests/tst_playback.cpp
    src/player/MpvPlayer.cpp src/player/MpvPlayer.h
    src/player/Playback.cpp src/player/Playback.h src/player/Player.h)
target_include_directories(tst_playback PRIVATE src/player)
target_link_libraries(tst_playback PRIVATE simplexcore PkgConfig::MPV Qt6::Qml Qt6::Test)
add_test(NAME tst_playback COMMAND tst_playback)

if(UNIX AND NOT APPLE)
    qt_add_executable(tst_mpris tests/tst_mpris.cpp src/platform/Mpris.cpp src/platform/Mpris.h
        src/player/Playback.cpp src/player/Playback.h src/player/Player.h)
    target_include_directories(tst_mpris PRIVATE src/player src/platform)
    target_link_libraries(tst_mpris PRIVATE simplexcore Qt6::DBus Qt6::Network Qt6::Qml Qt6::Test)
    add_test(NAME tst_mpris COMMAND tst_mpris)
endif()
