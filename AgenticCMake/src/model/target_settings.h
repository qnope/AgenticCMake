#pragma once

#include <string>
#include <vector>

#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// The visibility keyword written before a value; None when there is no keyword (or no visibility at all).
enum class Visibility {
    None,
    Public,
    Private,
    Interface,
};

// One value of a target setting with its visibility.
struct SettingValue {
    std::string value{};
    Visibility visibility = Visibility::None;

    friend bool operator==(const SettingValue&, const SettingValue&) = default;
};

// The settings of a target, per category, each in the order of its values.
struct TargetSettings {
    std::vector<SettingValue> links{};
    std::vector<SettingValue> compile_features{};
    std::vector<SettingValue> compile_definitions{};
    std::vector<SettingValue> include_directories{};
    std::vector<SettingValue> compile_options{};
    std::vector<SettingValue> sources{};

    friend bool operator==(const TargetSettings&, const TargetSettings&) = default;
};

}  // namespace agentic_cmake::model
