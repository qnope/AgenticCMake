#pragma once

// The types of gui/ and the Qt classes it uses, declared without their definitions.
class QGraphicsItem;
class QGraphicsRectItem;
class QGraphicsView;
class QPlainTextEdit;
class QSettings;
class QString;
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
struct ChoiceItem;
struct ChoiceList;
struct ColumnWidths;
struct TokenSpan;
enum class CMakeToken;
enum class FolderChoice;
class BuildFolderDialog;
class CMakeFileView;
class CMakeHighlighter;
class DependencyGraphPanel;
class DependencyGraphScene;
class GraphViewNavigation;
class LineNumberGutter;
class MainWindow;
class OpenProjectDialog;
class ProjectTreePanel;
class VariablesPanel;

}  // namespace agentic_cmake::gui
