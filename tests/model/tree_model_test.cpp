#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <gtest/gtest.h>

#include "model/tree_model.h"

using namespace agentic_cmake::model;

namespace {

struct Item : NodeBase<Item> {
    explicit Item(std::string text) : label(std::move(text)) {}

    std::vector<std::unique_ptr<Item>>& children() { return items; }
    const std::vector<std::unique_ptr<Item>>& children() const { return items; }
    Item* parent() const { return owner; }

    Item& add(std::string text) {
        auto& child = items.emplace_back(std::make_unique<Item>(std::move(text)));
        child->owner = this;
        return *child;
    }

    std::string label;
    Item* owner = nullptr;
    std::vector<std::unique_ptr<Item>> items;
};

struct NoParent {
    std::vector<std::unique_ptr<NoParent>>& children();
};

struct NoChildren {
    NoChildren* parent() const;
};

static_assert(NodeConcept<Item>);
static_assert(!NodeConcept<NoParent>);
static_assert(!NodeConcept<NoChildren>);

using ItemTree = TreeModel<Item>;

ItemTree::Roles display_label() {
    return {{Qt::DisplayRole, [](const Item& item) { return QVariant(QString::fromStdString(item.label)); }}};
}

// (root) -> {a, b}, a -> {c}
struct Fixture {
    Fixture() {
        auto tree = std::make_unique<Item>("root");
        root = tree.get();
        a = &tree->add("a");
        c = &a->add("c");
        b = &tree->add("b");
        model = std::make_unique<ItemTree>(std::move(tree), display_label());
    }

    QModelIndex index_a() const { return model->index(0, 0); }
    QModelIndex index_c() const { return model->index(0, 0, index_a()); }

    Item* root;
    Item* a;
    Item* b;
    Item* c;
    std::unique_ptr<ItemTree> model;
};

struct Rows {
    QModelIndex parent;
    int first;
    int last;
    bool operator==(const Rows&) const = default;
};

}  // namespace

TEST(TreeModel, RootIsInvisibleAndRowCountsFollowChildren) {
    Fixture tree;
    EXPECT_EQ(tree.model->rowCount({}), 2);
    EXPECT_EQ(tree.model->rowCount(tree.index_a()), 1);
    EXPECT_EQ(tree.model->rowCount(tree.model->index(1, 0)), 0);
    EXPECT_EQ(tree.model->rowCount(tree.index_c()), 0);
}

TEST(TreeModel, ParentOfIndexIsTheParentAtEveryLevel) {
    Fixture tree;
    const auto a = tree.index_a();
    EXPECT_FALSE(tree.model->parent(a).isValid());
    EXPECT_FALSE(tree.model->parent(tree.model->index(1, 0)).isValid());
    EXPECT_EQ(tree.model->parent(tree.model->index(0, 0, a)), a);
}

TEST(TreeModel, IndexReachesTheNodesMovedIn) {
    Fixture tree;
    EXPECT_EQ(&tree.model->node(tree.index_a()), tree.a);
    EXPECT_EQ(&tree.model->node(tree.model->index(1, 0)), tree.b);
    EXPECT_EQ(&tree.model->node(tree.index_c()), tree.c);
    EXPECT_EQ(&tree.model->root(), tree.root);
}

TEST(TreeModel, DataGivesNodeAccessorValue) {
    Fixture tree;
    EXPECT_EQ(tree.model->data(tree.index_c(), Qt::DisplayRole).toString(), QString("c"));
    EXPECT_EQ(tree.model->data(tree.model->index(1, 0), Qt::DisplayRole).toString(), QString("b"));
    EXPECT_FALSE(tree.model->data(tree.index_c(), Qt::ToolTipRole).isValid());
    EXPECT_FALSE(tree.model->data({}, Qt::DisplayRole).isValid());
}

TEST(TreeModel, FindGivesFirstMatchDepthFirstOrInvalid) {
    Fixture tree;
    tree.b->label = "c";
    EXPECT_EQ(tree.model->find([](const Item& item) { return item.label == "c"; }), tree.index_c());
    EXPECT_FALSE(tree.model->find([](const Item& item) { return item.label == "z"; }).isValid());
}

