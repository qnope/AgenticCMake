#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QModelIndex>
#include <QString>
#include <QTranslator>
#include <QVariant>
#include <gtest/gtest.h>

#include "model/project.h"
#include "model/target_details_model.h"

using namespace agentic_cmake::model;

namespace {

constexpr int ValueColumn = TargetDetailsModel::ValueColumn;
constexpr int VisibilityColumn = TargetDetailsModel::VisibilityColumn;

QString text(const TargetDetailsModel& model, const QModelIndex& index) {
    return model.data(index, Qt::DisplayRole).toString();
}

QString cell(const TargetDetailsModel& model, int row, int column, const QModelIndex& parent) {
    return text(model, model.index(row, column, parent));
}

TargetSettings declared_settings() {
    return TargetSettings{
        .links = {{"core", Visibility::Public}, {"m", Visibility::Private}},
        .compile_features = {{"cxx_std_26", Visibility::Public}},
        .compile_definitions = {{"A=1", Visibility::Private}, {"B", Visibility::Private}},
        .include_directories = {{"inc", Visibility::Interface}},
        .compile_options = {},
        .sources = {{"main.cpp", Visibility::None}},
    };
}

TargetSettings effective_settings() {
    return TargetSettings{
        .links = {{"core", Visibility::None}},
        .compile_options = {{"-Wall", Visibility::None}},
    };
}

Project project_with(Target app) {
    return Project{{Directory{.source_path = ".", .targets = {"app", "core", "m"}}},
                   {std::move(app), Target{.name = "core"}, Target{.name = "m", .external = true}}};
}

Target app_target(std::optional<TargetSettings> effective) {
    return Target{.name = "app", .declared = declared_settings(), .effective = std::move(effective)};
}

std::vector<QString> child_texts(const TargetDetailsModel& model, const QModelIndex& parent) {
    std::vector<QString> texts;
    for (int row = 0; row < model.rowCount(parent); ++row) {
        texts.push_back(cell(model, row, ValueColumn, parent));
    }
    return texts;
}

// The link row of the declared section whose value is this link.
QModelIndex declared_link(const TargetDetailsModel& model, const QString& link) {
    const auto links = model.index(0, 0, model.index(0, 0));
    for (int row = 0; row < model.rowCount(links); ++row) {
        if (cell(model, row, ValueColumn, links) == link) {
            return model.index(row, ValueColumn, links);
        }
    }
    return {};
}

// Translates only the context "TargetDetailsModel", into the text between brackets, while it lives.
class BracketTranslator : public QTranslator {
public:
    BracketTranslator() { QCoreApplication::installTranslator(this); }
    ~BracketTranslator() override { QCoreApplication::removeTranslator(this); }
    BracketTranslator(const BracketTranslator&) = delete;
    BracketTranslator& operator=(const BracketTranslator&) = delete;

    bool isEmpty() const override { return false; }
    QString translate(const char* context, const char* source_text, const char*, int) const override {
        return QString{context} == "TargetDetailsModel" ? QString{"[%1]"}.arg(source_text) : QString{};
    }
};

}  // namespace

TEST(TargetDetailsModel, DeclaredAndEffectiveAreTheTopRowsInThisOrder) {
    const TargetDetailsModel model{project_with(app_target(effective_settings())), "app"};
    ASSERT_EQ(model.rowCount(), 2);
    EXPECT_EQ(cell(model, 0, ValueColumn, {}), "Declared");
    EXPECT_EQ(cell(model, 1, ValueColumn, {}), "Effective");
}

TEST(TargetDetailsModel, SectionsHoldTheNonEmptyCategoriesInTheFixedOrder) {
    const TargetDetailsModel model{project_with(app_target(effective_settings())), "app"};
    const std::vector<QString> declared{"Links", "Compile features", "Compile definitions", "Include directories",
                                        "Sources"};
    const std::vector<QString> effective{"Links", "Compile options"};
    EXPECT_EQ(child_texts(model, model.index(0, 0)), declared);
    EXPECT_EQ(child_texts(model, model.index(1, 0)), effective);
}

