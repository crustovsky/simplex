#pragma once

#include "ArtColors.h"

#include <QColor>
#include <QObject>
#include <QMutex>
#include <QPointer>
#include <QQuickImageProvider>
#include <QVariantAnimation>
#include <QtQml/qqmlregistration.h>
#include <QUrl>
#include <functional>
#include <memory>

class QJSEngine;
class QNetworkReply;
class QQmlEngine;
class Settings;

// The colours of the interface: dark or light, tinted by the cover that is playing.
// Changes of tint are animated here, so QML only binds to the properties.
class Theme : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged) // 0 system, 1 dark, 2 light
    // The size the window opens at, from windowWidth and windowHeight in the settings file.
    Q_PROPERTY(int windowWidth READ windowWidth CONSTANT)
    Q_PROPERTY(int windowHeight READ windowHeight CONSTANT)
    // From the settings file as well: coverSize is the width of a cover in the album grid
    // and the Home rows, fontScale multiplies every text size (1 leaves them alone).
    Q_PROPERTY(int coverSize READ coverSize CONSTANT)
    Q_PROPERTY(qreal fontScale READ fontScale CONSTANT)
    // Device pixels per logical pixel of the window, fractions included (1.25, 1.5).
    Q_PROPERTY(qreal pixelRatio READ pixelRatio NOTIFY pixelRatioChanged)
    Q_PROPERTY(bool dark READ dark NOTIFY colorsChanged)
    Q_PROPERTY(QColor window READ window NOTIFY colorsChanged)   // behind everything
    Q_PROPERTY(QColor surface READ surface NOTIFY colorsChanged) // bars and rows that stand out
    Q_PROPERTY(QColor field READ field NOTIFY colorsChanged)     // buttons and text fields
    Q_PROPERTY(QColor bar READ bar NOTIFY colorsChanged)         // the player strip, in the cover's colour
    Q_PROPERTY(QColor navigation READ navigation NOTIFY colorsChanged) // the strip under it
    Q_PROPERTY(QColor pressed READ pressed NOTIFY colorsChanged)
    Q_PROPERTY(QColor text READ text NOTIFY colorsChanged)
    Q_PROPERTY(QColor subtext READ subtext NOTIFY colorsChanged)
    Q_PROPERTY(QColor faint READ faint NOTIFY colorsChanged)
    Q_PROPERTY(QColor accent READ accent NOTIFY colorsChanged)
    Q_PROPERTY(QColor onAccent READ onAccent NOTIFY colorsChanged)
    Q_PROPERTY(QColor danger READ danger NOTIFY colorsChanged)
    // The blurred cover to show behind everything; empty without a cover.
    Q_PROPERTY(QUrl backdrop READ backdrop NOTIFY backdropChanged)

public:
    // fetch starts a GET on the server for a path.
    Theme(Settings &settings, std::function<QNetworkReply *(const QString &)> fetch, QObject *parent = nullptr);
    static Theme *create(QQmlEngine *, QJSEngine *);

    int mode() const { return m_mode; }
    void setMode(int mode);
    qreal pixelRatio() const { return m_pixelRatio; }
    void setPixelRatio(qreal ratio);
    int windowWidth() const { return m_windowWidth; }
    int windowHeight() const { return m_windowHeight; }
    int coverSize() const { return m_coverSize; }
    qreal fontScale() const { return m_fontScale; }
    bool dark() const;

    QColor window() const { return m_window; }
    QColor surface() const { return shade(0.06); }
    QColor field() const { return shade(0.12); }
    QColor bar() const { return shade(0.2); }
    QColor navigation() const;
    QColor pressed() const { return shade(0.22); }
    QColor text() const { return dark() ? QColor("#ffffff") : QColor("#101010"); }
    QColor subtext() const { return shade(0.62); }
    QColor faint() const { return shade(0.42); }
    QColor accent() const { return m_accent; }
    QColor onAccent() const { return dark() ? QColor("#101010") : QColor("#ffffff"); }
    QColor danger() const { return dark() ? QColor("#f28b82") : QColor("#b3261e"); }

    // The cover the tint is taken from; empty goes back to neutral colours.
    void setArt(const QString &thumb);
    QUrl backdrop() const { return m_backdrop; }
    // Serves image://backdrop/<n>, the current blurred cover.
    // The engine takes ownership of what this returns.
    QQuickImageProvider *imageProvider();

signals:
    void modeChanged();
    void pixelRatioChanged();
    void colorsChanged();
    void backdropChanged();

private:
    QColor shade(double towardsText) const; // the window colour moved towards the text colour
    void retarget();

    Settings &m_settings;
    std::function<QNetworkReply *(const QString &)> m_fetch;
    int m_mode = 0;
    qreal m_pixelRatio = 1;
    int m_windowWidth = 340, m_windowHeight = 580;
    int m_coverSize = 100;
    qreal m_fontScale = 1;
    QString m_thumb;
    QPointer<QNetworkReply> m_reply;
    QImage m_cover; // the small copy the colours and the backdrop are made from
    ArtPalette m_palette;
    QColor m_window, m_accent;                       // as shown now
    QColor m_fromWindow, m_fromAccent, m_toWindow, m_toAccent;
    QVariantAnimation m_animation;
    QUrl m_backdrop;
    int m_backdropSerial = 0;
    struct Shared { QMutex mutex; QImage image; int serial = 0; }; // read from the engine's image thread
    std::shared_ptr<Shared> m_shared = std::make_shared<Shared>();
};
