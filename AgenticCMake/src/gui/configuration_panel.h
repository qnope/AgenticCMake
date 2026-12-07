#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <QString>
#include <QWidget>

#include "cmake/cmake_messages.h"
#include "cmake/fwd_decls.h"
#include "gui/fwd_decls.h"
#include "gui/output_panel.h"
#include "gui/read_only_open.h"
#include "model/cmake_problems_model.h"
#include "ui_configuration_panel.h"

namespace agentic_cmake::gui {

// What the Configure and Clean configuration buttons depend on.
struct ConfigurationState {
    bool project_open = false;
    bool read_only = false;
    bool loading = false;
};

// Whether Configure and Clean configuration can be clicked: only for an open project that is not read-only,
// when no load runs.
bool configuration_buttons_enabled(const ConfigurationState& state);

// The file and line a problem of the problems model leads to, its file under `source` when it is relative;
// none for a problem without location.
std::optional<FileLocation> problem_location(const QModelIndex& index, const std::filesystem::path& source);

// The panel "Configuration and output": the Configure and Clean configuration buttons, the Problems tab (the
// CMake messages, filtered by severity, in their colors) and the Log tab (the output of the last configure or
// preset command, its CMake messages in their colors).
class ConfigurationPanel : public QWidget {
public:
    using Callback = std::function<void()>;
    using LocationCallback = std::function<void(const FileLocation& location)>;

    explicit ConfigurationPanel(QWidget* parent = nullptr);
    ~ConfigurationPanel() override;

    void set_state(const ConfigurationState& state);
    // The folder the relative files of the problems are under.
    void set_source_folder(std::filesystem::path source);
    void set_problems(std::vector<cmake::CMakeMessage> messages);
    void set_palette(const Palette& palette);
    void show_problems_tab();
    void show_log_tab();

    // Shows the command line of a configure, then its whole output, in the Log tab.
    void show_configure(const cmake::ConfigureCommand& command, std::string output);
    // Clears the Log tab and shows the command line of a preset command.
    void start(presets::PresetRunCommand command);
    // Shows a chunk of the standard output or error of the preset command.
    void append(std::string chunk);
    // Shows the exit code of the preset command.
    void finish(int exit_code);
    // Adds warnings of the project edits after what the Log tab shows.
    void add_warnings(const QString& text);

    void on_configure(Callback callback);
    void on_clean(Callback callback);
    // Called on a double-click on a problem that has a location.
    void on_show_location(LocationCallback callback);

private:
    void connect_controls();
    void show_log();

    Ui::ConfigurationPanel ui_;
    model::CMakeProblemsModel problems_;
    ProblemsDelegate* delegate_;
    LogHighlighter* highlighter_ = nullptr;
    std::filesystem::path source_;
    OutputLog log_;
    Callback configure_;
    Callback clean_;
    LocationCallback show_location_;
};

}  // namespace agentic_cmake::gui
