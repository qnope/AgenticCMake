#include "gui/configuration_actions.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include <QCoreApplication>

#include "presets/preset_run_command.h"
#include "presets/presets_file.h"

namespace agentic_cmake::gui {

namespace {

QString actions_tr(const char* text) { return QCoreApplication::translate("ConfigurationActions", text); }

cmake::CMakeMessage error_without_location(std::string text) {
    return {.severity = cmake::CMakeSeverity::Error, .file = std::nullopt, .line = std::nullopt,
            .text = std::move(text)};
}

cmake::CMakeMessage missing_file_warning(const loader::MissingFile& missing) {
    return {.severity = cmake::CMakeSeverity::Warning, .file = std::nullopt, .line = std::nullopt,
            .text = actions_tr("Cannot read %1: %2")
                        .arg(QString::fromStdString(missing.path), QString::fromStdString(missing.error))
                        .toStdString()};
}

}  // namespace

CleanConfirmation clean_confirmation(const std::filesystem::path& build) {
    return {.title = actions_tr("Clean configuration"),
            .text = actions_tr("Delete the build folder %1 and everything in it, then configure the project again?")
                        .arg(QString::fromStdString(build.string())),
            .buttons = QMessageBox::Yes | QMessageBox::Cancel,
            .default_button = QMessageBox::Cancel};
}

std::optional<cmake::CMakeMessage> clean_configuration(const std::filesystem::path& build,
                                                       const std::filesystem::path& source,
                                                       const BuildCleaner& clean,
                                                       const std::function<void()>& configure) {
    if (auto cleaned = clean(build, source); !cleaned) {
        return error_without_location(std::move(cleaned.error()));
    }
    configure();
    return std::nullopt;
}

LoadOutcome load_outcome(const LoadResult& result) {
    if (result) {
        const bool failed = result->configure_failed;
        auto problems = cmake::parse_cmake_messages(result->output);
        if (failed) {
            std::ranges::transform(result->missing_files, std::back_inserter(problems), missing_file_warning);
        }
        return {.shows_project = true, .problems = std::move(problems), .raise_problems = failed,
                .status = failed ? actions_tr("Configuration failed") : QString{},
                .missing_files_box = !failed && !result->missing_files.empty()};
    }
    const auto& error = result.error();
    if (error.output.empty()) {
        return {.problems = {error_without_location(error.message)}, .error_box = true};
    }
    std::vector<cmake::CMakeMessage> problems{error_without_location(error.message)};
    std::ranges::move(cmake::parse_cmake_messages(error.output), std::back_inserter(problems));
    return {.problems = std::move(problems), .raise_problems = true, .status = actions_tr("Configuration failed")};
}

bool keeps_pending_changes(const LoadResult& result) { return !result || result->configure_failed; }

std::vector<cmake::CacheEntry> shown_entries(tool::LoadKind kind, const LoadResult& result,
                                             const std::vector<cmake::CacheEntry>& previous) {
    if (kind == tool::LoadKind::Reconfigure && keeps_pending_changes(result)) {
        return previous;
    }
    return result ? result->variables : previous;
}

cmake::ConfigureCommand logged_configure(const std::filesystem::path& source,
                                         const std::optional<std::filesystem::path>& build,
                                         const std::vector<cmake::CacheEntry>& changes,
                                         const std::optional<std::string>& preset) {
    if (preset) {
        auto command = presets::preset_run_command(presets::PresetKind::Configure, *preset, source, std::nullopt);
        return {.program = std::move(command.program), .arguments = std::move(command.arguments)};
    }
    if (build) {
        return cmake::configure_command_for_build(*build, {}, changes);
    }
    return cmake::configure_command_for_source(source);
}

}  // namespace agentic_cmake::gui
