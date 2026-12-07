#pragma once

#include <cstddef>
#include <expected>
#include <string>

// The types of model/ and the Qt classes it uses, declared without their definitions.
class QModelIndex;
class QObject;
class QString;
class QVariant;

namespace agentic_cmake::model {

enum class TargetType;
enum class Visibility;
enum class CallLock;
struct DeclaringCall;
struct ChainBranch;
struct SettingValue;
struct PackageGuess;
struct TargetSettings;
enum class QtAuto;
enum class AutoOrigin;
struct TargetAutoSwitch;
struct TargetQtAuto;
enum class ProjectAutoSource;
struct ProjectAutoSwitch;
struct ProjectQtAuto;
enum class QtFileKind;
struct DetailsNode;
class TargetDetailsModel;
enum class NodeKind;
struct Directory;
struct DeclaredOption;
struct OptionRow;
struct Target;
class Project;
struct NodePlacement;
struct ProjectNode;
class ProjectTreeModel;
class VariablesModel;
class CMakeProblemsModel;
enum class SettingCategory;
struct LinkedPackage;
struct LinkedQtModule;
struct PendingProject;
struct ValueEdit;
// The new pending project, or the error message of a refused edit.
using EditResult = std::expected<PendingProject, std::string>;
struct PresetEntry;
struct PresetNode;
class PresetsListModel;
enum class DetailEditor;
struct PresetDetailsNode;
class PresetDetailsModel;

template <class Node>
class NodeBase;
template <class Node>
class TreeModel;
template <class Row, std::size_t ColumnCount>
class TableModel;

}  // namespace agentic_cmake::model
