#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <ranges>

#include <QtLogging>

#include <string>
#include <vector>

#include "temp_folder.h"
#include "tool/target_structure_edits.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

// A source folder that does not exist: no subdirectory of it exists on disk.
const std::filesystem::path NoFolder = "/nonexistent/agentic_cmake_target_structure_edits_test";

SettingValue unlocked(std::string value, Visibility visibility) {
    return {.value = std::move(value), .visibility = visibility, .call = {.file = "CMakeLists.txt", .line = 3}};
}

SettingValue locked(std::string value, Visibility visibility) {
    return {.value = std::move(value),
            .visibility = visibility,
            .call = {.file = "CMakeLists.txt", .line = 5, .lock = CallLock::Written}};
}

// `app` (in `app/`) links `core` unlocked and `iface` locked; `core` has PUBLIC, PRIVATE and no-keyword values;
// `iface` is an interface library; `guarded` has a locked PRIVATE value; `generated` is not editable (created
// by a function); `zlib` is external.
PendingProject sample_pending(std::filesystem::path source_folder = NoFolder) {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .directory = 1,
               .dependencies = {"core", "iface"},
               .definition_file = "app/CMakeLists.txt",
               .editable = true};
    app.declared.links = {unlocked("core", Visibility::Private), locked("iface", Visibility::Private)};
    Target core{.name = "core", .type = TargetType::StaticLibrary, .definition_file = "CMakeLists.txt", .editable = true};
    core.declared.include_directories = {unlocked("include", Visibility::Public)};
    core.declared.sources = {unlocked("core.cpp", Visibility::Private)};
    core.declared.compile_definitions = {unlocked("CORE", Visibility::Private)};
    Target iface{.name = "iface", .type = TargetType::InterfaceLibrary, .editable = true};
    iface.declared.include_directories = {unlocked("api", Visibility::Interface)};
    Target guarded{.name = "guarded", .type = TargetType::StaticLibrary, .editable = true};
    guarded.declared.compile_options = {locked("${FLAGS}", Visibility::Private)};
    Target generated{.name = "generated", .type = TargetType::Executable};
    Target zlib{.name = "zlib", .type = TargetType::StaticLibrary, .external = true};
    return PendingProject{
        .source_folder = std::move(source_folder),
        .project = Project{{Directory{.source_path = ".",
                                      .subdirectories = {1},
                                      .targets = {"core", "iface", "guarded", "generated"}},
                            Directory{.source_path = "app", .parent = 0, .targets = {"app"}}},
                           {app, core, iface, guarded, generated, zlib}},
    };
}

const Target& target(const PendingProject& pending, std::string_view name) {
    return *std::ranges::find(pending.project.targets(), name, &Target::name);
}

std::vector<std::string> link_names(const PendingProject& pending, std::string_view name) {
    auto links = target(pending, name).declared.links | std::views::transform(&SettingValue::value);
    return {links.begin(), links.end()};
}

std::vector<std::string> target_names(const PendingProject& pending) {
    auto names = pending.project.targets() | std::views::transform(&Target::name);
    return {names.begin(), names.end()};
}

// Records the Qt messages (warnings, ...) printed while it lives, instead of printing them.
class QtMessageRecorder {
public:
    QtMessageRecorder() { previous_handler = qInstallMessageHandler(record); }
    ~QtMessageRecorder() {
        qInstallMessageHandler(previous_handler);
        messages().clear();
    }
    QtMessageRecorder(const QtMessageRecorder&) = delete;
    QtMessageRecorder& operator=(const QtMessageRecorder&) = delete;

    static std::vector<std::string>& messages() {
        static std::vector<std::string> recorded;
        return recorded;
    }

private:
    static void record(QtMsgType, const QMessageLogContext&, const QString& message) {
        messages().push_back(message.toStdString());
    }

    QtMessageHandler previous_handler = nullptr;
};