TEST(TargetDetailsModel, CategoriesHoldTheirValuesWithTheirVisibility) {
    const TargetDetailsModel model{project_with(app_target(effective_settings())), "app"};
    const auto declared = model.index(0, 0);
    const auto definitions = model.index(2, 0, declared);
    ASSERT_EQ(model.rowCount(definitions), 2);
    EXPECT_EQ(cell(model, 0, ValueColumn, definitions), "A=1");
    EXPECT_EQ(cell(model, 0, VisibilityColumn, definitions), "PRIVATE");
    EXPECT_EQ(cell(model, 1, ValueColumn, definitions), "B");
    EXPECT_EQ(cell(model, 0, VisibilityColumn, model.index(1, 0, declared)), "PUBLIC");
    EXPECT_EQ(cell(model, 0, VisibilityColumn, model.index(3, 0, declared)), "INTERFACE");
    const auto sources = model.index(4, 0, declared);
    EXPECT_EQ(cell(model, 0, ValueColumn, sources), "main.cpp");
    EXPECT_TRUE(cell(model, 0, VisibilityColumn, sources).isEmpty());
    const auto effective_options = model.index(1, 0, model.index(1, 0));
    EXPECT_EQ(cell(model, 0, ValueColumn, effective_options), "-Wall");
    EXPECT_TRUE(cell(model, 0, VisibilityColumn, effective_options).isEmpty());
}

TEST(TargetDetailsModel, ValueRowsHaveNoChildrenAndKnowTheirParent) {
    const TargetDetailsModel model{project_with(app_target(effective_settings())), "app"};
    const auto links = model.index(0, 0, model.index(0, 0));
    const auto visibility = model.index(0, VisibilityColumn, links);
    EXPECT_EQ(model.rowCount(model.index(0, ValueColumn, links)), 0);
    EXPECT_EQ(model.parent(visibility), links);
    EXPECT_EQ(model.parent(links), model.index(0, 0));
}

TEST(TargetDetailsModel, ATargetWithoutEffectiveSettingsHasOnlyDeclared) {
    const TargetDetailsModel model{project_with(app_target(std::nullopt)), "app"};
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_EQ(cell(model, 0, ValueColumn, {}), "Declared");
}

TEST(TargetDetailsModel, EmptyEffectiveSettingsGiveNoEffectiveRow) {
    const TargetDetailsModel model{project_with(app_target(TargetSettings{})), "app"};
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_EQ(cell(model, 0, ValueColumn, {}), "Declared");
}

TEST(TargetDetailsModel, EmptyDeclaredSettingsGiveNoDeclaredRow) {
    const TargetDetailsModel model{project_with(Target{.name = "app", .effective = effective_settings()}), "app"};
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_EQ(cell(model, 0, ValueColumn, {}), "Effective");
}

TEST(TargetDetailsModel, ATargetWithNoSettingAtAllGivesNoRow) {
    const TargetDetailsModel model{project_with(Target{.name = "app", .effective = TargetSettings{}}), "app"};
    EXPECT_EQ(model.rowCount(), 0);
}

TEST(TargetDetailsModel, AnExternalTargetGivesNoRow) {
    auto app = app_target(effective_settings());
    app.external = true;
    EXPECT_EQ((TargetDetailsModel{project_with(std::move(app)), "app"}.rowCount()), 0);
}

TEST(TargetDetailsModel, NoTargetGivesNoRow) {
    const auto project = project_with(app_target(effective_settings()));
    EXPECT_EQ((TargetDetailsModel{project, ""}.rowCount()), 0);
    EXPECT_EQ((TargetDetailsModel{project, "unknown"}.rowCount()), 0);
}

