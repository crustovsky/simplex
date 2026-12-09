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

// The backdrop: the cover blurred until only its colours are left. Made once per cover
// on the CPU from a small copy (128x128 out), then stretched over the window by the GPU.
QImage blurredBackdrop(const QImage &smallCover);

// Fine grain to lay over the backdrop, tiled. Soft gradients under a dark scrim show
// bands in 8-bit colour; a little noise hides them.
QImage noiseTile();
