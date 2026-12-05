// Windows implementation of the configure runner; its body is empty elsewhere.
#include "cmake/configure_runner_windows.h"

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "cmake/configure_command.h"

namespace agentic_cmake::cmake {

namespace {

// Quotes one argument with the rules of CommandLineToArgvW, only when it needs it:
// cmd.exe reads its switches raw, and takes `"/c" "x"` as the command `" "x"`.
std::string quoted_argument(const std::string& argument) {
    if (!argument.empty() && argument.find_first_of(" \t\n\v\"") == std::string::npos) {
        return argument;
    }
    std::string result = "\"";
    std::size_t backslashes = 0;
    for (const char character : argument) {
        if (character == '\\') {
            ++backslashes;
            continue;
        }
        result.append(character == '"' ? backslashes * 2 + 1 : backslashes, '\\');
        backslashes = 0;
        result += character;
    }
    result.append(backslashes * 2, '\\');
    return result + "\"";
}

std::string command_line_of(const ConfigureCommand& command) {
    auto line = quoted_argument(command.program);
    for (const auto& argument : command.arguments) {
        line += " " + quoted_argument(argument);
    }
    return line;
}

std::string read_all(HANDLE handle) {
    std::string output;
    char buffer[4096];
    DWORD size = 0;
    while (ReadFile(handle, buffer, sizeof buffer, &size, nullptr) && size != 0) {
        output.append(buffer, size);
    }
    return output;
}

std::string start_error(const ConfigureCommand& command) {
    return "Cannot start " + command.program + ": error " + std::to_string(GetLastError());
}

}  // namespace

std::expected<std::string, std::string> run_process_windows(const ConfigureCommand& command) {
    SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE read_end = nullptr;
    HANDLE write_end = nullptr;
    if (!CreatePipe(&read_end, &write_end, &attributes, 0)) {
        return std::unexpected(start_error(command));
    }
    SetHandleInformation(read_end, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOA startup{};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = write_end;
    startup.hStdError = write_end;
    PROCESS_INFORMATION process{};
    auto line = command_line_of(command);
    const auto folder = command.working_folder ? command.working_folder->string() : std::string{};
    const bool started = CreateProcessA(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                        command.working_folder ? folder.c_str() : nullptr, &startup, &process);
    auto error = started ? std::string{} : start_error(command);
    CloseHandle(write_end);
    if (!started) {
        CloseHandle(read_end);
        return std::unexpected(error);
    }
    auto output = read_all(read_end);
    CloseHandle(read_end);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);
    if (code != 0) {
        return std::unexpected(output);
    }
    return output;
}

} // namespace agentic_cmake::cmake

#endif // _WIN32
