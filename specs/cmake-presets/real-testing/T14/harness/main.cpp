// Scratch real test of T14: drives the real MainWindow offscreen.
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFont>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStatusBar>
#include <QTimer>
#include <QTreeView>
#include <QtTest/QTest>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <thread>

#include "gui/main_window.h"
#include "gui/presets_panel.h"

using namespace agentic_cmake;
namespace fs = std::filesystem;
using presets::PresetKind;

static fs::path out_dir;
static gui::MainWindow* win;

static void pump(int ms = 50) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end) {
        QApplication::processEvents(QEventLoop::AllEvents, 10);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}
static bool wait_until(const std::function<bool()>& pred, int ms) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end) {
        QApplication::processEvents(QEventLoop::AllEvents, 10);
        if (pred()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return pred();
}
static void shot(const std::string& name, QWidget* w = nullptr) {
    pump(150);
    if (!w) w = win;
    w->grab().save(QString::fromStdString((out_dir / (name + ".png")).string()));
    std::cout << "[shot] " << name << ".png  title=\"" << win->windowTitle().toStdString() << "\"\n";
}
static std::string read_file(const fs::path& p) {
    std::ifstream in(p);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}
static void save_presets(const fs::path& dir, const std::string& tag) {
    if (fs::exists(dir / "CMakePresets.json"))
        fs::copy_file(dir / "CMakePresets.json", out_dir / (tag + ".CMakePresets.json"), fs::copy_options::overwrite_existing);
    else
        std::ofstream(out_dir / (tag + ".CMakePresets.json")) << "(file does not exist)\n";
    std::cout << "[file " << tag << "] saved\n";
}
static QPushButton* button(const char* name) { return win->presets_panel().findChild<QPushButton*>(name); }
static QAction* action(const char* name) { return win->findChild<QAction*>(name); }
static QDockWidget* dock(const char* name) { return win->findChild<QDockWidget*>(name); }
static QTreeView* presets_tree() { return win->presets_panel().findChild<QTreeView*>("tree"); }
static QTreeView* details_view() { return win->findChild<QTreeView*>("details"); }
static QPlainTextEdit* output_text() { return dock("output_dock")->findChild<QPlainTextEdit*>("text"); }
static bool loading() { return !action("action_open")->isEnabled(); }
static void print_buttons(const std::string& state) {
    std::cout << "[buttons " << state << "] use=" << button("use")->isEnabled() << " new=" << button("add")->isEnabled()
              << " rename=" << button("rename")->isEnabled() << " delete=" << button("remove")->isEnabled()
              << " create_visible=" << button("create")->isVisibleTo(&win->presets_panel()) << "\n";
}
static void print_edit_actions(const std::string& tag) {
    std::cout << "[edit menu " << tag << "] undo=\"" << action("action_undo")->text().toStdString() << "\" enabled="
              << action("action_undo")->isEnabled() << " redo=\"" << action("action_redo")->text().toStdString()
              << "\" enabled=" << action("action_redo")->isEnabled() << "\n";
}
static void print_docks(const std::string& tag) {
    for (auto* d : win->findChildren<QDockWidget*>()) {
        const auto g = d->geometry();
        std::cout << "[dock " << tag << "] " << d->objectName().toStdString() << " title=\"" << d->windowTitle().toStdString()
                  << "\" area=" << win->dockWidgetArea(d) << " visible=" << d->isVisible()
                  << " shown(not behind tab)=" << !d->visibleRegion().isEmpty() << " geom=" << g.x() << "," << g.y() << " "
                  << g.width() << "x" << g.height() << "\n";
    }
}
static void dump_presets_list(const std::string& tag) {
    auto* m = presets_tree()->model();
    std::cout << "[presets list " << tag << "]\n";
    for (int r = 0; r < m->rowCount(); ++r) {
        auto k = m->index(r, 0);
        std::cout << "  " << k.data().toString().toStdString() << "\n";
        for (int c = 0; c < m->rowCount(k); ++c) {
            auto i = m->index(c, 0, k);
            std::cout << "    " << i.data().toString().toStdString() << (i.data(Qt::FontRole).toBool() ? " [BOLD]" : "")
                      << (i.data(Qt::ForegroundRole).toBool() ? " [grey]" : "") << "\n";
        }
    }
}
static QModelIndex find_detail(const QString& text) {
    auto* m = details_view()->model();
    std::function<QModelIndex(const QModelIndex&)> walk = [&](const QModelIndex& parent) -> QModelIndex {
        for (int r = 0; r < m->rowCount(parent); ++r) {
            auto i = m->index(r, 0, parent);
            if (i.data().toString() == text) return i;
            if (auto c = walk(i); c.isValid()) return c;
        }
        return {};
    };
    return walk({});
}
static void dump_details(const std::string& tag) {
    auto* m = details_view()->model();
    std::cout << "[details " << tag << "]\n";
    std::function<void(const QModelIndex&, int)> walk = [&](const QModelIndex& parent, int depth) {
        for (int r = 0; r < m->rowCount(parent); ++r) {
            std::cout << std::string(depth * 2 + 2, ' ');
            for (int c = 0; c < m->columnCount(parent); ++c) {
                auto i = m->index(r, c, parent);
                std::cout << i.data().toString().toStdString();
                if (i.data(Qt::ForegroundRole).toBool()) std::cout << " (grey, tip=" << i.data(Qt::ToolTipRole).toString().toStdString() << ")";
                std::cout << " [editable=" << bool(m->flags(i) & Qt::ItemIsEditable) << " checkable=" << bool(m->flags(i) & Qt::ItemIsUserCheckable) << "] | ";
            }
            std::cout << "\n";
            walk(m->index(r, 0, parent), depth + 1);
        }
    };
    walk({}, 0);
}
// Runs `action` on the modal dialog once it is shown.
static void on_dialog(std::function<void(QWidget*)> act) {
    QTimer::singleShot(400, [act] {
        if (auto* w = QApplication::activeModalWidget()) act(w);
        else std::cout << "[dialog] no modal widget!\n";
    });
}
// The message boxes the window opened with open().
static int report_boxes(const std::string& tag, bool close) {
    int n = 0;
    for (auto* w : QApplication::topLevelWidgets()) {
        if (auto* box = qobject_cast<QMessageBox*>(w); box && box->isVisible()) {
            ++n;
            std::cout << "[message box " << tag << "] title=\"" << box->windowTitle().toStdString() << "\" text=\""
                      << box->text().toStdString() << "\"\n";
            if (close) {
                shot(tag + "-box", box);
                box->button(QMessageBox::Ok)->click();
                pump(100);
            }
        }
    }
    if (n == 0) std::cout << "[message box " << tag << "] none\n";
    return n;
}
static void click_use() { QTest::mouseClick(button("use"), Qt::LeftButton); }
// Runs Use on a non-configure preset, watching Use and loading while it runs.
static void run_preset(PresetKind kind, const std::string& name, const std::string& tag, int timeout_ms) {
    win->presets_panel().select_preset(kind, name);
    pump(50);
    std::cout << "[run " << name << "] use enabled before=" << button("use")->isEnabled() << "\n";
    click_use();
    QApplication::processEvents();
    std::cout << "[run " << name << "] use enabled right after click=" << button("use")->isEnabled() << "\n";
    bool saw_loading = false, saw_disabled = !button("use")->isEnabled();
    bool mid_shot = false;
    const auto start = std::chrono::steady_clock::now();
    bool finished = wait_until([&] {
        saw_loading |= loading();
        if (!button("use")->isEnabled()) saw_disabled = true;
        if (!mid_shot && std::chrono::steady_clock::now() - start > std::chrono::milliseconds(1200) && !button("use")->isEnabled()) {
            mid_shot = true;
            win->grab().save(QString::fromStdString((out_dir / (tag + "-running.png")).string()));
            std::cout << "[shot] " << tag << "-running.png (use enabled=" << button("use")->isEnabled() << ")\n";
            std::cout << "[output while running " << name << "]\n" << output_text()->toPlainText().toStdString() << "\n[/output]\n";
        }
        return output_text()->toPlainText().contains("exit code", Qt::CaseInsensitive) && button("use")->isEnabled();
    }, timeout_ms);
    const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    std::cout << "[run " << name << "] finished=" << finished << " in " << took << " ms, use disabled while running=" << saw_disabled
              << ", project reload seen=" << saw_loading << ", title=\"" << win->windowTitle().toStdString() << "\"\n";
    std::cout << "[output " << name << "]\n" << output_text()->toPlainText().toStdString() << "\n[/output]\n";
    shot(tag);
}
static void open_and_wait(const fs::path& src) {
    win->open_project(src, std::nullopt);
    std::cout << "[open " << src << "] loading=" << loading() << "\n";
    wait_until([] { return !loading(); }, 120000);
    pump(200);
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    out_dir = argv[1];
    const fs::path work = argv[2];
    const fs::path tmpl = argv[3];
    const std::string url = argv[4];
    const fs::path proj = work / "proj";
    fs::remove_all(proj);
    fs::remove_all(work / "nopresets");
    fs::copy(tmpl / "proj", proj, fs::copy_options::recursive);
    fs::copy(tmpl / "nopresets", work / "nopresets", fs::copy_options::recursive);

    gui::MainWindow window;
    win = &window;
    window.show();
    shot("00-empty-window");
    print_docks("empty");

    // 1. Open the project without a preset.
    open_and_wait(proj);
    report_boxes("01-open", true);
    std::cout << "[after open] build/CMakeCache.txt=" << fs::exists(proj / "build/CMakeCache.txt")
              << " build/dev/CMakeCache.txt=" << fs::exists(proj / "build/dev/CMakeCache.txt") << "\n";
    dump_presets_list("after open, no preset");
    print_buttons("nothing selected");
    print_docks("opened");
    shot("01-opened-no-preset");

    // 2. Select presets: details.
    window.presets_panel().select_preset(PresetKind::Configure, "dev");
    pump(100);
    print_buttons("configure dev");
    print_docks("dev selected");
    std::cout << "[details dock visible after select] " << !dock("preset_details_dock")->visibleRegion().isEmpty() << " presets dock visible=" << !dock("presets_dock")->visibleRegion().isEmpty() << " use button visible=" << !button("use")->visibleRegion().isEmpty() << "\n";
    shot("02a-dev-selected-as-is");
    // (no manual raise: the window must show the details itself)
    dump_details("configure dev");
    shot("02b-dev-details-raised");
    // (no manual raise)
    window.presets_panel().select_preset(PresetKind::Configure, "base");
    pump(100);
    print_buttons("hidden base");
    // (no manual raise: the window must show the details itself)
    shot("02c-base-hidden-details");
    // (no manual raise)
    shot("02d-base-hidden-selected");
    window.presets_panel().select_preset(PresetKind::Workflow, "dev-flow");
    // (no manual raise: the window must show the details itself)
    dump_details("workflow dev-flow");
    shot("02e-workflow-details");
    // (no manual raise)

    // 3. Edits: field, new, rename, delete; undo/redo through Edit menu.
    window.presets_panel().select_preset(PresetKind::Configure, "dev");
    pump(50);
    print_edit_actions("before edits");
    auto* m = details_view()->model();
    auto dn = find_detail("displayName");
    m->setData(dn.siblingAtColumn(1), QString("Development (edited)"), Qt::EditRole);
    pump(100);
    save_presets(proj, "03a-field-edit");
    print_edit_actions("after field edit");
    m = details_view()->model();
    auto gen = find_detail("generator");
    std::cout << "[generator before override] " << gen.siblingAtColumn(1).data().toString().toStdString()
              << " grey=" << gen.siblingAtColumn(1).data(Qt::ForegroundRole).toBool() << "\n";
    // (no manual raise: the window must show the details itself)
    shot("03b-after-field-edit");
    // (no manual raise)
    dump_presets_list("after field edit");

    on_dialog([&](QWidget* d) {
        d->findChild<QComboBox*>("kind")->setCurrentIndex(1);
        d->findChild<QLineEdit*>("name")->setText("fast");
        shot("04a-new-dialog", d);
        d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    QTest::mouseClick(button("add"), Qt::LeftButton);
    pump(100);
    save_presets(proj, "04-new-build-fast");
    print_edit_actions("after new");
    shot("04b-after-new");

    window.presets_panel().select_preset(PresetKind::Configure, "rel");
    on_dialog([&](QWidget* d) {
        d->findChild<QLineEdit*>()->setText("release");
        shot("05a-rename-dialog", d);
        static_cast<QInputDialog*>(d)->accept();
    });
    QTest::mouseClick(button("rename"), Qt::LeftButton);
    pump(100);
    save_presets(proj, "05-rename-rel-release");
    print_edit_actions("after rename");
    shot("05b-after-rename");

    window.presets_panel().select_preset(PresetKind::Build, "fast");
    on_dialog([&](QWidget* d) {
        auto* box = static_cast<QMessageBox*>(d);
        std::cout << "[delete question] " << box->text().toStdString() << "\n";
        shot("06a-delete-question", d);
        box->button(QMessageBox::Yes)->click();
    });
    QTest::mouseClick(button("remove"), Qt::LeftButton);
    pump(100);
    save_presets(proj, "06-delete-fast");
    print_edit_actions("after delete");
    shot("06b-after-delete");

    // Undo x4 then redo x4.
    for (int i = 1; i <= 4; ++i) {
        std::cout << "[undo " << i << "] " << action("action_undo")->text().toStdString() << "\n";
        action("action_undo")->trigger();
        pump(100);
        save_presets(proj, "07-undo-" + std::to_string(i));
    }
    print_edit_actions("after 4 undos");
    std::cout << "[undo all restores original] " << (read_file(proj / "CMakePresets.json") == read_file(tmpl / "proj/CMakePresets.json")) << "\n";
    dump_presets_list("after 4 undos");
    shot("07-after-undos");
    for (int i = 1; i <= 4; ++i) {
        std::cout << "[redo " << i << "] " << action("action_redo")->text().toStdString() << "\n";
        action("action_redo")->trigger();
        pump(100);
        save_presets(proj, "08-redo-" + std::to_string(i));
    }
    print_edit_actions("after 4 redos");
    dump_presets_list("after 4 redos");
    shot("08-after-redos");
    // Go back to the original file for the run part.
    for (int i = 0; i < 4; ++i) action("action_undo")->trigger();
    pump(100);

    // 4. Use configure dev.
    window.presets_panel().select_preset(PresetKind::Configure, "dev");
    pump(50);
    click_use();
    std::cout << "[use dev] loading right after click=" << loading() << " status=\"" << window.statusBar()->currentMessage().toStdString() << "\"\n";
    shot("09a-use-dev-configuring");
    wait_until([] { return !loading(); }, 120000);
    pump(300);
    report_boxes("09-use-dev", true);
    std::cout << "[after use dev] build/dev/CMakeCache.txt=" << fs::exists(proj / "build/dev/CMakeCache.txt")
              << " build/dev/build.ninja=" << fs::exists(proj / "build/dev/build.ninja") << " title=\"" << window.windowTitle().toStdString() << "\"\n";
    dump_presets_list("after use dev");
    print_edit_actions("after use dev");
    shot("09b-after-use-dev");

    // 5. Use broken: error box, active unchanged.
    window.presets_panel().select_preset(PresetKind::Configure, "broken");
    pump(50);
    click_use();
    wait_until([] { return !loading(); }, 120000);
    pump(300);
    shot("10a-use-broken-error");
    report_boxes("10-use-broken", true);
    dump_presets_list("after use broken");
    shot("10b-after-broken-closed");

    // 6. Run build, slow build, failing build, test, package, workflow.
    run_preset(PresetKind::Build, "dev-slow", "11-build-slow", 60000);
    run_preset(PresetKind::Build, "dev-build", "12-build", 60000);
    run_preset(PresetKind::Build, "dev-fail", "13-build-fail", 60000);
    run_preset(PresetKind::Test, "dev-test", "14-test", 60000);
    run_preset(PresetKind::Package, "dev-pkg", "15-package", 60000);
    run_preset(PresetKind::Workflow, "dev-flow", "16-workflow", 120000);
    dump_presets_list("after runs");
    std::cout << "[package file] " << fs::exists(proj / "build/dev/demo-1.0-Linux.tar.gz") << "\n";

    // 7. Project without presets.
    open_and_wait(work / "nopresets");
    report_boxes("17-nopresets", true);
    print_buttons("no presets");
    dump_presets_list("no presets");
    shot("17-no-presets");

    // 8. Read-only over HTTP.
    window.open_read_only(QString::fromStdString(url));
    wait_until([] { return !loading(); }, 60000);
    pump(300);
    report_boxes("18-read-only", true);
    dump_presets_list("read-only");
    print_buttons("read-only nothing selected");
    window.presets_panel().select_preset(PresetKind::Configure, "dev");
    pump(100);
    print_buttons("read-only dev selected");
    dump_details("read-only dev");
    print_edit_actions("read-only");
    shot("18a-read-only-dev-selected");
    click_use();
    pump(300);
    std::cout << "[read-only use click] loading=" << loading() << " output unchanged? " << "\n";
    // (no manual raise: the window must show the details itself)
    shot("18b-read-only-details");
    window.presets_panel().select_preset(PresetKind::Build, "dev-build");
    print_buttons("read-only build selected");
    return 0;
}
