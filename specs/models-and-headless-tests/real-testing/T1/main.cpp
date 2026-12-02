#include <QCoreApplication>
#include <QAbstractItemModel>

#include <QVariant>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>
import agentic_cmake.model.table_model;
import agentic_cmake.model.tree_model;
using namespace agentic_cmake::model;
struct Row { QString name; int size; QString tip;
  Row(QString n,int s,QString t):name(n),size(s),tip(t){}
  Row(const Row&) { std::puts("COPY of Row!"); } Row(Row&&)=default; Row& operator=(Row&&)=default; };
struct Node { QString label; std::optional<std::size_t> parent; };
int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  // A1
  std::vector<Row> rows; rows.reserve(3);
  rows.emplace_back("alpha",1,"tip a"); rows.emplace_back("beta",2,"tip b"); rows.emplace_back("gamma",3,"tip g");
  const Row* buf = rows.data();
  TableModel<Row,2> t(std::move(rows), {{{"Name",[](const Row& r){return QVariant(r.name);}},{"Size",[](const Row& r){return QVariant(r.size);}}}},
                      {{Qt::ToolTipRole,[](const Row& r){return QVariant(r.tip);}}});
  std::printf("rows=%d cols=%d nocopy=%d\n", t.rowCount(), t.columnCount(), &t.row(0)==buf);
  int resets=0; QObject::connect(&t, &QAbstractItemModel::modelReset, [&]{++resets;});
  t.set_filter([](const Row& r){return r.size==2;});
  std::printf("after filter rows=%d resets=%d\n", t.rowCount(), resets);
  auto i = t.index(0,0), j = t.index(0,1);
  std::printf("display=%s,%s header=%s,%s tip=%s deco_valid=%d\n", qPrintable(t.data(i).toString()), qPrintable(t.data(j).toString()),
    qPrintable(t.headerData(0,Qt::Horizontal).toString()), qPrintable(t.headerData(1,Qt::Horizontal).toString()),
    qPrintable(t.data(i,Qt::ToolTipRole).toString()), t.data(i,Qt::DecorationRole).isValid());
  std::vector<Row> nr; nr.reserve(2); nr.emplace_back("d",2,"x"); nr.emplace_back("e",2,"y");
  t.set_rows(std::move(nr));
  std::printf("set_rows rows=%d resets=%d first=%s\n", t.rowCount(), resets, qPrintable(t.data(t.index(0,0)).toString()));
  // A2
  std::vector<Node> nodes{{"root",{}},{"a",0},{"b",0},{"c",1}};
  const Node* nb = nodes.data();
  TreeModel<Node> tr(std::move(nodes), [](const Node& n){return n.parent;}, {{Qt::DisplayRole,[](const Node& n){return QVariant(n.label);}}});
  std::printf("tree nocopy=%d top=%d\n", &tr.node(tr.index(0,0))==nb, tr.rowCount());
  auto walk = [&](auto& self, QModelIndex p, int d) -> void {
    for (int r=0;r<tr.rowCount(p);++r){ auto c=tr.index(r,0,p);
      std::printf("%*s%s parentOK=%d children=%d\n", d*2,"", qPrintable(tr.data(c).toString()), tr.parent(c)==p, tr.rowCount(c)); self(self,c,d+1);} };
  walk(walk, {}, 0);
  auto f = tr.find([](const Node& n){return n.label=="c";});
  auto g = tr.find([](const Node& n){return n.label=="zzz";});
  std::printf("find c -> %s valid=%d; find zzz valid=%d\n", qPrintable(tr.data(f).toString()), f.isValid(), g.isValid());
}
