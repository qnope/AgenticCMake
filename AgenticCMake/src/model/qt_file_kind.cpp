#include "model/qt_file_kind.h"

#include <algorithm>
#include <cctype>

namespace agentic_cmake::model {

namespace {

bool ends_with_ignoring_case(std::string_view text, std::string_view suffix) {
    if (text.size() < suffix.size()) {
        return false;
    }
    return std::ranges::equal(text.substr(text.size() - suffix.size()), suffix, [](char left, char right) {
        return std::tolower(static_cast<unsigned char>(left)) == right;
    });
}

}  // namespace

QtFileKind qt_file_kind(std::string_view path) {
    if (ends_with_ignoring_case(path, ".ui")) {
        return QtFileKind::Form;
    }
    if (ends_with_ignoring_case(path, ".qrc")) {
        return QtFileKind::Resource;
    }
    return QtFileKind::Other;
}

}  // namespace agentic_cmake::model
