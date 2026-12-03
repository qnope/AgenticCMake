#include "gui/graph_view.h"

#include <QEvent>
#include <QGraphicsView>
#include <QWheelEvent>

namespace agentic_cmake::gui {

qreal zoom_factor(int delta) {
    constexpr qreal ZoomStep = 1.15;
    if (delta == 0) {
        return 1;
    }
    return delta > 0 ? ZoomStep : 1 / ZoomStep;
}

GraphViewNavigation::GraphViewNavigation(QGraphicsView& view) : QObject(&view), view_(view), viewport_(view.viewport()) {
    view.setDragMode(QGraphicsView::ScrollHandDrag);
    view.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    view.viewport()->installEventFilter(this);
}

bool GraphViewNavigation::eventFilter(QObject* watched, QEvent* event) {
    if (watched != viewport_ || event->type() != QEvent::Wheel) {
        return QObject::eventFilter(watched, event);
    }
    const qreal factor = zoom_factor(static_cast<QWheelEvent*>(event)->angleDelta().y());
    view_.scale(factor, factor);
    return true;
}

}  // namespace agentic_cmake::gui
