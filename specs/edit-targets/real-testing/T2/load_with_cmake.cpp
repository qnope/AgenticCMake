// Reads a project with the public static reader and prints, per target, editable and each declared value
// with its call (file:line) and lock.
#include <iostream>
#include <string>
#include <vector>

#include "loader/file_fetcher.h"
#include "loader/static_reader.h"
#include "loader/cmake_project_source.h"
#include "model/project.h"

using namespace agentic_cmake;

static const char* lock_name(model::CallLock lock) {
    switch (lock) {
    case model::CallLock::None: return "unlocked";
    case model::CallLock::Written: return "LOCKED(written)";
    case model::CallLock::Block: return "LOCKED(block)";
    case model::CallLock::OtherFile: return "LOCKED(other-file)";
    }
    return "?";
}
static const char* vis(model::Visibility v) {
    switch (v) {
    case model::Visibility::None: return "-";
    case model::Visibility::Public: return "PUBLIC";
    case model::Visibility::Private: return "PRIVATE";
    case model::Visibility::Interface: return "INTERFACE";
    }
    return "?";
}
static void print(const char* category, const std::vector<model::SettingValue>& values) {
    for (const auto& value : values) {
        std::cout << "    " << category << " " << value.value << " [" << vis(value.visibility) << "] at "
                  << value.call.file << ":" << value.call.line << " " << lock_name(value.call.lock) << "\n";
    }
}
static void print_project(const model::Project& project) {
    for (const auto& target : project.targets()) {
        std::cout << "target " << target.name << " def=" << target.definition_file << ":" << target.definition_line
                  << " editable=" << (target.editable ? "yes" : "no") << " external=" << target.external
                  << " conditional=" << target.conditional << "\n";
        const auto& d = target.declared;
        print("source", d.sources);
        print("include", d.include_directories);
        print("definition", d.compile_definitions);
        print("option", d.compile_options);
        print("feature", d.compile_features);
        print("link", d.links);
    }
}

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const auto read = loader::CMakeProjectSource(argv[1], std::string(argv[2]), {}).load();
    if (!read) {
        std::cout << "error: " << read.error() << "\n";
        return 1;
    }
    print_project(read->project);
    for (const auto& missing : read->missing_files) (void)missing, std::cout << "missing file\n";
    return 0;
}
