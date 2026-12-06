#pragma once

#include <optional>
#include <string>
#include <vector>

#include "cmake/cmake_cache.h"

namespace agentic_cmake::model {

// The field that edits the value of a cache variable.
enum class ValueEditor { ComboBox, CheckBox, LineEdit };

// The choices of the value of the named variable: the STRINGS of its cache entry when it
// has some, else the four build types for CMAKE_BUILD_TYPE, else none.
std::vector<std::string> cache_variable_choices(const std::string& name, const std::vector<cmake::CacheEntry>& cache);

// A combo box when there are choices, else a checkbox for BOOL, else a text field.
ValueEditor cache_variable_editor(const std::vector<std::string>& choices, const std::string& type);

// The type of a known variable, else the type of its cache entry, else none.
std::optional<std::string> default_cache_variable_type(const std::string& name,
                                                       const std::vector<cmake::CacheEntry>& cache);

// The known variables, then the names of the cache entries that are not INTERNAL or STATIC,
// sorted, each name once.
std::vector<std::string> cache_variable_suggestions(const std::vector<cmake::CacheEntry>& cache);

}  // namespace agentic_cmake::model
