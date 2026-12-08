#pragma once

#include <QImage>

namespace Imagine {

/**
 * CPU-side post-processing filters for authentic Japanese Manga B&W screentone
 * inking and crisp Western comic ink enhancement.
 */
class MangaPostProcessor {
public:
    struct MangaOptions {
        double contrast = 1.32;
        double screentoneStrength = 0.55; // 0 = pure high-contrast ink, 1 = rich halftone dots
        int dotPitchPx = 5;
        bool sharpenInkEdges = true;
    };

    static QImage toMangaScreentone(const QImage& source, const MangaOptions& opts);
    static QImage toComicInkEnhance(const QImage& source, double inkPunch = 0.22);
};

} // namespace Imagine
