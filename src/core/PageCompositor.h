#pragma once

#include "Types.h"
#include <QIcon>
#include <QImage>
#include <QPainter>
#include <QRectF>

namespace Imagine {

/**
 * Computes Western Comic (LTR) and Japanese Manga (RTL / 4-Koma / Shonen / Webtoon)
 * panel layouts, draws speech bubbles and SFX, and exports full pages to PNG/JPG/PDF.
 */
class PageCompositor {
public:
    static int defaultPanelCount(PageLayoutType layout);
    static QString layoutDisplayName(PageLayoutType layout);
    static QIcon createLayoutThumbnail(PageLayoutType layout);

    static QList<QRectF> computePanelRects(const PageDocument& page);

    static void renderPage(QPainter& painter,
                           const PageDocument& page,
                           const QSizeF& targetSize,
                           int selectedPanelIndex = -1,
                           const QString& selectedBubbleId = QString(),
                           bool drawEditingGuides = false);

    static QImage renderPageToImage(const PageDocument& page);
    static bool exportPageToImage(const PageDocument& page, const QString& filePath);
    static bool exportPagesToPdf(const QList<PageDocument>& pages, const QString& pdfPath);

private:
    static void drawSpeechBubble(QPainter& painter,
                                 const SpeechBubble& bubble,
                                 const QRectF& panelRect,
                                 bool selected);
};

} // namespace Imagine
