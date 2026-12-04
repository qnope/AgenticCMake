// Usage: fetch local <root> <relpath> | fetch http <root_url> <relpath> [timeout_ms]
#include <QCoreApplication>
#include <chrono>
#include <cstdio>
#include <iostream>
#include "loader/file_fetcher.h"
using namespace agentic_cmake::loader;
int main(int argc, char** argv) {
    QCoreApplication app{argc, argv};
    std::string mode = argv[1];
    FileReader reader = mode == "local" ? local_file_reader(argv[2])
        : (argc > 4 ? http_file_reader(argv[2], std::chrono::milliseconds{std::stoi(argv[4])}) : http_file_reader(argv[2]));
    auto start = std::chrono::steady_clock::now();
    auto result = reader(argv[3]);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    if (result) { std::cout << "OK (" << result->size() << " bytes, " << ms << " ms)\n" << result->substr(0, 400) << "\n"; return 0; }
    std::cout << "ERROR (" << ms << " ms): " << result.error() << "\n"; return 1;
}
