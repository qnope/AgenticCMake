#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "model/pending_project.h"
#include "model/project.h"
#include "tool/project_writer.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

const std::string AppText = "add_executable(app)\n"
                            "target_compile_features(app PRIVATE cxx_std_26)\n"
                            "target_precompile_headers(app PRIVATE pch.h)\n"
                            "target_link_libraries(app PRIVATE core)\n"
                            "if(WIN32)\n"
                            "  target_precompile_headers(app PRIVATE win.h)\n"
                            "endif()\n";

SettingValue at_line(std::string value, Visibility visibility, int line, CallLock lock = CallLock::None) {
    return {.value = std::move(value),
            .visibility = visibility,
            .call = {.file = "CMakeLists.txt", .line = line, .lock = lock}};
}

SettingValue created(std::string value, Visibility visibility = Visibility::None) {
    return {.value = std::move(value), .visibility = visibility};
}

// `app` as written in `text`: its features on line 2, its links on `link_line`.
Target loaded_app(int link_line) {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .definition_file = "CMakeLists.txt",
               .definition_line = 1,
               .editable = true};
    app.declared.compile_features = {at_line("cxx_std_26", Visibility::Private, 2)};
    app.declared.links = {at_line("core", Visibility::Private, link_line)};
    return app;
}

// `app` of AppText: its unlocked header pch.h on line 3, its locked header win.h under if() on line 6.
Target loaded_app_with_headers() {
    auto app = loaded_app(4);
    app.declared.precompile_headers = {at_line("pch.h", Visibility::Private, 3),
                                       at_line("win.h", Visibility::Private, 6, CallLock::Block)};
    return app;
}

Project project_of(Target app) { return Project{{Directory{.source_path = ".", .targets = {app.name}}}, {app}}; }

PendingProject pending_with(const Target& app) {
    return {.source_folder = "/nonexistent/agentic_cmake_project_writer_precompile_test",
            .project = project_of(app),
            .changed_targets = {app.name}};
}

// The new text of the only file changed when `loaded`, read from `text`, becomes `edited`.
std::string written_text(const Target& loaded, const Target& edited, const std::string& text) {
    const auto changes = project_changes(project_of(loaded), pending_with(edited), [&](const std::string& path) {
        return path == "CMakeLists.txt" ? std::optional{text} : std::nullopt;
    });
    EXPECT_TRUE(changes.has_value()) << changes.error();
    EXPECT_EQ(changes.value_or(std::vector<FileChange>{}).size(), 1U);
    return changes && !changes->empty() ? changes->front().new_text : std::string{};
}

}  // namespace

TEST(ProjectWriterPrecompile, HeadersAreWrittenAfterTheFeaturesAndBeforeTheLinks) {
    const auto loaded = loaded_app(3);
    auto edited = loaded;
    edited.declared.precompile_headers = {created("<vector>", Visibility::Private),
                                          created("pch.h", Visibility::Private)};

    EXPECT_EQ(written_text(loaded, edited,
                           "add_executable(app)\n"
                           "target_compile_features(app PRIVATE cxx_std_26)\n"
                           "target_link_libraries(app PRIVATE core)\n"),
              "add_executable(app)\n"
              "target_compile_features(app PRIVATE cxx_std_26)\n"
              "target_precompile_headers(app\n"
              "    PRIVATE\n"
              "        <vector>\n"
              "        pch.h\n"
              ")\n"
              "target_link_libraries(app PRIVATE core)\n");
}

TEST(ProjectWriterPrecompile, UnlockedCallIsReplacedAndLockedCallKept) {
    const auto loaded = loaded_app_with_headers();
    auto edited = loaded;
    edited.declared.precompile_headers[0].value = "<vector>";

    EXPECT_EQ(written_text(loaded, edited, AppText), "add_executable(app)\n"
                                                     "target_compile_features(app PRIVATE cxx_std_26)\n"
                                                     "target_precompile_headers(app PRIVATE <vector>)\n"
                                                     "target_link_libraries(app PRIVATE core)\n"
                                                     "if(WIN32)\n"
                                                     "  target_precompile_headers(app PRIVATE win.h)\n"
                                                     "endif()\n");
}

TEST(ProjectWriterPrecompile, ReuseIsWrittenOnOneLineInPlaceOfTheUnlockedHeaders) {
    const auto loaded = loaded_app_with_headers();
    auto edited = loaded;
    edited.declared.precompile_headers.erase(edited.declared.precompile_headers.begin());
    edited.declared.precompile_reuse = {created("core")};

    EXPECT_EQ(written_text(loaded, edited, AppText), "add_executable(app)\n"
                                                     "target_compile_features(app PRIVATE cxx_std_26)\n"
                                                     "target_precompile_headers(app REUSE_FROM core)\n"
                                                     "target_link_libraries(app PRIVATE core)\n"
                                                     "if(WIN32)\n"
                                                     "  target_precompile_headers(app PRIVATE win.h)\n"
                                                     "endif()\n");
}

TEST(ProjectWriterPrecompile, RemovedReuseRemovesItsCall) {
    auto loaded = loaded_app(3);
    loaded.declared.compile_features.clear();
    loaded.declared.precompile_reuse = {at_line("core", Visibility::None, 2)};
    auto edited = loaded;
    edited.declared.precompile_reuse.clear();

    EXPECT_EQ(written_text(loaded, edited, "add_executable(app)\n"
                                           "target_precompile_headers(app REUSE_FROM core)\n"
                                           "target_link_libraries(app PRIVATE core)\n"),
              "add_executable(app)\n"
              "target_link_libraries(app PRIVATE core)\n");
}

TEST(ProjectWriterPrecompile, NewTargetWritesItsHeadersAfterTheFeaturesAndBeforeTheLinks) {
    Target created_app{.name = "app",
                       .type = TargetType::Executable,
                       .definition_file = "CMakeLists.txt",
                       .editable = true};
    created_app.declared.compile_features = {created("cxx_std_26", Visibility::Private)};
    created_app.declared.precompile_headers = {created("<vector>", Visibility::Private)};
    created_app.declared.links = {created("core", Visibility::Private)};
    const Project empty{{Directory{.source_path = "."}}, {}};

    const auto changes = project_changes(empty, pending_with(created_app), [](const std::string&) {
        return std::optional<std::string>{};
    });

    ASSERT_TRUE(changes.has_value()) << changes.error();
    ASSERT_EQ(changes->size(), 1U);
    EXPECT_EQ(changes->front().new_text, "add_executable(app)\n"
                                         "target_compile_features(app PRIVATE cxx_std_26)\n"
                                         "target_precompile_headers(app PRIVATE <vector>)\n"
                                         "target_link_libraries(app PRIVATE core)\n");
}
