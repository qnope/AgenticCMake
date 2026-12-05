#include <cstdio>
#include <QApplication>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>
#include <QTest>
#include "gui/link_package_dialog.h"
#include "model/package_guess.h"

using agentic_cmake::gui::LinkPackageDialog;

static void report(LinkPackageDialog& d, const char* step, const char* png) {
    auto* port = d.findChild<QLineEdit*>("port");
    auto* fp = d.findChild<QLineEdit*>("find_package_name");
    auto* it = d.findChild<QLineEdit*>("imported_target");
    auto* ok = d.findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok);
    std::printf("[%s] port='%s' find_package='%s' target='%s' OK=%s\n", step, qPrintable(port->text()),
                qPrintable(fp->text()), qPrintable(it->text()), ok->isEnabled() ? "enabled" : "disabled");
    QApplication::processEvents();
    d.grab().save(png);
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    for (auto p : {"fmt", "nlohmann-json", "", "a-b-c"}) {
        auto g = agentic_cmake::model::guess_package(p);
        std::printf("guess('%s') -> '%s' '%s'\n", p, g.find_package_name.c_str(), g.imported_target.c_str());
    }
    LinkPackageDialog d;
    d.show();
    QApplication::processEvents();
    auto* port = d.findChild<QLineEdit*>("port");
    auto* fp = d.findChild<QLineEdit*>("find_package_name");
    auto* it = d.findChild<QLineEdit*>("imported_target");
    report(d, "01 empty", "01_empty.png");
    QTest::keyClicks(port, "fmt");
    report(d, "02 fmt", "02_fmt.png");
    port->clear(); QTest::keyClicks(port, "x"); for (int i = 0; i < 1; ++i) QTest::keyClick(port, Qt::Key_Backspace);
    report(d, "03 cleared", "03_cleared.png");
    QTest::keyClicks(port, "nlohmann-json");
    report(d, "04 nlohmann-json", "04_nlohmann.png");
    it->selectAll(); QTest::keyClicks(it, "nlohmann_json::json_custom");
    report(d, "05 target edited", "05_target_edited.png");
    QTest::keyClicks(port, "-extra");
    report(d, "06 port typed more", "06_port_more.png");
    it->selectAll(); QTest::keyClick(it, Qt::Key_Delete);
    report(d, "07 target emptied by user", "07_target_empty.png");
    QTest::keyClicks(port, "2");
    report(d, "08 port typed after target emptied", "08_after_empty.png");
    fp->selectAll(); QTest::keyClicks(fp, "   ");
    report(d, "09 find_package blanks", "09_fp_blank.png");
    QTest::keyClicks(it, "foo::foo"); fp->selectAll(); QTest::keyClicks(fp, "foo");
    report(d, "10 all filled", "10_all_filled.png");
    port->selectAll(); QTest::keyClick(port, Qt::Key_Delete);
    report(d, "11 port emptied", "11_port_empty.png");
    auto f = d.fields();
    std::printf("fields(): '%s' '%s' '%s' edited=%d/%d\n", f.port.c_str(), f.find_package_name.c_str(), f.imported_target.c_str(), f.find_package_name_edited, f.imported_target_edited);
    return 0;
}
