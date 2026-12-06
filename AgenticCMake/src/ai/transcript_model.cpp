#include "ai/transcript_model.h"

#include <QPointer>
#include <QString>
#include <QVariant>

#include "ai/transcript.h"

namespace agentic_cmake::ai {

TranscriptModel::TranscriptModel(Transcript& transcript, QObject* parent)
    : QAbstractListModel(parent), transcript_(transcript) {
    // The transcript keeps its listeners: they do nothing once the model is destroyed.
    const QPointer<TranscriptModel> self{this};
    transcript.on_entry_added([self](const TranscriptEntry&) {
        if (self) {
            const int last = self->rowCount() - 1;
            self->beginInsertRows({}, last, last);
            self->endInsertRows();
        }
    });
    transcript.on_cleared([self] {
        if (self) {
            self->beginResetModel();
            self->endResetModel();
        }
    });
}

int TranscriptModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(transcript_.entries().size());
}

QVariant TranscriptModel::data(const QModelIndex& index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const TranscriptEntry& entry = transcript_.entries()[static_cast<std::size_t>(index.row())];
    switch (role) {
    case Qt::DisplayRole:
    case Qt::ToolTipRole:
        return QString::fromStdString(display_text(entry));
    case KindRole:
        return QVariant::fromValue(entry.kind);
    case RefusedRole:
        return entry.refused;
    default:
        return {};
    }
}

}  // namespace agentic_cmake::ai
