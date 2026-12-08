#include "MangaPostProcessor.h"

#include <QtMath>
#include <algorithm>
#include <vector>

namespace Imagine {

QImage MangaPostProcessor::toMangaScreentone(const QImage& source, const MangaOptions& opts) {
    if (source.isNull()) return {};
    const QImage rgb = source.convertToFormat(QImage::Format_RGB32);
    const int w = rgb.width();
    const int h = rgb.height();

    std::vector<double> lum(static_cast<size_t>(w) * h, 0.0);
    for (int y = 0; y < h; ++y) {
        const QRgb* row = reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            const QRgb px = row[x];
            const double yNorm = (0.299 * qRed(px) + 0.587 * qGreen(px) + 0.114 * qBlue(px)) / 255.0;
            // S-curve contrast around mid-gray
            const double c = qBound(0.0, (yNorm - 0.5) * opts.contrast + 0.5, 1.0);
            lum[static_cast<size_t>(y) * w + x] = c;
        }
    }

    QImage out(w, h, QImage::Format_RGB32);
    const double pitch = qMax(3, opts.dotPitchPx);
    // 45-degree rotated grid cosine/sine
    constexpr double kCos45 = 0.7071067811865476;
    constexpr double kSin45 = 0.7071067811865476;

    for (int y = 0; y < h; ++y) {
        QRgb* dst = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < w; ++x) {
            double v = lum[static_cast<size_t>(y) * w + x];

            if (opts.sharpenInkEdges && x > 0 && x + 1 < w && y > 0 && y + 1 < h) {
                const double gx = lum[static_cast<size_t>(y) * w + (x + 1)]
                                  - lum[static_cast<size_t>(y) * w + (x - 1)];
                const double gy = lum[static_cast<size_t>(y + 1) * w + x]
                                  - lum[static_cast<size_t>(y - 1) * w + x];
                const double edge = std::sqrt(gx * gx + gy * gy);
                if (edge > 0.16) {
                    v = qMax(0.0, v - edge * 0.85);
                }
            }

            int gray = 255;
            if (v < 0.19) {
                // Deep black G-pen ink
                gray = 10;
            } else if (v > 0.86) {
                // Clean manga white paper
                gray = 252;
            } else if (opts.screentoneStrength > 0.05) {
                // Classic 45-degree halftone screentone dot matrix
                const double rx = (x * kCos45 - y * kSin45) / pitch;
                const double ry = (x * kSin45 + y * kCos45) / pitch;
                const double fx = rx - std::floor(rx) - 0.5;
                const double fy = ry - std::floor(ry) - 0.5;
                const double dist = std::sqrt(fx * fx + fy * fy) * 1.41421356;

                const double darkness = (0.86 - v) / (0.86 - 0.19);
                const double dotRadius = std::sqrt(qBound(0.0, darkness, 1.0)) * opts.screentoneStrength * 1.05;
                gray = (dist <= dotRadius) ? 20 : 248;
            } else {
                gray = v < 0.5 ? 16 : 250;
            }
            dst[x] = qRgb(gray, gray, gray);
        }
    }
    return out;
}

QImage MangaPostProcessor::toComicInkEnhance(const QImage& source, double inkPunch) {
    if (source.isNull()) return {};
    QImage out = source.convertToFormat(QImage::Format_RGB32);
    const double factor = 1.0 + qBound(0.0, inkPunch, 0.8);
    const int w = out.width();
    const int h = out.height();

    for (int y = 0; y < h; ++y) {
        QRgb* row = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const QRgb px = row[x];
            auto adjust = [factor](int c) -> int {
                const double norm = c / 255.0;
                const double boosted = qBound(0.0, (norm - 0.5) * factor + 0.5, 1.0);
                return qRound(boosted * 255.0);
            };
            row[x] = qRgb(adjust(qRed(px)), adjust(qGreen(px)), adjust(qBlue(px)));
        }
    }
    return out;
}

} // namespace Imagine
