#include "cmake/variable_expansion.h"

#include <optional>

namespace agentic_cmake::cmake {

namespace {

constexpr std::string_view ReferenceStart = "${";

struct Expansion {
    std::string value;
    std::size_t end = 0;  // the index just after the closing `}`
};

std::string value_of(std::string_view name, const Variables& variables) {
    const auto found = variables.find(name);
    return found == variables.end() ? std::string{} : found->second;
}

// The value of the reference whose `${` starts at `start`, nested references included; nothing
// when the reference is never closed.
std::optional<Expansion> expand_reference(std::string_view text, std::size_t start,
                                          const Variables& variables) {
    auto name = std::string{};
    auto index = start + ReferenceStart.size();
    while (index < text.size()) {
        if (text[index] == '}') {
            return Expansion{value_of(name, variables), index + 1};
        }
        if (text.substr(index).starts_with(ReferenceStart)) {
            const auto nested = expand_reference(text, index, variables);
            if (!nested) {
                return std::nullopt;
            }
            name += nested->value;
            index = nested->end;
        } else {
            name += text[index];
            ++index;
        }
    }
    return std::nullopt;
}

}  // namespace

std::string expand_variables(std::string_view text, const Variables& variables) {
    auto result = std::string{};
    auto index = std::size_t{0};
    while (index < text.size()) {
        if (text.substr(index).starts_with(ReferenceStart)) {
            if (const auto reference = expand_reference(text, index, variables)) {
                result += reference->value;
                index = reference->end;
                continue;
            }
        }
        result += text[index];
        ++index;
    }
    return result;
}

}  // namespace agentic_cmake::cmake
