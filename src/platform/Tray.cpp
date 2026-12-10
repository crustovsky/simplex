#include "Tray.h"

#include "Playback.h"

#include <QIcon>
#include <private/qguiapplication_p.h>
#include <qpa/qplatformmenu.h>
#include <qpa/qplatformsystemtrayicon.h>
#include <qpa/qplatformtheme.h>

Tray::Tray(Playback &playback, const QIcon &icon, QObject *parent)
    : QObject(parent), m_playback(playback), m_icon(icon)
{
}

bool Tray::start()
{
    if (m_tray)
        return true;
    QPlatformTheme *theme = QGuiApplicationPrivate::platformTheme();
    m_tray = theme ? theme->createPlatformSystemTrayIcon() : nullptr;
    if (m_tray && !m_tray->isSystemTrayAvailable()) {
        delete m_tray;
        m_tray = nullptr;
    }
    if (!m_tray)
        return false;
    m_tray->init();
    m_tray->updateIcon(m_icon);

    connect(m_tray, &QPlatformSystemTrayIcon::activated, this, [this](QPlatformSystemTrayIcon::ActivationReason reason) {
        if (reason == QPlatformSystemTrayIcon::Trigger || reason == QPlatformSystemTrayIcon::DoubleClick)
            emit toggleWindowRequested();
        else if (reason == QPlatformSystemTrayIcon::MiddleClick)
            m_playback.toggle();
    });

    m_menu = m_tray->createMenu();
    if (m_menu) {
        const auto add = [this](const QString &text, auto slot) {
            QPlatformMenuItem *item = m_menu->createMenuItem();
            item->setText(text);
            connect(item, &QPlatformMenuItem::activated, this, slot);
            m_menu->insertMenuItem(item, nullptr);
            return item;
        };
        m_playPause = add({}, [this] { m_playback.toggle(); });
        add(tr("Next"), [this] { m_playback.next(); });
        add(tr("Previous"), [this] { m_playback.previous(); });
        QPlatformMenuItem *separator = m_menu->createMenuItem();
        separator->setIsSeparator(true);
        m_menu->insertMenuItem(separator, nullptr);
        add(tr("Show or hide Simplex"), [this] { emit toggleWindowRequested(); });
        add(tr("Quit"), [this] { emit quitRequested(); });
        m_tray->updateMenu(m_menu);
    }

    connect(&m_playback, &Playback::trackChanged, this, &Tray::refresh);
    connect(&m_playback, &Playback::pausedChanged, this, &Tray::refresh);
    refresh();
    return true;
}

Tray::~Tray()
{
    if (m_tray)
        m_tray->cleanup();
    delete m_menu;
    delete m_tray;
}

void Tray::refresh()
{
    const QString track = m_playback.title().isEmpty() ? QStringLiteral("Simplex")
                                                       : m_playback.title() + " · " + m_playback.artist();
    m_tray->updateToolTip(track);
    if (m_playPause) {
        m_playPause->setText(m_playback.paused() ? tr("Play") : tr("Pause"));
        m_menu->syncMenuItem(m_playPause);
    }
}
