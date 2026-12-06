#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include <QDialog>

#include "cmake/block_condition.h"
#include "gui/fwd_decls.h"
#include "model/pending_project.h"
#include "tool/condition_edits.h"
#include "ui_value_condition_dialog.h"

namespace agentic_cmake::gui {

// A declared value of a target whose condition the dialog sets (B14).
struct ValueSubject {
    std::string target{};
    model::SettingCategory category = model::SettingCategory::Sources;
    std::size_t index = 0;
};

// A directory whose add_subdirectory condition the dialog sets (B15).
struct DirectorySubject {
    std::string source_path{};
};

using ConditionSubject = std::variant<ValueSubject, DirectorySubject>;

enum class ConditionMode { Value, Directory };

// What the dialog shows: the chains of the target (none in directory mode), the names of the declared options
// and the current condition, as the request that keeps it (in directory mode: no block or a new block).
struct ValueConditionContent {
    ConditionMode mode = ConditionMode::Value;
    std::vector<cmake::ChainConditions> chains{};
    std::vector<std::string> options{};
    tool::ConditionRequest current{};
};

enum class BlockChoiceKind { None, NewBlock, Branch };

// An entry of the block combo: "None", "New block" or "Branch of block <n> (<if text>)" of the chain `chain`.
struct BlockChoice {
    BlockChoiceKind kind = BlockChoiceKind::None;
    std::size_t chain = 0;
    std::string label{};
};

// An entry of the branch combo, in the order of branch_choices.
enum class BranchChoice { ElseIf, Else };

// The enable and `NOT` check boxes of a term.
struct TermFields {
    bool enabled = false;
    bool negated = false;

    friend bool operator==(const TermFields&, const TermFields&) = default;
};

// The widgets of the form: the index of the block choice, the branch, and each term with its values.
struct ConditionForm {
    std::size_t block = 0;
    BranchChoice branch = BranchChoice::ElseIf;
    TermFields option_term{};
    std::string option{};
    TermFields compiler_term{};
    std::set<cmake::Compiler> compilers{};
    TermFields platform_term{};
    std::set<cmake::Platform> platforms{};
    TermFields configuration_term{};
    std::set<cmake::Configuration> configurations{};
};

// Which parts of the form may be changed.
struct ConditionFieldsEnabled {
    bool branch = false;
    bool terms = false;
    bool configuration = false;

    friend bool operator==(const ConditionFieldsEnabled&, const ConditionFieldsEnabled&) = default;
};

// Whether OK may be pressed, and the error message shown under the form when it may not.
struct ConditionValidation {
    bool ok_enabled = false;
    std::string error{};
};

// The entries of the option combo and the index of the selected one (-1: none).
struct OptionChoices {
    std::vector<std::string> names{};
    int selected = -1;
};

ValueConditionContent condition_content(const model::PendingProject& pending, const ConditionSubject& subject);

// "None", "New block", then one branch choice per chain (none in directory mode).
std::vector<BlockChoice> block_choices(const ValueConditionContent& content);

// The labels of the branch combo: "elseif", "else".
std::vector<std::string> branch_choices();

// The form filled with the current condition of the content.
ConditionForm condition_form(const ValueConditionContent& content);

// The request of the form: only its enabled terms, no configuration term in directory mode.
tool::ConditionRequest condition_request(const ValueConditionContent& content, const ConditionForm& form);

ConditionFieldsEnabled condition_fields_enabled(const ValueConditionContent& content, const ConditionForm& form);

// OK is enabled when set_condition (B14), or set_directory_condition (B15) in directory mode, accepts the
// request; otherwise the error is their refusal.
ConditionValidation condition_validation(const model::PendingProject& pending, const ConditionSubject& subject,
                                         const tool::ConditionRequest& request);

// The condition of a directory request: none for no block, the condition of a new block.
std::optional<cmake::BlockCondition> directory_condition(const tool::ConditionRequest& request);

// The declared options of the pending project, `selected` selected when it is one of them.
OptionChoices option_choices(const model::PendingProject& pending, const std::string& selected);

// Sets the condition of a value of a target, or of a directory; "New option…" creates an option through the
// tools and selects it.
class ValueConditionDialog : public QDialog {
public:
    ValueConditionDialog(tool::ProjectTools& tools, ConditionSubject subject, QWidget* parent = nullptr);

    // The request of the form, for set_condition.
    tool::ConditionRequest request() const;
    // The condition of the form, for set_directory_condition.
    std::optional<cmake::BlockCondition> directory_condition() const;

private:
    void show_form(const ConditionForm& form);
    void show_options(const std::string& selected);
    ConditionForm form() const;
    void update_state();
    void create_option();

    Ui::ValueConditionDialog ui_;
    tool::ProjectTools* tools_;
    ConditionSubject subject_;
    model::PendingProject pending_;
    ValueConditionContent content_;
    std::vector<BlockChoice> choices_;
};

}  // namespace agentic_cmake::gui
