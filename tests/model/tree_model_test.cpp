#include <gtest/gtest.h>

#include <QString>
#include <QVariant>

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

import agentic_cmake.model.tree_model;

using namespace agentic_cmake::model;

namespace {

struct Item {
    std::string label;
    std::optional<std::size_t> parent;
};

using ItemTree = TreeModel<Item>;

// root -> {a, b}, a -> {c}
std::vector<Item> items() {
    return {{"root", std::nullopt}, {"a", 0}, {"b", 0}, {"c", 1}};
}

ItemTree make_tree(std::vector<Item> nodes) {
    return ItemTree(std::move(nodes), [](const Item& item) { return item.parent; },
                    {{Qt::DisplayRole, [](const Item& item) { return QVariant(QString::fromStdString(item.label)); }}});
}

}  // namespace

TEST(TreeModel, RowCountAndParentAreConsistentAndNodesNotCopied) {
    auto nodes = items();
    const Item* buffer = nodes.data();
    auto model = make_tree(std::move(nodes));
    ASSERT_EQ(model.rowCount(), 1);
    const auto root = model.index(0, 0);
    EXPECT_EQ(&model.node(root), buffer);
    EXPECT_EQ(model.rowCount(root), 2);
    const auto a = model.index(0, 0, root);
    EXPECT_EQ(model.rowCount(a), 1);
    EXPECT_EQ(model.rowCount(model.index(1, 0, root)), 0);
    EXPECT_EQ(model.parent(model.index(0, 0, a)), a);
    EXPECT_EQ(model.parent(a), root);
    EXPECT_FALSE(model.parent(root).isValid());
}

TEST(TreeModel, DataGivesNodeAccessorValue) {
    auto model = make_tree(items());
    const auto root = model.index(0, 0);
    const auto a = model.index(0, 0, root);
    const auto c = model.index(0, 0, a);
    EXPECT_EQ(model.data(c, Qt::DisplayRole).toString(), QString("c"));
    EXPECT_EQ(model.data(model.index(1, 0, root), Qt::DisplayRole).toString(), QString("b"));
    EXPECT_FALSE(model.data(c, Qt::ToolTipRole).isValid());
}

TEST(TreeModel, FindGivesFirstMatchOrInvalid) {
    auto model = make_tree(items());
    const auto c = model.index(0, 0, model.index(0, 0, model.index(0, 0)));
    EXPECT_EQ(model.find([](const Item& item) { return item.label == "c"; }), c);
    EXPECT_FALSE(model.find([](const Item& item) { return item.label == "z"; }).isValid());
}
