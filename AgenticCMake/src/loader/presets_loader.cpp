#include "loader/presets_loader.h"

#include <cstddef>
#include <filesystem>
#include <set>
#include <utility>

#include <QCoreApplication>
#include <QString>

namespace agentic_cmake::loader {
namespace {

QString to_qstring(std::string_view text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

// The path of `included`, relative to the folder of `including`, both relative to the project root.
std::string included_path(const std::string& including, const std::string& included) {
    const auto parent = std::filesystem::path{including}.parent_path();
    return (parent / included).lexically_normal().generic_string();
}

// Reads the presets files one after the other, depth first, each once.
class PresetsReader {
public:
    explicit PresetsReader(const FileReader& read_file) : read_file_{read_file} {}

    LoadedPresets read() {
        auto text = read_file_(PresetsFileName);
        if (!text) {
            return {};
        }
        result_.presets_text = *text;
        visited_.emplace(PresetsFileName);
        add_file(std::string{PresetsFileName}, *text);
        warn_about_duplicates();
        return std::move(result_);
    }

private:
    void read_included(const std::string& path) {
        if (!visited_.insert(path).second) {
            return;
        }
        const auto text = read_file_(path);
        if (!text) {
            warn_cannot_read(path, text.error());
            return;
        }
        add_file(path, *text);
    }

    void add_file(const std::string& path, std::string_view text) {
        auto file = presets::read_presets_file(text);
        if (!file) {
            warn_cannot_read(path, file.error());
            return;
        }
        for (const presets::PresetKind kind : presets::AllPresetKinds) {
            for (const presets::Preset& preset : file->of(kind)) {
                result_.presets[static_cast<std::size_t>(kind)].push_back({.preset = preset, .file = path});
            }
        }
        for (const std::string& include : file->includes) {
            read_included(included_path(path, include));
        }
    }

    void warn_about_duplicates() {
        for (const presets::PresetKind kind : presets::AllPresetKinds) {
            std::set<std::string, std::less<>> names;
            for (const SourcedPreset& sourced : result_.of(kind)) {
                if (!names.insert(sourced.preset.name).second) {
                    warn(QCoreApplication::translate("PresetsLoader", "The preset name %1 is used twice in %2")
                             .arg(to_qstring(sourced.preset.name), to_qstring(presets::kind_key(kind))));
                }
            }
        }
    }

    void warn_cannot_read(const std::string& path, const std::string& reason) {
        warn(QCoreApplication::translate("PresetsLoader", "Cannot read the presets file %1: %2")
                 .arg(to_qstring(path), to_qstring(reason)));
    }

    void warn(const QString& message) { result_.warnings.push_back(message.toStdString()); }

    const FileReader& read_file_;
    std::set<std::string, std::less<>> visited_;
    LoadedPresets result_;
};

}  // namespace

const std::vector<SourcedPreset>& LoadedPresets::of(presets::PresetKind kind) const {
    return presets[static_cast<std::size_t>(kind)];
}

LoadedPresets load_presets(const FileReader& read_file) {
    return PresetsReader{read_file}.read();
}

}  // namespace agentic_cmake::loader
