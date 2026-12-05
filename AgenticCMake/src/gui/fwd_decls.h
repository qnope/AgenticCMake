#pragma once

// The types of gui/ and the Qt classes it uses, declared without their definitions.
class QAbstractItemModel;
class QAbstractItemView;
class QComboBox;
class QGraphicsItem;
class QGraphicsRectItem;
class QGraphicsView;
class QItemSelectionModel;
class QMenu;
class QModelIndex;
class QPlainTextEdit;
class QSettings;
class QString;
class QStyle;
class QStyleOptionViewItem;
class QTextDocument;
class QWidget;

namespace agentic_cmake::gui {

struct Color;
struct Palette;
struct NodeBox;
struct FileText;
struct FileLocation;
struct ThemeEntry;
struct ThemeMenu;
struct OpenProjectCheck;
struct NewProjectCheck;
struct ProjectFolders;
struct LinkPackageFields;
struct NewTargetFields;
struct NewTargetValidation;
struct ChoiceItem;
struct ChoiceList;
struct ConditionDialogValues;
struct ConditionDialogContent;
struct ConditionFieldsShown;
struct ColumnWidths;
struct TokenSpan;
struct TargetHeader;
struct AddEntry;
struct LinkCandidate;
struct ValueRef;
struct EditControls;
struct EditActions;
struct TreeMenuEntry;
struct OutputLog;
struct NewPresetContext;
struct NewPresetValidation;
struct PresetSelection;
struct PresetsMode;
struct PresetButtons;
struct PresetsFileState;
struct PresetsPanelState;
enum class TreeAction;
enum class LinkKind;
enum class CMakeToken;
enum class FolderChoice;
enum class EditorKind;
class BuildFolderDialog;
class CMakeFileView;
class ConditionDialog;
class CMakeHighlighter;
class DependencyGraphPanel;
class DependencyGraphScene;
class GraphViewNavigation;
class LinkPackageDialog;
class LineNumberGutter;
class MainWindow;
class NewPresetDialog;
class NewProjectDialog;
class OutputPanel;
class PresetDelegate;
class PresetDetailsPanel;
class PresetsPanel;
class NewTargetDialog;
class OpenProjectDialog;
class ProjectTreePanel;
class TargetDetailsPanel;
class TargetSelectionLink;
class VariableDelegate;
class VisibilityDelegate;
class VariablesPanel;

}  // namespace agentic_cmake::gui
