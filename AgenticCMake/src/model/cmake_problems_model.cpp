#include "model/cmake_problems_model.h"

#include <string>
#include <utility>

#include <QString>
#include <QVariantList>

namespace agentic_cmake::model {

namespace {

using cmake::CMakeMessage;
using cmake::CMakeSeverity;

QString severity_name(CMakeSeverity severity) {
    switch (severity) {
        case CMakeSeverity::Error:
            return QCoreApplication::translate("CMakeProblemsModel", "Error");
        case CMakeSeverity::Warning:
            return QCoreApplication::translate("CMakeProblemsModel", "Warning");
        case CMakeSeverity::Deprecation:
            return QCoreApplication::translate("CMakeProblemsModel", "Deprecation");
    }
    return {};
}

QVariant first_line(const std::string& text) { return QString::fromStdString(text.substr(0, text.find('\n'))); }

QVariant file_of(const CMakeMessage& message) {
    return message.file ? QVariant(QString::fromStdString(*message.file)) : QVariant{};
}

QVariant line_of(const CMakeMessage& message) { return message.line ? QVariant(*message.line) : QVariant{}; }

QVariant location_of(const CMakeMessage& message) {
    return message.file ? QVariant(QVariantList{file_of(message), line_of(message)}) : QVariant{};
}

ProblemsTable::Columns problems_columns() {
    // The titles, marked for translation in the "TableModel" context.
    return {{
        {QT_TRANSLATE_NOOP("TableModel", "Severity"),
         [](const CMakeMessage& message) { return QVariant(severity_name(message.severity)); }},
        {QT_TRANSLATE_NOOP("TableModel", "File"), file_of},
        {QT_TRANSLATE_NOOP("TableModel", "Line"), line_of},
        {QT_TRANSLATE_NOOP("TableModel", "Message"),
         [](const CMakeMessage& message) { return first_line(message.text); }},
    }};
}

ProblemsTable::Roles problems_roles() {
    return {
        {Qt::ToolTipRole, [](const CMakeMessage& message) { return QVariant(QString::fromStdString(message.text)); }},
        {CMakeProblemsModel::SeverityRole,
         [](const CMakeMessage& message) { return QVariant(static_cast<int>(message.severity)); }},
        {CMakeProblemsModel::LocationRole, location_of}};
}

}  // namespace

CMakeProblemsModel::CMakeProblemsModel(std::vector<CMakeMessage> messages, QObject* parent)
    : ProblemsTable(std::move(messages), problems_columns(), problems_roles(), parent) {}

void CMakeProblemsModel::set_messages(std::vector<CMakeMessage> messages) { set_rows(std::move(messages)); }

void CMakeProblemsModel::set_severity_shown(CMakeSeverity severity, bool shown) {
    if (shown) {
        hidden_.erase(severity);
    } else {
        hidden_.insert(severity);
    }
    set_filter([hidden = hidden_](const CMakeMessage& message) { return !hidden.contains(message.severity); });
}

}  // namespace agentic_cmake::model
