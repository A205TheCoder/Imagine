#include "PageCompositor.h"

#include <QFontMetricsF>
#include <QPainterPath>
#include <QPdfWriter>
#include <QtMath>

namespace Imagine {

int PageCompositor::defaultPanelCount(PageLayoutType layout) {
    switch (layout) {
    case PageLayoutType::SingleSplash: return 1;
    case PageLayoutType::Strip2x1: return 2;
    case PageLayoutType::Dynamic3Panel: return 3;
    case PageLayoutType::ComicGrid1: return 4;
    case PageLayoutType::Grid2x2: return 4;
    case PageLayoutType::Manga4Koma: return 4;
    case PageLayoutType::WebtoonVertical: return 4;
    case PageLayoutType::MangaShonenSpread: return 5;
    case PageLayoutType::Classic2x3: return 6;
    case PageLayoutType::Grid3x3: return 9;
    }
    return 4;
}

QString PageCompositor::layoutDisplayName(PageLayoutType layout) {
    switch (layout) {
    case PageLayoutType::ComicGrid1: return QStringLiteral("GRID 1 (Asymmetric 4)");
    case PageLayoutType::Grid2x2: return QStringLiteral("GRID 2 (2x2 Classic)");
    case PageLayoutType::Dynamic3Panel: return QStringLiteral("GRID 3 (1 Wide + 2)");
    case PageLayoutType::Classic2x3: return QStringLiteral("GRID 4 (2x3 Story 6)");
    case PageLayoutType::Strip2x1: return QStringLiteral("2-PANEL STRIP");
    case PageLayoutType::SingleSplash: return QStringLiteral("SPLASH (1 Full Page)");
    case PageLayoutType::Grid3x3: return QStringLiteral("GRID 9 (3x3)");
    case PageLayoutType::Manga4Koma: return QStringLiteral("MANGA 4-KOMA");
    case PageLayoutType::MangaShonenSpread: return QStringLiteral("SHONEN SPREAD (5)");
    case PageLayoutType::WebtoonVertical: return QStringLiteral("WEBTOON VERTICAL");
    }
    return QStringLiteral("GRID 1");
}

QIcon PageCompositor::createLayoutThumbnail(PageLayoutType layout) {
    PageDocument sample;
    sample.layout = layout;
    sample.pageWidthPx = 140;
    sample.pageHeightPx = 190;
    sample.gutterPx = 8;
    sample.borderPx = 2;
    const int n = defaultPanelCount(layout);
    for (int i = 0; i < n; ++i) sample.panels.append(PanelItem::createNew(i));

    QPixmap pm(26, 34);
    pm.fill(Qt::white);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.scale(26.0 / sample.pageWidthPx, 34.0 / sample.pageHeightPx);
    const auto rects = computePanelRects(sample);
    p.setPen(QPen(QColor(30, 41, 59), 6));
    p.setBrush(QColor(226, 232, 240));
    for (const QRectF& r : rects) {
        p.drawRect(r);
    }
    p.end();
    return QIcon(pm);
}

QList<QRectF> PageCompositor::computePanelRects(const PageDocument& page) {
    const double w = page.pageWidthPx;
    const double h = page.pageHeightPx;
    const double g = page.gutterPx;
    const double margin = g * 1.4;
    const double innerW = qMax(100.0, w - margin * 2.0);
    const double innerH = qMax(100.0, h - margin * 2.0);

    // Asymmetric 2-column 4-panel GRID 1 (left: short top + tall bottom, right: tall top + short bottom)
    if (page.layout == PageLayoutType::ComicGrid1) {
        const double col1W = (innerW - g) * 0.47;
        const double col2W = (innerW - g) * 0.53;
        const double leftX = page.rightToLeft ? (margin + col2W + g) : margin;
        const double rightX = page.rightToLeft ? margin : (margin + col1W + g);

        const double shortH = (innerH - g) * 0.36;
        const double tallH = (innerH - g) * 0.64;

        QList<QRectF> rects;
        if (page.rightToLeft) {
            // RTL: top-right, top-left, bottom-right, bottom-left
            rects << QRectF(leftX, margin, col1W, shortH)
                  << QRectF(rightX, margin, col2W, tallH)
                  << QRectF(leftX, margin + shortH + g, col1W, tallH)
                  << QRectF(rightX, margin + tallH + g, col2W, shortH);
        } else {
            rects << QRectF(leftX, margin, col1W, shortH)
                  << QRectF(rightX, margin, col2W, tallH)
                  << QRectF(leftX, margin + shortH + g, col1W, tallH)
                  << QRectF(rightX, margin + tallH + g, col2W, shortH);
        }
        return rects;
    }

    // Normalized rows: each row is {yFrac, hFrac, colFracs...}
    struct RowSpec {
        double yFrac;
        double hFrac;
        QList<double> colWeights;
    };

    QList<RowSpec> rows;
    switch (page.layout) {
    case PageLayoutType::ComicGrid1:
        break;
    case PageLayoutType::SingleSplash:
        rows = {{0.0, 1.0, {1.0}}};
        break;
    case PageLayoutType::Strip2x1:
        rows = {{0.0, 0.49, {1.0}}, {0.51, 0.49, {1.0}}};
        break;
    case PageLayoutType::Dynamic3Panel:
        rows = {{0.0, 0.48, {1.0}}, {0.50, 0.50, {0.5, 0.5}}};
        break;
    case PageLayoutType::Grid2x2:
        rows = {{0.0, 0.49, {0.5, 0.5}}, {0.51, 0.49, {0.5, 0.5}}};
        break;
    case PageLayoutType::Classic2x3:
        rows = {
            {0.00, 0.32, {0.5, 0.5}},
            {0.34, 0.32, {0.5, 0.5}},
            {0.68, 0.32, {0.5, 0.5}}
        };
        break;
    case PageLayoutType::Grid3x3:
        rows = {
            {0.00, 0.32, {1.0, 1.0, 1.0}},
            {0.34, 0.32, {1.0, 1.0, 1.0}},
            {0.68, 0.32, {1.0, 1.0, 1.0}}
        };
        break;
    case PageLayoutType::Manga4Koma:
        rows = {
            {0.00, 0.235, {1.0}},
            {0.255, 0.235, {1.0}},
            {0.51, 0.235, {1.0}},
            {0.765, 0.235, {1.0}}
        };
        break;
    case PageLayoutType::MangaShonenSpread:
        rows = {
            {0.00, 0.31, {0.38, 0.62}},
            {0.33, 0.34, {1.0}},
            {0.69, 0.31, {0.58, 0.42}}
        };
        break;
    case PageLayoutType::WebtoonVertical:
        rows = {
            {0.00, 0.235, {1.0}},
            {0.255, 0.235, {1.0}},
            {0.51, 0.235, {1.0}},
            {0.765, 0.235, {1.0}}
        };
        break;
    }

    QList<QRectF> rects;
    for (const RowSpec& row : rows) {
        const double rowY = margin + row.yFrac * innerH;
        const double rowH = row.hFrac * innerH;
        const int cols = row.colWeights.size();
        const double totalGuttersX = g * (cols - 1);
        const double availW = qMax(40.0, innerW - totalGuttersX);
        double weightSum = 0.0;
        for (double wt : row.colWeights) weightSum += wt;

        QList<QRectF> rowRects;
        double curX = margin;
        for (int c = 0; c < cols; ++c) {
            const double cw = availW * (row.colWeights[c] / weightSum);
            rowRects.append(QRectF(curX, rowY, cw, rowH));
            curX += cw + g;
        }

        if (page.rightToLeft) {
            // Manga RTL reads top-right -> top-left per row
            for (int c = rowRects.size() - 1; c >= 0; --c) {
                rects.append(rowRects[c]);
            }
        } else {
            rects.append(rowRects);
        }
    }

    // If user added extra panels beyond the preset count, arrange overflow in clean 2-col rows
    const int extra = page.panels.size() - rects.size();
    if (extra > 0) {
        const double extraRowH = innerH * 0.28;
        double curY = h - margin + g;
        for (int i = 0; i < extra; ++i) {
            const int col = i % 2;
            const double cw = (innerW - g) * 0.5;
            const double x = page.rightToLeft
                                 ? (col == 0 ? margin + cw + g : margin)
                                 : (col == 0 ? margin : margin + cw + g);
            rects.append(QRectF(x, curY, cw, extraRowH));
            if (col == 1) curY += extraRowH + g;
        }
    }
    return rects;
}

void PageCompositor::renderPage(QPainter& painter,
                                const PageDocument& page,
                                const QSizeF& targetSize,
                                int selectedPanelIndex,
                                const QString& selectedBubbleId,
                                bool drawEditingGuides) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const double sx = targetSize.width() / qMax(1, page.pageWidthPx);
    const double sy = targetSize.height() / qMax(1, page.pageHeightPx);
    painter.scale(sx, sy);

