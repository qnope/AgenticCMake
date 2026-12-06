#pragma once

// How the Prompt panel draws each entry of the transcript, so that a prompt, a reply, a tool call, its
// result, an error and a stop read differently.
#include <QString>
#include <QStyledItemDelegate>

#include "ai/fwd_decls.h"
#include "gui/fwd_decls.h"

namespace agentic_cmake::gui {

// The color of an entry: the text color of the view, a dimmed one, or the color of errors.
enum class EntryTone { Normal, Muted, Error };

struct EntryStyle {
    QString prefix;  // Translated, shown before the display text.
    EntryTone tone = EntryTone::Normal;
    bool bold = false;
    bool italic = false;
    bool monospace = false;
    // The length of the shown text without its prefix, ellipsis included, when the display text is
    // longer; 0 shows the whole display text.
    qsizetype max_length = 0;

    bool operator==(const EntryStyle&) const = default;
};

// The style of an entry of this kind; a refused tool result has the color of errors.
EntryStyle entry_style(ai::EntryKind kind, bool refused);

// The text shown for an entry of this style: the prefix, then the display text. A shortened entry
// is shown on one line (its runs of white space become one space) and cut with an ellipsis.
QString shown_text(const EntryStyle& style, const QString& display);

// The delegate of the transcript list: draws each row with the style of its kind
// (TranscriptModel::KindRole, TranscriptModel::RefusedRole).
class TranscriptDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

protected:
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;
};

}  // namespace agentic_cmake::gui
