#include "model/target_details_model.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>

#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QVariant>

#include "cmake/block_condition.h"
#include "model/project.h"
#include "model/qt_file_kind.h"
#include "model/target_details_merge.h"

namespace agentic_cmake::model {

namespace {

// Every text of the model is translated in the context "TargetDetailsModel"; its literals are marked
// with QT_TRANSLATE_NOOP so that lupdate files them there too.
constexpr const char* Context = "TargetDetailsModel";

QString translated(const char* text) { return QCoreApplication::translate(Context, text); }

std::string translated_string(const char* text) { return translated(text).toStdString(); }

QVariant optional_text(const std::string& text) {
    return text.empty() ? QVariant{} : QVariant{QString::fromStdString(text)};
}

// The keywords of the visibilities, in the order a Visibility cell offers them; shown translated,
// edited as is.
constexpr std::array<std::pair<const char*, Visibility>, 3> VisibilityKeywords{{
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "PUBLIC"), Visibility::Public},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "PRIVATE"), Visibility::Private},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "INTERFACE"), Visibility::Interface},
}};

QVariant visibility_text(Visibility visibility) {
    const auto found =
        std::ranges::find(VisibilityKeywords, visibility, [](const auto& entry) { return entry.second; });
    return found == VisibilityKeywords.end() ? QVariant{} : QVariant{translated(found->first)};
}

std::optional<Visibility> visibility_of(const QString& keyword) {
    const auto found = std::ranges::find(VisibilityKeywords, keyword, [](const auto& entry) { return entry.first; });
    return found == VisibilityKeywords.end() ? std::nullopt : std::optional{found->second};
}

// An interface library accepts only INTERFACE.
QStringList visibility_choices(bool interface_library) {
    QStringList keywords;
    for (const auto& [keyword, visibility] : VisibilityKeywords) {
        if (!interface_library || visibility == Visibility::Interface) {
            keywords.append(keyword);
        }
    }
    return keywords;
}

QVariant lock_reason(const DetailsNode& node) {
    switch (node.lock) {
    case CallLock::Written:
        return translated(
            QT_TRANSLATE_NOOP("TargetDetailsModel", "Written with a variable, a generator expression or a file set"));
    case CallLock::Block:
        return translated(QT_TRANSLATE_NOOP("TargetDetailsModel", "Written under a condition or in a function"));
    case CallLock::OtherFile:
        return translated(QT_TRANSLATE_NOOP("TargetDetailsModel", "Written in another file"));
    case CallLock::None:
        break;
    }
    return {};
}

QVariant node_text(const DetailsNode& node) { return QString::fromStdString(node.text); }

// The edit text of a Value cell is its text, so that its cell editor opens with it.
TargetDetailsModel::Roles roles() {
    return {{Qt::DisplayRole, node_text},
            {Qt::EditRole, node_text},
            {TargetDetailsModel::TargetRole, [](const DetailsNode& node) { return optional_text(node.target); }},
            {Qt::ToolTipRole, lock_reason},
            {Qt::FontRole, [](const DetailsNode& node) { return node.changed ? QVariant{true} : QVariant{}; }}};
}

// A category of values: its title, the values it shows and, for a split of the sources, the Qt kind of
// the sources it keeps. The values of `extra` follow; they have no category and are not editable. With
// `extra_format`, an extra value names a project target and is shown in this format (`%1` is the value).
struct Category {
    const char* title;
    std::vector<SettingValue> TargetSettings::* values;
    SettingCategory id;
    bool links = false;
    std::optional<QtFileKind> kind{};
    std::vector<SettingValue> TargetSettings::* extra = nullptr;
    const char* extra_format = nullptr;
};

constexpr std::array<Category, 10> Categories{{
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Aliases"), &TargetSettings::aliases, SettingCategory::Aliases},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Links"), &TargetSettings::links, SettingCategory::Links, true},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Compile features"), &TargetSettings::compile_features,
     SettingCategory::CompileFeatures},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Compile definitions"), &TargetSettings::compile_definitions,
     SettingCategory::CompileDefinitions},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Include directories"), &TargetSettings::include_directories,
     SettingCategory::IncludeDirectories},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Compile options"), &TargetSettings::compile_options,
     SettingCategory::CompileOptions},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Precompiled headers"), &TargetSettings::precompile_headers,
     SettingCategory::PrecompileHeaders, false, std::nullopt, &TargetSettings::precompile_reuse,
     QT_TRANSLATE_NOOP("TargetDetailsModel", "Reuse from %1")},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Sources"), &TargetSettings::sources, SettingCategory::Sources, false,
     QtFileKind::Other},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Forms"), &TargetSettings::sources, SettingCategory::Sources, false,
     QtFileKind::Form},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Resources"), &TargetSettings::sources, SettingCategory::Sources, false,
     QtFileKind::Resource, &TargetSettings::resources},
}};

// A value row of a category: the value, the settings member that holds it and its index there.
struct CategoryValue {
    const SettingValue& value;
    std::vector<SettingValue> TargetSettings::* values;
    std::size_t index;
};

