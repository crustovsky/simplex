#include "ArtColors.h"

#include <QList>
#include <QTransform>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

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

// One pass of a box blur along one axis, edges repeated, on float pixels (three
// channels each). Three passes are close to a Gaussian.
static void boxBlur(std::vector<float> &px, int size, int radius, bool vertical)
{
    const int step = (vertical ? size : 1) * 3, lineStep = (vertical ? 1 : size) * 3;
    std::vector<float> line(size);
    const float n = 2 * radius + 1;
    for (int l = 0; l < size; ++l) {
        for (int c = 0; c < 3; ++c) {
            float *p = px.data() + l * lineStep + c;
            double sum = 0;
            for (int i = -radius; i <= radius; ++i)
                sum += p[qBound(0, i, size - 1) * step];
            for (int i = 0; i < size; ++i) {
                line[i] = float(sum / n);
                sum += p[qBound(0, i + radius + 1, size - 1) * step] - p[qBound(0, i - radius, size - 1) * step];
            }
            for (int i = 0; i < size; ++i)
                p[i * step] = line[i];
        }
    }
}

QImage blurredBackdrop(const QImage &smallCover, const QColor &scrim, double strength)
{
    if (smallCover.isNull())
        return {};
    // Everything up to the last step is done in floats. Rounding to 8 bits early (the
    // blur, then the scrim blended over it on the GPU) is what made visible bands.
    const int small = 128, big = 512;
    const QImage source = smallCover.scaled(small, small, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                              .convertToFormat(QImage::Format_RGB32);
    std::vector<float> px(small * small * 3);
    for (int y = 0; y < small; ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(source.constScanLine(y));
        for (int x = 0; x < small; ++x) {
            float *p = &px[(y * small + x) * 3];
            p[0] = qRed(row[x]), p[1] = qGreen(row[x]), p[2] = qBlue(row[x]);
        }
    }
    for (int pass = 0; pass < 3; ++pass) {
        boxBlur(px, small, 12, false);
        boxBlur(px, small, 12, true);
    }

    // Enlarge, lay the scrim over it, and only then round, with a little noise added
    // first (dithering) so that neighbouring levels mix instead of forming a step.
    const float tint[3] = {float(scrim.red()), float(scrim.green()), float(scrim.blue())};
    const float keep = float(1.0 - strength);
    QImage out(big, big, QImage::Format_RGB32);
    quint32 state = 0x9E3779B9; // fixed seed: the same grain every time
    const auto noise = [&state] { // -1..1, most often near 0
        state ^= state << 13, state ^= state >> 17, state ^= state << 5;
        const float a = (state & 0xffff) / 65535.0f, b = (state >> 16) / 65535.0f;
        return a - b;
    };
    for (int y = 0; y < big; ++y) {
        const float fy = qBound(0.0f, (y + 0.5f) * small / big - 0.5f, small - 1.0f);
        const int y0 = int(fy), y1 = qMin(y0 + 1, small - 1);
        const float wy = fy - y0;
        QRgb *row = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < big; ++x) {
            const float fx = qBound(0.0f, (x + 0.5f) * small / big - 0.5f, small - 1.0f);
            const int x0 = int(fx), x1 = qMin(x0 + 1, small - 1);
            const float wx = fx - x0;
            int rgb[3];
            for (int c = 0; c < 3; ++c) {
                const float top = px[(y0 * small + x0) * 3 + c] * (1 - wx) + px[(y0 * small + x1) * 3 + c] * wx;
                const float bottom = px[(y1 * small + x0) * 3 + c] * (1 - wx) + px[(y1 * small + x1) * 3 + c] * wx;
                const float v = (top * (1 - wy) + bottom * wy) * keep + tint[c] * float(strength);
                rgb[c] = qBound(0, int(std::lround(v + noise())), 255);
            }
            row[x] = qRgb(rgb[0], rgb[1], rgb[2]);
        }
    }
    return out;
}
