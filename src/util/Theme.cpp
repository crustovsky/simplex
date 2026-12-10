#include "Theme.h"

#include "Settings.h"

#include <QGuiApplication>
#include <QNetworkReply>
#include <QQmlEngine>
#include <QStyleHints>
#include <QThreadPool>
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
    // The starting size lives in the settings file so it can be changed there. The
    // defaults are written out the first time, to be found.
    const auto size = [this](const QString &key, int &value) {
        const int stored = m_settings.get(key).toInt();
        if (stored >= 240 && stored <= 4000)
            value = stored;
        else
            m_settings.set(key, QString::number(value));
    };
    size("windowWidth", m_windowWidth);
    size("windowHeight", m_windowHeight);
    if (const int cover = m_settings.get("coverSize").toInt(); cover >= 60 && cover <= 400)
        m_coverSize = cover;
    else
        m_settings.set("coverSize", QString::number(m_coverSize));
    if (const double scale = m_settings.get("fontScale").toDouble(); scale >= 0.7 && scale <= 2)
        m_fontScale = scale;
    else
        m_settings.set("fontScale", "1");
    m_settings.save();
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

void Theme::setPixelRatio(qreal ratio)
{
    if (ratio <= 0 || qFuzzyCompare(ratio, m_pixelRatio))
        return;
    m_pixelRatio = ratio;
    emit pixelRatioChanged();
}

QColor Theme::navigation() const
{
    // A step away from the text colour: darker than the window when dark, lighter when light.
    return dark() ? m_window.darker(135) : m_window.lighter(104);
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
        m_cover = {};
        retarget();
        return;
    }
    // One small copy of the cover gives both the colours and the blurred backdrop.
    QNetworkReply *reply = m_fetch("/photo/:/transcode?width=64&height=64&format=jpeg&url="
                                   + QString::fromLatin1(QUrl::toPercentEncoding(thumb)));
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, thumb] {
        reply->deleteLater();
        if (thumb != m_thumb)
            return;
        if (reply->error() != QNetworkReply::NoError) {
            // No colours from another album, and the next call may try again.
            m_thumb.clear();
            m_palette = {};
            m_cover = {};
            retarget();
            return;
        }
        m_cover = QImage::fromData(reply->readAll());
        m_palette = pickColors(m_cover);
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

    // The backdrop has the scrim baked in, so it is made again when the colours change.
    // It takes about 4 ms, a whole frame on a fast display, so it is made on another
    // thread; the old one stays up until the new one is ready.
    const int serial = ++m_backdropSerial;
    if (m_cover.isNull()) {
        m_backdrop.clear();
        emit backdropChanged();
        return;
    }
    QThreadPool::globalInstance()->start(
        [shared = m_shared, cover = m_cover, scrim = m_toWindow, strength = dark() ? 0.72 : 0.78, serial,
         self = QPointer<Theme>(this)] {
            const QImage backdrop = blurredBackdrop(cover, scrim, strength);
            {
                QMutexLocker lock(&shared->mutex);
                if (serial < shared->serial)
                    return; // a newer one got there first
                shared->image = backdrop;
                shared->serial = serial;
            }
            if (QCoreApplication *app = QCoreApplication::instance()) {
                QMetaObject::invokeMethod(app, [self, serial] {
                    if (!self || serial != self->m_backdropSerial)
                        return;
                    self->m_backdrop = QUrl(QString("image://backdrop/%1").arg(serial));
                    emit self->backdropChanged();
                });
            }
        });
}

QQuickImageProvider *Theme::imageProvider()
{
    class Provider : public QQuickImageProvider
    {
    public:
        explicit Provider(std::shared_ptr<Shared> shared)
            : QQuickImageProvider(QQuickImageProvider::Image), m_shared(std::move(shared)) {}
        QImage requestImage(const QString &, QSize *size, const QSize &) override
        {
            QImage image;
            {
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
