// Real test of T11: reads a copy of a project with the static reader, pushes edits on an EditSession of a
// CommandStack, Cancel, Apply with a reconfigure that runs the real cmake on the copy, then undo and redo.
// usage: apply_cli <scenario> <project folder> <build folder> <stubs folder>
#include <QCoreApplication>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "cmake/configure_command.h"
#include "cmake/configure_runner.h"
#include "loader/file_fetcher.h"
#include "loader/static_reader.h"
#include "model/apply_command.h"
#include "model/command_stack.h"
#include "model/edit_commands.h"
#include "model/project_edits.h"
#include "model/target_structure_edits.h"

using namespace agentic_cmake;
using namespace agentic_cmake::model;
namespace fs = std::filesystem;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    std::cout << (ok ? "  [ok]   " : "  [FAIL] ") << what << "\n";
    if (!ok) ++failures;
}

static std::string values(const std::vector<SettingValue>& vs) {
    std::ostringstream s;
    for (const auto& v : vs)
        s << "[" << v.value << " vis=" << int(v.visibility) << " " << v.call.file << ":" << v.call.line
          << " lock=" << int(v.call.lock) << "]";
    return s.str();
}

// Every field of the pending project, to compare two of them exactly.
static std::string dump(const PendingProject& p) {
    std::ostringstream s;
    s << "folder=" << p.source_folder << "\n";
    for (const auto& d : p.project.directories()) {
        s << "dir " << d.source_path << " parent=" << (d.parent ? int(*d.parent) : -1) << " ext=" << d.external
          << " subs=";
        for (auto i : d.subdirectories) s << i << ",";
        s << " targets=";
        for (const auto& t : d.targets) s << t << ",";
        s << "\n";
    }
    for (const auto& t : p.project.targets()) {
        s << "target " << t.name << " type=" << int(t.type) << " dir=" << t.directory << " def=" << t.definition_file
          << ":" << t.definition_line << " ext=" << t.external << " cond=" << t.conditional
          << " editable=" << t.editable << " deps=";
        for (const auto& d : t.dependencies) s << d << ",";
        const auto& d = t.declared;
        s << "\n   src" << values(d.sources) << "\n   inc" << values(d.include_directories) << "\n   def"
          << values(d.compile_definitions) << "\n   opt" << values(d.compile_options) << "\n   feat"
          << values(d.compile_features) << "\n   link" << values(d.links) << "\n";
    }
    for (const auto& [a, n] : p.project.aliases()) s << "alias " << a << "->" << n << "\n";
    for (const auto& k : p.packages) s << "pkg " << k.port << "/" << k.find_package_name << "/" << k.imported_target << "\n";
    s << "changed=";
    for (const auto& c : p.changed_targets) s << c << ",";
    s << "\nto_create=";
    for (const auto& c : p.sources_to_create) s << c << ",";
    return s.str() + "\n";
}

static std::size_t index_of(const PendingProject& p, std::string_view target, const std::vector<SettingValue>& vs,
                            std::string_view v) {
    for (std::size_t i = 0; i < vs.size(); ++i)
        if (vs[i].value == v) return i;
    std::cout << "value not found " << v << " in " << target << "\n";
    std::exit(4);
}

static std::size_t dir_index(const PendingProject& p, std::string_view path) {
    for (std::size_t i = 0; i < p.project.directories().size(); ++i)
        if (p.project.directories()[i].source_path == path) return i;
    std::exit(4);
}

static std::string changed(const EditSession& s) {
    std::string out;
    for (const auto& c : s.pending().changed_targets) out += c + ",";
    return out;
}

static void state(const EditSession& s, const std::string& when) {
    const auto& st = s.stack();
    std::cout << "-- state " << when << ": pending_edits=" << s.state().pending_edits
              << " has_pending=" << s.has_pending_edits() << " changed(bold)={" << changed(s) << "}"
              << " can_undo=" << st.can_undo() << " undo_text='" << st.undo_text() << "' can_redo=" << st.can_redo()
              << " redo_text='" << st.redo_text() << "'\n";
}

static void push(EditSession& s, const std::string& text, const EditSession::Edit& edit, bool expect_ok = true) {
    const auto before = dump(s.pending());
    const auto undo_before = s.stack().undo_text();
    auto r = s.push_edit(text, edit);
    if (r) {
        std::cout << "push '" << text << "' -> ok\n";
    } else {
        std::cout << "push '" << text << "' -> refused: " << r.error() << "\n";
        check(dump(s.pending()) == before, "refused edit leaves the pending project unchanged");
        check(s.stack().undo_text() == undo_before, "refused edit pushes nothing");
    }
    check(bool(r) == expect_ok, expect_ok ? "edit accepted" : "edit refused");
}

