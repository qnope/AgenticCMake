#pragma once

#include <set>
#include <vector>

#include "cmake/cmake_messages.h"
#include "model/fwd_decls.h"
#include "model/table_model.h"

namespace agentic_cmake::model {

using ProblemsTable = TableModel<cmake::CMakeMessage, 4>;

// The table of the Problems tab: Severity, File, Line and Message (the first
// line of the text), with the whole text as tooltip. A message without location
// has empty File and Line. Every severity is shown at first; the rows of a
// hidden severity are left out, the others keep their order. New messages keep
// the severities shown.
class CMakeProblemsModel : public ProblemsTable {
public:
    // The severity of the row, as the int of its cmake::CMakeSeverity.
    static constexpr int SeverityRole = Qt::UserRole;
    // The location of the row as a QVariantList {file (QString), line (int, or
    // invalid when unknown)}; invalid when the message has no file.
    static constexpr int LocationRole = Qt::UserRole + 1;

    explicit CMakeProblemsModel(std::vector<cmake::CMakeMessage> messages = {}, QObject* parent = nullptr);

    void set_messages(std::vector<cmake::CMakeMessage> messages);
    void set_severity_shown(cmake::CMakeSeverity severity, bool shown);

private:
    std::set<cmake::CMakeSeverity> hidden_;
};

}  // namespace agentic_cmake::model