    // Paper background
    painter.fillRect(QRectF(0, 0, page.pageWidthPx, page.pageHeightPx), page.pageBackground);

    const QList<QRectF> rects = computePanelRects(page);
    const int count = qMin(page.panels.size(), rects.size());

    for (int i = 0; i < count; ++i) {
        const PanelItem& panel = page.panels[i];
        const QRectF r = rects[i];

        painter.save();
        painter.setClipRect(r);

        if (!panel.imagePath.isEmpty()) {
            QImage img(panel.imagePath);
            if (!img.isNull()) {
                const QSizeF scaledSize = QSizeF(img.size()).scaled(r.size(), Qt::KeepAspectRatioByExpanding);
                const QRectF drawRect(r.center().x() - scaledSize.width() * 0.5,
                                      r.center().y() - scaledSize.height() * 0.5,
                                      scaledSize.width(),
                                      scaledSize.height());
                painter.drawImage(drawRect, img);
            } else {
                painter.fillRect(r, QColor(238, 240, 244));
            }
        } else {
            painter.fillRect(r, QColor(242, 244, 248));
            if (drawEditingGuides) {
                painter.setPen(QColor(135, 145, 160));
                QFont f = painter.font();
                f.setPointSize(24);
                f.setBold(true);
                painter.setFont(f);
                const QString placeholder = panel.scenePrompt.trimmed().isEmpty()
                                                ? QStringLiteral("Panel %1\n(Empty — Enter prompt & Generate)").arg(i + 1)
                                                : QStringLiteral("Panel %1\n%2").arg(i + 1).arg(panel.scenePrompt.left(90));
                painter.drawText(r.adjusted(24, 24, -24, -24),
                                 Qt::AlignCenter | Qt::TextWordWrap,
                                 placeholder);
            }
        }

        // Draw speech bubbles and SFX inside the panel
        for (const SpeechBubble& bubble : panel.bubbles) {
            drawSpeechBubble(painter, bubble, r, drawEditingGuides && (bubble.id == selectedBubbleId));
        }
        painter.restore();

        // Inked panel border
        const bool isSelected = drawEditingGuides && (i == selectedPanelIndex);
        QPen borderPen(isSelected ? QColor(59, 130, 246) : QColor(18, 18, 22),
                       isSelected ? qMax(6, page.borderPx + 2) : page.borderPx);
        borderPen.setJoinStyle(Qt::MiterJoin);
        painter.setPen(borderPen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(r);

        // Panel reading-order badge during editing
        if (drawEditingGuides) {
            const QRectF badge(r.left() + 10, r.top() + 10, 48, 34);
            painter.setPen(Qt::NoPen);
            painter.setBrush(isSelected ? QColor(59, 130, 246, 230) : QColor(20, 22, 28, 200));
            painter.drawRoundedRect(badge, 6, 6);
            painter.setPen(Qt::white);
            QFont bf = painter.font();
            bf.setPointSize(16);
            bf.setBold(true);
            painter.setFont(bf);
            painter.drawText(badge, Qt::AlignCenter, QString::number(i + 1));
        }
    }

    painter.restore();
}

void PageCompositor::drawSpeechBubble(QPainter& painter,
                                      const SpeechBubble& bubble,
                                      const QRectF& panelRect,
                                      bool selected) {
    const QRectF bRect(
        panelRect.left() + bubble.normalizedRect.x() * panelRect.width(),
        panelRect.top() + bubble.normalizedRect.y() * panelRect.height(),
        qMax(60.0, bubble.normalizedRect.width() * panelRect.width()),
        qMax(40.0, bubble.normalizedRect.height() * panelRect.height()));

    const QPointF tailPt(
        panelRect.left() + bubble.tailTarget.x() * panelRect.width(),
        panelRect.top() + bubble.tailTarget.y() * panelRect.height());

    painter.save();
    QFont font = painter.font();
    font.setFamily(bubble.style == BubbleStyle::MangaSfx ? QStringLiteral("Impact") : QStringLiteral("Comic Sans MS"));
    font.setPointSize(qMax(12, qRound(bubble.fontSizePt * (panelRect.width() / 560.0))));
    font.setBold(bubble.style == BubbleStyle::ShoutBurst || bubble.style == BubbleStyle::MangaSfx);
    painter.setFont(font);

    if (bubble.style == BubbleStyle::MangaSfx) {
        // Bold SFX lettering with crisp white outline + black fill
        QPainterPath textPath;
        QFontMetricsF fm(font);
        const QPointF baseline(bRect.left() + 8, bRect.center().y() + fm.ascent() * 0.35);
        textPath.addText(baseline, font, bubble.text);
        painter.setPen(QPen(Qt::white, 6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(textPath);
        painter.fillPath(textPath, bubble.textColor);
        if (selected) {
            painter.setPen(QPen(QColor(59, 130, 246), 3, Qt::DashLine));
            painter.drawRect(bRect);
        }
        painter.restore();
        return;
    }

    QPainterPath shape;
    if (bubble.style == BubbleStyle::NarratorBox) {
        shape.addRect(bRect);
    } else if (bubble.style == BubbleStyle::ShoutBurst) {
        const int spikes = 16;
        const QPointF c = bRect.center();
        const double rx = bRect.width() * 0.5;
        const double ry = bRect.height() * 0.5;
        QPolygonF poly;
        for (int s = 0; s < spikes * 2; ++s) {
            const double ang = (s * M_PI) / spikes;
            const double mult = (s % 2 == 0) ? 1.06 : 0.80;
            poly << QPointF(c.x() + std::cos(ang) * rx * mult,
                            c.y() + std::sin(ang) * ry * mult);
        }
        shape.addPolygon(poly);
        shape.closeSubpath();
    } else if (bubble.style == BubbleStyle::ThoughtCloud) {
        const int bumps = 12;
        const QPointF c = bRect.center();
        const double rx = bRect.width() * 0.42;
        const double ry = bRect.height() * 0.40;
        shape.addEllipse(bRect.adjusted(rx * 0.16, ry * 0.16, -rx * 0.16, -ry * 0.16));
        for (int b = 0; b < bumps; ++b) {
            const double ang = (2.0 * M_PI * b) / bumps;
            const QPointF pc(c.x() + std::cos(ang) * rx, c.y() + std::sin(ang) * ry);
            QPainterPath puff;
            puff.addEllipse(pc, rx * 0.26, ry * 0.28);
            shape = shape.united(puff);
        }
    } else {
        shape.addEllipse(bRect);
    }

    if (bubble.hasTail && bubble.style != BubbleStyle::NarratorBox && bubble.style != BubbleStyle::ThoughtCloud) {
        const QPointF c = bRect.center();
        const QPointF dir = tailPt - c;
        const QPointF perp(-dir.y(), dir.x());
        const double len = std::hypot(perp.x(), perp.y());
        const QPointF n = (len > 1.0) ? QPointF(perp.x() / len, perp.y() / len) : QPointF(1.0, 0.0);
        QPainterPath tail;
        tail.moveTo(c + n * 16.0);
        tail.lineTo(tailPt);
        tail.lineTo(c - n * 16.0);
        tail.closeSubpath();
        shape = shape.united(tail);
    }

    painter.setPen(QPen(selected ? QColor(59, 130, 246) : QColor(20, 20, 24), selected ? 4 : 3));
    painter.setBrush(bubble.fillColor);
    painter.drawPath(shape);

    if (bubble.hasTail && bubble.style == BubbleStyle::ThoughtCloud) {
        const QPointF c = bRect.center();
        for (int d = 1; d <= 2; ++d) {
            const double t = 0.45 + 0.22 * d;
            const QPointF pt = c * (1.0 - t) + tailPt * t;
            const double rad = 11.0 - d * 3.0;
            painter.drawEllipse(pt, rad, rad);
        }
    }

    painter.setPen(bubble.textColor);
    painter.drawText(bRect.adjusted(18, 12, -18, -12),
                     Qt::AlignCenter | Qt::TextWordWrap,
                     bubble.text);
    painter.restore();
}

QImage PageCompositor::renderPageToImage(const PageDocument& page) {
    QImage img(page.pageWidthPx, page.pageHeightPx, QImage::Format_RGB32);
    img.fill(page.pageBackground);
    QPainter p(&img);
    renderPage(p, page, QSizeF(page.pageWidthPx, page.pageHeightPx), -1, QString(), false);
    p.end();
    return img;
}

bool PageCompositor::exportPageToImage(const PageDocument& page, const QString& filePath) {
    const QImage img = renderPageToImage(page);
    return img.save(filePath);
}

bool PageCompositor::exportPagesToPdf(const QList<PageDocument>& pages, const QString& pdfPath) {
    if (pages.isEmpty()) return false;
    QPdfWriter pdf(pdfPath);
    pdf.setResolution(150);
    pdf.setPageSize(QPageSize(QPageSize::A4));

    QPainter painter(&pdf);
    if (!painter.isActive()) return false;

    for (int i = 0; i < pages.size(); ++i) {
        if (i > 0) pdf.newPage();
        const QRectF pageRect = pdf.pageLayout().paintRectPixels(pdf.resolution());
        const PageDocument& doc = pages[i];
        const QSizeF target = QSizeF(doc.pageWidthPx, doc.pageHeightPx).scaled(pageRect.size(), Qt::KeepAspectRatio);
        painter.save();
        painter.translate((pageRect.width() - target.width()) * 0.5,
                          (pageRect.height() - target.height()) * 0.5);
        renderPage(painter, doc, target, -1, QString(), false);
        painter.restore();
    }
    painter.end();
    return true;
}

} // namespace Imagine
