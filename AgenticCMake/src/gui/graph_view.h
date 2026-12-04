#pragma once

#include <QObject>
#include <QPointer>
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
    // Taken at construction: the view is not called while it is being torn down.
    QPointer<QObject> viewport_;
};

}  // namespace agentic_cmake::gui
