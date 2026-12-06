#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "temp_folder.h"
#include "loader/file_fetcher.h"
#include "loader/presets_loader.h"
#include "presets/presets_file.h"

namespace agentic_cmake::loader {
namespace {

namespace fs = std::filesystem;
using presets::PresetKind;

// A fake project source: the texts of the files by path relative to the project root. It records the
// paths it is asked for, in order.
class FakeFiles {
public:
    explicit FakeFiles(std::map<std::string, std::string> texts) : texts_{std::move(texts)} {}

    FileReader reader() {
        return [this](std::string_view path) -> std::expected<std::string, std::string> {
            requested_.emplace_back(path);
            const auto found = texts_.find(std::string{path});
            if (found == texts_.end()) {
                return std::unexpected{"Cannot read " + std::string{path}};
            }
            return found->second;
        };
    }

    const std::vector<std::string>& requested() const { return requested_; }

private:
    std::map<std::string, std::string> texts_;
    std::vector<std::string> requested_;
};

// "name@file" for each preset of `kind`, in order.
std::vector<std::string> names_and_files(const LoadedPresets& loaded, PresetKind kind) {
    std::vector<std::string> result;
    for (const SourcedPreset& sourced : loaded.of(kind)) {
        result.push_back(sourced.preset.name + "@" + sourced.file);
    }
    return result;
}

bool any_names(const std::vector<std::string>& warnings, std::string_view part) {
    for (const std::string& warning : warnings) {
        if (warning.find(part) != std::string::npos) {
            return true;
        }
    }
    return false;
}

TEST(PresetsLoader, NoPresetsFileGivesNoPresetsAndNoWarning) {
    FakeFiles files{{}};

    const LoadedPresets loaded = load_presets(files.reader());

    EXPECT_FALSE(loaded.presets_text.has_value());
    for (const PresetKind kind : presets::AllPresetKinds) {
        EXPECT_TRUE(loaded.of(kind).empty());
    }
    EXPECT_TRUE(loaded.warnings.empty());
}

TEST(PresetsLoader, FileWithoutIncludeGivesItsPresetsAndItsText) {
    const std::string text = R"({"version": 6, "configurePresets": [{"name": "debug"}],
        "buildPresets": [{"name": "debug", "configurePreset": "debug"}]})";
    FakeFiles files{{{"CMakePresets.json", text}}};

    const LoadedPresets loaded = load_presets(files.reader());

    EXPECT_EQ(loaded.presets_text, text);
    EXPECT_EQ(names_and_files(loaded, PresetKind::Configure), std::vector<std::string>{"debug@CMakePresets.json"});
    EXPECT_EQ(names_and_files(loaded, PresetKind::Build), std::vector<std::string>{"debug@CMakePresets.json"});
    EXPECT_TRUE(loaded.warnings.empty());
}

TEST(PresetsLoader, IncludedFilesAreReadRelativeToTheIncludingFileRecursively) {
    FakeFiles files{{
        {"CMakePresets.json", R"({"version": 6, "include": ["presets/ci.json"],
            "configurePresets": [{"name": "main"}]})"},
        {"presets/ci.json", R"({"version": 6, "include": ["../common.json"],
            "configurePresets": [{"name": "ci"}], "testPresets": [{"name": "ci-test"}]})"},
        {"common.json", R"({"version": 6, "configurePresets": [{"name": "common"}]})"},
    }};

    const LoadedPresets loaded = load_presets(files.reader());

    EXPECT_EQ(names_and_files(loaded, PresetKind::Configure),
              (std::vector<std::string>{"main@CMakePresets.json", "ci@presets/ci.json", "common@common.json"}));
    EXPECT_EQ(names_and_files(loaded, PresetKind::Test), std::vector<std::string>{"ci-test@presets/ci.json"});
    EXPECT_TRUE(loaded.warnings.empty());
}

TEST(PresetsLoader, FileIncludedTwiceOrInACycleIsReadOnce) {
    FakeFiles files{{
        {"CMakePresets.json", R"({"include": ["a.json", "b.json"]})"},
        {"a.json", R"({"include": ["common.json"], "configurePresets": [{"name": "a"}]})"},
        {"b.json", R"({"include": ["./common.json", "CMakePresets.json"], "configurePresets": [{"name": "b"}]})"},
        {"common.json", R"({"include": ["a.json"], "configurePresets": [{"name": "common"}]})"},
    }};

    const LoadedPresets loaded = load_presets(files.reader());

    EXPECT_EQ(names_and_files(loaded, PresetKind::Configure),
              (std::vector<std::string>{"a@a.json", "common@common.json", "b@b.json"}));
    EXPECT_EQ(files.requested(), (std::vector<std::string>{"CMakePresets.json", "a.json", "common.json", "b.json"}));
    EXPECT_TRUE(loaded.warnings.empty());
}

TEST(PresetsLoader, ReadOnlyProjectFetchesEveryFileThroughItsSource) {
    FakeFiles files{{
        {"CMakePresets.json", R"({"include": ["presets/ci.json"]})"},
        {"presets/ci.json", R"({"include": ["../common.json"]})"},
        {"common.json", R"({"configurePresets": [{"name": "common"}]})"},
    }};

    const LoadedPresets loaded = load_presets(files.reader());

    EXPECT_EQ(files.requested(),
              (std::vector<std::string>{"CMakePresets.json", "presets/ci.json", "common.json"}));
    EXPECT_EQ(names_and_files(loaded, PresetKind::Configure), std::vector<std::string>{"common@common.json"});
}

