#pragma once

#include "core/PageCompositor.h"
#include "core/Types.h"

#include <QWidget>

namespace Imagine {

/**
 * Interactive Comic & Manga page viewer and speech-bubble/SFX editor.
 * Supports clicking panels to select, dragging speech bubbles in-panel,
 * and Shift+Dragging to reposition bubble tail pointers.
 */
class PageCanvasWidget : public QWidget {
    Q_OBJECT
public:
    explicit PageCanvasWidget(QWidget* parent = nullptr);

    void setPageDocument(const PageDocument& page);
    const PageDocument& pageDocument() const { return m_page; }

    void setSelectedPanelIndex(int idx);
    int selectedPanelIndex() const { return m_selectedPanelIndex; }

    void setSelectedBubbleId(const QString& bubbleId);
    QString selectedBubbleId() const { return m_selectedBubbleId; }

    void setZoomFactor(double zoom);
    double zoomFactor() const { return m_zoom; }

signals:
    void panelSelected(int index);
    void bubbleSelected(const QString& bubbleId);
    void bubbleMoved(int panelIndex, const QString& bubbleId, const QRectF& normRect, const QPointF& tailTarget);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    QRectF pageDisplayRect() const;
    QPointF widgetToPage(const QPointF& pt) const;
    void updateMinimumCanvasSize();

    PageDocument m_page;
    int m_selectedPanelIndex = 0;
    QString m_selectedBubbleId;
    double m_zoom = 1.0;

    bool m_draggingBubble = false;
    bool m_draggingTail = false;
    int m_dragPanelIndex = -1;
    QPointF m_dragOffsetNorm;
};

} // namespace Imagine
