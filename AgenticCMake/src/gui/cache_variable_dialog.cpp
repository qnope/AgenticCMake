#include "gui/cache_variable_dialog.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>
#include <utility>

#include <QCompleter>
#include <QPushButton>
#include <QSignalBlocker>

namespace agentic_cmake::gui {

namespace {

constexpr std::array<std::string_view, 5> TypeChoices{"", "BOOL", "STRING", "PATH", "FILEPATH"};

std::string upper(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

bool is_cmake_true(const std::string& value) {
    constexpr std::array<std::string_view, 5> TrueValues{"ON", "TRUE", "YES", "Y", "1"};
    return std::ranges::contains(TrueValues, upper(value));
}

std::string trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

QString text_of(const std::string& text) { return QString::fromStdString(text); }

}  // namespace

CacheVariableForm::CacheVariableForm(CacheVariableFields fields, bool name_editable, bool type_chosen,
                                     std::vector<cmake::CacheEntry> cache)
    : fields_(std::move(fields)), name_editable_(name_editable), type_chosen_(type_chosen), cache_(std::move(cache)) {}

CacheVariableForm CacheVariableForm::add(std::vector<cmake::CacheEntry> cache) {
    return {{}, true, false, std::move(cache)};
}

CacheVariableForm CacheVariableForm::edit(CacheVariableFields fields, bool own, std::vector<cmake::CacheEntry> cache) {
    return {std::move(fields), own, true, std::move(cache)};
}

const CacheVariableFields& CacheVariableForm::fields() const { return fields_; }

std::vector<std::string> CacheVariableForm::name_suggestions() const {
    return model::cache_variable_suggestions(cache_);
}

std::vector<std::string> CacheVariableForm::type_choices() const {
    std::vector<std::string> choices(TypeChoices.begin(), TypeChoices.end());
    if (!std::ranges::contains(choices, fields_.type)) {
        choices.push_back(fields_.type);
    }
    return choices;
}

bool CacheVariableForm::name_editable() const { return name_editable_; }

bool CacheVariableForm::ok_enabled() const { return !trimmed(fields_.name).empty(); }

model::ValueEditor CacheVariableForm::value_editor() const {
    return model::cache_variable_editor(value_choices(), fields_.type);
}

std::vector<ChoiceItem> CacheVariableForm::value_items() const { return choice_items(value_choices(), fields_.value); }

bool CacheVariableForm::value_checked() const { return is_cmake_true(fields_.value); }

void CacheVariableForm::set_name(std::string name) {
    fields_.name = std::move(name);
    if (!type_chosen_) {
        fields_.type = model::default_cache_variable_type(trimmed(fields_.name), cache_).value_or("");
    }
    clear_value_the_user_did_not_set();
    select_first_choice_when_empty();
}

void CacheVariableForm::choose_type(std::string type) {
    fields_.type = std::move(type);
    type_chosen_ = true;
    select_first_choice_when_empty();
}

void CacheVariableForm::set_value(std::string value) {
    fields_.value = std::move(value);
    value_selected_by_form_ = false;
}

void CacheVariableForm::set_checked(bool checked) {
    fields_.value = checked ? "ON" : "OFF";
    value_selected_by_form_ = false;
}

CacheVariableFields CacheVariableForm::result() const {
    const bool check_box = value_editor() == model::ValueEditor::CheckBox;
    return {.name = trimmed(fields_.name),
            .type = fields_.type,
            .value = check_box ? (value_checked() ? "ON" : "OFF") : fields_.value};
}

// A combo of choices shows no empty value: an empty value becomes the first choice.
void CacheVariableForm::select_first_choice_when_empty() {
    const auto choices = value_choices();
    if (fields_.value.empty() && !choices.empty()) {
        fields_.value = choices.front();
        value_selected_by_form_ = true;
    }
}

// A name the user only passes through while typing leaves no value behind.
void CacheVariableForm::clear_value_the_user_did_not_set() {
    if (value_selected_by_form_) {
        fields_.value.clear();
        value_selected_by_form_ = false;
    }
}

std::vector<std::string> CacheVariableForm::value_choices() const {
    return model::cache_variable_choices(trimmed(fields_.name), cache_);
}

CacheVariableDialog::CacheVariableDialog(CacheVariableForm form, QWidget* parent)
    : QDialog(parent), form_(std::move(form)) {
    ui_.setupUi(this);
    fill_name_and_type();
    // Inline completion would set the name to a suggestion the user only passes through.
    ui_.name->completer()->setCompletionMode(QCompleter::PopupCompletion);
    connect(ui_.name, &QComboBox::currentTextChanged, this, [this](const QString& name) {
        form_.set_name(name.toStdString());
        show_form();
    });
    connect(ui_.type, &QComboBox::activated, this, [this](int index) {
        form_.choose_type(ui_.type->itemData(index).toString().toStdString());
        show_form();
    });
    connect(ui_.value_choices, &QComboBox::activated, this, [this](int index) {
        form_.set_value(ui_.value_choices->itemText(index).toStdString());
    });
    connect(ui_.value_check, &QCheckBox::toggled, this, [this](bool checked) { form_.set_checked(checked); });
    connect(ui_.value_text, &QLineEdit::textEdited, this,
            [this](const QString& text) { form_.set_value(text.toStdString()); });
    connect(ui_.buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui_.buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    show_form();
}

CacheVariableFields CacheVariableDialog::fields() const { return form_.result(); }

void CacheVariableDialog::fill_name_and_type() {
    const QSignalBlocker blocker(ui_.name);
    for (const auto& name : form_.name_suggestions()) {
        ui_.name->addItem(text_of(name));
    }
    ui_.name->setEditText(text_of(form_.fields().name));
    ui_.name->setEnabled(form_.name_editable());
}

// Shows the type and the value editor of the form, and enables OK when the name is not empty.
void CacheVariableDialog::show_form() {
    const QSignalBlocker blocker(ui_.type);
    ui_.type->clear();
    for (const auto& type : form_.type_choices()) {
        ui_.type->addItem(type.empty() ? tr("(none)") : text_of(type), text_of(type));
    }
    ui_.type->setCurrentIndex(ui_.type->findData(text_of(form_.fields().type)));
    show_value();
    ui_.buttons->button(QDialogButtonBox::Ok)->setEnabled(form_.ok_enabled());
}

void CacheVariableDialog::show_value() {
    const QSignalBlocker choices_blocker(ui_.value_choices);
    const QSignalBlocker check_blocker(ui_.value_check);
    switch (form_.value_editor()) {
    case model::ValueEditor::ComboBox: {
        ui_.value_choices->clear();
        const auto items = form_.value_items();
        for (const auto& item : items) {
            ui_.value_choices->addItem(text_of(item.text));
        }
        const auto checked = std::ranges::find(items, true, &ChoiceItem::checked);
        ui_.value_choices->setCurrentIndex(static_cast<int>(checked - items.begin()));
        ui_.value_pages->setCurrentWidget(ui_.choices_page);
        break;
    }
    case model::ValueEditor::CheckBox:
        ui_.value_check->setChecked(form_.value_checked());
        ui_.value_pages->setCurrentWidget(ui_.check_page);
        break;
    case model::ValueEditor::LineEdit:
        ui_.value_text->setText(text_of(form_.fields().value));
        ui_.value_pages->setCurrentWidget(ui_.text_page);
        break;
    }
}

}  // namespace agentic_cmake::gui
