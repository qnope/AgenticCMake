#pragma once

#include <string>
#include <vector>

#include <QDialog>

#include "cmake/cmake_cache.h"
#include "gui/choice_list.h"
#include "gui/fwd_decls.h"
#include "model/cache_variable_choices.h"
#include "ui_cache_variable_dialog.h"

namespace agentic_cmake::gui {

// A cache variable of a preset: an empty type is no type.
struct CacheVariableFields {
    std::string name;
    std::string type;
    std::string value;

    bool operator==(const CacheVariableFields&) const = default;
};

// The state of the cache variable dialog, with no widget: the fields, which value editor
// they give, and whether the user chose the type.
class CacheVariableForm {
public:
    // An empty name, no type and an empty value; the name gives its default type
    // until the user chooses a type.
    static CacheVariableForm add(std::vector<cmake::CacheEntry> cache);
    // The fields of the variable; the name is editable only for an own variable.
    static CacheVariableForm edit(CacheVariableFields fields, bool own, std::vector<cmake::CacheEntry> cache);

    const CacheVariableFields& fields() const;
    std::vector<std::string> name_suggestions() const;
    // "" (no type), BOOL, STRING, PATH, FILEPATH, then the current type when it is another one.
    std::vector<std::string> type_choices() const;
    bool name_editable() const;
    bool ok_enabled() const;

    model::ValueEditor value_editor() const;
    // The items of the value combo box: a current value not among the choices comes first.
    std::vector<ChoiceItem> value_items() const;
    // Whether the value is true for CMake: ON, TRUE, YES, Y or 1, in any case.
    bool value_checked() const;

    void set_name(std::string name);
    void choose_type(std::string type);
    void set_value(std::string value);
    void set_checked(bool checked);

    // The fields given on OK: the name without its surrounding spaces, ON / OFF for a checkbox.
    CacheVariableFields result() const;

private:
    CacheVariableForm(CacheVariableFields fields, bool name_editable, bool type_chosen,
                      std::vector<cmake::CacheEntry> cache);

    std::vector<std::string> value_choices() const;
    void select_first_choice_when_empty();
    void clear_value_the_user_did_not_set();

    CacheVariableFields fields_;
    bool name_editable_ = true;
    bool type_chosen_ = false;
    // Whether the value is the first choice that the form selected, not one the user set.
    bool value_selected_by_form_ = false;
    std::vector<cmake::CacheEntry> cache_;
};

// Asks the name, the type and the value of a cache variable of a preset.
class CacheVariableDialog : public QDialog {
public:
    explicit CacheVariableDialog(CacheVariableForm form, QWidget* parent = nullptr);

    // The fields of the form, as CacheVariableForm::result gives them.
    CacheVariableFields fields() const;

private:
    void fill_name_and_type();
    void show_form();
    void show_value();

    Ui::CacheVariableDialog ui_;
    CacheVariableForm form_;
};

}  // namespace agentic_cmake::gui
