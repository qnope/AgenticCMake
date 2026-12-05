#pragma once

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QString>

#include "model/preset_details_model.h"
#include "model/presets_list_model.h"
#include "presets/preset_edits.h"
#include "presets/presets_file.h"

// The helpers shared by the tests of the preset details model.
namespace agentic_cmake::model::preset_details_test {

using presets::FieldChange;
using presets::Json;
using presets::Preset;
using presets::PresetKind;

inline const std::filesystem::path MainFile{"/dev/app/CMakePresets.json"};
inline const std::filesystem::path IncludedFile{"/dev/app/cmake/more.json"};

inline PresetEntry entry(PresetKind kind, const std::string& name, Json fields = Json::object(),
                         std::filesystem::path file = MainFile) {
    fields["name"] = name;
    return PresetEntry{.kind = kind, .preset = Preset{.name = name, .fields = std::move(fields)}, .file = file};
}

// A model of one preset that records the field changes it asks.
struct Details {
    Details(std::vector<PresetEntry> entries, PresetKind kind, const std::string& name)
        : model{std::move(entries), kind, name, MainFile,
                [this](const FieldChange& change) { changes.push_back(change); }} {}

    std::vector<FieldChange> changes;
    PresetDetailsModel model;
};

inline std::vector<QString> labels(const PresetDetailsModel& model, const QModelIndex& parent = {}) {
    std::vector<QString> texts;
    for (int row = 0; row < model.rowCount(parent); ++row) {
        texts.push_back(model.data(model.index(row, PresetDetailsModel::FieldColumn, parent)).toString());
    }
    return texts;
}

// The Value cell of the row whose Field cell is `label`, under `parent`; invalid when none.
inline QModelIndex value_of(const PresetDetailsModel& model, const QString& label, const QModelIndex& parent = {}) {
    for (int row = 0; row < model.rowCount(parent); ++row) {
        if (model.data(model.index(row, PresetDetailsModel::FieldColumn, parent)).toString() == label) {
            return model.index(row, PresetDetailsModel::ValueColumn, parent);
        }
    }
    return {};
}

inline QString text(const PresetDetailsModel& model, const QModelIndex& index) { return model.data(index).toString(); }

inline bool any_cell_editable_or_checkable(const PresetDetailsModel& model, const QModelIndex& parent = {}) {
    for (int row = 0; row < model.rowCount(parent); ++row) {
        for (int column = 0; column < model.columnCount(parent); ++column) {
            const auto cell = model.index(row, column, parent);
            if (model.flags(cell).testAnyFlags(Qt::ItemIsEditable | Qt::ItemIsUserCheckable)) {
                return true;
            }
        }
        if (any_cell_editable_or_checkable(model, model.index(row, 0, parent))) {
            return true;
        }
    }
    return false;
}

inline const std::vector<QString> CommonRows{"name", "displayName", "hidden", "inherits", "environment", "condition"};

inline std::vector<QString> common_rows_and(std::vector<QString> kind_rows) {
    auto rows = CommonRows;
    rows.insert(rows.end(), kind_rows.begin(), kind_rows.end());
    return rows;
}

inline std::vector<PresetEntry> build_presets() {
    return {entry(PresetKind::Configure, "debug"), entry(PresetKind::Configure, "release"),
            entry(PresetKind::Build, "base", Json{{"jobs", 4}, {"configurePreset", "debug"}}),
            entry(PresetKind::Build, "dev", Json{{"inherits", "base"}, {"targets", Json::array({"app", "lib"})}})};
}

}  // namespace agentic_cmake::model::preset_details_test