// The edit made by `edit` is refused with a message, and prints no Qt message.
template <typename Edit>
void expect_refused_silently(Edit edit) {
    const QtMessageRecorder recorder;
    const EditResult result = edit();
    ASSERT_FALSE(result.has_value());
    EXPECT_FALSE(result.error().empty());
    EXPECT_TRUE(QtMessageRecorder::messages().empty()) << QtMessageRecorder::messages().front();
}

void expect_refused(const EditResult& result) {
    ASSERT_FALSE(result.has_value());
    EXPECT_FALSE(result.error().empty());
}

NewTarget new_target(std::string name, std::size_t directory = 0, std::optional<std::string> subdirectory = {}) {
    return {.name = std::move(name),
            .type = TargetType::Executable,
            .directory = directory,
            .subdirectory = std::move(subdirectory)};
}

}  // namespace

TEST(TargetStructureEdits, RenamingUpdatesTheTargetItsDirectoryAndTheUnlockedLinks) {
    const auto result = rename_target(sample_pending(), "core", "engine");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_FALSE(result->project.find_target("core"));
    ASSERT_TRUE(result->project.find_target("engine"));
    EXPECT_EQ(target(*result, "engine").directory, 0U);
    EXPECT_EQ(target(*result, "engine").declared.sources.size(), 1U);
    EXPECT_EQ(result->project.directories()[0].targets,
              (std::vector<std::string>{"engine", "iface", "guarded", "generated"}));
    EXPECT_EQ(link_names(*result, "app"), (std::vector<std::string>{"engine", "iface"}));
    EXPECT_EQ(target(*result, "app").dependencies, (std::vector<std::string>{"engine", "iface"}));
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"app", "engine"}));
}

TEST(TargetStructureEdits, ANameWithEveryAllowedCharacterIsAccepted) {
    const auto result = rename_target(sample_pending(), "core", "Core_2.x+y-z");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(result->project.find_target("Core_2.x+y-z"));
}

TEST(TargetStructureEdits, RenamingIsRefusedForAnEmptyOrInvalidName) {
    const auto pending = sample_pending();
    for (const auto* name : {"", "my core", "a/b", "a$b", "x;y", "c\xc3\xa9"}) {
        SCOPED_TRACE(name);
        expect_refused_silently([&] { return rename_target(pending, "core", name); });
    }
}

TEST(TargetStructureEdits, RenamingIsRefusedForANameInUse) {
    expect_refused(rename_target(sample_pending(), "core", "app"));
    expect_refused(rename_target(sample_pending(), "core", "zlib"));
}

TEST(TargetStructureEdits, RenamingIsRefusedWhenTheNameIsNotEditable) {
    expect_refused(rename_target(sample_pending(), "generated", "gen"));
    expect_refused(rename_target(sample_pending(), "zlib", "z"));
}

TEST(TargetStructureEdits, RenamingIsRefusedWhenALockedLinkNamesTheTarget) {
    expect_refused(rename_target(sample_pending(), "iface", "api"));
}

TEST(TargetStructureEdits, RenamingIsRefusedWhenAValueOfTheTargetIsLocked) {
    const auto pending = sample_pending();
    expect_refused_silently([&] { return rename_target(pending, "guarded", "kept"); });
    expect_refused(rename_target(pending, "app", "main"));
    EXPECT_TRUE(pending.project.find_target("guarded"));
    EXPECT_TRUE(pending.project.find_target("app"));
}

TEST(TargetStructureEdits, ChangingToAnInterfaceLibraryMakesPublicValuesInterfaceAndRemovesPrivateOnes) {
    const auto result = change_type(sample_pending(), "core", TargetType::InterfaceLibrary);
    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& core = target(*result, "core");
    EXPECT_EQ(core.type, TargetType::InterfaceLibrary);
    EXPECT_EQ(core.declared.include_directories,
              (std::vector{SettingValue{.value = "include", .visibility = Visibility::Interface}}));
    EXPECT_TRUE(core.declared.sources.empty());
    EXPECT_TRUE(core.declared.compile_definitions.empty());
    EXPECT_TRUE(result->changed_targets.contains("core"));
}

