// The widget of the value condition dialog; its logic is in the pure functions of value_condition_dialog.cpp.
#include <algorithm>
#include <set>
#include <utility>
#include <vector>

#include <QPushButton>

#include "gui/option_dialog.h"
#include "gui/value_condition_dialog.h"
#include "tool/project_tools.h"

namespace agentic_cmake::gui {

namespace {

template <typename Value>
using CheckBoxes = std::vector<std::pair<Value, QCheckBox*>>;

template <typename Value>
std::set<Value> checked(const CheckBoxes<Value>& boxes) {
    std::set<Value> values;
    for (const auto& [value, box] : boxes) {
        if (box->isChecked()) {
            values.insert(value);
        }
    }
    return values;
}

template <typename Value>
void check(const CheckBoxes<Value>& boxes, const std::set<Value>& values) {
    for (const auto& [value, box] : boxes) {
        box->setChecked(values.contains(value));
    }
}

TermFields term_fields(const QCheckBox* enabled, const QCheckBox* negated) {
    return {.enabled = enabled->isChecked(), .negated = negated->isChecked()};
}

void show_term(QCheckBox* enabled, QCheckBox* negated, const TermFields& fields) {
    enabled->setChecked(fields.enabled);
    negated->setChecked(fields.negated);
}

CheckBoxes<cmake::Compiler> compiler_boxes(const Ui::ValueConditionDialog& ui) {
    using cmake::Compiler;
    return {{Compiler::Msvc, ui.compiler_msvc},
            {Compiler::Gnu, ui.compiler_gnu},
            {Compiler::Clang, ui.compiler_clang},
            {Compiler::AppleClang, ui.compiler_apple_clang},
            {Compiler::IntelLlvm, ui.compiler_intel_llvm}};
}

CheckBoxes<cmake::Platform> platform_boxes(const Ui::ValueConditionDialog& ui) {
    using cmake::Platform;
    return {{Platform::Windows, ui.platform_windows},
            {Platform::Apple, ui.platform_macos},
            {Platform::Linux, ui.platform_linux}};
}

CheckBoxes<cmake::Configuration> configuration_boxes(const Ui::ValueConditionDialog& ui) {
    using cmake::Configuration;
    return {{Configuration::Debug, ui.configuration_debug},
            {Configuration::Release, ui.configuration_release},
            {Configuration::RelWithDebInfo, ui.configuration_rel_with_deb_info},
            {Configuration::MinSizeRel, ui.configuration_min_size_rel}};
}

}  // namespace

ValueConditionDialog::ValueConditionDialog(tool::ProjectTools& tools, ConditionSubject subject, QWidget* parent)
    : QDialog(parent), tools_(&tools), subject_(std::move(subject)), pending_(tools.project().value_or({})),
      content_(condition_content(pending_, subject_)), choices_(block_choices(content_)) {
    ui_.setupUi(this);
    for (const auto& choice : choices_) {
        ui_.block->addItem(QString::fromStdString(choice.label));
    }
    for (const auto& branch : branch_choices()) {
        ui_.branch->addItem(QString::fromStdString(branch));
    }
    const bool value_mode = content_.mode == ConditionMode::Value;
    ui_.configuration_enabled->setVisible(value_mode);
    ui_.configuration_row->setVisible(value_mode);
    show_form(condition_form(content_));
    for (auto* box : findChildren<QCheckBox*>()) {
        connect(box, &QCheckBox::toggled, this, [this] { update_state(); });
    }
    for (auto* combo : {ui_.block, ui_.branch, ui_.option}) {
        connect(combo, &QComboBox::currentIndexChanged, this, [this] { update_state(); });
    }
    connect(ui_.new_option, &QPushButton::clicked, this, [this] { create_option(); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    update_state();
}

tool::ConditionRequest ValueConditionDialog::request() const { return condition_request(content_, form()); }

std::optional<cmake::BlockCondition> ValueConditionDialog::directory_condition() const {
    return gui::directory_condition(request());
}

void ValueConditionDialog::show_form(const ConditionForm& form) {
    ui_.block->setCurrentIndex(static_cast<int>(form.block));
    ui_.branch->setCurrentIndex(form.branch == BranchChoice::ElseIf ? 0 : 1);
    show_options(form.option);
    show_term(ui_.option_enabled, ui_.option_negated, form.option_term);
    show_term(ui_.compiler_enabled, ui_.compiler_negated, form.compiler_term);
    check(compiler_boxes(ui_), form.compilers);
    show_term(ui_.platform_enabled, ui_.platform_negated, form.platform_term);
    check(platform_boxes(ui_), form.platforms);
    show_term(ui_.configuration_enabled, ui_.configuration_negated, form.configuration_term);
    check(configuration_boxes(ui_), form.configurations);
}

void ValueConditionDialog::show_options(const std::string& selected) {
    const auto choices = option_choices(pending_, selected);
    ui_.option->clear();
    for (const auto& name : choices.names) {
        ui_.option->addItem(QString::fromStdString(name));
    }
    ui_.option->setCurrentIndex(choices.selected);
}

ConditionForm ValueConditionDialog::form() const {
    return {.block = static_cast<std::size_t>(std::max(ui_.block->currentIndex(), 0)),
            .branch = ui_.branch->currentIndex() == 1 ? BranchChoice::Else : BranchChoice::ElseIf,
            .option_term = term_fields(ui_.option_enabled, ui_.option_negated),
            .option = ui_.option->currentText().toStdString(),
            .compiler_term = term_fields(ui_.compiler_enabled, ui_.compiler_negated),
            .compilers = checked(compiler_boxes(ui_)),
            .platform_term = term_fields(ui_.platform_enabled, ui_.platform_negated),
            .platforms = checked(platform_boxes(ui_)),
            .configuration_term = term_fields(ui_.configuration_enabled, ui_.configuration_negated),
            .configurations = checked(configuration_boxes(ui_))};
}

void ValueConditionDialog::update_state() {
    const auto current = form();
    const auto enabled = condition_fields_enabled(content_, current);
    ui_.branch->setEnabled(enabled.branch);
    for (auto* term : {ui_.option_enabled, ui_.compiler_enabled, ui_.platform_enabled}) {
        term->setEnabled(enabled.terms);
    }
    ui_.option_row->setEnabled(enabled.terms && current.option_term.enabled);
    ui_.new_option->setEnabled(enabled.terms);
    ui_.compiler_row->setEnabled(enabled.terms && current.compiler_term.enabled);
    ui_.platform_row->setEnabled(enabled.terms && current.platform_term.enabled);
    ui_.configuration_row->setEnabled(enabled.configuration && current.configuration_term.enabled);
    const auto validation = condition_validation(pending_, subject_, condition_request(content_, current));
    ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(validation.ok_enabled);
    ui_.error->setText(QString::fromStdString(validation.error));
}

// Opens the option dialog, pushes the option through the tools and selects it in the option combo.
void ValueConditionDialog::create_option() {
    OptionDialog dialog(pending_, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const auto option = dialog.request();
    if (const auto pushed = tools_->create_option(option); !pushed) {
        ui_.error->setText(QString::fromStdString(pushed.error()));
        return;
    }
    pending_ = tools_->project().value_or(pending_);
    content_.options = option_choices(pending_, option.name).names;
    show_options(option.name);
    ui_.option_enabled->setChecked(true);
    update_state();
}
}  // namespace agentic_cmake::gui
