#include "gui/condition_dialog.h"

#include <ranges>
#include <string_view>
#include <vector>

#include <QPushButton>

#include <nlohmann/json.hpp>

namespace agentic_cmake::gui {

namespace {

using presets::ConditionType;

std::string joined_lines(const std::vector<std::string>& list) {
    std::string lines;
    for (const std::string& entry : list) {
        lines += (lines.empty() ? "" : "\n") + entry;
    }
    return lines;
}

std::vector<std::string> non_empty_lines(std::string_view lines) {
    std::vector<std::string> list;
    for (const auto line : std::views::split(lines, '\n')) {
        if (!line.empty()) {
            list.emplace_back(std::string_view{line});
        }
    }
    return list;
}

QString text_of(const std::string& text) { return QString::fromStdString(text); }

}  // namespace

ConditionDialogContent condition_dialog_content(const presets::Json& condition) {
    ConditionDialogContent content{.form = std::nullopt, .json_text = presets::condition_text(condition)};
    if (const auto form = presets::condition_form(condition)) {
        content.form = ConditionDialogValues{.type = form->type, .lhs = form->lhs, .rhs = form->rhs,
                                             .string = form->string, .list_lines = joined_lines(form->list),
                                             .regex = form->regex, .value = form->value};
    }
    return content;
}

ConditionFieldsShown condition_fields_shown(ConditionType type) {
    switch (type) {
    case ConditionType::Equals:
    case ConditionType::NotEquals: return {.lhs = true, .rhs = true};
    case ConditionType::InList:
    case ConditionType::NotInList: return {.string = true, .list = true};
    case ConditionType::Matches:
    case ConditionType::NotMatches: return {.string = true, .regex = true};
    case ConditionType::Const: return {.value = true};
    }
    return {};
}

presets::Json condition_from_dialog(const ConditionDialogValues& values) {
    return presets::condition_json({.type = values.type, .lhs = values.lhs, .rhs = values.rhs,
                                    .string = values.string, .list = non_empty_lines(values.list_lines),
                                    .regex = values.regex, .value = values.value});
}

ConditionDialog::ConditionDialog(const presets::Json& condition, QWidget* parent) : QDialog(parent) {
    ui_.setupUi(this);
    for (const ConditionType type : presets::AllConditionTypes) {
        ui_.type->addItem(text_of(std::string{presets::condition_type_name(type)}));
    }
    const auto content = condition_dialog_content(condition);
    editable_ = content.form.has_value();
    ui_.json_text->setPlainText(text_of(content.json_text));
    if (editable_) {
        show_form(*content.form);
    } else {
        ui_.pages->setCurrentWidget(ui_.json_page);
        ui_.buttons->setStandardButtons(QDialogButtonBox::Close);
    }
    connect(ui_.type, &QComboBox::currentIndexChanged, this, [this] { show_fields_of_type(); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

bool ConditionDialog::editable() const { return editable_; }

presets::Json ConditionDialog::condition() const { return condition_from_dialog(values()); }

void ConditionDialog::show_form(const ConditionDialogValues& values) {
    ui_.pages->setCurrentWidget(ui_.form_page);
    ui_.type->setCurrentIndex(static_cast<int>(values.type));
    ui_.lhs->setText(text_of(values.lhs));
    ui_.rhs->setText(text_of(values.rhs));
    ui_.string->setText(text_of(values.string));
    ui_.list->setPlainText(text_of(values.list_lines));
    ui_.regex->setText(text_of(values.regex));
    ui_.value->setChecked(values.value);
    show_fields_of_type();
}

void ConditionDialog::show_fields_of_type() {
    const auto shown = condition_fields_shown(values().type);
    ui_.fields->setRowVisible(ui_.lhs, shown.lhs);
    ui_.fields->setRowVisible(ui_.rhs, shown.rhs);
    ui_.fields->setRowVisible(ui_.string, shown.string);
    ui_.fields->setRowVisible(ui_.list, shown.list);
    ui_.fields->setRowVisible(ui_.regex, shown.regex);
    ui_.fields->setRowVisible(ui_.value, shown.value);
}

ConditionDialogValues ConditionDialog::values() const {
    return {.type = presets::AllConditionTypes.at(static_cast<std::size_t>(std::max(ui_.type->currentIndex(), 0))),
            .lhs = ui_.lhs->text().toStdString(),
            .rhs = ui_.rhs->text().toStdString(),
            .string = ui_.string->text().toStdString(),
            .list_lines = ui_.list->toPlainText().toStdString(),
            .regex = ui_.regex->text().toStdString(),
            .value = ui_.value->isChecked()};
}

}  // namespace agentic_cmake::gui