TEST(TargetStructureEdits, ChangingToAnotherTypeKeepsTheValues) {
    const auto pending = sample_pending();
    const auto result = change_type(pending, "guarded", TargetType::SharedLibrary);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(target(*result, "guarded").type, TargetType::SharedLibrary);
    EXPECT_EQ(target(*result, "guarded").declared, target(pending, "guarded").declared);
    EXPECT_TRUE(result->changed_targets.contains("guarded"));
}

TEST(TargetStructureEdits, ChangingToAnInterfaceLibraryIsRefusedWhenAChangedValueIsLocked) {
    expect_refused(change_type(sample_pending(), "guarded", TargetType::InterfaceLibrary));
}

TEST(TargetStructureEdits, ChangingTheTypeIsRefusedWhenItIsNotEditable) {
    expect_refused(change_type(sample_pending(), "generated", TargetType::StaticLibrary));
    expect_refused(change_type(sample_pending(), "zlib", TargetType::SharedLibrary));
}

TEST(TargetStructureEdits, ChangingFromAnInterfaceLibraryKeepsTheValuesInterface) {
    const auto result = change_type(sample_pending(), "iface", TargetType::StaticLibrary);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(target(*result, "iface").type, TargetType::StaticLibrary);
    EXPECT_EQ(target(*result, "iface").declared.include_directories,
              (std::vector{SettingValue{.value = "api", .visibility = Visibility::Interface}}));
}

TEST(TargetStructureEdits, CreatingInADirectoryAddsATargetWithItsSourceToCreate) {
    auto request = new_target("tool", 1);
    request.type = TargetType::SharedLibrary;
    const auto result = create_target(sample_pending(), request);
    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& tool = target(*result, "tool");
    EXPECT_EQ(tool.type, TargetType::SharedLibrary);
    EXPECT_EQ(tool.directory, 1U);
    EXPECT_EQ(tool.definition_file, "app/CMakeLists.txt");
    EXPECT_TRUE(tool.editable);
    EXPECT_FALSE(tool.external);
    const TargetSettings with_source{.sources = {{.value = "tool.cpp", .visibility = Visibility::Private}}};
    EXPECT_EQ(tool.declared, with_source);
    EXPECT_EQ(result->sources_to_create, (std::vector<std::string>{"app/tool.cpp"}));
    EXPECT_EQ(result->project.directories()[1].targets, (std::vector<std::string>{"app", "tool"}));
    EXPECT_EQ(result->project.directories().size(), 2U);
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"tool"}));
}

TEST(TargetStructureEdits, EveryTypeButInterfaceLibraryGetsASource) {
    for (const auto type : {TargetType::Executable, TargetType::StaticLibrary, TargetType::SharedLibrary,
                            TargetType::ModuleLibrary, TargetType::ObjectLibrary}) {
        SCOPED_TRACE(static_cast<int>(type));
        auto request = new_target("tool");
        request.type = type;
        const auto result = create_target(sample_pending(), request);
        ASSERT_TRUE(result.has_value()) << result.error();
        EXPECT_EQ(target(*result, "tool").declared.sources.size(), 1U);
        EXPECT_EQ(result->sources_to_create, (std::vector<std::string>{"tool.cpp"}));
    }
}

TEST(TargetStructureEdits, AnInterfaceLibraryIsCreatedWithNoValue) {
    auto request = new_target("tool", 1);
    request.type = TargetType::InterfaceLibrary;
    const auto result = create_target(sample_pending(), request);
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(target(*result, "tool").declared, TargetSettings{});
    EXPECT_TRUE(result->sources_to_create.empty());
}

