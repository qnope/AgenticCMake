#include <gtest/gtest.h>

#include <QAbstractItemModel>
#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QGraphicsItem>
#include <QGraphicsRectItem>
#include <QGraphicsView>
#include <QHeaderView>
#include <QPen>
#include <QItemSelectionModel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QTableView>
#include <QTimer>
#include <QTreeView>

#include <chrono>
#include <expected>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <optional>
#include <string>

#include "test_application.h"

import agentic_cmake.model.project;
import agentic_cmake.model.project_loader;
import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.gui.main_window;
import agentic_cmake.gui.project_tree_panel;
import agentic_cmake.gui.dependency_graph_panel;
import agentic_cmake.gui.cmake_file_view;

using namespace agentic_cmake;
using gui::MainWindow;

namespace {

namespace fs = std::filesystem;

void write(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream{path} << text;
}

model::LoadedProject loaded_project() {
    model::Project project{
        {model::Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
         model::Directory{.source_path = "libs/math", .parent = 0, .targets = {"math"}}},
        {model::Target{.name = "app", .type = model::TargetType::Executable, .directory = 0,
                       .dependencies = {"math"}, .definition_file = "CMakeLists.txt", .definition_line = 3},
         model::Target{.name = "math", .type = model::TargetType::StaticLibrary, .directory = 1,
                       .definition_file = "libs/math/CMakeLists.txt", .definition_line = 2}}};
    return {.project = std::move(project),
            .cache = {cmake::CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug"}},
            .build_folder = "build"};
}

bool wait_until(const std::function<bool()>& done) {
    QElapsedTimer timer;
    timer.start();
    while (!done() && timer.elapsed() < 10000) {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return done();
}

class MainWindowTest : public ::testing::Test {
protected:
    void SetUp() override {
        source = fs::temp_directory_path() / ("MyEngine_" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) +
                                              ::testing::UnitTest::GetInstance()->current_test_info()->name());
        fs::remove_all(source);
        write(source / "CMakeLists.txt", "project(MyEngine)\nadd_subdirectory(libs/math)\nadd_executable(app main.cpp)\n");
        write(source / "libs/math/CMakeLists.txt", "# math\nadd_library(math math.cpp)\n");
    }
    void TearDown() override { fs::remove_all(source); }

    static gui::LoadResult succeed(const fs::path&, const std::optional<fs::path>&) { return loaded_project(); }

    void open_loaded(MainWindow& window) {
        window.open_project(source, std::nullopt);
        ASSERT_TRUE(wait_until([&] { return window.windowTitle().contains("MyEngine"); }));
    }

    QTreeView& tree(MainWindow& window) { return *window.tree_panel().findChild<QTreeView*>(); }

    QApplication& application = test_application();
    fs::path source;
};

}  // namespace

TEST_F(MainWindowTest, ALoadedProjectFillsEveryPanel) {
    MainWindow window{&succeed};
    open_loaded(window);
    EXPECT_TRUE(window.windowTitle().contains(QString::fromStdString(source.filename().string())));
    EXPECT_EQ(tree(window).model()->rowCount(), 1);
    EXPECT_EQ(window.graph_panel().scene().nodes().size(), 2u);
    auto* table = window.variables_panel().findChild<QTableView*>();
    ASSERT_EQ(table->model()->rowCount(), 1);
    EXPECT_EQ(table->model()->index(0, 0).data().toString(), "CMAKE_BUILD_TYPE");
    EXPECT_TRUE(window.file_view().text().startsWith("project(MyEngine)"));
}

TEST_F(MainWindowTest, TreeIsLeftAndGraphIsAboveVariablesOnTheRight) {
    MainWindow window{&succeed};
    window.resize(1200, 800);
    window.show();
    auto dock_of = [](QWidget* widget) {
        while (widget && !qobject_cast<QDockWidget*>(widget)) widget = widget->parentWidget();
        return qobject_cast<QDockWidget*>(widget);
    };
    auto* tree_d = dock_of(&window.tree_panel());
    auto* graph_d = dock_of(&window.graph_panel());
    auto* variables_d = dock_of(&window.variables_panel());
    ASSERT_TRUE(tree_d && graph_d && variables_d);
    EXPECT_EQ(window.dockWidgetArea(tree_d), Qt::LeftDockWidgetArea);
    EXPECT_EQ(window.dockWidgetArea(graph_d), Qt::RightDockWidgetArea);
    EXPECT_EQ(window.dockWidgetArea(variables_d), Qt::RightDockWidgetArea);
    QApplication::processEvents();
    EXPECT_LT(graph_d->geometry().bottom(), variables_d->geometry().top());
}

TEST_F(MainWindowTest, FileMenuHasOpenAndQuit) {
    MainWindow window{&succeed};
    QStringList texts;
    for (auto* menu : window.menuBar()->findChildren<QMenu*>()) {
        for (auto* action : menu->actions()) texts << action->text().remove('&');
    }
    EXPECT_TRUE(texts.contains(QString::fromUtf8("Open…")));
    EXPECT_TRUE(texts.contains("Quit"));
}

TEST_F(MainWindowTest, StatusBarSaysConfiguringWhileTheEventLoopRuns) {
    std::promise<void> release;
    auto released = release.get_future().share();
    MainWindow window{[released](const fs::path&, const std::optional<fs::path>&) -> gui::LoadResult {
        released.wait();
        return loaded_project();
    }};
    window.open_project(source, std::nullopt);
    EXPECT_EQ(window.statusBar()->currentMessage(), QString::fromUtf8("Configuring…"));
    bool ticked = false;
    QTimer::singleShot(0, [&] { ticked = true; });
    EXPECT_TRUE(wait_until([&] { return ticked; }));
    release.set_value();
    EXPECT_TRUE(wait_until([&] { return window.windowTitle().contains("MyEngine"); }));
    EXPECT_TRUE(window.statusBar()->currentMessage().isEmpty());
}

TEST_F(MainWindowTest, AFailingLoadShowsAnErrorAndKeepsThePreviousProject) {
    bool fail = false;
    MainWindow window{[&fail](const fs::path&, const std::optional<fs::path>&) -> gui::LoadResult {
        if (fail) return std::unexpected(std::string{"CMake Error at CMakeLists.txt:2: broken"});
        return loaded_project();
    }};
    open_loaded(window);
    const auto title = window.windowTitle();
    fail = true;
    window.open_project(source, std::nullopt);
    QMessageBox* box = nullptr;
    ASSERT_TRUE(wait_until([&] { return (box = window.findChild<QMessageBox*>()) != nullptr; }));
    EXPECT_TRUE(box->text().contains("CMake Error at CMakeLists.txt:2: broken") ||
                box->detailedText().contains("CMake Error at CMakeLists.txt:2: broken") ||
                box->informativeText().contains("CMake Error at CMakeLists.txt:2: broken"));
    EXPECT_EQ(window.windowTitle(), title);
    EXPECT_EQ(window.graph_panel().scene().nodes().size(), 2u);
    EXPECT_EQ(tree(window).model()->rowCount(), 1);
}

TEST_F(MainWindowTest, SelectingADirectoryShowsItsCMakeListsFromTheTop) {
    MainWindow window{&succeed};
    open_loaded(window);
    const auto root = tree(window).model()->index(0, 0);
    tree(window).selectionModel()->setCurrentIndex(tree(window).model()->index(0, 0, root),
                                                   QItemSelectionModel::ClearAndSelect);
    EXPECT_TRUE(window.file_view().text().startsWith("# math"));
    EXPECT_TRUE(window.file_view().is_line_visible(1));
}

TEST_F(MainWindowTest, SelectingATargetInTheTreeSelectsItsNodeAndShowsItsLine) {
    MainWindow window{&succeed};
    open_loaded(window);
    const auto root = tree(window).model()->index(0, 0);
    const auto math_dir = tree(window).model()->index(0, 0, root);
    tree(window).selectionModel()->setCurrentIndex(tree(window).model()->index(0, 0, math_dir),
                                                   QItemSelectionModel::ClearAndSelect);
    auto& scene = window.graph_panel().scene();
    ASSERT_EQ(scene.selectedItems().size(), 1);
    EXPECT_EQ(scene.name_of(scene.selectedItems().front()), "math");
    EXPECT_TRUE(window.file_view().text().startsWith("# math"));
    EXPECT_EQ(window.file_view().highlighted_line(), 2);
}

TEST_F(MainWindowTest, ClickingAGraphNodeSelectsItInTheTreeAndShowsItsLine) {
    MainWindow window{&succeed};
    open_loaded(window);
    auto& scene = window.graph_panel().scene();
    scene.clearSelection();
    scene.node("app")->setSelected(true);
    EXPECT_EQ(tree(window).currentIndex().data().toString(), "app");
    EXPECT_TRUE(window.file_view().text().startsWith("project(MyEngine)"));
    EXPECT_EQ(window.file_view().highlighted_line(), 3);
}

namespace {

gui::LoadResult chain_project(const fs::path&, const std::optional<fs::path>&) {
    model::Project project{
        {model::Directory{.source_path = ".", .targets = {"app", "core", "utils", "base"}}},
        {model::Target{.name = "app", .type = model::TargetType::Executable, .directory = 0,
                       .dependencies = {"core"}, .definition_file = "CMakeLists.txt", .definition_line = 3},
         model::Target{.name = "core", .type = model::TargetType::StaticLibrary, .directory = 0,
                       .dependencies = {"utils"}, .definition_file = "CMakeLists.txt", .definition_line = 1},
         model::Target{.name = "utils", .type = model::TargetType::StaticLibrary, .directory = 0,
                       .dependencies = {"base"}, .definition_file = "CMakeLists.txt", .definition_line = 1},
         model::Target{.name = "base", .type = model::TargetType::StaticLibrary, .directory = 0,
                       .definition_file = "CMakeLists.txt", .definition_line = 1}}};
    return model::LoadedProject{
        .project = std::move(project),
        .cache = {cmake::CacheEntry{.name = "CMAKE_CXX_COMPILER_LAUNCHER_FOR_SOMETHING_LONG", .type = "FILEPATH",
                                    .value = "/Applications/Xcode.app/Contents/Developer/usr/bin/clang++"},
                  cmake::CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug"}},
        .build_folder = "build"};
}

}  // namespace

TEST_F(MainWindowTest, AtNormalSizeEveryVariablesColumnIsVisible) {
    MainWindow window{&chain_project};
    window.resize(1280, 800);
    window.show();
    open_loaded(window);
    QApplication::processEvents();
    auto* table = window.variables_panel().findChild<QTableView*>();
    auto* header = table->horizontalHeader();
    const int width = table->viewport()->width();
    for (int column = 0; column < 3; ++column) {
        EXPECT_GE(header->sectionViewportPosition(column), 0) << column;
        EXPECT_LE(header->sectionViewportPosition(column) + header->sectionSize(column), width) << column;
        EXPECT_GE(header->sectionSize(column), 60) << column;
    }
}

TEST_F(MainWindowTest, AtNormalSizeEveryGraphNodeIsVisible) {
    MainWindow window{&chain_project};
    window.resize(1280, 800);
    window.show();
    open_loaded(window);
    QApplication::processEvents();
    auto* view = window.graph_panel().view();
    const auto visible = view->mapToScene(view->viewport()->rect()).boundingRect();
    for (auto* node : window.graph_panel().scene().nodes()) {
        EXPECT_TRUE(visible.contains(node->sceneBoundingRect()));
    }
}

TEST_F(MainWindowTest, TheNodeOfATargetSelectedInTheTreeIsVisiblyMarked) {
    MainWindow window{&succeed};
    open_loaded(window);
    const auto root = tree(window).model()->index(0, 0);
    const auto math_dir = tree(window).model()->index(0, 0, root);
    tree(window).selectionModel()->setCurrentIndex(tree(window).model()->index(0, 0, math_dir),
                                                   QItemSelectionModel::ClearAndSelect);
    auto& scene = window.graph_panel().scene();
    const auto selected = scene.node("math")->pen();
    const auto other = scene.node("app")->pen();
    EXPECT_GE(selected.widthF(), 3.0);
    EXPECT_NE(selected.color(), other.color());
}
