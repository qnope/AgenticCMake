#include <QAbstractItemModelTester>
#include <QApplication>
#include <QHeaderView>
#include <QTreeView>
#include <QTranslator>
#include <QPixmap>
#include <cstdio>
#include <map>
#include <string_view>
#include "model/project.h"
#include "model/target_details_model.h"
using namespace agentic_cmake::model;

struct FakeFr : QTranslator {
    QString translate(const char* ctx, const char* src, const char*, int) const override {
        static const std::map<QString, QString> fr{{"Declared","Déclaré"},{"Effective","Effectif"},{"Links","Liens"},
            {"Compile features","Fonctionnalités de compilation"},{"Compile definitions","Définitions de compilation"},
            {"Include directories","Répertoires d'inclusion"},{"Compile options","Options de compilation"},
            {"Sources","Fichiers sources"},{"Value","Valeur"},{"Visibility","Visibilité"},{"PUBLIC","PUBLIQUE"},
            {"PRIVATE","PRIVÉE"},{"INTERFACE","INTERFACE"}};
        std::fprintf(stderr, "translate(%s, %s)\n", ctx, src);
        if (std::string_view(ctx) != "TargetDetailsModel") return QString{};
        auto it = fr.find(QString::fromUtf8(src));
        return it == fr.end() ? QString{} : it->second;
    }
    bool isEmpty() const override { return false; }
};

static Project make_project() {
    Target app{.name = "app", .type = TargetType::Executable, .dependencies = {"core", "net"},
               .declared = TargetSettings{
                   .links = {{"core", Visibility::Public}, {"Net::net", Visibility::Private}, {"m", Visibility::Private},
                             {"Qt6::Widgets", Visibility::Private}, {"plain", Visibility::None}},
                   .compile_features = {{"cxx_std_26", Visibility::Public}},
                   .compile_definitions = {{"A=1", Visibility::Private}, {"B", Visibility::Private}},
                   .include_directories = {{"inc", Visibility::Interface}},
                   .compile_options = {{"-Wall", Visibility::Private}},
                   .sources = {{"main.cpp", Visibility::Private}, {"a.cpp", Visibility::Private}, {"a.h", Visibility::Public}}},
               .effective = TargetSettings{
                   .links = {{"core", Visibility::None}, {"net", Visibility::None}, {"m", Visibility::None}},
                   .compile_features = {{"CXX 26", Visibility::None}},
                   .compile_definitions = {{"A=1", Visibility::None}, {"B", Visibility::None}},
                   .include_directories = {{"/src/inc", Visibility::None}},
                   .compile_options = {{"-Wall", Visibility::None}},
                   .sources = {{"/src/main.cpp", Visibility::None}, {"/src/a.cpp", Visibility::None}}}};
    Target core{.name = "core", .type = TargetType::StaticLibrary,
                .declared = TargetSettings{.sources = {{"core.cpp", Visibility::Private}}}};
    Target net{.name = "net", .type = TargetType::SharedLibrary,
               .declared = TargetSettings{.links = {{"core", Visibility::None}}}};
    Target m{.name = "m", .external = true, .declared = TargetSettings{.sources = {{"x", Visibility::None}}}};
    Target empty{.name = "empty", .type = TargetType::InterfaceLibrary};
    return Project{{Directory{.source_path = ".", .targets = {"app", "core", "net", "m", "empty"}}},
                   {app, core, net, m, empty}};
}

static int shot(QApplication&, const Project& p, const char* name, const char* file,
                const TargetDetailsModel::Aliases& aliases) {
    TargetDetailsModel model(p, name, aliases);
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::Fatal);
    QTreeView view;
    view.setModel(&model);
    view.resize(520, 560);
    view.show();
    view.expandAll();
    view.header()->resizeSection(0, 330);
    QApplication::processEvents();
    view.grab().save(file);
    std::printf("== %s: top rows %d\n", name, model.rowCount());
    std::printf("header: [%s] [%s] cols=%d\n", qPrintable(model.headerData(0, Qt::Horizontal).toString()),
                qPrintable(model.headerData(1, Qt::Horizontal).toString()), model.columnCount());
    for (int s = 0; s < model.rowCount(); ++s) {
        auto si = model.index(s, 0);
        std::printf("%s\n", qPrintable(si.data().toString()));
        for (int c = 0; c < model.rowCount(si); ++c) {
            auto ci = model.index(c, 0, si);
            std::printf("  %s (user=%s)\n", qPrintable(ci.data().toString()), qPrintable(ci.data(Qt::UserRole).toString()));
            for (int v = 0; v < model.rowCount(ci); ++v) {
                auto vi = model.index(v, 0, ci);
                auto vis = model.index(v, 1, ci);
                std::printf("    %-16s | %-10s | UserRole col0='%s' valid=%d col1='%s'\n", qPrintable(vi.data().toString()),
                            qPrintable(vis.data().toString()), qPrintable(vi.data(Qt::UserRole).toString()),
                            vi.data(Qt::UserRole).isValid(), qPrintable(vis.data(Qt::UserRole).toString()));
            }
        }
    }
    return 0;
}

int main(int argc, char** argv) {
    QApplication qapp(argc, argv);
    const Project p = make_project();
    TargetDetailsModel::Aliases aliases{{"Net::net", "net"}, {"Ext::m", "m"}};
    shot(qapp, p, "app", "app.png", aliases);
    Project p2{{Directory{.source_path = "."}}, {Target{.name = "lib", .declared = p.targets()[0].declared}}};
    shot(qapp, p2, "lib", "no_effective.png", aliases);
    shot(qapp, p, "m", "external.png", aliases);
    shot(qapp, p, "nope", "missing.png", aliases);
    shot(qapp, p, "empty", "empty_target.png", aliases);
    if (argc > 1) {
        static FakeFr t;
        std::printf("translator installed %d\n", QCoreApplication::installTranslator(&t));
        shot(qapp, p, "app", "app_fr.png", aliases);
    }
    return 0;
}