TEST(TargetStructureEdits, CreatingInANewSubdirectoryAddsADirectoryToTheProject) {
    const auto result = create_target(sample_pending(), new_target("tool", 1, "tool"));
    ASSERT_TRUE(result.has_value()) << result.error();
    const auto& directories = result->project.directories();
    ASSERT_EQ(directories.size(), 3U);
    EXPECT_EQ(directories[2].source_path, "app/tool");
    EXPECT_EQ(directories[2].parent, 1U);
    EXPECT_EQ(directories[2].targets, std::vector<std::string>{"tool"});
    EXPECT_EQ(directories[1].subdirectories, std::vector<std::size_t>{2});
    EXPECT_EQ(target(*result, "tool").directory, 2U);
    EXPECT_EQ(target(*result, "tool").definition_file, "app/tool/CMakeLists.txt");
    EXPECT_EQ(result->sources_to_create, (std::vector<std::string>{"app/tool/tool.cpp"}));
}

TEST(TargetStructureEdits, ANewSubdirectoryOfTheTopLevelDirectoryHasNoDotInItsPath) {
    const auto result = create_target(sample_pending(), new_target("tool", 0, "tools"));
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(result->project.directories()[2].source_path, "tools");
    EXPECT_EQ(target(*result, "tool").definition_file, "tools/CMakeLists.txt");
}

TEST(TargetStructureEdits, CreatingIsRefusedForANameRefusedByRenaming) {
    const auto pending = sample_pending();
    for (const auto* name : {"", "my tool", "a/b", "app", "zlib"}) {
        SCOPED_TRACE(name);
        expect_refused_silently([&] { return create_target(pending, new_target(name)); });
    }
}

TEST(TargetStructureEdits, CreatingIsRefusedForAnEmptySubdirectoryOrOneWithASlash) {
    const auto pending = sample_pending();
    for (const auto* subdirectory : {"", "a/b", "a\\b"}) {
        SCOPED_TRACE(subdirectory);
        expect_refused_silently([&] { return create_target(pending, new_target("tool", 0, subdirectory)); });
    }
}

TEST(TargetStructureEdits, CreatingIsRefusedForASubdirectoryAlreadyInTheProject) {
    const auto pending = *create_target(sample_pending(), new_target("tool", 0, "tools"));
    expect_refused(create_target(pending, new_target("other", 0, "tools")));
    expect_refused(create_target(pending, new_target("other", 0, "app")));
}

TEST(TargetStructureEdits, DeletingRemovesTheTargetAndItsUnlockedLinks) {
    const auto result = delete_target(sample_pending(), "core");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_FALSE(result->project.find_target("core"));
    EXPECT_EQ(result->project.directories()[0].targets,
              (std::vector<std::string>{"iface", "guarded", "generated"}));
    EXPECT_EQ(link_names(*result, "app"), std::vector<std::string>{"iface"});
    EXPECT_EQ(target(*result, "app").dependencies, std::vector<std::string>{"iface"});
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"app"}));
}

TEST(TargetStructureEdits, DeletingIsRefusedWhenTheTargetIsNotEditable) {
    expect_refused(delete_target(sample_pending(), "generated"));
    expect_refused(delete_target(sample_pending(), "zlib"));
    expect_refused(delete_target(sample_pending(), "nope"));
}

TEST(TargetStructureEdits, DeletingIsRefusedWhenALockedLinkNamesTheTarget) {
    expect_refused(delete_target(sample_pending(), "iface"));
}

TEST(TargetStructureEdits, DeletingIsRefusedWhenAValueOfTheTargetIsLocked) {
    const auto pending = sample_pending();
    expect_refused_silently([&] { return delete_target(pending, "guarded"); });
    expect_refused(delete_target(pending, "app"));
    EXPECT_EQ(target_names(pending), (std::vector<std::string>{"app", "core", "iface", "guarded", "generated", "zlib"}));
}