std::vector<CategoryValue> values_of(const TargetSettings& settings, const Category& category) {
    std::vector<CategoryValue> rows;
    const auto append = [&](std::vector<SettingValue> TargetSettings::* member, std::optional<QtFileKind> kind) {
        const auto& values = settings.*member;
        for (std::size_t index = 0; index < values.size(); ++index) {
            if (!kind || qt_file_kind(values[index].value) == *kind) {
                rows.push_back({values[index], member, index});
            }
        }
    };
    append(category.values, category.kind);
    if (category.extra) {
        append(category.extra, std::nullopt);
    }
    return rows;
}

// What the rows are built from.
struct RowSource {
    const Project& project;
    const TargetDetailsModel::Aliases& aliases;
    // The declared values before the pending edits of a target they changed; none when no value is
    // changed.
    std::optional<TargetSettings> original{};
};

// The name of the project target that a link names, directly or through an alias; empty when none.
std::string linked_target(const Project& project, const TargetDetailsModel::Aliases& aliases,
                          const std::string& link) {
    const auto alias = aliases.find(link);
    const auto target = project.find_target(alias == aliases.end() ? link : alias->second);
    return target && !target->external ? target->name : std::string{};
}

bool has_values(const TargetSettings& settings) {
    return std::ranges::any_of(Categories,
                               [&](const Category& category) { return !values_of(settings, category).empty(); });
}

// The Condition column text of a declared value of a target with these chains.
std::string condition_text(const std::vector<cmake::ChainConditions>& chains, const SettingValue& value) {
    if (value.branch && value.branch->chain < chains.size()) {
        return cmake::condition_column_text(chains[value.branch->chain], value.branch->branch, value.configuration);
    }
    return cmake::condition_column_text({}, std::nullopt, value.configuration);
}

// Adds the row of a value; `declared` names the target whose declared values the row shows.
void add_value(DetailsNode& category_node, const Category& category, const CategoryValue& row,
               const RowSource& source, const Target* declared) {
    const auto& value = row.value;
    const bool formatted = category.extra_format && row.values == category.extra;
    const bool names_target = category.links || formatted;
    auto& node = category_node.add(
        formatted ? translated(category.extra_format).arg(QString::fromStdString(value.value)).toStdString()
                  : value.value,
        value.visibility, names_target ? linked_target(source.project, source.aliases, value.value) : "");
    if (!declared) {
        return;
    }
    node.member = row.values;
    if (row.values == category.values) {
        node.category = category.id;
        node.index = row.index;
    }
    node.lock = value.call.lock;
    node.changed = source.original && !std::ranges::contains((*source.original).*row.values, value);
    node.condition = condition_text(declared->chains, value);
}

// A section with no value gives no row, a category with no value neither; `declared` names the target whose
// declared values it shows.
void add_section(DetailsNode& root, const char* title, const TargetSettings& settings, const RowSource& source,
                 const Target* declared) {
    if (!has_values(settings)) {
        return;
    }
    auto& section = root.add(translated_string(title));
    for (const auto& category : Categories) {
        const auto rows = values_of(settings, category);
        if (rows.empty()) {
            continue;
        }
        auto& category_node = section.add(translated_string(category.title));
        for (const auto& row : rows) {
            add_value(category_node, category, row, source, declared);
        }
    }
}

std::unique_ptr<DetailsNode> root_of(const RowSource& source, std::string_view target_name) {
    auto root = std::make_unique<DetailsNode>(std::string{}, Visibility::None, std::string{}, nullptr);
    const auto target = source.project.find_target(target_name);
    if (!target || target->external) {
        return root;
    }
    add_section(*root, QT_TRANSLATE_NOOP("TargetDetailsModel", "Declared"), target->declared, source, &*target);
    if (target->effective) {
        add_section(*root, QT_TRANSLATE_NOOP("TargetDetailsModel", "Effective"), *target->effective, source, nullptr);
    }
    return root;
}

// The rows of the target in the pending project, its values changed since the loaded project marked.
std::unique_ptr<DetailsNode> root_of(const PendingProject& pending, const Project& loaded,
                                     std::string_view target_name) {
    RowSource source{.project = pending.project, .aliases = pending.project.aliases()};
    if (pending.changed_targets.contains(target_name)) {
        const auto original = loaded.find_target(target_name);
        source.original = original ? original->declared : TargetSettings{};
    }
    return root_of(source, target_name);
}

bool is_interface_library(const Project& project, std::string_view target_name) {
    const auto target = project.find_target(target_name);
    return target && target->type == TargetType::InterfaceLibrary;
}

bool is_editable_target(const Project& project, std::string_view target_name) {
    const auto target = project.find_target(target_name);
    return target && target->editable && !target->external;
}

}  // namespace

DetailsNode::DetailsNode(std::string node_text, Visibility node_visibility, std::string node_target,
                         DetailsNode* parent_node)
    : text(std::move(node_text)), visibility(node_visibility), target(std::move(node_target)), owner(parent_node) {}

