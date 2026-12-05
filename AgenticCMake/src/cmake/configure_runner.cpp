// POSIX implementation here; configure_runner_windows.cpp holds the Windows one.
#include "cmake/configure_runner.h"

#include "cmake/configure_command.h"
#include "cmake/configure_runner_windows.h"

#ifndef _WIN32
#include <errno.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstring>
#include <filesystem>
#include <vector>

extern char** environ;

namespace agentic_cmake::cmake {

namespace {

std::string read_all(int fd) {
    std::string output;
    char buffer[4096];
    for (ssize_t size; (size = read(fd, buffer, sizeof buffer)) != 0;) {
        if (size < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        output.append(buffer, static_cast<std::size_t>(size));
    }
    return output;
}

std::vector<char*> argv_of(ConfigureCommand& command) {
    std::vector<char*> argv{command.program.data()};
    for (auto& argument : command.arguments) {
        argv.push_back(argument.data());
    }
    argv.push_back(nullptr);
    return argv;
}

// Makes the child start in `folder`. macOS 26 deprecates the _np name for the POSIX one, which older
// systems and glibc do not all have, so the _np name is kept there with its deprecation silenced.
void add_chdir(posix_spawn_file_actions_t& actions, const std::filesystem::path& folder) {
#if defined(__APPLE__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
    posix_spawn_file_actions_addchdir_np(&actions, folder.c_str());
#if defined(__APPLE__)
#pragma clang diagnostic pop
#endif
}

// Runs the command with its output and error streams merged in one pipe.
std::expected<std::string, std::string> run_process(ConfigureCommand command) {
    int fds[2];
    if (pipe(fds) != 0) {
        return std::unexpected("Cannot start " + command.program + ": " + std::strerror(errno));
    }
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addclose(&actions, fds[0]);
    posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions, fds[1], STDERR_FILENO);
    posix_spawn_file_actions_addclose(&actions, fds[1]);
    if (command.working_folder) {
        add_chdir(actions, *command.working_folder);
    }
    auto argv = argv_of(command);
    pid_t pid = 0;
    const int error = posix_spawnp(&pid, command.program.c_str(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fds[1]);
    if (error != 0) {
        close(fds[0]);
        return std::unexpected("Cannot start " + command.program + ": " + std::strerror(error));
    }
    auto output = read_all(fds[0]);
    close(fds[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 127 && output.empty()) {
        return std::unexpected("Cannot start " + command.program);
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return std::unexpected(output);
    }
    return output;
}

}  // namespace

}  // namespace agentic_cmake::cmake

#endif // _WIN32

namespace agentic_cmake::cmake {

std::expected<std::string, std::string> run_configure(const ConfigureCommand& command) {
#ifdef _WIN32
    return run_process_windows(command);
#else
    return run_process(command);
#endif
}

} // namespace agentic_cmake::cmake
