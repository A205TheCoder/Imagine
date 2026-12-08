#include "PageCanvasWidget.h"

#include <QMouseEvent>
#include <QPainter>

namespace Imagine {

PageCanvasWidget::PageCanvasWidget(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    m_page = PageDocument::createNew(GenerationMode::Comic, 1);
    updateMinimumCanvasSize();
}

void PageCanvasWidget::setPageDocument(const PageDocument& page) {
    m_page = page;
    if (m_selectedPanelIndex >= m_page.panels.size()) {
        m_selectedPanelIndex = qMax(0, m_page.panels.size() - 1);
    }
    updateMinimumCanvasSize();
    update();
}

void PageCanvasWidget::setSelectedPanelIndex(int idx) {
    m_selectedPanelIndex = idx;
    update();
}

void PageCanvasWidget::setSelectedBubbleId(const QString& bubbleId) {
    m_selectedBubbleId = bubbleId;
    update();
}

void PageCanvasWidget::setZoomFactor(double zoom) {
    m_zoom = qBound(0.25, zoom, 2.5);
    updateMinimumCanvasSize();
    update();
}

void PageCanvasWidget::updateMinimumCanvasSize() {
    const double baseScale = 0.42 * m_zoom;
    setMinimumSize(qRound(m_page.pageWidthPx * baseScale) + 32,
                   qRound(m_page.pageHeightPx * baseScale) + 32);
}

QRectF PageCanvasWidget::pageDisplayRect() const {
    const QSizeF pageSz(m_page.pageWidthPx, m_page.pageHeightPx);
    const QSizeF avail(qMax(120, width() - 28), qMax(120, height() - 28));
    const QSizeF scaled = pageSz.scaled(avail, Qt::KeepAspectRatio);
    return QRectF((width() - scaled.width()) * 0.5,
                  (height() - scaled.height()) * 0.5,
                  scaled.width(),
                  scaled.height());
}

QPointF PageCanvasWidget::widgetToPage(const QPointF& pt) const {
    const QRectF disp = pageDisplayRect();
    const double px = ((pt.x() - disp.left()) / qMax(1.0, disp.width())) * m_page.pageWidthPx;
    const double py = ((pt.y() - disp.top()) / qMax(1.0, disp.height())) * m_page.pageHeightPx;
    return QPointF(px, py);
}

void PageCanvasWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), QColor(248, 250, 252));

    const QRectF disp = pageDisplayRect();
    // Subtle paper drop shadow
    painter.fillRect(disp.translated(4, 5), QColor(15, 23, 42, 24));
    painter.setPen(QPen(QColor(203, 213, 225), 1));
    painter.drawRect(disp);

    painter.save();
    painter.translate(disp.topLeft());
    PageCompositor::renderPage(painter,
                               m_page,
                               disp.size(),
                               m_selectedPanelIndex,
                               m_selectedBubbleId,
                               true);
    painter.restore();
}

void PageCanvasWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;
    const QPointF pagePt = widgetToPage(event->position());
    const QList<QRectF> rects = PageCompositor::computePanelRects(m_page);
    const int count = qMin(rects.size(), m_page.panels.size());

    for (int i = 0; i < count; ++i) {
        if (!rects[i].contains(pagePt)) continue;

        m_selectedPanelIndex = i;
        emit panelSelected(i);

        // Check speech bubbles top-down (last drawn = top-most)
        const QRectF& pr = rects[i];
        const auto& bubbles = m_page.panels[i].bubbles;
        for (int b = bubbles.size() - 1; b >= 0; --b) {
            const SpeechBubble& bub = bubbles[b];
            const QRectF bRect(
                pr.left() + bub.normalizedRect.x() * pr.width(),
                pr.top() + bub.normalizedRect.y() * pr.height(),
                bub.normalizedRect.width() * pr.width(),
                bub.normalizedRect.height() * pr.height());
            if (bRect.contains(pagePt)) {
                m_selectedBubbleId = bub.id;
                m_dragPanelIndex = i;
                m_draggingBubble = true;
                m_draggingTail = (event->modifiers() & Qt::ShiftModifier);
                const QPointF normClick((pagePt.x() - pr.left()) / pr.width(),
                                        (pagePt.y() - pr.top()) / pr.height());
                m_dragOffsetNorm = normClick - bub.normalizedRect.topLeft();
                emit bubbleSelected(bub.id);
                update();
                return;
            }
        }
        m_selectedBubbleId.clear();
        update();
        return;
    }
}

void PageCanvasWidget::mouseMoveEvent(QMouseEvent* event) {
    if (!m_draggingBubble || m_dragPanelIndex < 0 || m_dragPanelIndex >= m_page.panels.size()) {
        return;
    }
    const QList<QRectF> rects = PageCompositor::computePanelRects(m_page);
    if (m_dragPanelIndex >= rects.size()) return;
    const QRectF& pr = rects[m_dragPanelIndex];
    const QPointF pagePt = widgetToPage(event->position());
    const QPointF normPt(qBound(0.0, (pagePt.x() - pr.left()) / pr.width(), 1.0),
                         qBound(0.0, (pagePt.y() - pr.top()) / pr.height(), 1.0));

    auto& bubbles = m_page.panels[m_dragPanelIndex].bubbles;
    for (SpeechBubble& bub : bubbles) {
        if (bub.id == m_selectedBubbleId) {
            if (m_draggingTail) {
                bub.tailTarget = normPt;
            } else {
                const double nx = qBound(0.0, normPt.x() - m_dragOffsetNorm.x(), 1.0 - bub.normalizedRect.width());
                const double ny = qBound(0.0, normPt.y() - m_dragOffsetNorm.y(), 1.0 - bub.normalizedRect.height());
                bub.normalizedRect.moveTopLeft(QPointF(nx, ny));
            }
            update();
            return;
        }
    }
}

void PageCanvasWidget::mouseReleaseEvent(QMouseEvent*) {
    if (m_draggingBubble && m_dragPanelIndex >= 0 && m_dragPanelIndex < m_page.panels.size()) {
        for (const SpeechBubble& bub : m_page.panels[m_dragPanelIndex].bubbles) {
            if (bub.id == m_selectedBubbleId) {
                emit bubbleMoved(m_dragPanelIndex, bub.id, bub.normalizedRect, bub.tailTarget);
                break;
            }
        }
    }
    m_draggingBubble = false;
    m_draggingTail = false;
    m_dragPanelIndex = -1;
}

} // namespace Imagine
