#include "model/presets_list_model.h"

#include <utility>

#include <QCoreApplication>
#include <QString>
#include <QVariant>

namespace agentic_cmake::model {

namespace {

using presets::PresetKind;

QString kind_label(PresetKind kind) {
    switch (kind) {
    case PresetKind::Configure:
        return QCoreApplication::translate("PresetsListModel", "Configure");
    case PresetKind::Build:
        return QCoreApplication::translate("PresetsListModel", "Build");
    case PresetKind::Test:
        return QCoreApplication::translate("PresetsListModel", "Test");
    case PresetKind::Package:
        return QCoreApplication::translate("PresetsListModel", "Package");
    case PresetKind::Workflow:
        return QCoreApplication::translate("PresetsListModel", "Workflow");
    }
    return {};
}

// The displayName of the preset when it has a non-empty one, else its name.
QString preset_label(const PresetEntry& entry) {
    const auto& fields = entry.preset.fields;
    const auto display_name = fields.find("displayName");
    if (display_name != fields.end() && display_name->is_string()) {
        if (const auto& text = display_name->get_ref<const std::string&>(); !text.empty()) {
            return QString::fromStdString(text);
        }
    }
    return QString::fromStdString(entry.preset.name);
}

bool is_hidden(const PresetNode& node) {
    if (!node.entry) {
        return false;
    }
    const auto& fields = node.entry->preset.fields;
    const auto hidden = fields.find("hidden");
    return hidden != fields.end() && hidden->is_boolean() && hidden->get<bool>();
}

PresetsListModel::Roles roles() {
    return {{Qt::DisplayRole,
             [](const PresetNode& node) {
                 return QVariant{node.entry ? preset_label(*node.entry) : kind_label(node.kind)};
             }},
            {Qt::ForegroundRole, [](const PresetNode& node) { return is_hidden(node) ? QVariant{true} : QVariant{}; }},
            {Qt::FontRole, [](const PresetNode& node) { return node.active ? QVariant{true} : QVariant{}; }}};
}

std::unique_ptr<PresetNode> root_of(std::vector<PresetEntry> entries, const std::string& active_configure) {
    auto root = std::make_unique<PresetNode>(PresetKind::Configure, std::nullopt, nullptr);
    for (const auto kind : presets::AllPresetKinds) {
        PresetNode* kind_node = nullptr;
        for (auto& entry : entries) {
            if (entry.kind != kind) {
                continue;
            }
            if (kind_node == nullptr) {
                kind_node = &root->add(kind, std::nullopt);
            }
            const bool active = kind == PresetKind::Configure && !active_configure.empty() &&
                                entry.preset.name == active_configure;
            kind_node->add(kind, std::move(entry)).active = active;
        }
    }
    return root;
}

}  // namespace

PresetNode::PresetNode(PresetKind node_kind, std::optional<PresetEntry> node_entry, PresetNode* parent_node)
    : kind(node_kind), entry(std::move(node_entry)), owner(parent_node) {}

PresetNode& PresetNode::add(PresetKind node_kind, std::optional<PresetEntry> node_entry) {
    return *nodes.emplace_back(std::make_unique<PresetNode>(node_kind, std::move(node_entry), this));
}

PresetsListModel::PresetsListModel(std::vector<PresetEntry> entries, const std::string& active_configure)
    : TreeModel(root_of(std::move(entries), active_configure), roles()) {}

const PresetEntry* PresetsListModel::entry(const QModelIndex& index) const {
    if (!index.isValid()) {
        return nullptr;
    }
    const auto& found = node(index).entry;
    return found ? &*found : nullptr;
}

QModelIndex PresetsListModel::find_preset(PresetKind kind, const std::string& name) const {
    return find([&](const PresetNode& node) {
        return node.entry && node.entry->kind == kind && node.entry->preset.name == name;
    });
}

}  // namespace agentic_cmake::model
