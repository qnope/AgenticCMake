// Scratch real test of T13: the presets, details and output panels wired the way T14 will wire them.
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QTimer>
#include <QTreeView>
#include <QVBoxLayout>
#include <QtTest/QTest>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>

#include "gui/output_panel.h"
#include "gui/preset_details_panel.h"
#include "gui/presets_panel.h"
#include "loader/file_fetcher.h"
#include "loader/presets_loader.h"
#include "model/command_stack.h"
#include "model/preset_commands.h"

using namespace agentic_cmake;
namespace fs = std::filesystem;
using presets::PresetKind;

static fs::path out_dir;

static void shot(QWidget* w, const std::string& name) {
    QApplication::processEvents();
    const auto path = out_dir / (name + ".png");
    w->grab().save(QString::fromStdString(path.string()));
    std::cout << "[shot] " << path.filename().string() << "\n";
}

[[maybe_unused]] static std::string read_file(const fs::path& p) {
    std::ifstream in(p);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

static void check_cmake(const fs::path& dir, const std::string& tag) {
    const auto cmd = "cd '" + dir.string() + "' && cmake --list-presets=all > '" + (out_dir / (tag + ".list-presets.txt")).string() + "' 2>&1; echo $?";
    FILE* p = popen(cmd.c_str(), "r");
    char buf[32] = {};
    fgets(buf, sizeof buf, p);
    pclose(p);
    std::cout << "[cmake --list-presets=all after " << tag << "] exit " << buf;
}

static void save_file(const fs::path& dir, const std::string& tag) {
    fs::copy_file(dir / "CMakePresets.json", out_dir / (tag + ".CMakePresets.json"), fs::copy_options::overwrite_existing);
    check_cmake(dir, tag);
}

// Runs `action` on the modal dialog once it is shown.
static void on_dialog(std::function<void(QWidget*)> action) {
    QTimer::singleShot(300, [action] {
        if (auto* w = QApplication::activeModalWidget()) {
            action(w);
        } else {
            std::cout << "[dialog] no modal widget!\n";
        }
    });
}

static QPushButton* button(QWidget* panel, const char* name) { return panel->findChild<QPushButton*>(name); }

static void print_buttons(QWidget* panel, const std::string& state) {
    std::cout << "[buttons " << state << "] use=" << button(panel, "use")->isEnabled()
              << " new=" << button(panel, "add")->isEnabled() << " rename=" << button(panel, "rename")->isEnabled()
              << " delete=" << button(panel, "remove")->isEnabled()
              << " create_visible=" << button(panel, "create")->isVisibleTo(panel) << "\n";
}

struct Harness {
    fs::path dir;
    model::CommandStack stack;
    QWidget window;
    gui::PresetsPanel* panel;
    gui::PresetDetailsPanel* details;
    gui::OutputPanel* output;
    std::unique_ptr<model::PresetEditor> editor;
    std::string active;

    explicit Harness(fs::path project, std::string active_preset) : dir(std::move(project)), active(std::move(active_preset)) {
        window.resize(1100, 650);
        auto* layout = new QVBoxLayout(&window);
        auto* top = new QSplitter(Qt::Horizontal);
        auto* vertical = new QSplitter(Qt::Vertical);
        panel = new gui::PresetsPanel;
        details = new gui::PresetDetailsPanel;
        output = new gui::OutputPanel;
        top->addWidget(panel);
        top->addWidget(details);
        top->setSizes({400, 700});
        vertical->addWidget(top);
        vertical->addWidget(output);
        vertical->setSizes({450, 200});
        layout->addWidget(vertical);
        editor = std::make_unique<model::PresetEditor>(
            stack, model::disk_presets_storage(dir / "CMakePresets.json"), [this] { reload(); },
            [](const std::string& e) { std::cout << "[editor error] " << e << "\n"; });
        panel->on_select([this](const std::optional<model::PresetEntry>& e) {
            if (e) details->show_preset(panel->entries(), e->kind, e->preset.name);
            else details->clear();
        });
        details->on_field_change([this](const presets::FieldChange& c) { report(editor->set_field(c), "set_field"); });
        panel->on_add([this](PresetKind k, const std::string& n) { report(editor->add(k, n), "add " + n); });
        panel->on_rename([this](PresetKind k, const std::string& o, const std::string& n) {
            report(editor->rename(k, o, n), "rename " + o + "->" + n);
        });
        panel->on_remove([this](PresetKind k, const std::string& n) { report(editor->remove(k, n), "remove " + n); });
        panel->on_use([this](PresetKind k, const std::string& n) {
            std::cout << "[use] kind=" << static_cast<int>(k) << " name=" << n << "\n";
        });
        reload();
        window.show();
    }
    void reload() {
        auto loaded = loader::load_presets(loader::local_file_reader(dir));
        for (const auto& w : loaded.warnings) std::cout << "[warning] " << w << "\n";
        panel->show_presets(std::move(loaded), active);
    }
    static void report(const model::PresetEditor::Result& r, const std::string& what) {
        std::cout << "[edit " << what << "] " << (r ? std::string("ok") : "error: " + r.error()) << "\n";
    }
    QTreeView* tree() { return panel->findChild<QTreeView*>("tree"); }
    QTreeView* details_view() { return details->findChild<QTreeView*>("details"); }
    QModelIndex find_detail(const QString& text) {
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
    void dump_details(const std::string& tag) {
        auto* m = details_view()->model();
        std::cout << "[details " << tag << "]\n";
        std::function<void(const QModelIndex&, int)> walk = [&](const QModelIndex& parent, int depth) {
            for (int r = 0; r < m->rowCount(parent); ++r) {
                std::cout << std::string(depth * 2 + 2, ' ');
                for (int c = 0; c < m->columnCount(parent); ++c) {
                    auto i = m->index(r, c, parent);
                    std::cout << i.data().toString().toStdString() << " | ";
                    if (i.data(Qt::ForegroundRole).toBool()) std::cout << "(grey, tip=" << i.data(Qt::ToolTipRole).toString().toStdString() << ") ";
                    std::cout << "flags=" << (int)m->flags(i) << " ; ";
                }
                std::cout << "\n";
                walk(m->index(r, 0, parent), depth + 1);
            }
        };
        walk({}, 0);
    }
};

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    out_dir = argv[1];
    const fs::path work = argv[2];
    const fs::path repo_presets = argv[3];
    fs::remove_all(work);
    fs::create_directories(work / "proj");
    fs::create_directories(work / "empty");
    fs::copy_file(repo_presets, work / "proj" / "CMakePresets.json");
    std::ofstream(work / "proj" / "CMakeLists.txt") << "cmake_minimum_required(VERSION 4.0)\nproject(p)\n";
    std::ofstream(work / "empty" / "CMakeLists.txt") << "cmake_minimum_required(VERSION 4.0)\nproject(p)\n";

    {
        Harness h(work / "proj", "debug");
        shot(&h.window, "01-list-nothing-selected");
        print_buttons(h.panel, "nothing selected");
        h.tree()->setCurrentIndex(h.tree()->model()->index(0, 0));
        print_buttons(h.panel, "kind row Configure");
        h.panel->select_preset(PresetKind::Configure, "debug");
        print_buttons(h.panel, "configure debug");
        h.dump_details("configure debug");
        shot(&h.window, "02-configure-debug-selected-inherited-grey");
        h.panel->select_preset(PresetKind::Configure, "base");
        print_buttons(h.panel, "hidden configure base");
        shot(&h.window, "03-hidden-base-selected");
        h.panel->select_preset(PresetKind::Test, "debug");
        h.dump_details("test debug");
        shot(&h.window, "04-test-debug-inherited");
        QTest::mouseClick(button(h.panel, "use"), Qt::LeftButton);
        h.panel->set_running(true);
        print_buttons(h.panel, "test debug running");
        shot(&h.window, "05-running");
        h.panel->set_running(false);
        print_buttons(h.panel, "test debug after running");
        h.panel->set_read_only(true);
        h.details->set_read_only(true);
        print_buttons(h.panel, "test debug read-only");
        h.dump_details("test debug read-only");
        shot(&h.window, "06-read-only");
        h.panel->set_read_only(false);
        h.details->set_read_only(false);

        // Output panel with a fake run.
        h.output->start({.program = "/opt/my cmake/bin/ctest", .arguments = {"--preset", "debug"}, .working_folder = h.dir});
        h.output->append("Test project /tmp/build/debug\n    Start 1: a\n");
        h.output->append("1/1 Test #1: a ................   Passed    0.01 sec\n\n100% tests passed\n");
        h.output->finish(0);
        shot(&h.window, "07-output-fake-run");
        shot(h.output, "07b-output-panel-only");

        // Field edit: displayName of configure debug through the view's model.
        h.panel->select_preset(PresetKind::Configure, "debug");
        auto* m = h.details_view()->model();
        auto dn = h.find_detail("displayName");
        std::cout << "[displayName row valid] " << dn.isValid() << "\n";
        m->setData(dn.siblingAtColumn(1), QString("Debug (edited)"), Qt::EditRole);
        QApplication::processEvents();
        save_file(h.dir, "08-field-edit");
        // Inherited generator overridden.
        auto gen = h.find_detail("generator");
        m = h.details_view()->model();
        m->setData(gen.siblingAtColumn(1), QString("Unix Makefiles"), Qt::EditRole);
        QApplication::processEvents();
        save_file(h.dir, "09-override-inherited");
        h.dump_details("configure debug after edits");
        shot(&h.window, "09-after-field-edits");

        // New preset dialog: duplicate name first, then a valid one.
        on_dialog([&](QWidget* d) {
            auto* kind = d->findChild<QComboBox*>("kind");
            auto* name = d->findChild<QLineEdit*>("name");
            std::cout << "[new dialog] kinds:";
            for (int i = 0; i < kind->count(); ++i) std::cout << " " << kind->itemText(i).toStdString();
            std::cout << "\n";
            shot(d, "10a-new-dialog-empty");
            std::cout << "[new dialog empty] ok=" << d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->isEnabled() << " error=" << d->findChild<QLabel*>("error")->text().toStdString() << "\n";
            kind->setCurrentIndex(1);
            name->setText("debug");
            shot(d, "10b-new-dialog-used-name");
            std::cout << "[new dialog used] ok=" << d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->isEnabled() << " error=" << d->findChild<QLabel*>("error")->text().toStdString() << "\n";
            name->setText("  fast  ");
            shot(d, "10c-new-dialog-valid");
            std::cout << "[new dialog valid] ok=" << d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->isEnabled() << "\n";
            QTest::mouseClick(d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok), Qt::LeftButton);
        });
        QTest::mouseClick(button(h.panel, "add"), Qt::LeftButton);
        save_file(h.dir, "10-new-build-fast");
        h.panel->select_preset(PresetKind::Build, "fast");
        shot(&h.window, "10d-after-new");

        // Rename configure release -> rel.
        h.panel->select_preset(PresetKind::Configure, "release");
        on_dialog([&](QWidget* d) {
            shot(d, "11a-rename-dialog");
            auto* line = d->findChild<QLineEdit*>();
            line->setText("rel");
            static_cast<QInputDialog*>(d)->accept();
        });
        QTest::mouseClick(button(h.panel, "rename"), Qt::LeftButton);
        save_file(h.dir, "11-rename-release-rel");
        shot(&h.window, "11b-after-rename");

        // Delete configure test, with the references listed.
        h.panel->select_preset(PresetKind::Configure, "test");
        on_dialog([&](QWidget* d) {
            shot(d, "12a-delete-confirmation");
            auto* box = static_cast<QMessageBox*>(d);
            std::cout << "[delete text]\n" << box->text().toStdString() << "\n[/delete text]\n";
            box->button(QMessageBox::Yes)->click();
        });
        QTest::mouseClick(button(h.panel, "remove"), Qt::LeftButton);
        save_file(h.dir, "12-delete-test");
        shot(&h.window, "12b-after-delete");

        // Delete cancelled.
        h.panel->select_preset(PresetKind::Configure, "debug");
        on_dialog([&](QWidget* d) {
            auto* box = static_cast<QMessageBox*>(d);
            std::cout << "[delete debug text]\n" << box->text().toStdString() << "\n[/delete debug text]\n";
            shot(d, "13a-delete-debug-confirmation");
            box->button(QMessageBox::No)->click();
        });
        QTest::mouseClick(button(h.panel, "remove"), Qt::LeftButton);
        save_file(h.dir, "13-delete-cancelled");

        // Condition dialog on configure test-windows.
        h.panel->select_preset(PresetKind::Configure, "test-windows");
        auto cond = h.find_detail("condition");
        std::cout << "[condition row valid] " << cond.isValid() << "\n";
        on_dialog([&](QWidget* d) {
            shot(d, "14a-condition-dialog");
            if (auto* rhs = d->findChild<QLineEdit*>("rhs")) rhs->setText("Linux");
            shot(d, "14b-condition-dialog-edited");
            d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        });
        emit h.details_view()->doubleClicked(cond);
        QApplication::processEvents();
        save_file(h.dir, "14-condition");
        shot(&h.window, "14c-after-condition");

        // Undo the last edit through the stack.
        h.stack.undo();
        save_file(h.dir, "15-undo-condition");
    }

    // Project with an included file.
    fs::create_directories(work / "inc");
    std::ofstream(work / "inc" / "CMakeLists.txt") << "cmake_minimum_required(VERSION 4.0)\nproject(p)\n";
    std::ofstream(work / "inc" / "CMakePresets.json") << R"({"version": 6, "include": ["more.json"],
  "configurePresets": [{"name": "main", "binaryDir": "${sourceDir}/build"}]})";
    std::ofstream(work / "inc" / "more.json") << R"({"version": 6,
  "configurePresets": [{"name": "extra", "inherits": "main", "generator": "Ninja"}]})";
    {
        Harness h(work / "inc", "");
        h.panel->select_preset(PresetKind::Configure, "extra");
        print_buttons(h.panel, "included preset");
        h.dump_details("included extra");
        shot(&h.window, "16-included-preset");
    }

    // Project without CMakePresets.json.
    {
        Harness h(work / "empty", "");
        print_buttons(h.panel, "no presets normal");
        shot(&h.window, "17-no-presets-normal");
        h.panel->set_read_only(true);
        print_buttons(h.panel, "no presets read-only");
        shot(&h.window, "18-no-presets-read-only");
        h.panel->set_read_only(false);
        on_dialog([&](QWidget* d) {
            shot(d, "19a-create-dialog");
            d->findChild<QComboBox*>("kind")->setCurrentIndex(0);
            d->findChild<QLineEdit*>("name")->setText("dev");
            shot(d, "19b-create-dialog-filled");
            d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        });
        QTest::mouseClick(button(h.panel, "create"), Qt::LeftButton);
        std::cout << "[file exists after create] " << fs::exists(h.dir / "CMakePresets.json") << "\n";
        save_file(h.dir, "19-created");
        h.panel->select_preset(PresetKind::Configure, "dev");
        print_buttons(h.panel, "after create dev");
        shot(&h.window, "19c-after-create");
        h.stack.undo();
        std::cout << "[file exists after undo create] " << fs::exists(h.dir / "CMakePresets.json") << "\n";
        shot(&h.window, "20-after-undo-create");
    }
    return 0;
}
