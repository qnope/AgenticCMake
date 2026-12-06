#include "model/preset_details_model.h"

#include <charconv>
#include <ranges>
#include <string_view>
#include <utility>

#include <QCoreApplication>
#include <QVariant>

#include "model/inherits_choices.h"

namespace agentic_cmake::model {

namespace {

using presets::Json;
using presets::PresetKind;

// Every text of the model is translated in the context "PresetDetailsModel".
constexpr const char* Context = "PresetDetailsModel";

QString translated(const char* text) { return QCoreApplication::translate(Context, text); }

std::vector<presets::Preset> presets_of(const std::vector<PresetEntry>& entries, PresetKind kind) {
    std::vector<presets::Preset> found;
    for (const auto& entry : entries) {
        if (entry.kind == kind) {
            found.push_back(entry.preset);
        }
    }
    return found;
}

QStringList names_of(const std::vector<presets::Preset>& presets) {
    QStringList names;
    for (const auto& preset : presets) {
        names.append(QString::fromStdString(preset.name));
    }
    return names;
}

QString file_if_included(const std::vector<PresetEntry>& entries, PresetKind kind, const std::string& name,
                         const std::filesystem::path& main_file) {
    for (const auto& entry : entries) {
        if (entry.kind == kind && entry.preset.name == name && entry.file != main_file) {
            return QString::fromStdString(entry.file.string());
        }
    }
    return {};
}

std::optional<Json> parsed_integer(const std::string& text) {
    int number = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return Json(number);
}

std::string trimmed(std::string_view text) {
    constexpr std::string_view Blanks = " \t\r\n";
    const auto first = text.find_first_not_of(Blanks);
    if (first == std::string_view::npos) {
        return {};
    }
    return std::string{text.substr(first, text.find_last_not_of(Blanks) - first + 1)};
}

// The entries of `text` separated by ';', trimmed, without the empty ones. A single entry stays a string
// when the field is a string now, as `inherits` may be.
Json parsed_list(const std::string& text, const std::optional<Json>& current) {
    auto list = Json::array();
    for (const auto part : std::views::split(text, ';')) {
        auto entry = trimmed(std::string_view{part.begin(), part.end()});
        if (!entry.empty()) {
            list.push_back(std::move(entry));
        }
    }
    if (list.size() == 1 && current && current->is_string()) {
        return list.front();
    }
    return list;
}

// The new value of the row from a non-empty text; none when the text is refused.
std::optional<Json> parsed_value(const PresetDetailsNode& row, const std::string& text) {
    switch (row.editor) {
    case DetailEditor::Integer:
        return parsed_integer(text);
    case DetailEditor::List:
        return parsed_list(text, row.value);
    default:
        break;
    }
    if (row.value && row.value->is_object() && row.value->contains("value")) {
        auto typed = *row.value;  // keeps the type or strategy next to the value
        typed["value"] = text;
        return typed;
    }
    return Json(text);
}

std::string value_text(const PresetDetailsNode& row) {
    return row.kind == DetailRow::CacheVariable ? cache_value_text(*row.value) : details_value_text(*row.value);
}

// The parents named by the own `inherits` of the row: a string or a list of strings.
std::vector<std::string> parents_of(const PresetDetailsNode& row) {
    if (!row.value || row.inherited) {
        return {};
    }
    if (row.value->is_string()) {
        return {row.value->get<std::string>()};
    }
    std::vector<std::string> parents;
    if (row.value->is_array()) {
        for (const Json& parent : *row.value) {
            if (parent.is_string()) {
                parents.push_back(parent.get<std::string>());
            }
        }
    }
    return parents;
}

QStringList to_qt(const std::vector<std::string>& names) {
    QStringList list;
    for (const auto& name : names) {
        list.append(QString::fromStdString(name));
    }
    return list;
}

bool is_checked(const PresetDetailsNode& row) { return row.value && row.value->is_boolean() && row.value->get<bool>(); }

}  // namespace

PresetDetailsModel::PresetDetailsModel(const std::vector<PresetEntry>& entries, PresetKind kind, std::string name,
                                       const std::filesystem::path& main_file, FieldChangeRequest request,
                                       QObject* parent)
    : TreeModel(preset_details_rows(presets_of(entries, kind), kind, name), {}, parent),
      kind_(kind),
      name_(std::move(name)),
      configure_presets_(names_of(presets_of(entries, PresetKind::Configure))),
      offered_parents_(offered_parents(entries, kind, name_)),
      included_file_(file_if_included(entries, kind, name_, main_file)),
      request_(std::move(request)) {}

void PresetDetailsModel::set_read_only(bool read_only) {
    beginResetModel();
    read_only_ = read_only;
    endResetModel();
}

QString PresetDetailsModel::included_file() const { return included_file_; }

std::vector<CacheVariableMenuItem> PresetDetailsModel::cache_variable_menu(const QModelIndex& index) const {
    if (!index.isValid()) {
        return {};
    }
    return model::cache_variable_menu(node(index), !included_file_.isEmpty(), read_only_);
}

QModelIndex PresetDetailsModel::index(int row, int column, const QModelIndex& parent) const {
    if (column < 0 || column >= columnCount(parent)) {
        return {};
    }
    const auto first = TreeModel::index(row, FieldColumn, parent);
    return first.isValid() ? createIndex(row, column, first.internalPointer()) : QModelIndex{};
}

int PresetDetailsModel::columnCount(const QModelIndex&) const { return 3; }

QVariant PresetDetailsModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid()) {
        return {};
    }
    const auto& row = node(index);
    if (role == Qt::ForegroundRole) {
        return row.inherited ? QVariant{true} : QVariant{};
    }
    if (role == Qt::ToolTipRole) {
        return row.inherited ? QVariant{translated(QT_TRANSLATE_NOOP("PresetDetailsModel", "Inherited from %1")).arg(QString::fromStdString(row.origin))}
                             : QVariant{};
    }
    if (index.column() == FieldColumn) {
        return role == Qt::DisplayRole ? QVariant{QString::fromStdString(row.label)} : QVariant{};
    }
    if (index.column() == TypeColumn) {
        return role == Qt::DisplayRole && row.kind == DetailRow::CacheVariable
                   ? QVariant{QString::fromStdString(row.type)}
                   : QVariant{};
    }
    return value_data(row, role);
}

