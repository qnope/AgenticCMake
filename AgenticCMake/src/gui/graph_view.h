#pragma once

#include <QObject>
#include <QtGlobal>

#include "gui/fwd_decls.h"

class QEvent;

namespace agentic_cmake::gui {

// The scale a wheel turn of `delta` applies: up zooms in, down zooms out, no turn keeps the scale.
qreal zoom_factor(int delta);

// Gives a graphics view its navigation: the wheel zooms, dragging the background pans.
class GraphViewNavigation : public QObject {
public:
    explicit GraphViewNavigation(QGraphicsView& view);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QGraphicsView& view_;
    // Taken once: the filter compares with it and calls no member of a view being destroyed.
    const QObject* viewport_;
};

}  // namespace agentic_cmake::gui