TEST(TargetStructureEdits, AcceptanceRenameRetypeCreateAndDelete) {
    auto pending = sample_pending();
    auto directories = pending.project.directories();
    directories[0].subdirectories.push_back(2);
    directories.push_back(Directory{.source_path = "tools", .parent = 0});
    pending.project = Project{std::move(directories), pending.project.targets()};

    pending = *rename_target(pending, "core", "engine");
    EXPECT_EQ(link_names(pending, "app"), (std::vector<std::string>{"engine", "iface"}));

    pending = *change_type(pending, "engine", TargetType::InterfaceLibrary);
    EXPECT_EQ(target(pending, "engine").declared.include_directories,
              (std::vector{SettingValue{.value = "include", .visibility = Visibility::Interface}}));
    EXPECT_TRUE(target(pending, "engine").declared.sources.empty());

    const auto before = target_names(pending);
    const auto created = create_target(pending, new_target("tool", 2, "tool"));
    ASSERT_TRUE(created.has_value()) << created.error();
    EXPECT_EQ(created->project.directories()[3].source_path, "tools/tool");
    EXPECT_EQ(target(*created, "tool").directory, 3U);
    const auto deleted = delete_target(*created, "tool");
    ASSERT_TRUE(deleted.has_value()) << deleted.error();
    EXPECT_EQ(target_names(*deleted), before);
}


namespace {

SettingValue alias(std::string name, CallLock lock = CallLock::None) {
    return {.value = std::move(name), .call = {.file = "CMakeLists.txt", .line = 2, .lock = lock}};
}

// The sample project named `Demo`, where `core` has the alias `Demo::core` (with this lock), that `app` links
// unlocked, and `iface` links with this lock, beside its link to `core`.
PendingProject aliased_pending(CallLock alias_lock = CallLock::None, CallLock link_lock = CallLock::None) {
    const auto sample = sample_pending();
    auto targets = sample.project.targets();
    for (auto& changed : targets) {
        if (changed.name == "core") {
            changed.declared.aliases = {alias("Demo::core", alias_lock)};
        } else if (changed.name == "app") {
            changed.declared.links.push_back(unlocked("Demo::core", Visibility::Private));
        } else if (changed.name == "iface") {
            auto link = unlocked("Demo::core", Visibility::Interface);
            link.call.lock = link_lock;
            changed.declared.links = {link};
            changed.dependencies = {"core"};
        }
    }
    auto pending = sample;
    pending.project = Project{sample.project.directories(), std::move(targets), {{"Demo::core", "core"}}, "Demo"};
    return pending;
}

}  // namespace

TEST(TargetStructureEdits, RenamingMakesTheAliasesOfTheTargetAliasTheNewName) {
    const auto result = rename_target(aliased_pending(), "core", "base");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(result->project.aliases(), (Project::Aliases{{"Demo::core", "base"}}));
    EXPECT_EQ(target(*result, "base").declared.aliases, std::vector{alias("Demo::core")});
    EXPECT_EQ(link_names(*result, "app"), (std::vector<std::string>{"base", "iface", "Demo::core"}));
    EXPECT_EQ(link_names(*result, "iface"), std::vector<std::string>{"Demo::core"});
    EXPECT_EQ(target(*result, "iface").dependencies, std::vector<std::string>{"base"});
    EXPECT_TRUE(result->changed_targets.contains("base"));
    EXPECT_EQ(result->project.name(), "Demo");
}

TEST(TargetStructureEdits, RenamingIsRefusedWhenALockedAliasCallNamesTheTarget) {
    for (const auto lock : {CallLock::Written, CallLock::Block, CallLock::OtherFile}) {
        SCOPED_TRACE(static_cast<int>(lock));
        expect_refused_silently([&] { return rename_target(aliased_pending(lock), "core", "base"); });
    }
}

