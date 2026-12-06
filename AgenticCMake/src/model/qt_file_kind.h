#pragma once

#include <string_view>

#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// What Qt does with a file of a target.
enum class QtFileKind {
    Other,
    Form,      // a `.ui` file, compiled by AUTOUIC
    Resource,  // a `.qrc` file, compiled by AUTORCC
};

// Returns the Qt kind of `path` from its extension, whatever its case.
[[nodiscard]] QtFileKind qt_file_kind(std::string_view path);

}  // namespace agentic_cmake::model
