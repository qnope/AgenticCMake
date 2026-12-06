#include "tool/option_tools.h"

#include <QCoreApplication>

#include "tool/edit_commands.h"
#include "tool/option_edits.h"

namespace agentic_cmake::tool {

namespace {

// The undo text `text`, translated in the context "OptionTools", with the option name for %1.
std::string undo_text(const char* text, std::string_view name) {
    return QCoreApplication::translate("OptionTools", text)
        .arg(QString::fromUtf8(name.data(), static_cast<qsizetype>(name.size())))
        .toStdString();
}

}  // namespace

OptionTools::OptionTools(EditSession& session) : session_(&session) {}

OptionTools::Result OptionTools::create_option(const cmake::OptionCall& option) {
    return session_->push_edit(undo_text(QT_TRANSLATE_NOOP("OptionTools", "Create option %1"), option.name),
                               [&](const PendingProject& pending) { return tool::create_option(pending, option); });
}

OptionTools::Result OptionTools::edit_option(std::string_view name, const cmake::OptionCall& option) {
    return session_->push_edit(undo_text(QT_TRANSLATE_NOOP("OptionTools", "Edit option %1"), name),
                               [&](const PendingProject& pending) { return tool::edit_option(pending, name, option); });
}

OptionTools::Result OptionTools::delete_option(std::string_view name) {
    return session_->push_edit(undo_text(QT_TRANSLATE_NOOP("OptionTools", "Delete option %1"), name),
                               [&](const PendingProject& pending) { return tool::delete_option(pending, name); });
}

}  // namespace agentic_cmake::tool
