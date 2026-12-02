module;

#include <QEvent>
#include <QGraphicsView>
#include <QObject>
#include <QWheelEvent>

export module agentic_cmake.gui.graph_view;

export namespace agentic_cmake::gui {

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
        const int delta = static_cast<QWheelEvent*>(event)->angleDelta().y();
        if (delta != 0) {
            const qreal factor = delta > 0 ? ZoomStep : 1 / ZoomStep;
            view_.scale(factor, factor);
        }
        return true;
    }

private:
    static constexpr qreal ZoomStep = 1.15;
    QGraphicsView& view_;
};

}  // namespace agentic_cmake::gui
