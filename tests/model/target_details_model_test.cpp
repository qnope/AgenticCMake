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

#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/target_details_model.h"

using namespace agentic_cmake::model;

namespace {

constexpr int ValueColumn = TargetDetailsModel::ValueColumn;
constexpr int VisibilityColumn = TargetDetailsModel::VisibilityColumn;
constexpr int ConditionColumn = TargetDetailsModel::ConditionColumn;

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

TEST(TargetDetailsModel, HasTheColumnsValueVisibilityAndCondition) {
    const TargetDetailsModel model{project_with(app_target(effective_settings())), "app"};
    EXPECT_EQ(model.columnCount(), 3);
    EXPECT_EQ(model.headerData(ValueColumn, Qt::Horizontal).toString(), "Value");
    EXPECT_EQ(model.headerData(VisibilityColumn, Qt::Horizontal).toString(), "Visibility");
    EXPECT_EQ(model.headerData(ConditionColumn, Qt::Horizontal).toString(), "Condition");
}

TEST(TargetDetailsModel, AllTextsAreTranslatedInTheContextTargetDetailsModel) {
    const BracketTranslator translator;
    const TargetDetailsModel model{project_with(app_target(effective_settings())), "app"};
    EXPECT_EQ(model.headerData(ValueColumn, Qt::Horizontal).toString(), "[Value]");
    EXPECT_EQ(model.headerData(VisibilityColumn, Qt::Horizontal).toString(), "[Visibility]");
    EXPECT_EQ(model.headerData(ConditionColumn, Qt::Horizontal).toString(), "[Condition]");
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

namespace {

using agentic_cmake::cmake::BlockCondition;
using agentic_cmake::cmake::ChainConditions;
using agentic_cmake::cmake::Compiler;
using agentic_cmake::cmake::CompilerTerm;
using agentic_cmake::cmake::Configuration;
using agentic_cmake::cmake::ConfigurationTerm;

const ChainConditions IfMsvcElse{BlockCondition{.compiler = CompilerTerm{.compilers = {Compiler::Msvc}}}, std::nullopt};
const ConfigurationTerm DebugOnly{.configurations = {Configuration::Debug}};

SettingValue option(std::string value, std::optional<ChainBranch> branch = std::nullopt,
                    std::optional<ConfigurationTerm> configuration = std::nullopt, CallLock lock = CallLock::None) {
    return {.value = std::move(value),
            .visibility = Visibility::Private,
            .call = {.file = "CMakeLists.txt", .line = 2, .lock = lock},
            .branch = branch,
            .configuration = std::move(configuration)};
}

// `app` (editable) has `/W4` in the `if(MSVC)` of its chain, `-Wall` in its `else`, `-O2` with no
// condition, `-g` for Debug only, and `-locked` written with a variable; its effective option is `-Wall`.
Target conditional_app() {
    Target app{.name = "app", .type = TargetType::Executable, .definition_file = "CMakeLists.txt", .editable = true};
    app.declared.compile_options = {option("/W4", ChainBranch{.chain = 0, .branch = 0}),
                                    option("-Wall", ChainBranch{.chain = 0, .branch = 1}), option("-O2"),
                                    option("-g", std::nullopt, DebugOnly),
                                    option("-locked", std::nullopt, std::nullopt, CallLock::Written)};
    app.effective = TargetSettings{.compile_options = {{"-Wall", Visibility::None}}};
    app.chains = {IfMsvcElse};
    return app;
}

PendingProject pending_with(Target app) { return PendingProject{.project = project_with(std::move(app))}; }

TargetDetailsModel::EditFunction accept_edits() {
    return [](const std::string&, const ValueEdit&) { return true; };
}

// The Condition cell of the declared compile option `value`.
QModelIndex declared_option_condition(const TargetDetailsModel& model, const QString& value) {
    const auto options = model.index(0, 0, model.index(0, 0));
    for (int row = 0; row < model.rowCount(options); ++row) {
        if (cell(model, row, ValueColumn, options) == value) {
            return model.index(row, ConditionColumn, options);
        }
    }
    return {};
}

bool condition_editable(const TargetDetailsModel& model, const QString& value) {
    return model.data(declared_option_condition(model, value), Qt::UserRole).toBool();
}

}  // namespace

TEST(TargetDetailsModel, TheConditionColumnShowsTheConditionOfEachDeclaredValue) {
    const TargetDetailsModel model{project_with(conditional_app()), "app"};
    EXPECT_EQ(text(model, declared_option_condition(model, "/W4")), "MSVC");
    EXPECT_EQ(text(model, declared_option_condition(model, "-Wall")), "NOT MSVC");
    EXPECT_EQ(text(model, declared_option_condition(model, "-g")),
              QString::fromStdString(agentic_cmake::cmake::condition_column_text({}, std::nullopt, DebugOnly)));
    EXPECT_TRUE(declared_option_condition(model, "-O2").isValid());
    EXPECT_TRUE(text(model, declared_option_condition(model, "-O2")).isEmpty());
}

TEST(TargetDetailsModel, TheConditionColumnOfOtherRowsIsEmpty) {
    const TargetDetailsModel model{project_with(conditional_app()), "app"};
    const auto effective_options = model.index(0, 0, model.index(1, 0));
    ASSERT_EQ(cell(model, 0, ValueColumn, effective_options), "-Wall");
    EXPECT_TRUE(cell(model, 0, ConditionColumn, effective_options).isEmpty());
    EXPECT_TRUE(cell(model, 0, ConditionColumn, model.index(0, 0)).isEmpty());
}

TEST(TargetDetailsModel, TheConditionOfAnUnlockedValueOfAnEditableTargetIsEditable) {
    const auto pending = pending_with(conditional_app());
    TargetDetailsModel model{pending, pending.project, "app", accept_edits()};
    EXPECT_TRUE(condition_editable(model, "-Wall"));
    EXPECT_TRUE(condition_editable(model, "-O2"));
    EXPECT_FALSE(condition_editable(model, "-locked"));
    model.set_read_only(true);
    EXPECT_FALSE(condition_editable(model, "-Wall"));
}

TEST(TargetDetailsModel, TheConditionOfAValueIsNotEditableWithoutEditSessionOrOnATargetThatIsNotEditable) {
    const TargetDetailsModel read_only{project_with(conditional_app()), "app"};
    EXPECT_FALSE(condition_editable(read_only, "-Wall"));
    auto app = conditional_app();
    app.editable = false;
    const auto pending = pending_with(std::move(app));
    const TargetDetailsModel model{pending, pending.project, "app", accept_edits()};
    EXPECT_FALSE(condition_editable(model, "-Wall"));
}

TEST(TargetDetailsModel, TheConditionCellIsNotEditedInPlace) {
    const auto pending = pending_with(conditional_app());
    bool edited = false;
    TargetDetailsModel model{pending, pending.project, "app", [&](const std::string&, const ValueEdit&) {
                                 edited = true;
                                 return true;
                             }};
    const auto condition = declared_option_condition(model, "-Wall");
    EXPECT_FALSE(model.flags(condition).testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(model.setData(condition, "PUBLIC"));
    EXPECT_FALSE(edited);
}

TEST(TargetDetailsModel, APendingChangedValueIsBoldInTheConditionColumn) {
    const auto loaded = project_with(conditional_app());
    auto app = conditional_app();
    app.declared.compile_options[2].branch = ChainBranch{.chain = 0, .branch = 0};
    auto pending = pending_with(std::move(app));
    pending.changed_targets.insert("app");
    const TargetDetailsModel model{pending, loaded, "app", accept_edits()};
    const auto moved = declared_option_condition(model, "-O2");
    EXPECT_EQ(text(model, moved), "MSVC");
    EXPECT_TRUE(model.data(moved, Qt::FontRole).toBool());
    EXPECT_FALSE(model.data(declared_option_condition(model, "-Wall"), Qt::FontRole).toBool());
}

TEST(TargetDetailsModel, ANewPendingProjectUpdatesTheConditionColumnInPlace) {
    const auto loaded = project_with(conditional_app());
    TargetDetailsModel model{pending_with(conditional_app()), loaded, "app", accept_edits()};
    const auto before = declared_option_condition(model, "-O2");
    auto app = conditional_app();
    app.declared.compile_options[2].branch = ChainBranch{.chain = 0, .branch = 1};
    auto pending = pending_with(std::move(app));
    pending.changed_targets.insert("app");
    model.set_pending(pending, loaded);
    EXPECT_EQ(declared_option_condition(model, "-O2"), before);
    EXPECT_EQ(text(model, before), "NOT MSVC");
}
