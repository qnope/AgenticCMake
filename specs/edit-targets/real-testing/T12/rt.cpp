#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include <QApplication>
#include <QPushButton>
#include <QTableView>
#include <QFont>
#include "cmake/cmake_cache.h"
#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"
#include "loader/project_loader.h"
#include "model/command_stack.h"
#include "model/variables_model.h"
#include "gui/variables_panel.h"

using namespace agentic_cmake;
namespace fs = std::filesystem;

static gui::VariablesPanel* panel;
static int shot = 0;
static std::string dir;

static QModelIndex find(QAbstractItemModel* m, const char* name) {
    for (int r = 0; r < m->rowCount(); ++r)
        if (m->index(r, 0).data().toString() == name) return m->index(r, 1);
    return {};
}
static void dump(const char* step) {
    auto* t = panel->findChild<QTableView*>("table");
    auto* m = t->model();
    std::printf("== %s\n", step);
    for (const char* n : {"A", "B", "C"}) {
        auto i = find(m, n);
        std::printf("  %s value=%s bold=%d check=%s\n", n, i.data().toString().toStdString().c_str(),
                    i.data(Qt::FontRole).toBool(), i.data(Qt::CheckStateRole).toString().toStdString().c_str());
    }
    std::printf("  configure enabled=%d cancel enabled=%d\n", panel->findChild<QPushButton*>("configure")->isEnabled(),
                panel->findChild<QPushButton*>("cancel")->isEnabled());
    QApplication::processEvents();
    auto file = dir + "/" + std::to_string(++shot) + "_" + step + ".png";
    panel->grab().save(QString::fromStdString(file));
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    dir = argv[1];
    fs::path source = fs::path(dir) / "proj";
    fs::path build = source / "build";
    fs::remove_all(build);
    auto loaded = loader::load_project(source, std::nullopt);
    if (!loaded) { std::printf("load failed %s\n", loaded.error().c_str()); return 1; }
    std::vector<cmake::CacheEntry> cache = loaded->cache;

    model::CommandStack stack;
    gui::VariablesPanel p;
    panel = &p;
    p.resize(600, 300);
    p.set_command_stack(stack);
    p.on_configure([&](std::vector<cmake::CacheEntry> changes) {
        auto cmd = cmake::configure_command_for_build(build, cache, changes);
        std::printf("  RUNNER:");
        for (auto& a : cmd.arguments) if (a.rfind("-D", 0) == 0) std::printf(" %s", a.c_str());
        std::printf("\n");
        auto r = loader::load_project(source, build, changes);
        if (!r) { std::printf("  reconfigure failed %s\n", r.error().c_str()); return; }
        cache = r->cache;
        for (auto& e : cache) if (e.name == "A" || e.name == "B" || e.name == "C") std::printf("  cache %s=%s\n", e.name.c_str(), e.value.c_str());
        p.show_entries(cache);
    });
    p.show_entries(cache);
    p.show();
    dump("loaded");
    auto* m = p.findChild<QTableView*>("table")->model();
    m->setData(find(m, "A"), Qt::Checked, Qt::CheckStateRole);
    dump("A_on");
    m->setData(find(m, "B"), Qt::Checked, Qt::CheckStateRole);
    dump("B_on");
    std::printf("  undo_text=%s\n", stack.undo_text().c_str());
    stack.undo();
    dump("undo_B");
    stack.redo();
    dump("redo_B");
    m->setData(find(m, "C"), QString("world"), Qt::EditRole);
    dump("C_world");
    p.findChild<QPushButton*>("cancel")->click();
    dump("cancel");
    std::printf("  can_redo=%d redo_text=%s\n", stack.can_redo(), stack.redo_text().c_str());
    stack.redo();
    dump("redo_after_cancel_A");
    p.findChild<QPushButton*>("configure")->click();
    dump("configured");
    std::printf("  undo_text=%s\n", stack.undo_text().c_str());
    stack.undo();
    dump("undo_configure");
    stack.redo();
    dump("redo_configure");
    p.set_read_only(true);
    bool can = stack.can_redo();
    auto ut = stack.undo_text();
    bool ok = m->setData(find(m, "B"), Qt::Checked, Qt::CheckStateRole);
    std::printf("  read-only setData returned %d, undo_text before=%s after=%s can_redo %d->%d\n", ok, ut.c_str(), stack.undo_text().c_str(), can, stack.can_redo());
    dump("read_only");
    return 0;
}
