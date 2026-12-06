#include "gui/transcript_style.h"

#include <QColor>
#include <QCoreApplication>
#include <QFont>
#include <QFontDatabase>
#include <QModelIndex>
#include <QPalette>
#include <QStyleOptionViewItem>

#include "ai/transcript.h"
#include "ai/transcript_model.h"

namespace agentic_cmake::gui {

namespace {

QString tr(const char* text) { return QCoreApplication::translate("TranscriptDelegate", text); }

// A tool call or a result of a few lines: enough to see what it is, its tooltip holds the whole text.
constexpr qsizetype ToolTextLength = 200;

// Readable on the light and on the dark palettes.
constexpr QColor ErrorColor{0xE0, 0x40, 0x40};

QColor tone_color(EntryTone tone, const QPalette& palette) {
    switch (tone) {
        case EntryTone::Muted:
            return palette.color(QPalette::PlaceholderText);
        case EntryTone::Error:
            return ErrorColor;
        case EntryTone::Normal:
            break;
    }
    return palette.color(QPalette::Text);
}

}  // namespace

EntryStyle entry_style(ai::EntryKind kind, bool refused) {
    switch (kind) {
        case ai::EntryKind::Prompt:
            return {.prefix = tr("You: "), .bold = true};
        case ai::EntryKind::Reply:
            return {.prefix = tr("AI: ")};
        case ai::EntryKind::ToolCall:
            return {.prefix = tr("Call: "), .tone = EntryTone::Muted, .monospace = true,
                    .max_length = ToolTextLength};
        case ai::EntryKind::ToolResult:
            return {.prefix = tr("Result: "), .tone = refused ? EntryTone::Error : EntryTone::Muted,
                    .monospace = true, .max_length = ToolTextLength};
        case ai::EntryKind::Error:
            return {.prefix = tr("Error: "), .tone = EntryTone::Error, .bold = true};
        case ai::EntryKind::Stopped:
            return {.prefix = {}, .tone = EntryTone::Muted, .italic = true};
    }
    return {};
}

QString shown_text(const EntryStyle& style, const QString& display) {
    if (style.max_length == 0) {
        return style.prefix + display;
    }
    const QString line = display.simplified();
    if (line.size() <= style.max_length) {
        return style.prefix + line;
    }
    return style.prefix + line.first(style.max_length - 1) + QChar{0x2026};
}

void TranscriptDelegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const {
    QStyledItemDelegate::initStyleOption(option, index);
    const EntryStyle style = entry_style(index.data(ai::TranscriptModel::KindRole).value<ai::EntryKind>(),
                                         index.data(ai::TranscriptModel::RefusedRole).toBool());
    option->text = shown_text(style, option->text);
    if (style.monospace) {
        const qreal size = option->font.pointSizeF();
        option->font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        option->font.setPointSizeF(size);
    }
    option->font.setBold(style.bold);
    option->font.setItalic(style.italic);
    option->palette.setColor(QPalette::Text, tone_color(style.tone, option->palette));
}

}  // namespace agentic_cmake::gui
