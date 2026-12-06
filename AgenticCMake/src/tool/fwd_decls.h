#pragma once

#include "model/fwd_decls.h"

// The types of tool/, declared without their definitions, and the model types it uses.

namespace agentic_cmake::tool {

// The model types that the edits work on, by their short names.
using model::CallLock;
using model::DeclaringCall;
using model::EditResult;
using model::Directory;
using model::LinkedPackage;
using model::PendingProject;
using model::Project;
using model::SettingCategory;
using model::SettingValue;
using model::Target;
using model::TargetSettings;
using model::TargetType;
using model::ValueEdit;
using model::Visibility;

class Command;
class CommandStack;
class EditSession;
class EditCommand;
class ApplyCommand;
enum class LoadKind;
class ProjectEditing;
struct FileChange;
class WorkingFile;
class ProjectWorkspace;
struct NewTarget;
struct NewProjectFile;
struct PresetsStorage;
class PresetEditor;
class PresetCommand;
class SetVariableCommand;
class ConfigureVariablesCommand;
class VariableEditing;
struct ValueRef;
struct ToolsState;
class ProjectTools;
class TargetTools;
class OptionTools;

}  // namespace agentic_cmake::tool