DetailsNode& DetailsNode::add(std::string node_text, Visibility node_visibility, std::string node_target) {
    return *nodes.emplace_back(
        std::make_unique<DetailsNode>(std::move(node_text), node_visibility, std::move(node_target), this));
}

TargetDetailsModel::TargetDetailsModel(const Project& project, std::string_view target_name, const Aliases& aliases,
                                       QObject* parent)
    : TreeModel(root_of(RowSource{.project = project, .aliases = aliases}, target_name), roles(), parent) {}

TargetDetailsModel::TargetDetailsModel(const PendingProject& pending, const Project& loaded,
                                       std::string_view target_name, EditFunction edit, QObject* parent)
    : TreeModel(root_of(pending, loaded, target_name), roles(), parent),
      edit_(std::move(edit)),
      target_name_(target_name),
      interface_library_(is_interface_library(pending.project, target_name)),
      editable_target_(is_editable_target(pending.project, target_name)) {}

void TargetDetailsModel::set_pending(const PendingProject& pending, const Project& loaded) {
    interface_library_ = is_interface_library(pending.project, target_name_);
    editable_target_ = is_editable_target(pending.project, target_name_);
    const auto fresh = root_of(pending, loaded, target_name_);
    merge_rows(root(), *fresh, [this](const DetailsNode& row) {
        const auto first = row.model_index();
        emit dataChanged(first, first.siblingAtColumn(ConditionColumn));
    });
}

void TargetDetailsModel::set_read_only(bool read_only) { read_only_ = read_only; }

QModelIndex TargetDetailsModel::index(int row, int column, const QModelIndex& parent) const {
    if (column < 0 || column >= columnCount(parent)) {
        return {};
    }
    const auto first = TreeModel::index(row, ValueColumn, parent);
    return first.isValid() ? createIndex(row, column, first.internalPointer()) : QModelIndex{};
}

int TargetDetailsModel::columnCount(const QModelIndex&) const { return 3; }

QVariant TargetDetailsModel::data(const QModelIndex& index, int role) const {
    if (index.isValid() && index.column() == VisibilityColumn && (role == Qt::DisplayRole || role == Qt::EditRole)) {
        return visibility_text(node(index).visibility);
    }
    if (index.isValid() && index.column() == ConditionColumn) {
        if (role == Qt::DisplayRole) {
            return QString::fromStdString(node(index).condition);
        }
        if (role == ConditionEditableRole) {
            return is_condition_editable(index);
        }
    }
    if (role == ChoicesRole) {
        if (!is_editable(index) || index.column() != VisibilityColumn) {
            return {};
        }
        return visibility_choices(interface_library_);
    }
    return TreeModel::data(index, role);
}

Qt::ItemFlags TargetDetailsModel::flags(const QModelIndex& index) const {
    const auto flags = TreeModel::flags(index);
    return is_editable(index) ? flags | Qt::ItemIsEditable : flags;
}

bool TargetDetailsModel::setData(const QModelIndex& index, const QVariant& value, int role) {
    if (role != Qt::EditRole || !is_editable(index)) {
        return false;
    }
    const auto& row = node(index);
    if (index.column() == ValueColumn) {
        auto text = value.toString().toStdString();
        return text == row.text ||
               forward_edit(QT_TRANSLATE_NOOP("TargetDetailsModel", "Change value"), row, std::move(text));
    }
    const auto visibility = visibility_of(value.toString());
    if (!visibility) {
        return false;
    }
    return *visibility == row.visibility ||
           forward_edit(QT_TRANSLATE_NOOP("TargetDetailsModel", "Change visibility"), row, *visibility);
}

bool TargetDetailsModel::forward_edit(const char* text, const DetailsNode& row,
                                      std::variant<std::string, Visibility> change) {
    return edit_(translated_string(text), ValueEdit{.target = target_name_,
                                                    .category = *row.category,
                                                    .index = row.index,
                                                    .change = std::move(change)});
}

bool TargetDetailsModel::is_editable_value(const QModelIndex& index) const {
    if (!index.isValid() || !edit_ || read_only_) {
        return false;
    }
    const auto& row = node(index);
    // An alias has no visibility to edit.
    const bool has_visibility = row.category != SettingCategory::Aliases;
    return row.category.has_value() && row.lock == CallLock::None &&
           (index.column() == ValueColumn || has_visibility);
}

bool TargetDetailsModel::is_editable(const QModelIndex& index) const {
    return index.column() != ConditionColumn && is_editable_value(index);
}

bool TargetDetailsModel::is_condition_editable(const QModelIndex& index) const {
    return editable_target_ && is_editable_value(index);
}

QVariant TargetDetailsModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }
    switch (section) {
    case ValueColumn:
        return translated(QT_TRANSLATE_NOOP("TargetDetailsModel", "Value"));
    case VisibilityColumn:
        return translated(QT_TRANSLATE_NOOP("TargetDetailsModel", "Visibility"));
    case ConditionColumn:
        return translated(QT_TRANSLATE_NOOP("TargetDetailsModel", "Condition"));
    default:
        return {};
    }
}

}  // namespace agentic_cmake::model
