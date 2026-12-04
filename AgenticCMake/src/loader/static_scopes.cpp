#include "loader/static_scopes.h"

#include <optional>
#include <string>

namespace agentic_cmake::loader {
namespace {

bool same_variable(const Scope& left, const Scope& right, const std::string& name) {
    const auto left_value = left.variables.find(name);
    const auto right_value = right.variables.find(name);
    const auto left_set = left_value != left.variables.end();
    const auto right_set = right_value != right.variables.end();
    return left_set == right_set && (!left_set || left_value->second == right_value->second) &&
           left.normal_names.contains(name) == right.normal_names.contains(name) &&
           left.undefined_names.contains(name) == right.undefined_names.contains(name) &&
           left.unknown_names.contains(name) == right.unknown_names.contains(name);
}

// The names that `scope` gives a value or a state.
cmake::VariableNames names_of(const Scope& scope) {
    cmake::VariableNames names{scope.normal_names};
    names.insert(scope.undefined_names.begin(), scope.undefined_names.end());
    names.insert(scope.unknown_names.begin(), scope.unknown_names.end());
    for (const auto& [name, value] : scope.variables) {
        names.insert(name);
    }
    return names;
}

// The names whose cache entry differs between `left` and `right` (one holds none, or another value).
cmake::VariableNames changed_cache_names(const Scope& left, const Scope& right) {
    cmake::VariableNames names;
    const auto add_differences = [&names](const Scope& from, const Scope& to) {
        for (const auto& [name, value] : from.cache) {
            const auto other = to.cache.find(name);
            if (other == to.cache.end() || other->second != value) {
                names.insert(name);
            }
        }
    };
    add_differences(left, right);
    add_differences(right, left);
    return names;
}

// Makes unknown in `base` what `outcome` gives the parent directory otherwise.
void merge_parent_changes(Scope& base, const Scope& before, const Scope& outcome) {
    auto names = before.parent_unknown_names;
    names.insert(outcome.parent_unknown_names.begin(), outcome.parent_unknown_names.end());
    for (const auto* scope : {&before, &outcome}) {
        for (const auto& [name, value] : scope->parent_values) {
            names.insert(name);
        }
    }
    for (const auto& name : names) {
        const auto before_value = before.parent_values.find(name);
        const auto outcome_value = outcome.parent_values.find(name);
        const auto same = before_value == before.parent_values.end()
                              ? outcome_value == outcome.parent_values.end()
                              : outcome_value != outcome.parent_values.end() && *before_value == *outcome_value;
        if (!same || before.parent_unknown_names.contains(name) != outcome.parent_unknown_names.contains(name)) {
            base.parent_values.erase(name);
            base.parent_unknown_names.insert(name);
        }
    }
}

// Gives `parent` what its child directory, whose scope ended as `child`, set or unset with PARENT_SCOPE.
void apply_parent_changes(Scope& parent, const Scope& child) {
    for (const auto& [name, value] : child.parent_values) {
        if (value) {
            assign_normal(parent, name, *value);
            continue;
        }
        unset_normal(parent, name);
        if (!parent.cache.contains(name)) {
            parent.undefined_names.insert(name);
        }
    }
    for (const auto& name : child.parent_unknown_names) {
        assign_normal_or_unknown(parent, name, std::nullopt);
    }
}

// Shows in `scope` the cache entry of `name` that a child directory changed, unless a normal value hides it.
void show_cache_entry(Scope& scope, const std::string& name) {
    if (scope.normal_names.contains(name) || scope.unknown_names.contains(name)) {
        return;
    }
    const auto entry = scope.cache.find(name);
    if (entry == scope.cache.end()) {
        scope.variables.erase(name);
        scope.undefined_names.insert(name);
    } else if (entry->second) {
        scope.undefined_names.erase(name);
        scope.variables.insert_or_assign(name, *entry->second);
    } else {
        make_unknown(scope, name);
    }
}

}  // namespace

Scope merge_undecided_branches(Scope base, std::span<const Scope> outcomes) {
    const auto before = base;
    for (const auto& outcome : outcomes) {
        auto names = names_of(before);
        names.merge(names_of(outcome));
        for (const auto& name : names) {
            if (!same_variable(before, outcome, name)) {
                make_unknown(base, name);
            }
        }
        for (const auto& name : changed_cache_names(before, outcome)) {
            base.cache.insert_or_assign(name, std::nullopt);
        }
        merge_parent_changes(base, before, outcome);
    }
    return base;
}

Scope merge_child_directory(Scope parent, const Scope& child) {
    const auto changed = changed_cache_names(parent, child);
    parent.cache = child.cache;
    for (const auto& name : changed) {
        show_cache_entry(parent, name);
    }
    apply_parent_changes(parent, child);
    return parent;
}

std::size_t block_end(const Calls& calls, std::size_t begin, std::size_t end, std::string_view open,
                      std::string_view close) {
    int depth = 0;
    for (auto index = begin; index < end; ++index) {
        depth += calls[index].name == open ? 1 : calls[index].name == close ? -1 : 0;
        if (depth == 0) {
            return index;
        }
    }
    return end;
}

IfBranches if_branches(const Calls& calls, std::size_t begin, std::size_t end) {
    IfBranches branches{.heads = {begin}, .endif = block_end(calls, begin, end, "if", "endif")};
    int depth = 0;
    for (auto index = begin + 1; index < branches.endif; ++index) {
        const auto& name = calls[index].name;
        depth += name == "if" ? 1 : name == "endif" ? -1 : 0;
        if (depth == 0 && (name == "elseif" || name == "else")) {
            branches.heads.push_back(index);
        }
    }
    return branches;
}

}  // namespace agentic_cmake::loader
