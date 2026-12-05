#include "loader/file_api_definition.h"

#include <filesystem>
#include <optional>

#include <nlohmann/json.hpp>

namespace agentic_cmake::loader {

namespace {

// Files of the backtrace graph are source-relative, or absolute outside the source.
std::string generic_path(const std::string& path) {
    return std::filesystem::path{path}.lexically_normal().generic_string();
}

}  // namespace

Definition read_definition(const nlohmann::json& reply_target, const std::string& directory_source) {
    Definition definition{.file = generic_path(directory_source + "/CMakeLists.txt"), .line = 0};
    if (!reply_target.contains("backtrace")) {
        return definition;
    }
    const auto& graph = reply_target.at("backtraceGraph");
    const auto& nodes = graph.at("nodes");
    std::optional<std::size_t> index = reply_target.at("backtrace").get<std::size_t>();
    // Bounded by the node count, so that a cycle of parents cannot loop forever.
    for (std::size_t step = 0; index && step < nodes.size(); ++step) {
        const auto& node = nodes.at(*index);
        const auto file = graph.at("files").at(node.at("file").get<std::size_t>()).get<std::string>();
        const auto line = node.value("line", 0);
        if (line > 0 && generic_path(file) == definition.file) {
            definition.line = line;
            return definition;
        }
        index = node.contains("parent") ? std::optional{node.at("parent").get<std::size_t>()} : std::nullopt;
    }
    return definition;
}

}  // namespace agentic_cmake::loader
