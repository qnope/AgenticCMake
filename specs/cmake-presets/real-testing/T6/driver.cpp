// Real-test driver for T6: prints the command of each kind and runs it (no shell).
#include "presets/preset_run_command.h"
#include "presets/presets_file.h"
#include <cstdio>
#include <iostream>
#include <optional>
#include <sys/wait.h>
#include <unistd.h>
using namespace agentic_cmake::presets;

static int run(const PresetRunCommand& c) {
    pid_t pid = fork();
    if (pid == 0) {
        std::filesystem::current_path(c.working_folder);
        std::vector<char*> argv{const_cast<char*>(c.program.c_str())};
        for (auto& a : c.arguments) argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        execvp(c.program.c_str(), argv.data());
        perror("execvp");
        _exit(127);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

int main(int argc, char** argv) {
    // argv[1] = source folder, argv[2] = optional CMAKE_COMMAND, argv[3] = "run" to execute
    std::filesystem::path source = argv[1];
    std::optional<std::filesystem::path> cmake;
    if (argc > 2 && std::string(argv[2]) != "-") cmake = argv[2];
    bool do_run = argc > 3;
    struct { PresetKind k; const char* n; } list[] = {{PresetKind::Configure, "dev"}, {PresetKind::Build, "dev"},
        {PresetKind::Test, "ci"}, {PresetKind::Package, "pkg"}, {PresetKind::Workflow, "all"}};
    int fails = 0;
    for (auto& e : list) {
        auto c = preset_run_command(e.k, e.n, source, cmake);
        std::cout << "== " << kind_key(e.k) << ": [" << c.program << "]";
        for (auto& a : c.arguments) std::cout << " [" << a << "]";
        std::cout << " in " << c.working_folder << std::endl;
        if (do_run) {
            int rc = run(c);
            std::cout << "-> exit " << rc << std::endl;
            fails += rc != 0;
        }
    }
    return fails;
}
