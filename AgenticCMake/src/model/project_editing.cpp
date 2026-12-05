#include "model/project_editing.h"

#include <utility>

#include "model/project.h"

namespace agentic_cmake::model {

bool ProjectEditing::loaded(LoadKind kind, const Project& project, const std::filesystem::path& source_folder,
                            bool read_only) {
    const PendingProject unedited{.source_folder = source_folder, .project = project};
    if (kind == LoadKind::Reconfigure && session_ && !read_only) {
        if (!session_->has_pending_edits()) {
            session_->set_state({.loaded = project, .pending = unedited});
        }
        return false;
    }
    stack_.clear();
    session_.reset();
    if (read_only) {
        return false;
    }
    session_ = std::make_unique<EditSession>(stack_, unedited);
    return true;
}

}  // namespace agentic_cmake::model
