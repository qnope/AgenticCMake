#include "model/graph_layout.h"

#include <algorithm>
#include <map>

#include "model/project.h"

namespace agentic_cmake::model {

namespace {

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
        // A named copy: GCC 14 does not extend the life of a temporary in a range-for (P2718).
        const auto target = project_.find_target(name);
        for (const auto& dependency : target->dependencies) {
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

}  // namespace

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