TEST(TargetDetailsModel, HasTheColumnsValueAndVisibility) {
    const TargetDetailsModel model{project_with(app_target(effective_settings())), "app"};
    EXPECT_EQ(model.columnCount(), 2);
    EXPECT_EQ(model.headerData(ValueColumn, Qt::Horizontal).toString(), "Value");
    EXPECT_EQ(model.headerData(VisibilityColumn, Qt::Horizontal).toString(), "Visibility");
}

TEST(TargetDetailsModel, AllTextsAreTranslatedInTheContextTargetDetailsModel) {
    const BracketTranslator translator;
    const TargetDetailsModel model{project_with(app_target(effective_settings())), "app"};
    EXPECT_EQ(model.headerData(ValueColumn, Qt::Horizontal).toString(), "[Value]");
    EXPECT_EQ(model.headerData(VisibilityColumn, Qt::Horizontal).toString(), "[Visibility]");
    const auto declared = model.index(0, 0);
    EXPECT_EQ(text(model, declared), "[Declared]");
    EXPECT_EQ(cell(model, 0, ValueColumn, declared), "[Links]");
    EXPECT_EQ(cell(model, 0, VisibilityColumn, model.index(0, 0, declared)), "[PUBLIC]");
}

TEST(TargetDetailsModel, ALinkToAProjectTargetGivesItsName) {
    const TargetDetailsModel model{project_with(app_target(effective_settings())), "app"};
    const auto core = declared_link(model, "core");
    EXPECT_EQ(model.data(core, Qt::UserRole).toString(), "core");
    EXPECT_EQ(model.data(core.siblingAtColumn(VisibilityColumn), Qt::UserRole).toString(), "core");
    const auto effective_core = model.index(0, 0, model.index(0, 0, model.index(1, 0)));
    EXPECT_EQ(model.data(effective_core, Qt::UserRole).toString(), "core");
}

TEST(TargetDetailsModel, ALinkToAnAliasOfAProjectTargetGivesTheTargetName) {
    auto app = app_target(std::nullopt);
    app.declared.links = {{"App::core", Visibility::Public}};
    const TargetDetailsModel model{project_with(std::move(app)), "app", {{"App::core", "core"}}};
    EXPECT_EQ(model.data(declared_link(model, "App::core"), Qt::UserRole).toString(), "core");
}

TEST(TargetDetailsModel, OtherRowsGiveAnEmptyTargetName) {
    const TargetDetailsModel model{project_with(app_target(effective_settings())), "app"};
    const auto declared = model.index(0, 0);
    EXPECT_FALSE(model.data(declared_link(model, "m"), Qt::UserRole).isValid());
    EXPECT_FALSE(model.data(declared, Qt::UserRole).isValid());
    EXPECT_FALSE(model.data(model.index(0, 0, declared), Qt::UserRole).isValid());
    EXPECT_FALSE(model.data(model.index(0, 0, model.index(4, 0, declared)), Qt::UserRole).isValid());
}

TEST(TargetDetailsModel, AModelWithoutEditSessionHasNoEditableCell) {
    TargetDetailsModel model{project_with(app_target(std::nullopt)), "app"};
    const auto core = declared_link(model, "core");
    EXPECT_FALSE(model.flags(core).testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(model.setData(core, "base"));
    EXPECT_EQ(cell(model, 0, ValueColumn, core.parent()), "core");
}

TEST(TargetDetailsModel, ATargetWithAliasesHasTheCategoryAliasesWithOneRowPerAlias) {
    auto app = app_target(std::nullopt);
    app.declared = TargetSettings{.aliases = {{"Demo::app", Visibility::None}, {"Old::app", Visibility::None}}};
    const TargetDetailsModel model{project_with(std::move(app)), "app"};
    const auto declared = model.index(0, 0);
    EXPECT_EQ(child_texts(model, declared), std::vector<QString>{"Aliases"});
    const auto aliases = model.index(0, 0, declared);
    EXPECT_EQ(child_texts(model, aliases), (std::vector<QString>{"Demo::app", "Old::app"}));
    EXPECT_TRUE(cell(model, 0, VisibilityColumn, aliases).isEmpty());
}