namespace {

struct Signals {
    explicit Signals(QAbstractItemModel& model) {
        QObject::connect(&model, &QAbstractItemModel::rowsAboutToBeInserted,
                         [this](const QModelIndex& p, int f, int l) { about_to_insert.push_back({p, f, l}); });
        QObject::connect(&model, &QAbstractItemModel::rowsInserted,
                         [this](const QModelIndex& p, int f, int l) { inserted.push_back({p, f, l}); });
        QObject::connect(&model, &QAbstractItemModel::rowsAboutToBeRemoved,
                         [this](const QModelIndex& p, int f, int l) { about_to_remove.push_back({p, f, l}); });
        QObject::connect(&model, &QAbstractItemModel::rowsRemoved,
                         [this](const QModelIndex& p, int f, int l) { removed.push_back({p, f, l}); });
        QObject::connect(&model, &QAbstractItemModel::dataChanged,
                         [this](const QModelIndex& top_left, const QModelIndex& bottom_right) {
                             changed.push_back({top_left, bottom_right});
                         });
    }

    std::vector<Rows> about_to_insert;
    std::vector<Rows> inserted;
    std::vector<Rows> about_to_remove;
    std::vector<Rows> removed;
    std::vector<std::pair<QModelIndex, QModelIndex>> changed;
};

}  // namespace

TEST(TreeModel, InsertThroughNodeNotifiesWithNodeIndex) {
    Fixture tree;
    Signals spy(*tree.model);
    tree.a->begin_insert(1, 1);
    auto& d = tree.a->add("d");
    tree.a->end_insert();
    const auto a = tree.index_a();
    EXPECT_EQ(spy.about_to_insert, (std::vector<Rows>{{a, 1, 1}}));
    EXPECT_EQ(spy.inserted, (std::vector<Rows>{{a, 1, 1}}));
    EXPECT_EQ(&tree.model->node(tree.model->index(1, 0, a)), &d);
}

TEST(TreeModel, InsertUnderRootNotifiesWithInvalidParent) {
    Fixture tree;
    Signals spy(*tree.model);
    tree.root->begin_insert(2, 2);
    tree.root->add("e");
    tree.root->end_insert();
    EXPECT_EQ(spy.about_to_insert, (std::vector<Rows>{{QModelIndex{}, 2, 2}}));
    EXPECT_EQ(spy.inserted, (std::vector<Rows>{{QModelIndex{}, 2, 2}}));
    EXPECT_EQ(tree.model->rowCount({}), 3);
}

TEST(TreeModel, InsertedChildNotifiesItsOwnChanges) {
    Fixture tree;
    tree.a->begin_insert(1, 1);
    auto& d = tree.a->add("d");
    tree.a->end_insert();
    Signals spy(*tree.model);
    d.data_changed();
    const auto d_index = tree.model->index(1, 0, tree.index_a());
    ASSERT_EQ(spy.changed.size(), 1u);
    EXPECT_EQ(spy.changed[0].first, d_index);
}

TEST(TreeModel, RemoveThroughNodeNotifiesWithNodeIndex) {
    Fixture tree;
    Signals spy(*tree.model);
    tree.a->begin_remove(0, 0);
    tree.a->items.erase(tree.a->items.begin());
    tree.a->end_remove();
    const auto a = tree.index_a();
    EXPECT_EQ(spy.about_to_remove, (std::vector<Rows>{{a, 0, 0}}));
    EXPECT_EQ(spy.removed, (std::vector<Rows>{{a, 0, 0}}));
    EXPECT_EQ(tree.model->rowCount(a), 0);
}

TEST(TreeModel, DataChangedOnGrandchildGivesItsIndex) {
    Fixture tree;
    Signals spy(*tree.model);
    tree.c->label = "changed";
    tree.c->data_changed();
    const auto c = tree.index_c();
    ASSERT_EQ(spy.changed.size(), 1u);
    EXPECT_EQ(spy.changed[0].first, c);
    EXPECT_EQ(spy.changed[0].second, c);
}

TEST(TreeModel, NotificationsOutsideAModelDoNothing) {
    Item lonely("lonely");
    lonely.begin_insert(0, 0);
    lonely.add("x");
    lonely.end_insert();
    lonely.begin_remove(0, 0);
    lonely.items.clear();
    lonely.end_remove();
    lonely.data_changed();
    EXPECT_FALSE(lonely.model_index().isValid());
}

TEST(TreeModel, DataChangedOnRootGivesNoSignal) {
    Fixture tree;
    Signals spy(*tree.model);
    tree.root->data_changed();
    EXPECT_TRUE(spy.changed.empty());
}
