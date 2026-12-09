#pragma once

#include <QObject>

class Playback;
class QIcon;
class QPlatformMenu;
class QPlatformMenuItem;
class QPlatformSystemTrayIcon;

// The tray icon: click to show or hide the window, a menu with the transport and
// Quit, the current track as tooltip. It uses the tray of Qt's platform theme (a
// StatusNotifierItem over D-Bus on Linux, the menu bar on macOS), so no QtWidgets.
class Tray : public QObject
{
    Q_OBJECT
public:
    Tray(Playback &playback, const QIcon &icon, QObject *parent = nullptr);
    ~Tray() override;

    // False when the desktop has nowhere to show a tray icon.
    bool available() const { return m_tray != nullptr; }

signals:
    void toggleWindowRequested();
    void quitRequested();

private:
    void refresh();

    Playback &m_playback;
    QPlatformSystemTrayIcon *m_tray = nullptr;
    QPlatformMenu *m_menu = nullptr;
    QPlatformMenuItem *m_playPause = nullptr;
};
