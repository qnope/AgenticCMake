#include "model/target_details_model.h"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

#include <QCoreApplication>
#include <QString>
#include <QVariant>

#include "model/project.h"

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

QVariant visibility_text(Visibility visibility) {
    switch (visibility) {
    case Visibility::Public:
        return translated(QT_TRANSLATE_NOOP("TargetDetailsModel", "PUBLIC"));
    case Visibility::Private:
        return translated(QT_TRANSLATE_NOOP("TargetDetailsModel", "PRIVATE"));
    case Visibility::Interface:
        return translated(QT_TRANSLATE_NOOP("TargetDetailsModel", "INTERFACE"));
    case Visibility::None:
        break;
    }
    return {};
}

TargetDetailsModel::Roles roles() {
    return {{Qt::DisplayRole, [](const DetailsNode& node) { return QVariant{QString::fromStdString(node.text)}; }},
            {TargetDetailsModel::TargetRole, [](const DetailsNode& node) { return optional_text(node.target); }}};
}

struct Category {
    const char* title;
    std::vector<SettingValue> TargetSettings::* values;
    bool links = false;
};

constexpr std::array<Category, 6> Categories{{
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Links"), &TargetSettings::links, true},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Compile features"), &TargetSettings::compile_features},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Compile definitions"), &TargetSettings::compile_definitions},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Include directories"), &TargetSettings::include_directories},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Compile options"), &TargetSettings::compile_options},
    {QT_TRANSLATE_NOOP("TargetDetailsModel", "Sources"), &TargetSettings::sources},
}};

// The name of the project target that a link names, directly or through an alias; empty when none.
std::string linked_target(const Project& project, const TargetDetailsModel::Aliases& aliases,
                          const std::string& link) {
    const auto alias = aliases.find(link);
    const auto target = project.find_target(alias == aliases.end() ? link : alias->second);
    return target && !target->external ? target->name : std::string{};
}

bool has_values(const TargetSettings& settings) {
    return std::ranges::any_of(Categories,
                               [&](const Category& category) { return !(settings.*category.values).empty(); });
}

// A section with no value gives no row.
void add_section(DetailsNode& root, const char* title, const TargetSettings& settings, const Project& project,
                 const TargetDetailsModel::Aliases& aliases) {
    if (!has_values(settings)) {
        return;
    }
    auto& section = root.add(translated_string(title));
    for (const auto& category : Categories) {
        const auto& values = settings.*category.values;
        if (values.empty()) {
            continue;
        }
        auto& category_node = section.add(translated_string(category.title));
        for (const auto& [value, visibility, call] : values) {
            category_node.add(value, visibility, category.links ? linked_target(project, aliases, value) : "");
        }
    }
}

std::unique_ptr<DetailsNode> root_of(const Project& project, std::string_view target_name,
                                     const TargetDetailsModel::Aliases& aliases) {
    auto root = std::make_unique<DetailsNode>(std::string{}, Visibility::None, std::string{}, nullptr);
    const auto target = project.find_target(target_name);
    if (!target || target->external) {
        return root;
    }
    add_section(*root, QT_TRANSLATE_NOOP("TargetDetailsModel", "Declared"), target->declared, project, aliases);
    if (target->effective) {
        add_section(*root, QT_TRANSLATE_NOOP("TargetDetailsModel", "Effective"), *target->effective, project,
                    aliases);
    }
    return root;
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
    : TreeModel(root_of(project, target_name, aliases), roles(), parent) {}

QModelIndex TargetDetailsModel::index(int row, int column, const QModelIndex& parent) const {
    if (column < 0 || column >= columnCount(parent)) {
        return {};
    }
    const auto first = TreeModel::index(row, ValueColumn, parent);
    return first.isValid() ? createIndex(row, column, first.internalPointer()) : QModelIndex{};
}

int TargetDetailsModel::columnCount(const QModelIndex&) const { return 2; }

QVariant TargetDetailsModel::data(const QModelIndex& index, int role) const {
    if (index.isValid() && index.column() == VisibilityColumn && role == Qt::DisplayRole) {
        return visibility_text(node(index).visibility);
    }
    return TreeModel::data(index, role);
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
    default:
        return {};
    }
}

}  // namespace agentic_cmake::model
