module;

// POSIX implementation here; configure_runner_windows.cppm holds the Windows one.
#ifndef _WIN32

#include <cerrno>
#include <cstring>

#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

export module agentic_cmake.cmake.configure_runner;

import std;

import agentic_cmake.cmake.configure_command;
import agentic_cmake.cmake.configure_runner_windows;

#ifndef _WIN32

namespace agentic_cmake::cmake {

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

} // namespace agentic_cmake::cmake

#endif // _WIN32

export namespace agentic_cmake::cmake {

// Runs a configure command: its output on success, else its output or the start error.
std::expected<std::string, std::string> run_configure(const ConfigureCommand& command) {
#ifdef _WIN32
    return run_process_windows(command);
#else
    return run_process(command);
#endif
}

} // namespace agentic_cmake::cmake
