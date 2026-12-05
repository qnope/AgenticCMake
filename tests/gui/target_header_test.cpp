#include <gtest/gtest.h>

#include "model/project.h"

#include "gui/target_header.h"

using agentic_cmake::gui::target_header;
using agentic_cmake::model::Target;
using agentic_cmake::model::TargetType;

TEST(TargetHeader, ExecutableWithALineGivesItsNameTypeFileAndLine) {
    const auto header = target_header(Target{.name = "app", .type = TargetType::Executable,
                                             .definition_file = "src/CMakeLists.txt", .definition_line = 12});

    EXPECT_EQ(header.name, QString("app"));
    EXPECT_EQ(header.type, QString("Executable"));
    EXPECT_EQ(header.definition, QString("src/CMakeLists.txt:12"));
    EXPECT_TRUE(header.mention.isEmpty());
}

TEST(TargetHeader, StaticLibraryWithLineZeroGivesOnlyTheFile) {
    const auto header = target_header(Target{.name = "core", .type = TargetType::StaticLibrary,
                                             .definition_file = "CMakeLists.txt", .definition_line = 0});

    EXPECT_EQ(header.type, QString("Static library"));
    EXPECT_EQ(header.definition, QString("CMakeLists.txt"));
}

TEST(TargetHeader, ExternalTargetIsAnExternalDependency) {
    const auto header = target_header(Target{.name = "zlib", .type = TargetType::SharedLibrary,
                                             .definition_file = "build/_deps/zlib-src/CMakeLists.txt",
                                             .definition_line = 3, .external = true});

    EXPECT_EQ(header.type, QString("Shared library"));
    EXPECT_EQ(header.mention, QString("External dependency"));
}

TEST(TargetHeader, ConditionalTargetIsConditional) {
    const auto header = target_header(Target{.name = "tool", .type = TargetType::InterfaceLibrary,
                                             .conditional = true});

    EXPECT_EQ(header.type, QString("Interface library"));
    EXPECT_EQ(header.mention, QString("Conditional"));
}

TEST(TargetHeader, ExternalTargetWithoutDefinitionFileHasNoTypeAndNoDefinition) {
    const auto header = target_header(Target{.name = "Threads::Threads", .external = true});

    EXPECT_EQ(header.name, QString("Threads::Threads"));
    EXPECT_TRUE(header.type.isEmpty());
    EXPECT_TRUE(header.definition.isEmpty());
    EXPECT_EQ(header.mention, QString("External dependency"));
}

TEST(TargetHeader, ProjectTargetWithoutDefinitionFileKeepsItsTypeAndHasNoDefinition) {
    const auto header = target_header(Target{.name = "app", .type = TargetType::Executable, .definition_line = 4});

    EXPECT_EQ(header.type, QString("Executable"));
    EXPECT_TRUE(header.definition.isEmpty());
}
