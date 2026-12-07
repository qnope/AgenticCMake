#include <string>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <QVariantList>
#include <gtest/gtest.h>

#include "cmake/cmake_messages.h"
#include "model/cmake_problems_model.h"

using agentic_cmake::cmake::CMakeMessage;
using agentic_cmake::cmake::CMakeSeverity;
using agentic_cmake::model::CMakeProblemsModel;

namespace {

constexpr int SeverityColumn = 0;
constexpr int FileColumn = 1;
constexpr int LineColumn = 2;
constexpr int MessageColumn = 3;

CMakeMessage error_message() {
    return {.severity = CMakeSeverity::Error,
            .file = "src/CMakeLists.txt",
            .line = 12,
            .text = "Cannot find source file:\n\n  main.cpp\nCall Stack (most recent call first):\n  CMakeLists.txt:3"};
}

CMakeMessage message(CMakeSeverity severity, std::string text) {
    return {.severity = severity, .file = "CMakeLists.txt", .line = 1, .text = std::move(text)};
}

// The rows, in this order: an error, a warning, a deprecation, a warning.
std::vector<CMakeMessage> mixed_messages() {
    return {message(CMakeSeverity::Error, "first error"), message(CMakeSeverity::Warning, "first warning"),
            message(CMakeSeverity::Deprecation, "old call"), message(CMakeSeverity::Warning, "second warning")};
}

QVariant cell(const CMakeProblemsModel& model, int row, int column, int role = Qt::DisplayRole) {
    return model.data(model.index(row, column), role);
}

std::vector<QString> message_column(const CMakeProblemsModel& model) {
    std::vector<QString> texts;
    for (int row = 0; row < model.rowCount(); ++row) {
        texts.push_back(cell(model, row, MessageColumn).toString());
    }
    return texts;
}

}  // namespace

TEST(CMakeProblemsModel, two_messages_give_two_rows_and_four_titled_columns) {
    const CMakeProblemsModel model({error_message(), message(CMakeSeverity::Warning, "careful")});

    EXPECT_EQ(model.rowCount(), 2);
    ASSERT_EQ(model.columnCount(), 4);
    EXPECT_EQ(model.headerData(SeverityColumn, Qt::Horizontal).toString(), "Severity");
    EXPECT_EQ(model.headerData(FileColumn, Qt::Horizontal).toString(), "File");
    EXPECT_EQ(model.headerData(LineColumn, Qt::Horizontal).toString(), "Line");
    EXPECT_EQ(model.headerData(MessageColumn, Qt::Horizontal).toString(), "Message");
}

TEST(CMakeProblemsModel, row_shows_severity_file_line_and_first_line_with_whole_text_as_tooltip) {
    const CMakeProblemsModel model({error_message()});

    EXPECT_EQ(cell(model, 0, SeverityColumn).toString(), "Error");
    EXPECT_EQ(cell(model, 0, FileColumn).toString(), "src/CMakeLists.txt");
    EXPECT_EQ(cell(model, 0, LineColumn).toString(), "12");
    EXPECT_EQ(cell(model, 0, MessageColumn).toString(), "Cannot find source file:");
    EXPECT_EQ(cell(model, 0, MessageColumn, Qt::ToolTipRole).toString(), QString::fromStdString(error_message().text));
}

TEST(CMakeProblemsModel, severity_column_names_warning_and_deprecation) {
    const CMakeProblemsModel model({message(CMakeSeverity::Warning, "w"), message(CMakeSeverity::Deprecation, "d")});

    EXPECT_EQ(cell(model, 0, SeverityColumn).toString(), "Warning");
    EXPECT_EQ(cell(model, 1, SeverityColumn).toString(), "Deprecation");
}

TEST(CMakeProblemsModel, message_without_location_has_empty_file_and_line_and_no_location_role) {
    const CMakeProblemsModel model({CMakeMessage{.severity = CMakeSeverity::Error,
                                                 .file = {},
                                                 .line = {},
                                                 .text = "The source directory \"/x\" does not exist."}});

    EXPECT_EQ(cell(model, 0, FileColumn).toString(), "");
    EXPECT_EQ(cell(model, 0, LineColumn).toString(), "");
    EXPECT_FALSE(cell(model, 0, MessageColumn, CMakeProblemsModel::LocationRole).isValid());
}

TEST(CMakeProblemsModel, severity_and_location_roles_give_severity_and_file_and_line) {
    const CMakeProblemsModel model({message(CMakeSeverity::Warning, "careful"), error_message()});

    EXPECT_EQ(cell(model, 0, FileColumn, CMakeProblemsModel::SeverityRole).toInt(),
              static_cast<int>(CMakeSeverity::Warning));
    EXPECT_EQ(cell(model, 1, FileColumn, CMakeProblemsModel::SeverityRole).toInt(),
              static_cast<int>(CMakeSeverity::Error));
    const QVariantList location = cell(model, 1, SeverityColumn, CMakeProblemsModel::LocationRole).toList();
    ASSERT_EQ(location.size(), 2);
    EXPECT_EQ(location[0].toString(), "src/CMakeLists.txt");
    EXPECT_EQ(location[1].toInt(), 12);
}

TEST(CMakeProblemsModel, unchecking_warning_hides_warnings_and_checking_it_shows_them_again) {
    CMakeProblemsModel model(mixed_messages());

    model.set_severity_shown(CMakeSeverity::Warning, false);
    EXPECT_EQ(message_column(model), (std::vector<QString>{"first error", "old call"}));

    model.set_severity_shown(CMakeSeverity::Warning, true);
    EXPECT_EQ(message_column(model),
              (std::vector<QString>{"first error", "first warning", "old call", "second warning"}));
}

TEST(CMakeProblemsModel, unchecking_every_severity_gives_no_row) {
    CMakeProblemsModel model(mixed_messages());

    model.set_severity_shown(CMakeSeverity::Error, false);
    model.set_severity_shown(CMakeSeverity::Warning, false);
    model.set_severity_shown(CMakeSeverity::Deprecation, false);

    EXPECT_EQ(model.rowCount(), 0);
}

TEST(CMakeProblemsModel, new_messages_replace_the_rows_and_keep_the_filter) {
    CMakeProblemsModel model(mixed_messages());
    model.set_severity_shown(CMakeSeverity::Error, false);

    model.set_messages({message(CMakeSeverity::Error, "new error"), message(CMakeSeverity::Warning, "new warning"),
                        message(CMakeSeverity::Deprecation, "new deprecation")});

    EXPECT_EQ(message_column(model), (std::vector<QString>{"new warning", "new deprecation"}));
}
