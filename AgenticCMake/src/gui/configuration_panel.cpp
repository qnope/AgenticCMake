#include "gui/configuration_panel.h"

#include <utility>

#include <QCheckBox>
#include <QHeaderView>
#include <QModelIndex>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTableView>
#include <QVariantList>

#include "gui/problem_colors.h"

namespace agentic_cmake::gui {

bool configuration_buttons_enabled(const ConfigurationState& state) {
    return state.project_open && !state.read_only && !state.loading;
}

std::optional<FileLocation> problem_location(const QModelIndex& index, const std::filesystem::path& source) {
    const QVariant location = index.data(model::CMakeProblemsModel::LocationRole);
    if (!location.isValid()) {
        return std::nullopt;
    }
    const QVariantList parts = location.toList();
    cmake::CMakeMessage message;
    message.file = parts.value(0).toString().toStdString();
    const QVariant line = parts.value(1);
    const int number = line.isValid() ? line.toInt() : 0;
    return FileLocation{.file = *cmake::message_location(message, source), .first_line = number, .last_line = number};
}

ConfigurationPanel::ConfigurationPanel(QWidget* parent)
    : QWidget(parent), delegate_(new ProblemsDelegate(this)) {
    ui_.setupUi(this);
    ui_.problems_view->setModel(&problems_);
    ui_.problems_view->setItemDelegate(delegate_);
    ui_.problems_view->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    ui_.problems_view->horizontalHeader()->setStretchLastSection(true);
    highlighter_ = new LogHighlighter(ui_.log->document());
    set_state({});
    connect_controls();
}

ConfigurationPanel::~ConfigurationPanel() { ui_.problems_view->setModel(nullptr); }

void ConfigurationPanel::connect_controls() {
    connect(ui_.configure_button, &QPushButton::clicked, this, [this] {
        if (configure_) {
            configure_();
        }
    });
    connect(ui_.clean_button, &QPushButton::clicked, this, [this] {
        if (clean_) {
            clean_();
        }
    });
    const std::pair<QCheckBox*, cmake::CMakeSeverity> filters[] = {
        {ui_.errors_check, cmake::CMakeSeverity::Error},
        {ui_.warnings_check, cmake::CMakeSeverity::Warning},
        {ui_.deprecations_check, cmake::CMakeSeverity::Deprecation},
    };
    for (const auto& [check, severity] : filters) {
        connect(check, &QCheckBox::toggled, this,
                [this, severity](bool shown) { problems_.set_severity_shown(severity, shown); });
    }
    connect(ui_.problems_view, &QTableView::doubleClicked, this, [this](const QModelIndex& index) {
        if (const auto location = problem_location(index, source_); location && show_location_) {
            show_location_(*location);
        }
    });
}

void ConfigurationPanel::set_state(const ConfigurationState& state) {
    const bool enabled = configuration_buttons_enabled(state);
    ui_.configure_button->setEnabled(enabled);
    ui_.clean_button->setEnabled(enabled);
}

void ConfigurationPanel::set_source_folder(std::filesystem::path source) { source_ = std::move(source); }

void ConfigurationPanel::set_problems(std::vector<cmake::CMakeMessage> messages) {
    problems_.set_messages(std::move(messages));
}

void ConfigurationPanel::set_palette(const Palette& palette) {
    delegate_->set_palette(palette);
    highlighter_->set_palette(palette);
    ui_.problems_view->viewport()->update();
}

void ConfigurationPanel::show_problems_tab() { ui_.tabs->setCurrentWidget(ui_.problems_tab); }

void ConfigurationPanel::show_log_tab() { ui_.tabs->setCurrentWidget(ui_.log_tab); }

void ConfigurationPanel::show_configure(const cmake::ConfigureCommand& command, std::string output) {
    log_ = configure_output(command, std::move(output));
    show_log();
}

void ConfigurationPanel::start(presets::PresetRunCommand command) {
    log_ = start_output(std::move(command));
    show_log();
}

void ConfigurationPanel::append(std::string chunk) {
    log_ = append_output(std::move(log_), std::move(chunk));
    show_log();
}

void ConfigurationPanel::finish(int exit_code) {
    log_ = finish_output(std::move(log_), exit_code);
    show_log();
}

void ConfigurationPanel::add_warnings(const QString& text) {
    log_ = append_warnings(std::move(log_), text.toStdString());
    show_log();
}

void ConfigurationPanel::on_configure(Callback callback) { configure_ = std::move(callback); }

void ConfigurationPanel::on_clean(Callback callback) { clean_ = std::move(callback); }

void ConfigurationPanel::on_show_location(LocationCallback callback) { show_location_ = std::move(callback); }

void ConfigurationPanel::show_log() {
    ui_.log->setPlainText(output_text(log_));
    auto* scroll = ui_.log->verticalScrollBar();
    scroll->setValue(scroll->maximum());
}

}  // namespace agentic_cmake::gui
