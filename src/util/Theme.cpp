#include "Theme.h"

#include "Settings.h"

#include <QGuiApplication>
#include <QNetworkReply>
#include <QQmlEngine>
#include <QStyleHints>
#include <QUrl>

static Theme *s_instance = nullptr;

static QColor mix(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
}

Theme::Theme(Settings &settings, std::function<QNetworkReply *(const QString &)> fetch, QObject *parent)
    : QObject(parent), m_settings(settings), m_fetch(std::move(fetch))
{
    s_instance = this;
    m_mode = qBound(0, m_settings.get("theme").toInt(), 2);
    m_window = m_toWindow = themeBackground({}, dark());
    m_accent = m_toAccent = themeAccent({}, dark());
    m_animation.setDuration(300);
    m_animation.setStartValue(0.0);
    m_animation.setEndValue(1.0);
    connect(&m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &t) {
        m_window = mix(m_fromWindow, m_toWindow, t.toDouble());
        m_accent = mix(m_fromAccent, m_toAccent, t.toDouble());
        emit colorsChanged();
    });
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Theme::retarget);
}

Theme *Theme::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

bool Theme::dark() const
{
    if (m_mode == 0) // follow the desktop; dark when it does not say
        return QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
    return m_mode == 1;
}

void Theme::setMode(int mode)
{
    if (mode == m_mode || mode < 0 || mode > 2)
        return;
    m_mode = mode;
    m_settings.set("theme", QString::number(mode));
    m_settings.save();
    emit modeChanged();
    retarget();
}

QColor Theme::scrim() const
{
    QColor c = m_window;
    c.setAlphaF(dark() ? 0.72 : 0.78);
    return c;
}

QColor Theme::shade(double towardsText) const
{
    return mix(m_window, text(), towardsText);
}

void Theme::setArt(const QString &thumb)
{
    if (thumb == m_thumb)
        return;
    m_thumb = thumb;
    if (m_reply)
        m_reply->abort();
    if (thumb.isEmpty()) {
        m_palette = {};
        m_backdrop.clear();
        emit backdropChanged();
        retarget();
        return;
    }
    // One small copy of the cover gives both the colours and the blurred backdrop.
    QNetworkReply *reply = m_fetch("/photo/:/transcode?width=64&height=64&format=jpeg&url="
                                   + QString::fromLatin1(QUrl::toPercentEncoding(thumb)));
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, thumb] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError || thumb != m_thumb)
            return;
        const QImage cover = QImage::fromData(reply->readAll());
        m_palette = pickColors(cover);
        {
            QMutexLocker lock(&m_shared->mutex);
            m_shared->image = blurredBackdrop(cover);
        }
        m_backdrop = QUrl(QString("image://backdrop/%1").arg(++m_backdropSerial));
        emit backdropChanged();
        retarget();
    });
}

void Theme::retarget()
{
    m_fromWindow = m_window;
    m_fromAccent = m_accent;
    m_toWindow = themeBackground(m_palette.dominant, dark());
    m_toAccent = themeAccent(m_palette.accent, dark());
    m_animation.stop();
    m_animation.start();
}

QQuickImageProvider *Theme::imageProvider()
{
    class Provider : public QQuickImageProvider
    {
    public:
        explicit Provider(std::shared_ptr<Shared> shared)
            : QQuickImageProvider(QQuickImageProvider::Image), m_shared(std::move(shared)) {}
        QImage requestImage(const QString &id, QSize *size, const QSize &) override
        {
            QImage image;
            if (id == "noise") {
                image = noiseTile();
            } else {
                QMutexLocker lock(&m_shared->mutex);
                image = m_shared->image;
            }
            if (size)
                *size = image.size();
            return image;
        }

    private:
        std::shared_ptr<Shared> m_shared;
    };
    return new Provider(m_shared);
}