TEST(PresetsLoader, UnreadableIncludedFileGivesAWarningThatNamesItAndTheOthersAreKept) {
    FakeFiles files{{
        {"CMakePresets.json", R"({"include": ["missing.json", "ok.json"], "configurePresets": [{"name": "main"}]})"},
        {"ok.json", R"({"configurePresets": [{"name": "ok"}]})"},
    }};

    const LoadedPresets loaded = load_presets(files.reader());

    EXPECT_EQ(names_and_files(loaded, PresetKind::Configure),
              (std::vector<std::string>{"main@CMakePresets.json", "ok@ok.json"}));
    ASSERT_EQ(loaded.warnings.size(), 1U);
    EXPECT_TRUE(any_names(loaded.warnings, "missing.json"));
}

TEST(PresetsLoader, InvalidIncludedFileGivesAWarningThatNamesItAndItsPresetsAreLeftOut) {
    FakeFiles files{{
        {"CMakePresets.json", R"({"include": ["bad.json"], "configurePresets": [{"name": "main"}]})"},
        {"bad.json", R"({"configurePresets": [{"name": "lost"}, {"noname": true}]})"},
    }};

    const LoadedPresets loaded = load_presets(files.reader());

    EXPECT_EQ(names_and_files(loaded, PresetKind::Configure), std::vector<std::string>{"main@CMakePresets.json"});
    ASSERT_EQ(loaded.warnings.size(), 1U);
    EXPECT_TRUE(any_names(loaded.warnings, "bad.json"));
}

TEST(PresetsLoader, WarningOfABrokenIncludedFileDoesNotNameCMakePresetsJson) {
    FakeFiles files{{
        {"CMakePresets.json", R"({"include": ["presets/broken.json", "presets/noname.json"]})"},
        {"presets/broken.json", "{ not json"},
        {"presets/noname.json", R"({"configurePresets": [{"noname": true}]})"},
    }};

    const LoadedPresets loaded = load_presets(files.reader());

    ASSERT_EQ(loaded.warnings.size(), 2U);
    EXPECT_TRUE(any_names(loaded.warnings, "presets/broken.json"));
    EXPECT_TRUE(any_names(loaded.warnings, "presets/noname.json"));
    EXPECT_FALSE(any_names(loaded.warnings, "CMakePresets.json")) << loaded.warnings[0] << "\n" << loaded.warnings[1];
}

TEST(PresetsLoader, InvalidPresetsFileGivesAWarningThatNamesItAndNoPresets) {
    FakeFiles files{{{"CMakePresets.json", "{ not json"}}};

    const LoadedPresets loaded = load_presets(files.reader());

    EXPECT_EQ(loaded.presets_text, "{ not json");
    EXPECT_TRUE(loaded.of(PresetKind::Configure).empty());
    ASSERT_EQ(loaded.warnings.size(), 1U);
    EXPECT_TRUE(any_names(loaded.warnings, "CMakePresets.json"));
}

TEST(PresetsLoader, NameUsedTwiceInAKindGivesAWarningThatNamesIt) {
    FakeFiles files{{
        {"CMakePresets.json", R"({"include": ["more.json"], "configurePresets": [{"name": "debug"}],
            "buildPresets": [{"name": "debug"}]})"},
        {"more.json", R"({"configurePresets": [{"name": "debug"}]})"},
    }};

    const LoadedPresets loaded = load_presets(files.reader());

    ASSERT_EQ(loaded.warnings.size(), 1U);
    EXPECT_TRUE(any_names(loaded.warnings, "debug"));
    EXPECT_TRUE(any_names(loaded.warnings, "configurePresets"));
}

// A fresh empty folder named after the test, so that tests running in parallel never share it.
fs::path test_folder(const std::string& name) {
    const auto dir = agentic_cmake::tests::process_temp_folder() / "presets_loader_test" / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    return dir;
}

void write_file(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream{path} << text;
}

TEST(PresetsLoaderOnDisk, ReadsTheIncludedFilesOfAFolderAndWarnsAboutMissingFilesAndDuplicates) {
    const fs::path root = test_folder("ReadsTheIncludedFilesOfAFolder");
    write_file(root / "CMakePresets.json", R"({"version": 6, "include": ["presets/ci.json"],
        "configurePresets": [{"name": "main"}]})");
    write_file(root / "presets/ci.json", R"({"version": 6, "include": ["../common.json", "gone.json"],
        "configurePresets": [{"name": "ci"}, {"name": "main"}]})");
    write_file(root / "common.json", R"({"version": 6, "configurePresets": [{"name": "common"}]})");

    const LoadedPresets loaded = load_presets(local_file_reader(root));

    EXPECT_EQ(names_and_files(loaded, PresetKind::Configure),
              (std::vector<std::string>{"main@CMakePresets.json", "ci@presets/ci.json", "main@presets/ci.json",
                                        "common@common.json"}));
    EXPECT_EQ(loaded.warnings.size(), 2U);
    EXPECT_TRUE(any_names(loaded.warnings, "presets/gone.json"));
    EXPECT_TRUE(any_names(loaded.warnings, "main"));
}

}  // namespace
}  // namespace agentic_cmake::loader