QVariant PresetDetailsModel::value_data(const PresetDetailsNode& row, int role) const {
    const bool checkbox = row.editor == DetailEditor::Check;
    switch (role) {
    case Qt::DisplayRole:
    case Qt::EditRole:
        return checkbox || !row.value ? QVariant{} : QVariant{QString::fromStdString(value_text(row))};
    case Qt::CheckStateRole:
        return checkbox ? QVariant{static_cast<int>(is_checked(row) ? Qt::Checked : Qt::Unchecked)} : QVariant{};
    case ChoicesRole:
        return row.editor == DetailEditor::Choice ? QVariant{configure_presets_} : QVariant{};
    case InheritsItemsRole:
        return row.editor == DetailEditor::Inherits
                   ? QVariant::fromValue(inherits_items(parents_of(row), offered_parents_))
                   : QVariant{};
    case ParentsRole:
        return row.editor == DetailEditor::Inherits ? QVariant{to_qt(parents_of(row))} : QVariant{};
    default:
        return {};
    }
}

QVariant PresetDetailsModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }
    switch (section) {
    case FieldColumn:
        return translated(QT_TRANSLATE_NOOP("PresetDetailsModel", "Field"));
    case ValueColumn:
        return translated(QT_TRANSLATE_NOOP("PresetDetailsModel", "Value"));
    case TypeColumn:
        return translated(QT_TRANSLATE_NOOP("PresetDetailsModel", "Type"));
    default:
        return {};
    }
}

Qt::ItemFlags PresetDetailsModel::flags(const QModelIndex& index) const {
    const auto flags = TreeModel::flags(index);
    if (!is_editable(index)) {
        return flags;
    }
    return flags | (node(index).editor == DetailEditor::Check ? Qt::ItemIsUserCheckable : Qt::ItemIsEditable);
}

bool PresetDetailsModel::setData(const QModelIndex& index, const QVariant& value, int role) {
    if (!is_editable(index)) {
        return false;
    }
    const auto& row = node(index);
    if (row.editor == DetailEditor::Check) {
        if (role != Qt::CheckStateRole) {
            return false;
        }
        ask_change(row, Json(value.toInt() == Qt::Checked));
        return true;
    }
    if (role != Qt::EditRole) {
        return false;
    }
    if (row.editor == DetailEditor::Inherits) {
        ask_parents_change(row, value.toStringList());
        return true;
    }
    const auto text = value.toString().trimmed().toStdString();
    if (text.empty()) {
        ask_change(row, std::nullopt);
        return true;
    }
    auto parsed = parsed_value(row, text);
    if (!parsed) {
        return false;
    }
    ask_change(row, std::move(parsed));
    return true;
}

bool PresetDetailsModel::is_editable(const QModelIndex& index) const {
    return index.isValid() && index.column() == ValueColumn && !read_only_ && included_file_.isEmpty() &&
           node(index).editor != DetailEditor::None;
}

void PresetDetailsModel::ask_change(const PresetDetailsNode& row, std::optional<Json> value) const {
    const bool own = row.value && !row.inherited;
    if ((!value && !own) || (value && own && *value == *row.value)) {
        return;
    }
    request_(presets::FieldChange{.kind = kind_, .preset = name_, .path = row.path, .value = std::move(value)});
}

void PresetDetailsModel::ask_parents_change(const PresetDetailsNode& row, const QStringList& parents) const {
    std::vector<std::string> names;
    for (const auto& parent : parents) {
        if (auto name = parent.trimmed().toStdString(); !name.empty()) {
            names.push_back(std::move(name));
        }
    }
    if (names != parents_of(row)) {
        ask_change(row, inherits_value(names));
    }
}

}  // namespace agentic_cmake::model
