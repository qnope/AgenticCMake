#include "gui/condition_dialog.h"
#include "presets/preset_condition.h"
#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QStackedWidget>
#include <QCheckBox>
#include <QFile>
#include <QTimer>
#include <iostream>
#include <fstream>
#include <sstream>
#include <nlohmann/json.hpp>
using namespace agentic_cmake;
using Json = nlohmann::ordered_json;

static int fails = 0; static int dummy = (std::cout << std::unitbuf, 0);
static void check(bool ok, const std::string& what) { std::cout << (ok ? "OK   " : "FAIL ") << what << "\n"; if (!ok) ++fails; }

template <class J> static void roundtrip(const J& c) {
    auto f = presets::condition_form(c);
    if (!f) { std::cout << "FAIL no form for " << c.dump() << "\n"; ++fails; return; }
    auto back = presets::condition_json(*f);
    check(back == c, "roundtrip " + c.dump() + " -> " + back.dump());
}

static void vis(QWidget* d, const char* name) {
    auto* w = d->findChild<QWidget*>(name);
    std::cout << "   field " << name << " visible=" << (w && w->isVisible()) << "\n";
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    std::ifstream in(argv[1]);
    auto file = presets::Json::parse(in);
    for (auto& p : file["configurePresets"]) {
        if (p.contains("condition")) {
            std::cout << "repo preset " << p["name"].get<std::string>() << ":\n";
            roundtrip(p["condition"]);
        }
    }
    for (auto s : {R"({"type":"equals","lhs":"a","rhs":"b"})", R"({"type":"notEquals","lhs":"a","rhs":"b"})",
                   R"({"type":"inList","string":"${hostSystemName}","list":["Linux","Darwin"]})",
                   R"({"type":"notInList","string":"x","list":[]})", R"({"type":"matches","string":"abc","regex":"^a.*"})",
                   R"({"type":"notMatches","string":"abc","regex":"z"})", R"({"type":"const","value":true})",
                   R"({"type":"const","value":false})"})
        roundtrip(presets::Json::parse(s));
    for (auto s : {R"({"type":"allOf","conditions":[{"type":"const","value":true}]})", R"({"type":"anyOf","conditions":[]})",
                   R"({"type":"not","condition":{"type":"const","value":true}})", "null"}) {
        auto c = presets::Json::parse(s);
        check(!presets::condition_form(c).has_value(), std::string("no form for ") + s);
        std::cout << "   text:\n" << presets::condition_text(c) << "\n";
    }
    std::string out = argv[2];
    // A1 equals
    auto eq = file["configurePresets"][4]["condition"];
    {
        gui::ConditionDialog d(eq);
        d.show(); app.processEvents();
        d.grab().save(QString::fromStdString(out + "/equals_before.png"));
        vis(&d, "lhs"); vis(&d, "rhs"); vis(&d, "string"); vis(&d, "list"); vis(&d, "regex"); vis(&d, "value");
        d.findChild<QLineEdit*>("rhs")->setText("Linux");
        app.processEvents();
        d.grab().save(QString::fromStdString(out + "/equals_rhs_changed.png"));
        auto* box = d.findChild<QDialogButtonBox*>("buttons");
        box->button(QDialogButtonBox::Ok)->click();
        check(d.result() == QDialog::Accepted, "OK accepts");
        auto expected = eq; expected["rhs"] = "Linux";
        auto got = d.condition();
        check(d.editable(), "equals editable");
        check(got == expected, "OK gives " + got.dump() + " expected " + expected.dump());
        check(got.dump() == expected.dump(), "same key order");
    }
    {
        auto c = presets::Json::parse(R"({"type":"allOf","conditions":[{"type":"equals","lhs":"${hostSystemName}","rhs":"Linux"},{"type":"const","value":true}]})");
        gui::ConditionDialog d(c);
        d.show(); app.processEvents();
        d.grab().save(QString::fromStdString(out + "/allOf.png"));
        auto* t = d.findChild<QPlainTextEdit*>("json_text");
        auto* pages = d.findChild<QStackedWidget*>("pages");
        check(!d.editable(), "allOf not editable");
        check(t->isReadOnly() && t->isVisible(), "json read-only and visible");
        check(pages->currentWidget()->objectName() == "json_page", "json page shown");
        check(!d.findChild<QComboBox*>("type")->isVisible(), "type combo hidden");
        auto* box = d.findChild<QDialogButtonBox*>("buttons");
        check(box->button(QDialogButtonBox::Ok) == nullptr, "no OK button");
        std::cout << "   json text: " << t->toPlainText().toStdString() << "\n";
    }
    {
        auto c = presets::Json::parse(R"({"type":"inList","string":"${hostSystemName}","list":["Linux","Darwin"]})");
        gui::ConditionDialog d(c);
        d.show(); app.processEvents();
        d.grab().save(QString::fromStdString(out + "/inList.png"));
        vis(&d, "lhs"); vis(&d, "string"); vis(&d, "list"); vis(&d, "regex");
        check(d.condition() == c, "inList unchanged OK gives same");
        d.findChild<QComboBox*>("type")->setCurrentIndex(4); // matches
        app.processEvents();
        d.grab().save(QString::fromStdString(out + "/inList_to_matches.png"));
        vis(&d, "list"); vis(&d, "regex");
        std::cout << "   after type->matches: " << d.condition().dump() << "\n";
    }
    {
        auto c = presets::Json::parse(R"({"type":"const","value":true})");
        gui::ConditionDialog d(c);
        d.show(); app.processEvents();
        d.grab().save(QString::fromStdString(out + "/const.png"));
        check(d.condition() == c, "const OK same");
    }
    {
        gui::ConditionDialog d(presets::Json(nullptr));
        d.show(); app.processEvents();
        d.grab().save(QString::fromStdString(out + "/null.png"));
        check(!d.editable(), "null not editable");
    }
    std::cout << "fails=" << fails << "\n";
    return fails;
}
