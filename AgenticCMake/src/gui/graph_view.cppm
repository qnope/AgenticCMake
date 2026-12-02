module;

export module agentic_cmake.gui.graph_view;

// MSVC needs std::partial_ordering visible to instantiate the Qt containers.
import std;
import agentic_cmake.qt.widgets;

export namespace agentic_cmake::gui {

// The scale a wheel turn of `delta` applies: up zooms in, down zooms out, no turn keeps the scale.
qreal zoom_factor(int delta) {
    constexpr qreal ZoomStep = 1.15;
    if (delta == 0) {
        return 1;
    }
    return delta > 0 ? ZoomStep : 1 / ZoomStep;
}

// Gives a graphics view its navigation: the wheel zooms, dragging the background pans.
class GraphViewNavigation : public QObject {
public:
    explicit GraphViewNavigation(QGraphicsView& view) : QObject(&view), view_(view) {
        view.setDragMode(QGraphicsView::ScrollHandDrag);
        view.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        view.viewport()->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched != view_.viewport() || event->type() != QEvent::Wheel) {
            return QObject::eventFilter(watched, event);
        }
        const qreal factor = zoom_factor(static_cast<QWheelEvent*>(event)->angleDelta().y());
        view_.scale(factor, factor);
        return true;
    }

private:
    QGraphicsView& view_;
};

}  // namespace agentic_cmake::gui
