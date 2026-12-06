#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "gui/qt_modules_model.h"
#include "vcpkg/qt_ports.h"

using namespace agentic_cmake::gui;

namespace {

QModelIndex row_of(const QtModulesModel& model, const std::string& module) {
    const auto modules = vcpkg::qt_modules();
    for (std::size_t row = 0; row < modules.size(); ++row) {
        if (modules[row] == module) {
            return model.index(static_cast<int>(row));
        }
    }
    return {};
}

bool check(QtModulesModel& model, const std::string& module, Qt::CheckState state = Qt::Checked) {
    return model.setData(row_of(model, module), state, Qt::CheckStateRole);
}

}  // namespace

TEST(QtModulesModel, HasOneRowPerModuleInTheOrderOfTheList) {
    const QtModulesModel model;
    const auto modules = vcpkg::qt_modules();
    ASSERT_EQ(model.rowCount(), static_cast<int>(modules.size()));
    for (std::size_t row = 0; row < modules.size(); ++row) {
        EXPECT_EQ(model.index(static_cast<int>(row)).data().toString().toStdString(), modules[row]);
    }
}

TEST(QtModulesModel, EveryRowIsCheckableAndUnchecked) {
    const QtModulesModel model;
    for (int row = 0; row < model.rowCount(); ++row) {
        const auto index = model.index(row);
        EXPECT_TRUE(model.flags(index).testFlag(Qt::ItemIsUserCheckable));
        EXPECT_EQ(index.data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Unchecked);
    }
}

TEST(QtModulesModel, NoModuleIsCheckedAtFirst) {
    EXPECT_TRUE(QtModulesModel{}.checked().empty());
}

TEST(QtModulesModel, SetDataChecksTheRow) {
    QtModulesModel model;
    EXPECT_TRUE(check(model, "Network"));
    EXPECT_EQ(row_of(model, "Network").data(Qt::CheckStateRole).value<Qt::CheckState>(), Qt::Checked);
    EXPECT_EQ(model.checked(), std::vector<std::string>{"Network"});
}

TEST(QtModulesModel, SetDataUnchecksTheRow) {
    QtModulesModel model;
    check(model, "Network");
    EXPECT_TRUE(check(model, "Network", Qt::Unchecked));
    EXPECT_TRUE(model.checked().empty());
}

TEST(QtModulesModel, CheckedModulesComeInTheOrderOfTheList) {
    QtModulesModel model;
    check(model, "Network");
    check(model, "Widgets");
    EXPECT_EQ(model.checked(), (std::vector<std::string>{"Widgets", "Network"}));
}

TEST(QtModulesModel, SetDataOfAnotherRoleChangesNothing) {
    QtModulesModel model;
    EXPECT_FALSE(model.setData(row_of(model, "Sql"), Qt::Checked, Qt::DisplayRole));
    EXPECT_TRUE(model.checked().empty());
}

TEST(QtModulesModel, CheckingSignalsTheChangedRow) {
    QtModulesModel model;
    int changed_row = -1;
    QObject::connect(&model, &QAbstractItemModel::dataChanged,
                     [&](const QModelIndex& top_left, const QModelIndex&) { changed_row = top_left.row(); });
    check(model, "Sql");
    EXPECT_EQ(changed_row, row_of(model, "Sql").row());
}
