#include "loader/file_api_reply.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "model/project.h"

namespace agentic_cmake::loader {

namespace {

namespace fs = std::filesystem;
using model::TargetType;
using nlohmann::json;

template <typename T>
using Result = std::expected<T, std::string>;

Result<json> read_json(const fs::path& file) {
    std::ifstream stream{file};
    if (!stream) {
        return std::unexpected("Cannot open File API file " + file.string());
    }
    json parsed = json::parse(stream, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        return std::unexpected("Malformed File API file " + file.string());
    }
    return parsed;
}

// Index names hold their timestamp, so the newest is the greatest name.
Result<fs::path> newest_index(const fs::path& reply) {
    std::error_code error;
    std::optional<fs::path> newest;
    for (const auto& entry : fs::directory_iterator{reply, error}) {
        const auto name = entry.path().filename().string();
        if (name.starts_with("index-") && name.ends_with(".json") &&
            (!newest || name > newest->filename().string())) {
            newest = entry.path();
        }
    }
    if (error || !newest) {
        return std::unexpected("No File API reply in " + reply.string());
    }
    return *newest;
}

TargetType target_type(const std::string& type) {
    static const std::map<std::string, TargetType> Types{
        {"EXECUTABLE", TargetType::Executable},
        {"STATIC_LIBRARY", TargetType::StaticLibrary},
        {"SHARED_LIBRARY", TargetType::SharedLibrary},
        {"MODULE_LIBRARY", TargetType::ModuleLibrary},
        {"OBJECT_LIBRARY", TargetType::ObjectLibrary},
        {"INTERFACE_LIBRARY", TargetType::InterfaceLibrary},
    };
    const auto found = Types.find(type);
    return found == Types.end() ? TargetType::Utility : found->second;
}

std::vector<model::Directory> read_directories(const json& configuration) {
    std::vector<model::Directory> directories;
    for (const auto& entry : configuration.at("directories")) {
        model::Directory directory{.source_path = entry.at("source").get<std::string>()};
        if (entry.contains("parentIndex")) {
            directory.parent = entry.at("parentIndex").get<std::size_t>();
        }
        directory.subdirectories = entry.value("childIndexes", std::vector<std::size_t>{});
        directories.push_back(std::move(directory));
    }
    return directories;
}

// The node of the target's backtrace is its add_* call; files are source-relative.
std::pair<std::string, int> read_definition(const json& reply_target) {
    if (!reply_target.contains("backtrace")) {
        return {};
    }
    const auto& graph = reply_target.at("backtraceGraph");
    const auto& node = graph.at("nodes").at(reply_target.at("backtrace").get<std::size_t>());
    return {graph.at("files").at(node.at("file").get<std::size_t>()).get<std::string>(), node.value("line", 0)};
}

// Build-order dependencies miss interface libraries, which only appear as link items.
std::vector<std::string> read_dependencies(const json& reply_target, const std::map<std::string, std::string>& names) {
    std::vector<std::string> dependencies;
    for (const auto* key : {"dependencies", "linkLibraries", "interfaceLinkLibraries"}) {
        for (const auto& dependency : reply_target.value(key, json::array())) {
            const auto found = names.find(dependency.value("id", ""));
            if (found != names.end() && std::ranges::find(dependencies, found->second) == dependencies.end()) {
                dependencies.push_back(found->second);
            }
        }
    }
    return dependencies;
}

// Utility targets that Visual Studio and Xcode add on their own; they are not the project's.
bool is_generator_target(const json& entry) {
    static const std::vector<std::string> Names{"ALL_BUILD", "ZERO_CHECK", "INSTALL", "install",
                                                "RUN_TESTS", "PACKAGE", "package"};
    return std::ranges::find(Names, entry.value("name", "")) != Names.end();
}

// Interface libraries are listed apart, as abstract targets.
std::vector<json> target_entries(const json& configuration) {
    std::vector<json> entries;
    for (const auto* key : {"targets", "abstractTargets"}) {
        for (const auto& entry : configuration.value(key, json::array())) {
            if (!is_generator_target(entry)) {
                entries.push_back(entry);
            }
        }
    }
    return entries;
}

model::Target make_target(const json& reply_target, const json& entry,
                          const std::map<std::string, std::string>& names) {
    auto [file, line] = read_definition(reply_target);
    return model::Target{.name = entry.at("name").get<std::string>(),
                         .type = target_type(reply_target.at("type").get<std::string>()),
                         .directory = entry.at("directoryIndex").get<std::size_t>(),
                         .dependencies = read_dependencies(reply_target, names),
                         .definition_file = std::move(file),
                         .definition_line = line};
}

// A target must sit in one of the directories of the codemodel.
Result<model::Target> read_target(const fs::path& reply, const json& entry,
                                  const std::map<std::string, std::string>& names, std::size_t directory_count) {
    const auto target_file = reply / entry.at("jsonFile").get<std::string>();
    const auto reply_target = read_json(target_file);
    if (!reply_target) {
        return std::unexpected(reply_target.error());
    }
    const auto malformed = std::unexpected("Malformed File API file " + target_file.string());
    try {
        auto target = make_target(*reply_target, entry, names);
        if (target.directory >= directory_count) {
            return malformed;
        }
        return target;
    } catch (const json::exception&) {
        return malformed;
    }
}

Result<std::vector<model::Target>> read_targets(const fs::path& reply, const json& configuration,
                                                std::size_t directory_count) {
    const auto entries = target_entries(configuration);
    std::map<std::string, std::string> names;
    for (const auto& entry : entries) {
        names[entry.at("id").get<std::string>()] = entry.at("name").get<std::string>();
    }
    std::vector<model::Target> targets;
    for (const auto& entry : entries) {
        auto target = read_target(reply, entry, names, directory_count);
        if (!target) {
            return std::unexpected(target.error());
        }
        targets.push_back(std::move(*target));
    }
    return targets;
}

Result<fs::path> find_codemodel(const fs::path& reply, const json& index) {
    for (const auto& object : index.value("objects", json::array())) {
        if (object.value("kind", "") == "codemodel") {
            return reply / object.at("jsonFile").get<std::string>();
        }
    }
    return std::unexpected("No codemodel in File API reply " + reply.string());
}

Result<fs::path> codemodel_file(const fs::path& reply, const fs::path& index_file, const json& index) {
    try {
        return find_codemodel(reply, index);
    } catch (const json::exception&) {
        return std::unexpected("Malformed File API file " + index_file.string());
    }
}

// Entries of the codemodel are read while its targets are, so its errors cover both.
Result<model::Project> make_project(const fs::path& reply, const json& codemodel) {
    const auto& configuration = codemodel.at("configurations").at(0);
    auto directories = read_directories(configuration);
    auto targets = read_targets(reply, configuration, directories.size());
    if (!targets) {
        return std::unexpected(targets.error());
    }
    for (const auto& target : *targets) {
        directories[target.directory].targets.push_back(target.name);
    }
    return model::Project{std::move(directories), std::move(*targets)};
}

// Parent and child indices must name directories of the codemodel.
bool directory_links_in_range(const std::vector<model::Directory>& directories) {
    const auto in_range = [&](std::size_t index) { return index < directories.size(); };
    return std::ranges::all_of(directories, [&](const model::Directory& directory) {
        return (!directory.parent || in_range(*directory.parent)) &&
               std::ranges::all_of(directory.subdirectories, in_range);
    });
}

Result<model::Project> read_codemodel(const fs::path& reply, const fs::path& file) {
    const auto codemodel = read_json(file);
    if (!codemodel) {
        return std::unexpected(codemodel.error());
    }
    const auto malformed = std::unexpected("Malformed File API file " + file.string());
    try {
        auto project = make_project(reply, *codemodel);
        if (project && !directory_links_in_range(project->directories())) {
            return malformed;
        }
        return project;
    } catch (const json::exception&) {
        return malformed;
    }
}

Result<model::Project> read_reply(const fs::path& reply) {
    const auto index_file = newest_index(reply);
    if (!index_file) {
        return std::unexpected(index_file.error());
    }
    const auto index = read_json(*index_file);
    if (!index) {
        return std::unexpected(index.error());
    }
    const auto codemodel = codemodel_file(reply, *index_file, *index);
    if (!codemodel) {
        return std::unexpected(codemodel.error());
    }
    return read_codemodel(reply, *codemodel);
}

}  // namespace

std::expected<model::Project, std::string> read_file_api_reply(const std::filesystem::path& build_folder) {
    // Composed part by part, so that every path it names has only native separators.
    const auto reply = fs::path{build_folder}.make_preferred() / ".cmake" / "api" / "v1" / "reply";
    try {
        return read_reply(reply);
    } catch (const std::exception& error) {
        return std::unexpected("Malformed File API reply in " + reply.string() + ": " + error.what());
    }
}

}  // namespace agentic_cmake::loader
