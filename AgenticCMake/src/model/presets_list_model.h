#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QModelIndex>

#include "model/fwd_decls.h"
#include "model/tree_model.h"
#include "presets/presets_file.h"

namespace agentic_cmake::model {

// One preset of the project: its kind, the preset as its file writes it, and the path of that file.
struct PresetEntry {
    presets::PresetKind kind;
    presets::Preset preset;
    std::filesystem::path file;
};

// A node of the presets list: a kind row (no entry), or a preset row under it (its entry).
struct PresetNode : NodeBase<PresetNode> {
    PresetNode(presets::PresetKind node_kind, std::optional<PresetEntry> node_entry, PresetNode* parent_node);

    std::vector<std::unique_ptr<PresetNode>>& children() { return nodes; }
    const std::vector<std::unique_ptr<PresetNode>>& children() const { return nodes; }
    PresetNode* parent() const { return owner; }

    PresetNode& add(presets::PresetKind node_kind, std::optional<PresetEntry> node_entry);

    presets::PresetKind kind;
    std::optional<PresetEntry> entry;
    // The configure preset the project was configured with.
    bool active = false;
    PresetNode* owner = nullptr;
    std::vector<std::unique_ptr<PresetNode>> nodes;
};

// Read-only tree of the presets: one row per kind that has presets (Configure, Build, Test, Package, Workflow),
// its presets under it in the order of the entries (the caller gives CMakePresets.json first, then each included
// file). A preset shows its displayName, else its name. The model has no Qt Gui, the view styles the rows:
// Qt::ForegroundRole holds true for a hidden preset (grey), Qt::FontRole holds true for the active configure
// preset (bold).
class PresetsListModel : public TreeModel<PresetNode> {
public:
    explicit PresetsListModel(std::vector<PresetEntry> entries, const std::string& active_configure = {});

    // The entry of a preset row, null for a kind row or an invalid index.
    [[nodiscard]] const PresetEntry* entry(const QModelIndex& index) const;

    // The index of the preset of this kind and name, invalid when there is none.
    [[nodiscard]] QModelIndex find_preset(presets::PresetKind kind, const std::string& name) const;
};

}  // namespace agentic_cmake::model
