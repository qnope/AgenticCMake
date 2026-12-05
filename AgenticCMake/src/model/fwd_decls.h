#pragma once

#include <cstddef>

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
struct SettingValue;
struct PackageGuess;
struct NewProjectFile;
struct TargetSettings;
struct DetailsNode;
class TargetDetailsModel;
enum class NodeKind;
struct Directory;
struct Target;
class Project;
struct NodePlacement;
struct ProjectNode;
class ProjectTreeModel;
class VariablesModel;
class Command;
class CommandStack;
class EditSession;
class ProjectEditing;
enum class LoadKind;
class EditCommand;
class ApplyCommand;
struct PresetEntry;
struct PresetNode;
class PresetsListModel;
struct PresetsStorage;
class PresetEditor;
class PresetCommand;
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
