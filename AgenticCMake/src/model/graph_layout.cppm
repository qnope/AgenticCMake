module;

#include <algorithm>
#include <map>
#include <string>
#include <vector>

export module agentic_cmake.model.graph_layout;

import agentic_cmake.model.project;

namespace agentic_cmake::model {

enum class Visit { InProgress, Done };

// Computes the row of a target: 0 without dependency, else one above its highest
// dependency. A dependency still in progress closes a cycle and is ignored.
class RowComputer {
public:
    explicit RowComputer(const Project& project) : project_(project) {}

    int row_of(const std::string& name) {
        if (const auto found = visits_.find(name); found != visits_.end()) {
            return found->second == Visit::Done ? rows_[name] : -1;
        }
        visits_[name] = Visit::InProgress;
        int row = 0;
        for (const auto& dependency : project_.find_target(name)->dependencies) {
            if (project_.find_target(dependency)) {
                row = std::max(row, row_of(dependency) + 1);
            }
        }
        visits_[name] = Visit::Done;
        rows_[name] = row;
        return row;
    }

private:
    const Project& project_;
    std::map<std::string, Visit> visits_;
    std::map<std::string, int> rows_;
};

}  // namespace agentic_cmake::model

export namespace agentic_cmake::model {

// The place of a target in the layered graph: row 0 is the bottom row.
struct NodePlacement {
    std::string name;
    int row = 0;
    int column = 0;
};

using GraphLayout = std::vector<NodePlacement>;

// Places each target so that every dependency arrow points down.
GraphLayout layout_graph(const Project& project) {
    RowComputer computer(project);
    std::map<int, int> next_column;
    GraphLayout layout;
    for (const auto& target : project.targets()) {
        const int row = computer.row_of(target.name);
        layout.push_back({.name = target.name, .row = row, .column = next_column[row]++});
    }
    return layout;
}

}  // namespace agentic_cmake::model
