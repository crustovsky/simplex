#include "ArtColors.h"

#include <array>
#include <cmath>

ArtPalette pickColors(const QImage &source)
{
    ArtPalette palette;
    if (source.isNull())
        return palette;
    const QImage image = source.scaled(16, 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_RGB32);

    // Dominant: the plain average. Accent: the hue that carries the most vivid pixels.
    struct Bin { double weight = 0, r = 0, g = 0, b = 0; };
    std::array<Bin, 12> hues;
    double r = 0, g = 0, b = 0, vivid = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor c = image.pixelColor(x, y);
            r += c.redF();
            g += c.greenF();
            b += c.blueF();
            float h, s, l;
            c.getHslF(&h, &s, &l);
            // Vivid means saturated and neither nearly black nor nearly white.
            const double weight = s * (1.0 - std::abs(l - 0.5) * 2.0);
            if (h < 0 || weight < 0.05)
                continue;
            Bin &bin = hues[int(h * 12) % 12];
            bin.weight += weight;
            bin.r += c.redF() * weight;
            bin.g += c.greenF() * weight;
            bin.b += c.blueF() * weight;
            vivid += weight;
        }
    }
    const double n = image.width() * image.height();
    palette.dominant = QColor::fromRgbF(r / n, g / n, b / n);

    const Bin *best = &hues[0];
    for (const Bin &bin : hues) {
        if (bin.weight > best->weight)
            best = &bin;
    }
    // A few stray coloured pixels on a grey cover are not an accent.
    if (vivid / n > 0.02 && best->weight > 0)
        palette.accent = QColor::fromRgbF(best->r / best->weight, best->g / best->weight, best->b / best->weight);
    return palette;
}

QColor themeBackground(const QColor &dominant, bool dark)
{
    if (!dominant.isValid())
        return dark ? QColor("#141414") : QColor("#f2f2f2");
    float h, s, l;
    dominant.getHslF(&h, &s, &l);
    return QColor::fromHslF(qMax(h, 0.0f), qMin(s, 0.45f), dark ? 0.11f : 0.92f);
}

QColor themeAccent(const QColor &accent, bool dark)
{
    if (!accent.isValid())
        return dark ? QColor("#d8d8d8") : QColor("#303030");
    float h, s, l;
    accent.getHslF(&h, &s, &l);
    return QColor::fromHslF(qMax(h, 0.0f), qBound(0.45f, s, 0.9f),
                            dark ? qBound(0.62f, l, 0.78f) : qBound(0.30f, l, 0.42f));
}
