#pragma once

#include <string>
#include <vector>

#include "model/fwd_decls.h"

namespace agentic_cmake::model {

// The place of a target in the layered graph: row 0 is the bottom row.
struct NodePlacement {
    std::string name;
    int row = 0;
    int column = 0;
};

using GraphLayout = std::vector<NodePlacement>;

// Places each target so that every dependency arrow points down.
GraphLayout layout_graph(const Project& project);

}  // namespace agentic_cmake::model
