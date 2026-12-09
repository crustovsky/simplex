#pragma once

#include <QColor>
#include <QImage>

// Two colours out of a cover, read from a tiny (16x16) copy of it.
struct ArtPalette {
    QColor dominant; // the cover's overall colour
    QColor accent;   // its most vivid colour; invalid when the cover has none (greyscale)
};

ArtPalette pickColors(const QImage &image);

// The colours as the interface uses them, fitted to a dark or light theme so that
// text and controls stay readable whatever the cover looks like.
QColor themeBackground(const QColor &dominant, bool dark);
QColor themeAccent(const QColor &accent, bool dark);

// The backdrop: the cover blurred until only its colours are left, with the scrim (the
// theme's colour at the given strength, 0 to 1) already laid over it. Made once per
// cover on the CPU, 512x512, and stretched over the window by the GPU. Blur and scrim
// are computed in floats and dithered when rounded to 8 bits, so it shows no bands.
QImage blurredBackdrop(const QImage &smallCover, const QColor &scrim, double strength);
