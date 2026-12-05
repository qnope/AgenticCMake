#include "gui/target_header.h"

#include <QCoreApplication>

#include "model/project.h"

namespace agentic_cmake::gui {

namespace {

QString header_tr(const char* text) { return QCoreApplication::translate("TargetHeader", text); }

QString definition_text(const model::Target& target) {
    const auto file = QString::fromStdString(target.definition_file);
    if (file.isEmpty() || target.definition_line == 0) {
        return file;
    }
    return QStringLiteral("%1:%2").arg(file).arg(target.definition_line);
}

// An external target with no definition file is only a name the project links: its type is unknown.
bool type_known(const model::Target& target) { return !target.external || !target.definition_file.empty(); }

QString mention_text(const model::Target& target) {
    if (target.external) {
        return header_tr("External dependency");
    }
    return target.conditional ? header_tr("Conditional") : QString{};
}

}  // namespace

QString type_text(model::TargetType type) {
    using enum model::TargetType;
    switch (type) {
    case Executable: return header_tr("Executable");
    case StaticLibrary: return header_tr("Static library");
    case SharedLibrary: return header_tr("Shared library");
    case ModuleLibrary: return header_tr("Module library");
    case ObjectLibrary: return header_tr("Object library");
    case InterfaceLibrary: return header_tr("Interface library");
    case Utility: return header_tr("Utility");
    }
    return {};
}

TargetHeader target_header(const model::Target& target) {
    return {.name = QString::fromStdString(target.name),
            .type = type_known(target) ? type_text(target.type) : QString{},
            .definition = definition_text(target),
            .mention = mention_text(target)};
}

}  // namespace agentic_cmake::gui
