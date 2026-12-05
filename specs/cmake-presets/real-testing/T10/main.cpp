#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <QApplication>
#include <QHeaderView>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QTreeView>
#include "model/preset_details_model.h"
#include "presets/preset_edits.h"
#include "presets/presets_file.h"

using namespace agentic_cmake;
namespace fs = std::filesystem;
using presets::PresetKind;

static std::string slurp(const fs::path& p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }

static std::vector<model::PresetEntry> entries_of(const fs::path& file, std::vector<model::PresetEntry> acc = {}) {
    auto parsed = presets::read_presets_file(slurp(file));
    if (!parsed) { std::cerr << "read error " << parsed.error() << "\n"; std::exit(2); }
    for (auto kind : presets::AllPresetKinds)
        for (auto& p : parsed->of(kind)) acc.push_back({kind, p, file});
    for (auto& inc : parsed->includes) acc = entries_of(file.parent_path() / inc, std::move(acc));
    return acc;
}

class GreyDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void initStyleOption(QStyleOptionViewItem* o, const QModelIndex& i) const override {
        QStyledItemDelegate::initStyleOption(o, i);
        if (i.data(Qt::ForegroundRole).toBool()) o->palette.setColor(QPalette::Text, Qt::gray);
    }
};

static const char* kind_name(PresetKind k) { const char* n[] = {"configure","build","test","package","workflow"}; return n[int(k)]; }

static void dump_rows(const model::PresetDetailsModel& m, const QModelIndex& parent, int depth) {
    for (int r = 0; r < m.rowCount(parent); ++r) {
        auto f = m.index(r, 0, parent), v = m.index(r, 1, parent);
        auto cs = v.data(Qt::CheckStateRole);
        std::printf("%*s%-26s | value=%-40s | grey=%d tip=\"%s\" check=%s choices=[%s] flags(value)=%s%s\n", depth*2, "",
            f.data().toString().toStdString().c_str(), v.data().toString().toStdString().c_str(),
            v.data(Qt::ForegroundRole).toBool(), v.data(Qt::ToolTipRole).toString().toStdString().c_str(),
            cs.isValid() ? (cs.toInt()==Qt::Checked?"checked":"unchecked") : "-",
            v.data(model::PresetDetailsModel::ChoicesRole).toStringList().join(",").toStdString().c_str(),
            (m.flags(v) & Qt::ItemIsEditable) ? "E" : "", (m.flags(v) & Qt::ItemIsUserCheckable) ? "C" : "");
        dump_rows(m, f, depth + 1);
    }
}

static void shot(model::PresetDetailsModel& m, const QString& file) {
    QTreeView view; view.setModel(&m); view.setItemDelegate(new GreyDelegate(&view));
    view.resize(720, 480); view.expandAll(); view.header()->resizeSection(0, 260);
    view.show(); QApplication::processEvents();
    view.grab().save(file);
}

struct Session { fs::path main; std::vector<model::PresetEntry> entries; std::vector<presets::FieldChange> asked; };

static std::unique_ptr<model::PresetDetailsModel> make(Session& s, PresetKind k, std::string name) {
    return std::make_unique<model::PresetDetailsModel>(s.entries, k, name, s.main,
        [&s](const presets::FieldChange& c) { s.asked.push_back(c); });
}

static QModelIndex find(const model::PresetDetailsModel& m, const QString& label, const QModelIndex& parent = {}) {
    for (int r = 0; r < m.rowCount(parent); ++r) {
        auto f = m.index(r, 0, parent);
        if (f.data().toString() == label) return m.index(r, 1, parent);
        auto c = find(m, label, f); if (c.isValid()) return c;
    }
    return {};
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    std::string mode = argv[1]; fs::path file = argv[2]; std::string out = argv[3];
    Session s{file, entries_of(file), {}};
    if (mode == "show") {
        for (int i = 4; i + 1 < argc; i += 2) {
            std::string kn = argv[i]; PresetKind k = PresetKind::Configure;
            for (auto kk : presets::AllPresetKinds) if (kn == kind_name(kk)) k = kk;
            auto m = make(s, k, argv[i+1]);
            std::printf("=== %s %s included_file=\"%s\" columns=%s|%s\n", argv[i], argv[i+1], m->included_file().toStdString().c_str(),
                m->headerData(0, Qt::Horizontal).toString().toStdString().c_str(), m->headerData(1, Qt::Horizontal).toString().toStdString().c_str());
            dump_rows(*m, {}, 0);
            shot(*m, QString::fromStdString(out + "/" + kn + "-" + argv[i+1] + ".png"));
            if (std::string(argv[i+1]) != "" && getenv("RO")) {
                m->set_read_only(true);
                std::printf("--- read-only\n"); dump_rows(*m, {}, 0);
                auto j = find(*m, "jobs"); auto h = find(*m, "cleanFirst");
                std::printf("setData(jobs,9)=%d setData(cleanFirst,Checked)=%d asked=%zu\n", m->setData(j, "9"),
                            m->setData(h, Qt::Checked, Qt::CheckStateRole), s.asked.size());
                shot(*m, QString::fromStdString(out + "/" + kn + "-" + argv[i+1] + "-readonly.png"));
            }
        }
        return 0;
    }
    // mode edit: kind preset label value [check]
    std::string kn = argv[4]; PresetKind k = PresetKind::Configure;
    for (auto kk : presets::AllPresetKinds) if (kn == kind_name(kk)) k = kk;
    auto m = make(s, k, argv[5]);
    auto idx = find(*m, argv[6]);
    if (!idx.isValid()) { std::printf("row %s not found\n", argv[6]); return 3; }
    bool ok = std::string(argv[7]) == "CHECK" ? m->setData(idx, Qt::Checked, Qt::CheckStateRole)
            : std::string(argv[7]) == "UNCHECK" ? m->setData(idx, Qt::Unchecked, Qt::CheckStateRole)
            : m->setData(idx, QString::fromStdString(argv[7]));
    std::printf("setData(%s, %s) -> %d, changes asked: %zu\n", argv[6], argv[7], ok, s.asked.size());
    std::string text = slurp(file);
    for (auto& c : s.asked) {
        std::string p; for (auto& x : c.path) p += (p.empty()?"":"/") + x;
        std::printf("  FieldChange{kind=%s preset=%s path=%s value=%s}\n", kind_name(c.kind), c.preset.c_str(), p.c_str(),
                    c.value ? c.value->dump().c_str() : "<remove>");
        auto r = presets::apply_field_change(text, c);
        if (!r) { std::printf("  apply refused: %s\n", r.error().c_str()); return 4; }
        text = *r;
    }
    std::ofstream(out) << text;
    return 0;
}
