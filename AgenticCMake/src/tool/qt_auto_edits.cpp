#include "tool/qt_auto_edits.h"

#include <QCoreApplication>

#include <algorithm>
#include <array>
#include <initializer_list>
#include <ranges>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cmake/qt_auto_edit.h"
#include "model/qt_file_kind.h"
#include "tool/project_workspace.h"

namespace agentic_cmake::tool {

namespace {

using model::AutoOrigin;
using model::ProjectAutoSource;
using model::ProjectQtAuto;
using model::QtAuto;
using model::TargetAutoSwitch;

constexpr std::array AllSwitches{QtAuto::Moc, QtAuto::Uic, QtAuto::Rcc};

// Every message is translated in the context "QtAutoEdits"; its literals are marked with QT_TRANSLATE_NOOP.
constexpr auto Context = "QtAutoEdits";

std::string property_name(QtAuto which) {
    switch (which) {
    case QtAuto::Uic:
        return "AUTOUIC";
    case QtAuto::Rcc:
        return "AUTORCC";
    case QtAuto::Moc:
        break;
    }
    return "AUTOMOC";
}

QString q_string(std::string_view text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

// The translation of `text` with %1, %2... replaced by `arguments`, in order.
std::string message(const char* text, std::initializer_list<std::string_view> arguments) {
    auto translated = QCoreApplication::translate(Context, text);
    for (const auto argument : arguments) {
        translated = translated.arg(q_string(argument));
    }
    return translated.toStdString();
}

std::unexpected<std::string> refused(const char* text, std::initializer_list<std::string_view> arguments) {
    return std::unexpected{message(text, arguments)};
}

bool is_locked(const TargetAutoSwitch& value) {
    return value.origin == AutoOrigin::Written && value.call.lock != model::CallLock::None;
}

// The pending project with these targets and project switches.
PendingProject with_switches(const PendingProject& pending, std::vector<Target> targets, ProjectQtAuto qt_auto) {
    auto result = pending;
    result.project = Project{pending.project.directories(), std::move(targets), pending.project.aliases(),
                             pending.project.name(), qt_auto};
    return result;
}

// The switch a target gets when it is turned `on`: written, unless turned OFF where it inherits ON.
TargetAutoSwitch turned(const TargetAutoSwitch& value, bool on) {
    if (on) {
        return {.on = true, .origin = AutoOrigin::Written, .call = value.call};
    }
    return value.origin == AutoOrigin::Written ? TargetAutoSwitch{}
                                               : TargetAutoSwitch{.on = false, .origin = AutoOrigin::Written};
}

// The value written on the target: none when it is inherited.
std::optional<bool> written_value(const TargetAutoSwitch& value) {
    return value.origin == AutoOrigin::Written ? std::optional{value.on} : std::nullopt;
}

// The target of `loaded` defined where `target` is, none for a new target.
std::optional<Target> loaded_target(const Project& loaded, const Target& target) {
    const auto found = std::ranges::find_if(loaded.targets(), [&](const Target& other) {
        return !other.external && other.definition_line > 0 && other.definition_file == target.definition_file &&
               other.definition_line == target.definition_line;
    });
    return found == loaded.targets().end() ? std::nullopt : std::optional{*found};
}

void write_target(const Target& target, const Target& before, ProjectWorkspace& workspace) {
    for (const auto which : AllSwitches) {
        const auto value = written_value(target.qt_auto.at(which));
        if (value == written_value(before.qt_auto.at(which))) {
            continue;
        }
        auto& file = workspace.file(target.definition_file);
        const auto property = property_name(which);
        file.set_text(value ? cmake::set_target_property(file.text(), target.name, property, *value ? "ON" : "OFF")
                            : cmake::remove_target_property(file.text(), target.name, property));
    }
}

}  // namespace

EditResult set_target_auto(const PendingProject& pending, std::string_view name, QtAuto which, bool on) {
    auto target = pending.project.find_target(name);
    if (!target) {
        return refused(QT_TRANSLATE_NOOP("QtAutoEdits", "There is no target %1"), {name});
    }
    if (target->external) {
        return refused(QT_TRANSLATE_NOOP("QtAutoEdits", "%1 is not part of the project and cannot be edited"), {name});
    }
    if (pending.project.qt_auto().at(which).on) {
        return refused(QT_TRANSLATE_NOOP("QtAutoEdits", "%1 is ON for the whole project: "
                                                        "turn the project switch OFF to change it on %2"),
                       {property_name(which), name});
    }
    auto& value = target->qt_auto.at(which);
    if (is_locked(value)) {
        return refused(QT_TRANSLATE_NOOP("QtAutoEdits", "The %1 value of %2 is locked: it is kept as written"),
                       {property_name(which), name});
    }
    if (value.on == on) {
        return pending;
    }
    value = turned(value, on);
    auto targets = pending.project.targets();
    std::ranges::replace_if(targets, [&](const Target& old) { return old.name == target->name; }, *target);
    auto result = with_switches(pending, std::move(targets), pending.project.qt_auto());
    result.changed_targets.insert(target->name);
    return result;
}

EditResult set_project_auto(const PendingProject& pending, QtAuto which, bool on) {
    auto qt_auto = pending.project.qt_auto();
    if (qt_auto.at(which).on == on) {
        return pending;
    }
    if (!on && qt_auto.at(which).source == ProjectAutoSource::StandardProjectSetup) {
        return refused(QT_TRANSLATE_NOOP("QtAutoEdits", "%1 is turned ON by qt_standard_project_setup(): "
                                                        "remove that call to turn it OFF"),
                       {property_name(which)});
    }
    auto targets = pending.project.targets();
    for (auto& target : targets | std::views::filter([](const Target& target) { return !target.external; })) {
        auto& value = target.qt_auto.at(which);
        if (on && is_locked(value)) {
            return refused(
                QT_TRANSLATE_NOOP("QtAutoEdits", "The %1 value of %2 is locked: the project switch cannot remove it"),
                {property_name(which), target.name});
        }
        if (on || value.origin == AutoOrigin::Inherited) {
            value = {.on = on};
        }
    }
    qt_auto.at(which) = on ? model::ProjectAutoSwitch{.on = true, .source = ProjectAutoSource::Set}
                           : model::ProjectAutoSwitch{};
    return with_switches(pending, std::move(targets), qt_auto);
}

EditResult turn_on_auto_for_source(const PendingProject& pending, std::string_view name, std::string_view path) {
    const auto kind = model::qt_file_kind(path);
    if (kind == model::QtFileKind::Other) {
        return pending;
    }
    const auto which = kind == model::QtFileKind::Form ? QtAuto::Uic : QtAuto::Rcc;
    const auto target = pending.project.find_target(name);
    if (!target || target->qt_auto.at(which).on || pending.project.qt_auto().at(which).on) {
        return pending;
    }
    auto result = set_target_auto(pending, name, which, true);
    if (result) {
        result->warnings.push_back(
            message(QT_TRANSLATE_NOOP("QtAutoEdits", "%1 was OFF on %2: it is now ON"), {property_name(which), name}));
    }
    return result;
}

void write_qt_auto(const Project& loaded, const PendingProject& pending, ProjectWorkspace& workspace) {
    for (const auto& target : pending.project.targets()) {
        if (!target.external && !target.definition_file.empty()) {
            write_target(target, loaded_target(loaded, target).value_or(Target{}), workspace);
        }
    }
    for (const auto which : AllSwitches) {
        const bool on = pending.project.qt_auto().at(which).on;
        if (on == loaded.qt_auto().at(which).on) {
            continue;
        }
        auto& top = workspace.file("CMakeLists.txt");
        const auto variable = "CMAKE_" + property_name(which);
        top.set_text(on ? cmake::set_variable_on(top.text(), variable) : cmake::remove_variable(top.text(), variable));
    }
}

}  // namespace agentic_cmake::tool