int main(int argc, char** argv) {
    QCoreApplication app{argc, argv};
    std::cout << std::unitbuf;
    const std::string scenario = argv[1];
    const fs::path root = fs::absolute(argv[2]);
    const fs::path build = fs::absolute(argv[3]);
    const fs::path stubs = fs::absolute(argv[4]);
    auto read = loader::read_project_statically(loader::local_file_reader(root));
    if (!read) {
        std::cout << "load error: " << read.error() << "\n";
        return 1;
    }
    int reconfigures = 0;
    std::string fail_reason;
    Reconfigure reconfigure = [&]() -> std::expected<void, std::string> {
        ++reconfigures;
        const cmake::ConfigureCommand command{
            "/usr/local/bin/cmake",
            {"-S", root.string(), "-B", build.string(), "-DCMAKE_PREFIX_PATH=" + stubs.string()}};
        auto out = cmake::run_configure(command);
        std::cout << "   >> reconfigure #" << reconfigures << ": " << (out ? "OK" : "FAILED") << "\n";
        std::ofstream{build.parent_path() / ("configure_" + std::to_string(reconfigures) + ".log")}
            << (out ? *out : out.error());
        if (!out) return std::unexpected{"configure failed:\n" + out.error()};
        return {};
    };
    std::vector<std::string> later_errors;
    ErrorHandler on_error = [&](const std::string& e) {
        std::cout << "   >> on_error: " << e.substr(0, 200) << "\n";
        later_errors.push_back(e);
    };

    CommandStack stack;
    const PendingProject p0{.source_folder = root, .project = read->project};
    EditSession session{stack, p0};
    int notifications = 0;
    session.add_listener([&] { ++notifications; });
    const auto initial = dump(session.pending());
    std::ofstream{build.parent_path() / "pending_initial.txt"} << initial;
    const LinkedPackage fmt{.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"};

    if (scenario == "main") {
        push(session, "Add CORE_FAST", [](const PendingProject& p) {
            return add_value(p, "core", SettingCategory::CompileDefinitions, "CORE_FAST=1", Visibility::Public);
        });
        const auto after1 = dump(session.pending());
        state(session, "after 1 edit");
        check(session.pending().changed_targets.contains("core"), "core marked changed (bold)");
        stack.undo();
        check(dump(session.pending()) == initial, "undo of the edit gives back the exact pending project");
        check(!session.has_pending_edits() && session.pending().changed_targets.empty(), "nothing pending after undo");
        stack.redo();
        check(dump(session.pending()) == after1, "redo applies the edit again");
        push(session, "cxx_std_20 private", [](const PendingProject& p) {
            const auto t = *p.project.find_target("core");
            return change_visibility(p, "core", SettingCategory::CompileFeatures,
                                     index_of(p, "core", t.declared.compile_features, "cxx_std_20"),
                                     Visibility::Private);
        });
        push(session, "Rename old", [](const PendingProject& p) { return rename_target(p, "old", "legacy"); });
        push(session, "Link fmt", [&](const PendingProject& p) {
            return link_package(p, "app", fmt, Visibility::Private);
        });
        push(session, "Add source extra/new.cpp", [](const PendingProject& p) {
            return add_source(p, "app", "extra/new.cpp");
        });
        push(session, "Create tool", [](const PendingProject& p) {
            return create_target(p, NewTarget{.name = "tool", .type = TargetType::Executable,
                                              .directory = dir_index(p, "."), .subdirectory = "tools"});
        });
        push(session, "Add tool.cpp", [](const PendingProject& p) { return add_source(p, "tool", "tool.cpp"); });
        // refused edits
        push(session, "Bad rename", [](const PendingProject& p) { return rename_target(p, "app", "bad name"); }, false);
        push(session, "Locked value", [](const PendingProject& p) {
            const auto t = *p.project.find_target("core");
            return remove_value(p, "core", SettingCategory::CompileDefinitions,
                                index_of(p, "core", t.declared.compile_definitions,
                                         "CORE_VERSION=\"${PROJECT_VERSION}\""));
        }, false);
        state(session, "after 7 edits");
        const auto all_edits = dump(session.pending());
        std::ofstream{build.parent_path() / "pending_all_edits.txt"} << all_edits;

        std::cout << "== Cancel\n";
        session.cancel();
        state(session, "after Cancel");
        check(dump(session.pending()) == initial, "Cancel gives back the initial pending project");
        check(stack.can_redo() && !stack.can_undo(), "the canceled edits are on the redo side");
        for (int i = 0; i < 7; ++i) stack.redo();
        check(dump(session.pending()) == all_edits, "redo x7 after Cancel gives back all the edits");
        state(session, "after redo x7");

        std::cout << "== Apply\n";
        auto applied = apply_edits(session, reconfigure, on_error);
        std::cout << "apply_edits -> " << (applied ? "ok" : "error: " + applied.error()) << "\n";
        check(bool(applied), "Apply succeeds");
        check(reconfigures == 1, "reconfigure ran once");
        state(session, "after Apply");
        check(!session.has_pending_edits() && session.pending().changed_targets.empty(),
              "no target bold after Apply");
        check(stack.undo_text() == "Apply", "undo text is Apply");
        std::cout << "== Cancel after Apply (nothing pending)\n";
        session.cancel();
        check(stack.undo_text() == "Apply" && reconfigures == 1, "Cancel after Apply undoes nothing");
        std::system(("cp -r '" + root.string() + "' '" + build.parent_path().string() + "/after_apply'").c_str());

        std::cout << "== Undo Apply\n";
        stack.undo();
        check(reconfigures == 2, "reconfigure ran twice");
        state(session, "after undo Apply");
        check(dump(session.pending()) == all_edits, "the edits are pending again (same pending project)");
        check(!fs::exists(root / "tools"), "created dir tools deleted");
        check(!fs::exists(root / "app/extra"), "created dir app/extra deleted");
        std::system(("cp -r '" + root.string() + "' '" + build.parent_path().string() + "/after_undo'").c_str());

        std::cout << "== Redo Apply\n";
        stack.redo();
        check(reconfigures == 3, "reconfigure ran a third time");
        state(session, "after redo Apply");
        std::system(("cp -r '" + root.string() + "' '" + build.parent_path().string() + "/after_redo'").c_str());

        std::cout << "== Undo Apply, then Cancel\n";
        stack.undo();
        session.cancel();
        state(session, "after undo Apply + Cancel");
        check(dump(session.pending()) == initial, "Cancel after undo of Apply gives back the initial project");
        check(reconfigures == 4, "reconfigure ran 4 times");
    } else if (scenario == "unwritable") {
        // app/gen is an existing regular file: app/gen/x.cpp cannot be created.
        push(session, "Create aaa", [](const PendingProject& p) {
            return create_target(p, NewTarget{.name = "aaa", .type = TargetType::Executable,
                                              .directory = dir_index(p, "."), .subdirectory = "aaa"});
        });
        push(session, "Link fmt", [&](const PendingProject& p) { return link_package(p, "app", fmt, Visibility::Private); });
        push(session, "Add gen/x.cpp", [](const PendingProject& p) { return add_source(p, "app", "gen/x.cpp"); });
        state(session, "before Apply");
        const auto before = dump(session.pending());
        auto applied = apply_edits(session, reconfigure, on_error);
        std::cout << "apply_edits -> " << (applied ? "ok" : "error: " + applied.error()) << "\n";
        check(!applied, "Apply gives an error");
        check(reconfigures == 0, "no reconfigure");
        check(stack.undo_text() == "Add gen/x.cpp", "nothing pushed");
        check(dump(session.pending()) == before && session.has_pending_edits(), "edits still pending");
        check(!fs::exists(root / "aaa"), "dir aaa not left behind");
        state(session, "after failed Apply");
    } else if (scenario == "failconf") {
        const LinkedPackage nope{.port = "nope", .find_package_name = "nope", .imported_target = "nope::nope"};
        push(session, "Link nope", [&](const PendingProject& p) { return link_package(p, "app", nope, Visibility::Private); });
        auto applied = apply_edits(session, reconfigure, on_error);
        std::cout << "apply_edits -> " << (applied ? "ok" : "error: " + applied.error().substr(0, 400)) << "\n";
        check(!applied, "Apply gives the configure error");
        check(reconfigures == 1, "reconfigure ran once");
        check(stack.undo_text() == "Apply", "Apply command stays on the stack");
        state(session, "after failing Apply");
        std::system(("cp -r '" + root.string() + "' '" + build.parent_path().string() + "/after_apply'").c_str());
        std::cout << "== Undo Apply\n";
        stack.undo();
        check(reconfigures == 2, "reconfigure ran again on undo");
        check(later_errors.empty(), "undo reconfigure succeeded (no error)");
        state(session, "after undo");
        std::cout << "== Redo Apply\n";
        stack.redo();
        check(later_errors.size() == 1, "redo's failing reconfigure goes to on_error");
        state(session, "after redo");
    }
    std::cout << "listener notifications: " << notifications << "\n";
    std::cout << (failures ? "SCENARIO FAILED: " : "SCENARIO OK: ") << failures << " failure(s)\n";
    return failures ? 1 : 0;
}
