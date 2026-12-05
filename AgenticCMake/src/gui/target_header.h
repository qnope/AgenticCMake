#pragma once

#include <QString>

#include "gui/fwd_decls.h"
#include "model/fwd_decls.h"

namespace agentic_cmake::gui {

// The texts of the header of the Target panel.
struct TargetHeader {
    QString name;
    // Empty when unknown: an external target without definition file.
    QString type;
    // `<file>:<line>`, only the file when the line is unknown (0); empty when the file is unknown.
    QString definition;
    // "External dependency", "Conditional", or empty.
    QString mention;

    friend bool operator==(const TargetHeader&, const TargetHeader&) = default;
};

// The name of a target type: "Executable", "Static library", ...
QString type_text(model::TargetType type);

TargetHeader target_header(const model::Target& target);

}  // namespace agentic_cmake::gui
