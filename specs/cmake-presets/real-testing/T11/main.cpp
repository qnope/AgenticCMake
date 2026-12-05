#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include <QCoreApplication>

#include "model/command_stack.h"
#include "model/preset_commands.h"
#include "presets/preset_edits.h"
#include "presets/preset_references.h"
#include "presets/presets_file.h"

using namespace agentic_cmake;
namespace fs = std::filesystem;

static fs::path g_dir;
static int g_failures = 0;
static int g_step = 0;

std::string slurp(const fs::path& p) {
    std::ifstream s{p, std::ios::binary};
    std::ostringstream o;
    o << s.rdbuf();
    return o.str();
}

void check(bool ok, const std::string& what) {
    std::cout << (ok ? "  OK   " : "  FAIL ") << what << "\n";
    if (!ok) ++g_failures;
}

void snapshot(const std::string& label, const std::string& expected, model::CommandStack& stack,
              const std::string& undo_text, const std::string& redo_text, bool run_cmake = true) {
    ++g_step;
    auto file = g_dir / "CMakePresets.json";
    bool exists = fs::exists(file);
    std::string actual = exists ? slurp(file) : std::string{};
    std::cout << "[" << g_step << "] " << label << " (file exists: " << exists << ", " << actual.size() << " bytes)\n";
    check(actual == expected, "file bytes == expected");
    check(stack.undo_text() == undo_text, "undo_text '" + stack.undo_text() + "' == '" + undo_text + "'");
    check(stack.redo_text() == redo_text, "redo_text '" + stack.redo_text() + "' == '" + redo_text + "'");
    std::ofstream{std::string{std::getenv("EVID")} + "/" + std::to_string(g_step) + "_" + label + ".json",
                  std::ios::binary} << actual;
    if (exists) {
        auto pf = presets::read_presets_file(actual);
        std::string names;
        if (pf) for (auto& p : pf->of(presets::PresetKind::Configure)) names += p.name + " ";
        check(pf.has_value(), "read_presets_file ok, configure presets: " + (pf ? names : pf.error()));
    }
    if (run_cmake && exists) {
        std::string cmd = "cd '" + g_dir.string() + "' && cmake --list-presets=all > /tmp/t11-real/cm.out 2>&1";
        int rc = std::system(cmd.c_str());
        std::cout << "  cmake --list-presets=all exit " << rc << ":\n" << slurp("/tmp/t11-real/cm.out");
    }
}

