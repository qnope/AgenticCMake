#pragma once

#include <expected>
#include <string>
#include <string_view>

#include "cmake/option_edit.h"
#include "tool/fwd_decls.h"

namespace agentic_cmake::tool {

// The option edits of an edit session (option_edits.h): each tool pushes one command named after the option,
// "Create option <name>", "Edit option <name>" (the name before the edit) or "Delete option <name>", whose undo
// gives back the pending project; a refused edit pushes nothing and gives its message.
class OptionTools {
public:
    using Result = std::expected<void, std::string>;

    explicit OptionTools(EditSession& session);

    Result create_option(const cmake::OptionCall& option);
    Result edit_option(std::string_view name, const cmake::OptionCall& option);
    Result delete_option(std::string_view name);

private:
    EditSession* session_;
};

}  // namespace agentic_cmake::tool
