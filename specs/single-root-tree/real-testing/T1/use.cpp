#include <QCoreApplication>
#include <QAbstractItemModel>
#include <cstdio>
import std;
import agentic_cmake.model.tree_model;
using namespace agentic_cmake::model;

struct Item : NodeBase<Item> {
    std::string name; Item* parent_ = nullptr; std::vector<std::unique_ptr<Item>> kids;
    explicit Item(std::string n) : name(std::move(n)) {}
    std::vector<std::unique_ptr<Item>>& children() { return kids; }
    const std::vector<std::unique_ptr<Item>>& children() const { return kids; }
    const Item* parent() const { return parent_; }
    Item* add(std::string n) { auto c = std::make_unique<Item>(std::move(n)); c->parent_ = this; kids.push_back(std::move(c)); return kids.back().get(); }
};
struct NoParent { std::vector<std::unique_ptr<NoParent>>& children(); const std::vector<std::unique_ptr<NoParent>>& children() const; };
struct NoChildren { const NoChildren* parent() const; };
static_assert(NodeConcept<Item>); static_assert(!NodeConcept<NoParent>); static_assert(!NodeConcept<NoChildren>);

struct Rec { std::vector<QVariant> v; QVariant at(int i) const { return v[i]; } };
struct Spy { std::vector<Rec> r; void push(std::vector<QVariant> x){ r.push_back({x}); } int count() const { return (int)r.size(); } const Rec& at(int i) const { return r[i]; } };
int fails = 0;
#define CHECK(c) do { bool ok_=(c); std::printf("%s: %s\n", ok_?"OK  ":"FAIL", #c); if(!ok_) ++fails; } while(0)

void dump(const TreeModel<Item>& m, const QModelIndex& p, int depth) {
    for (int r = 0; r < m.rowCount(p); ++r) {
        auto i = m.index(r, 0, p);
        std::printf("%*s%s (parent ok=%d)\n", depth*2, "", m.data(i).toString().toStdString().c_str(), m.parent(i) == p);
        dump(m, i, depth + 1);
    }
}
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    auto root = std::make_unique<Item>("root");
    auto* a = root->add("a"); auto* b = root->add("b"); auto* a1 = a->add("a1");
    TreeModel<Item> m(std::move(root), {{Qt::DisplayRole, [](const Item& n) { return QVariant(QString::fromStdString(n.name)); }}});
    std::puts("== A1 tree"); dump(m, {}, 0);
    auto ia = m.index(0,0), ib = m.index(1,0), ia1 = m.index(0,0,ia);
    CHECK(m.rowCount({}) == 2); CHECK(m.rowCount(ia) == 1); CHECK(m.rowCount(ib) == 0);
    CHECK(&m.node(ia) == a); CHECK(&m.node(ib) == b); CHECK(&m.node(ia1) == a1);
    CHECK(!m.parent(ia).isValid()); CHECK(m.parent(ia1) == ia);
    CHECK(!m.data(ia, Qt::ToolTipRole).isValid()); CHECK(!m.data({}).isValid());
    CHECK(!m.index(5,0).isValid()); CHECK(!m.index(0,1).isValid());

    std::puts("== A2");
    Spy abi, ins, abr, rem, dc;
    QObject::connect(&m, &QAbstractItemModel::rowsAboutToBeInserted, [&](auto p, int f, int l){ abi.push({QVariant::fromValue(QModelIndex(p)),f,l}); });
    QObject::connect(&m, &QAbstractItemModel::rowsInserted, [&](auto p, int f, int l){ ins.push({QVariant::fromValue(QModelIndex(p)),f,l}); });
    QObject::connect(&m, &QAbstractItemModel::rowsAboutToBeRemoved, [&](auto p, int f, int l){ abr.push({QVariant::fromValue(QModelIndex(p)),f,l}); });
    QObject::connect(&m, &QAbstractItemModel::rowsRemoved, [&](auto p, int f, int l){ rem.push({QVariant::fromValue(QModelIndex(p)),f,l}); });
    QObject::connect(&m, &QAbstractItemModel::dataChanged, [&](auto t, auto b){ dc.push({QVariant::fromValue(QModelIndex(t)),QVariant::fromValue(QModelIndex(b))}); });
    a->begin_insert(1, 1); auto* a2 = a->add("a2"); a->end_insert();
    CHECK(abi.count() == 1 && ins.count() == 1);
    CHECK(ins.at(0).at(0).value<QModelIndex>() == ia && ins.at(0).at(1).toInt() == 1 && ins.at(0).at(2).toInt() == 1);
    CHECK(&m.node(m.index(1,0,ia)) == a2);
    // insert under root
    m.root().begin_insert(2, 2); auto* c = m.root().add("c"); m.root().end_insert();
    CHECK(ins.count() == 2 && !ins.at(1).at(0).value<QModelIndex>().isValid() && ins.at(1).at(1).toInt() == 2);
    // data change on new nodes (attached?)
    a2->name = "a2-renamed"; a2->data_changed();
    CHECK(dc.count() == 1 && dc.at(0).at(0).value<QModelIndex>() == m.index(1,0,ia) && dc.at(0).at(1).value<QModelIndex>() == m.index(1,0,ia));
    c->name = "c2"; c->data_changed(); CHECK(dc.count() == 2);
    a1->name = "a1x"; a1->data_changed(); CHECK(dc.count() == 3 && dc.at(2).at(0).value<QModelIndex>() == ia1);
    CHECK(m.data(m.index(1,0,ia)).toString() == "a2-renamed");
    a->begin_remove(0, 0); a->kids.erase(a->kids.begin()); a->end_remove();
    CHECK(abr.count() == 1 && rem.count() == 1 && rem.at(0).at(0).value<QModelIndex>() == ia && rem.at(0).at(1).toInt() == 0 && rem.at(0).at(2).toInt() == 0);
    CHECK(m.rowCount(ia) == 1); CHECK(&m.node(m.index(0,0,ia)) == a2);
    m.root().data_changed(); CHECK(dc.count() == 3);
    std::puts("tree now:"); dump(m, {}, 0);

    std::puts("== B9 detached");
    Item loose("loose"); loose.begin_insert(0,0); loose.add("x"); loose.end_insert(); loose.data_changed();
    loose.begin_remove(0,0); loose.kids.clear(); loose.end_remove();
    CHECK(abi.count() == 2 && rem.count() == 1 && dc.count() == 3);

    std::puts("== A3");
    a->add("deep"); // not notified, just for find (silent add)
    auto f = m.find([](const Item& n){ return n.name == "a2-renamed"; });
    CHECK(f.isValid() && &m.node(f) == a2 && f == m.index(0,0,ia));
    // depth-first: grandchild named like later sibling
    auto f2 = m.find([](const Item& n){ return n.name.starts_with("a2") || n.name == "b"; });
    CHECK(&m.node(f2) == a2);
    CHECK(!m.find([](const Item&){ return false; }).isValid());
    std::printf("fails=%d\n", fails);
    return fails;
}