int main(int argc, char** argv) {
    QCoreApplication app{argc, argv};
    std::string mode = argv[1];
    g_dir = argv[2];
    auto file = g_dir / "CMakePresets.json";
    model::CommandStack stack;
    int changed = 0;
    std::string last_error;
    model::PresetEditor editor{stack, model::disk_presets_storage(file), [&] { ++changed; },
                               [&](const std::string& e) { last_error = e; }};
    using K = presets::PresetKind;

    if (mode == "repo") {
        std::string t0 = slurp(file);
        auto t1 = *presets::rename_preset(t0, K::Configure, "debug", "dbg");
        presets::FieldChange fc{K::Configure, "release", {"cacheVariables", "MY_VAR"}, presets::Json("hello")};
        auto t2 = *presets::apply_field_change(t1, fc);
        auto t3 = *presets::delete_preset(t2, K::Configure, "dbg");
        auto t4 = *presets::add_preset(t3, K::Build, "extra");
        snapshot("original", t0, stack, "", "");
        auto r = editor.rename(K::Configure, "debug", "dbg");
        check(r.has_value(), "rename ok"); check(changed == 1, "listener called once (" + std::to_string(changed) + ")");
        snapshot("rename", t1, stack, "Rename preset debug to dbg", "");
        r = editor.set_field(fc);
        check(r.has_value(), "set_field ok"); check(changed == 2, "listener (" + std::to_string(changed) + ")");
        snapshot("set_field", t2, stack, "Change cacheVariables.MY_VAR of release", "");
        r = editor.remove(K::Configure, "dbg");
        check(r.has_value(), "remove ok"); check(changed == 3, "listener (" + std::to_string(changed) + ")");
        snapshot("delete", t3, stack, "Delete preset dbg", "");
        stack.undo(); snapshot("undo1", t2, stack, "Change cacheVariables.MY_VAR of release", "Delete preset dbg");
        stack.undo(); snapshot("undo2", t1, stack, "Rename preset debug to dbg", "Change cacheVariables.MY_VAR of release");
        stack.undo(); snapshot("undo3", t0, stack, "", "Rename preset debug to dbg");
        check(changed == 6, "listener after 3 undos (" + std::to_string(changed) + ")");
        stack.redo(); snapshot("redo1", t1, stack, "Rename preset debug to dbg", "Change cacheVariables.MY_VAR of release");
        stack.redo(); snapshot("redo2", t2, stack, "Change cacheVariables.MY_VAR of release", "Delete preset dbg");
        stack.redo(); snapshot("redo3", t3, stack, "Delete preset dbg", "");
        check(changed == 9, "listener after 3 redos (" + std::to_string(changed) + ")");
        r = editor.add(K::Build, "extra");
        check(r.has_value(), "add ok");
        snapshot("add", t4, stack, "Add preset extra", "");
        stack.undo(); snapshot("undo_add", t3, stack, "Delete preset dbg", "Add preset extra");
        // new edit after undo drops the redo
        r = editor.set_field(presets::FieldChange{K::Configure, "release", {"binaryDir"}, presets::Json("${sourceDir}/out")});
        auto t5 = *presets::apply_field_change(t3, presets::FieldChange{K::Configure, "release", {"binaryDir"}, presets::Json("${sourceDir}/out")});
        snapshot("set_after_undo", t5, stack, "Change binaryDir of release", "");
        // refused edit pushes nothing
        int before_changed = changed;
        r = editor.rename(K::Configure, "release", "base");
        check(!r.has_value(), "rename to used name refused: " + (r ? std::string{} : r.error()));
        check(changed == before_changed, "listener not called on refused edit");
        snapshot("refused", t5, stack, "Change binaryDir of release", "", false);
        for (int i = 0; i < 5; ++i) stack.undo();
        snapshot("undo_all", t0, stack, "", "Rename preset debug to dbg");
    } else if (mode == "empty") {
        auto t1 = *presets::add_preset("", K::Configure, "dev");
        auto storage = model::disk_presets_storage(file);
        check(!fs::exists(file), "no file at start");
        { auto rd = storage.read(); check(rd.has_value() && !rd->has_value(), "storage.read on no file gives nullopt"); }
        snapshot("nofile", "", stack, "", "");
        auto r = editor.add(K::Configure, "dev");
        check(r.has_value(), "add on no file ok" + (r ? std::string{} : ": " + r.error()));
        snapshot("add_dev", t1, stack, "Add preset dev", "");
        std::cout << "--- file:\n" << slurp(file) << "---\n";
        stack.undo();
        snapshot("undo_add_dev", "", stack, "", "Add preset dev");
        check(!fs::exists(file), "file removed after undo");
        { auto rd = storage.read(); check(rd.has_value() && !rd->has_value(), "storage.read after undo gives nullopt"); }
        check(last_error.empty(), "no error after undo: '" + last_error + "'");
        check(changed == 2, "listener called on undo (" + std::to_string(changed) + ")");
        stack.redo();
        snapshot("redo_add_dev", t1, stack, "Add preset dev", "");
        check(fs::exists(file), "file written again after redo");
        { auto rd = storage.read(); check(rd.has_value() && rd->has_value() && **rd == t1, "storage.read after redo gives text"); }
        check(changed == 3, "listener called on redo (" + std::to_string(changed) + ")");
        stack.undo(); check(!fs::exists(file), "second undo removes file again");
        stack.redo(); check(fs::exists(file) && slurp(file) == t1, "second redo writes file again");
        check(last_error.empty(), "no error at end: '" + last_error + "'");
    } else if (mode == "readonly") {
        std::string t0 = slurp(file);
        auto r = editor.rename(K::Configure, "debug", "dbg");
        check(!r.has_value(), "rename on read-only refused: " + (r ? std::string{} : r.error()));
        check(changed == 0, "listener not called");
        check(!stack.can_undo(), "nothing pushed");
        snapshot("readonly_rename", t0, stack, "", "", false);
        r = editor.add(K::Build, "x");
        check(!r.has_value(), "add on read-only refused: " + (r ? std::string{} : r.error()));
        check(!stack.can_undo(), "nothing pushed");
    }
    std::cout << "FAILURES: " << g_failures << "\n";
    return g_failures ? 1 : 0;
}
