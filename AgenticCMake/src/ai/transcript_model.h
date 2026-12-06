#pragma once

#include <QAbstractListModel>

#include "ai/fwd_decls.h"

namespace agentic_cmake::ai {

// Read-only list over a transcript, which the prompt panel shows: one row per entry, in order.
// Qt::DisplayRole and Qt::ToolTipRole hold the display text of the entry, KindRole its EntryKind and
// RefusedRole whether a tool result was refused. The model follows
// the transcript: a row is inserted at the end for each entry added, and the model is reset when
// the transcript is cleared. The transcript must outlive the model.
class TranscriptModel : public QAbstractListModel {
public:
    static constexpr int KindRole = Qt::UserRole;
    static constexpr int RefusedRole = Qt::UserRole + 1;

    explicit TranscriptModel(Transcript& transcript, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

private:
    const Transcript& transcript_;
};

}  // namespace agentic_cmake::ai
