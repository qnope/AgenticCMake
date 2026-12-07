#include <filesystem>
#include <optional>
#include <string>

#include <gtest/gtest.h>

#include "loader/project_loader.h"
#include "loader/static_fallback_source.h"
#include "static_reader_test_helpers.h"

namespace agentic_cmake::loader {
namespace {

using namespace static_reader_test;

constexpr auto Output = "CMake Error at CMakeLists.txt:3 (add_library):\n  broken\n";

const FailedConfigure Failed{.build_folder = "/work/demo/build", .output = Output};

// B12
TEST(StaticFallback, GivesTheStaticReadEditableWithTheBuildFolderAndTheOutput) {
    const auto read = memory_reader({{"CMakeLists.txt", "option(WITH_GUI \"\" ON)\nadd_library(core)\n"}});

    const auto loaded = read_after_failed_configure(read, Failed);

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_TRUE(loaded->project.find_target("core").has_value());
    EXPECT_FALSE(loaded->read_only);
    EXPECT_EQ(loaded->build_folder, std::optional<std::filesystem::path>{"/work/demo/build"});
    EXPECT_TRUE(loaded->configure_failed);
    EXPECT_EQ(loaded->output, Output);
    ASSERT_EQ(loaded->variables.size(), 1U);
    EXPECT_EQ(loaded->variables[0].name, "WITH_GUI");
    EXPECT_EQ(loaded->texts.at("CMakeLists.txt"), "option(WITH_GUI \"\" ON)\nadd_library(core)\n");
}

// B12
TEST(StaticFallback, KeepsTheMissingFilesOfTheStaticRead) {
    const auto read = memory_reader({{"CMakeLists.txt", "add_subdirectory(gone)\nadd_library(core)\n"}});

    const auto loaded = read_after_failed_configure(read, Failed);

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    ASSERT_EQ(loaded->missing_files.size(), 1U);
    EXPECT_EQ(loaded->missing_files[0].path, "gone/CMakeLists.txt");
}

// B13
TEST(StaticFallback, WithoutRootGivesTheErrorOfTheStaticReadAndTheOutput) {
    const auto loaded = read_after_failed_configure(memory_reader({}), Failed);

    ASSERT_FALSE(loaded.has_value());
    const auto expected = read_project_statically(memory_reader({}));
    ASSERT_FALSE(expected.has_value());
    EXPECT_EQ(loaded.error().message, expected.error());
    EXPECT_EQ(loaded.error().output, Output);
}

}  // namespace
}  // namespace agentic_cmake::loader
