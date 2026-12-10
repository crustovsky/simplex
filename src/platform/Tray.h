#pragma once

#include <QIcon>
#include <QObject>

class Playback;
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

    // Puts the icon up. False when the desktop has nowhere to show one. Qt's Linux
    // theme decides that the first time it is asked and never looks again, so on Linux
    // call this only once the tray's host is known to be there.
    bool start();

signals:
    void toggleWindowRequested();
    void quitRequested();

private:
    void refresh();

    Playback &m_playback;
    QIcon m_icon;
    QPlatformSystemTrayIcon *m_tray = nullptr;
    QPlatformMenu *m_menu = nullptr;
    QPlatformMenuItem *m_playPause = nullptr;
};