TEST(TargetStructureEdits, DeletingRemovesTheAliasesOfTheTargetAndTheUnlockedLinksToThem) {
    const auto result = delete_target(aliased_pending(), "core");
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_TRUE(result->project.aliases().empty());
    EXPECT_EQ(link_names(*result, "app"), std::vector<std::string>{"iface"});
    EXPECT_EQ(target(*result, "app").dependencies, std::vector<std::string>{"iface"});
    EXPECT_TRUE(link_names(*result, "iface").empty());
    EXPECT_TRUE(target(*result, "iface").dependencies.empty());
    EXPECT_EQ(result->changed_targets, (std::set<std::string, std::less<>>{"app", "iface"}));
    EXPECT_EQ(result->project.name(), "Demo");
}

TEST(TargetStructureEdits, DeletingIsRefusedWhenAnAliasOfTheTargetIsLocked) {
    for (const auto lock : {CallLock::Written, CallLock::Block, CallLock::OtherFile}) {
        SCOPED_TRACE(static_cast<int>(lock));
        expect_refused_silently([&] { return delete_target(aliased_pending(lock), "core"); });
    }
}

TEST(TargetStructureEdits, DeletingIsRefusedWhenALockedLinkNamesAnAliasOfTheTarget) {
    const auto pending = aliased_pending(CallLock::None, CallLock::Written);
    expect_refused_silently([&] { return delete_target(pending, "core"); });
    EXPECT_TRUE(pending.project.find_target("core"));
}

TEST(TargetStructureEdits, AcceptanceRenameAndDeleteATargetWithAnAlias) {
    const auto renamed = rename_target(aliased_pending(), "core", "base");
    ASSERT_TRUE(renamed.has_value()) << renamed.error();
    EXPECT_EQ(renamed->project.aliases().at("Demo::core"), "base");
    const auto deleted = delete_target(*renamed, "base");
    ASSERT_TRUE(deleted.has_value()) << deleted.error();
    EXPECT_FALSE(deleted->project.aliases().contains("Demo::core"));
    EXPECT_FALSE(std::ranges::contains(link_names(*deleted, "app"), std::string{"Demo::core"}));
}

namespace {

// A source folder of its own for the running test, with the directory `app/tool` on disk.
std::filesystem::path test_folder() {
    const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
    const auto folder =
        agentic_cmake::tests::process_temp_folder() / "target_structure_edits_test" / info->name();
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "app" / "tool");
    return folder;
}

}  // namespace

TEST(TargetStructureEditsDisk, CreatingIsRefusedForASubdirectoryThatExistsOnDisk) {
    const auto pending = sample_pending(test_folder());
    expect_refused(create_target(pending, new_target("tool", 1, "tool")));
    const auto elsewhere = create_target(pending, new_target("tool", 1, "other"));
    EXPECT_TRUE(elsewhere.has_value()) << elsewhere.error();
}

TEST(TargetStructureEditsDisk, ASourceOfANewTargetThatExistsOnDiskIsNotToCreate) {
    const auto folder = test_folder();
    std::ofstream{folder / "app" / "cli.cpp"};
    const auto result = create_target(sample_pending(folder), new_target("cli", 1));
    ASSERT_TRUE(result.has_value()) << result.error();
    EXPECT_EQ(target(*result, "cli").declared.sources.size(), 1U);
    EXPECT_TRUE(result->sources_to_create.empty());
}

TEST(TargetStructureEdits, StructureEditsKeepTheDeclaredOptions) {
    auto pending = sample_pending();
    const std::vector<DeclaredOption> options{{.name = "ENABLE_TESTS", .help = "Build the tests"}};
    pending.project = pending.project.with_options(options);

    const auto renamed = rename_target(pending, "core", "engine");
    const auto changed = change_type(pending, "core", TargetType::SharedLibrary);
    const auto created = create_target(pending, new_target("tool"));
    const auto deleted = delete_target(pending, "core");

    for (const auto* result : {&renamed, &changed, &created, &deleted}) {
        ASSERT_TRUE(result->has_value()) << result->error();
        EXPECT_EQ((*result)->project.options(), options);
    }
}
