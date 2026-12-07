#include "tool/project_tools.h"

#include <utility>

#include <QCoreApplication>

#include "tool/apply_command.h"
#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/new_project.h"

namespace agentic_cmake::tool {

namespace {

namespace fs = std::filesystem;

constexpr auto PresetsFile = "CMakePresets.json";
constexpr auto UserPresetsFile = "CMakeUserPresets.json";

// The messages are translated in the context "ProjectTools".
std::unexpected<std::string> refused(const char* text) {
    return std::unexpected{QCoreApplication::translate("ProjectTools", text).toStdString()};
}

}  // namespace

ProjectTools::ProjectTools(ProjectToolsCallbacks callbacks, PresetsStorageFactory presets_storage,
                           FolderReaderFactory folders)
    : callbacks_(std::move(callbacks)),
      presets_storage_(std::move(presets_storage)),
      folders_(std::move(folders)),
      stack_(editing_.stack()),
      variables_(stack_, [this](const std::vector<cmake::CacheEntry>& changes) { configure(changes); }) {}

ProjectTools::~ProjectTools() = default;

void ProjectTools::loaded(LoadedProject load) {
    const bool opened = load.kind == LoadKind::Open;
    if (opened) {
        variables_.discard_variables();
    }
    if (editing_.loaded(load.kind, load.project, load.source_folder, load.read_only)) {
        for (const auto& listener : pending_listeners_) {
            editing_.session()->add_listener(listener);
        }
    }
    source_folder_ = load.source_folder;
    read_only_ = load.read_only;
    unedited_ = PendingProject{.source_folder = load.source_folder, .project = std::move(load.project)};
    if (load.configure_failed && !opened) {
        variables_.configure_failed();
    }
    variables_.set_entries(std::move(load.cache_entries));
    if (opened || !preset_tools_) {
        preset_tools_ = std::make_unique<PresetTools>(
            stack_, presets_storage_(load.source_folder / PresetsFile),
            [this] {
                if (callbacks_.presets_changed) {
                    callbacks_.presets_changed();
                }
            },
            [this](const std::string& error) { report(error); });
    }
    if (opened) {
        notify_pending();
    }
}

void ProjectTools::reconfigure_failed() { variables_.configure_failed(); }

ProjectTools::Done ProjectTools::check_loaded() const {
    if (!source_folder_) {
        return refused(QT_TRANSLATE_NOOP("ProjectTools", "No project is loaded."));
    }
    return {};
}

ProjectTools::Done ProjectTools::check_editable() const {
    if (auto loaded = check_loaded(); !loaded) {
        return loaded;
    }
    if (read_only_ || editing_.session() == nullptr) {
        return refused(QT_TRANSLATE_NOOP("ProjectTools", "The project is read-only."));
    }
    return {};
}

ProjectTools::Done ProjectTools::apply() {
    return check_editable().and_then([this] {
        return apply_edits(
            *editing_.session(),
            [this]() -> Done { return callbacks_.reconfigure ? callbacks_.reconfigure({}) : Done{}; },
            [this](const std::string& error) { report(error); });
    });
}

ProjectTools::Done ProjectTools::cancel() {
    return check_editable().transform([this] { editing_.session()->cancel(); });
}

ProjectTools::Done ProjectTools::undo() {
    return check_editable().and_then([this]() -> Done {
        if (!stack_.can_undo()) {
            return refused(QT_TRANSLATE_NOOP("ProjectTools", "Nothing to undo"));
        }
        stack_.undo();
        return {};
    });
}

ProjectTools::Done ProjectTools::redo() {
    return check_editable().and_then([this]() -> Done {
        if (!stack_.can_redo()) {
            return refused(QT_TRANSLATE_NOOP("ProjectTools", "Nothing to redo"));
        }
        stack_.redo();
        return {};
    });
}

ProjectTools::Done ProjectTools::set_variable(const std::string& name, const std::string& value) {
    return check_editable().and_then([&] { return variables_.set_variable(name, value); });
}

ProjectTools::Done ProjectTools::configure_variables() {
    return check_editable().transform([this] { variables_.configure_variables(); });
}

ProjectTools::Done ProjectTools::discard_variables() {
    return check_editable().transform([this] { variables_.discard_variables(); });
}

ProjectTools::Done ProjectTools::cancel_variables() {
    return check_editable().transform([this] { variables_.cancel(); });
}

ProjectTools::Done ProjectTools::check_new_project(std::string_view name, const fs::path& parent) {
    return tool::check_new_project(name, parent);
}

ProjectTools::Result<fs::path> ProjectTools::new_project(std::string_view name, const fs::path& parent) {
    return check_new_project(name, parent)
        .and_then([&] { return write_new_project(name, parent); })
        .transform([&] { return parent / name; });
}

ProjectTools::Result<PendingProject> ProjectTools::project() const {
    return check_loaded().transform([this] {
        const auto* session = editing_.session();
        return session != nullptr ? read_project(*session) : unedited_;
    });
}

ProjectTools::Result<Target> ProjectTools::target(std::string_view name) const {
    return project().and_then([name](const PendingProject& pending) { return read_target(pending, name); });
}

ProjectTools::Result<std::vector<VariableEntry>> ProjectTools::variables() const {
    return check_loaded().transform([this] { return read_variables(variables_); });
}

ProjectTools::Result<PresetNames> ProjectTools::presets() const {
    return check_loaded().and_then([this] {
        return read_preset_names(presets_storage_(*source_folder_ / PresetsFile),
                                 presets_storage_(*source_folder_ / UserPresetsFile));
    });
}

ProjectTools::Result<presets::Json> ProjectTools::preset(presets::PresetKind kind, std::string_view name) const {
    return check_loaded().and_then([&] {
        return read_preset(presets_storage_(*source_folder_ / PresetsFile),
                           presets_storage_(*source_folder_ / UserPresetsFile), kind, name);
    });
}

ToolsState ProjectTools::state() const {
    return read_state(source_folder_, read_only_, editing_.session(), stack_, variables_);
}

void ProjectTools::add_stack_listener(Listener listener) { stack_.add_listener(std::move(listener)); }

void ProjectTools::add_pending_listener(Listener listener) {
    if (auto* session = editing_.session()) {
        session->add_listener(listener);
    }
    pending_listeners_.push_back(std::move(listener));
}

void ProjectTools::add_variables_listener(Listener listener) { variables_.add_listener(std::move(listener)); }

void ProjectTools::configure(const std::vector<cmake::CacheEntry>& changes) {
    if (!callbacks_.reconfigure) {
        return;
    }
    if (auto configured = callbacks_.reconfigure(changes); !configured) {
        report(configured.error());
    }
}

void ProjectTools::report(const std::string& error) const {
    if (callbacks_.error) {
        callbacks_.error(error);
    }
}

void ProjectTools::notify_pending() const {
    for (const auto& listener : pending_listeners_) {
        listener();
    }
}

}  // namespace agentic_cmake::tool
