// Scratch real test of T14: does the Output panel show the output as it arrives?
#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QtTest/QTest>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <thread>
#include "gui/main_window.h"
#include "gui/presets_panel.h"
using namespace agentic_cmake;
namespace fs = std::filesystem;
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    const fs::path out = argv[1], work = argv[2], tmpl = argv[3];
    fs::remove_all(work / "stream");
    fs::create_directories(work);
    fs::copy(tmpl / "stream", work / "stream", fs::copy_options::recursive);
    gui::MainWindow w;
    w.show();
    auto busy = [&] { return !w.findChild<QAction*>("action_open")->isEnabled(); };
    auto pump_until = [&](auto pred, int ms) {
        auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (std::chrono::steady_clock::now() < end && !pred()) { QApplication::processEvents(QEventLoop::AllEvents, 10); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
    };
    w.open_project(work / "stream", std::nullopt);
    pump_until([&] { return !busy(); }, 60000);
    auto* use = w.presets_panel().findChild<QPushButton*>("use");
    w.presets_panel().select_preset(presets::PresetKind::Configure, "dev");
    QTest::mouseClick(use, Qt::LeftButton);
    pump_until([&] { return false; }, 200);
    pump_until([&] { return !busy(); }, 60000);
    std::cout << "[title after use dev] " << w.windowTitle().toStdString() << "\n";
    w.presets_panel().select_preset(presets::PresetKind::Test, "slow-tests");
    QTest::mouseClick(use, Qt::LeftButton);
    auto* text = w.findChild<QDockWidget*>("output_dock")->findChild<QPlainTextEdit*>("text");
    const auto start = std::chrono::steady_clock::now();
    int n = 0;
    for (int i = 0; i < 20 && !use->isEnabled(); ++i) {
        pump_until([&] { return false; }, 400);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        std::cout << "[t=" << ms << "ms use=" << use->isEnabled() << " lines=" << text->toPlainText().count('\n') + 1 << "] last: "
                  << text->toPlainText().split('\n').last().toStdString() << "\n";
        if (i == 4) { w.grab().save(QString::fromStdString((out / "19-stream-midway.png").string())); ++n; }
    }
    pump_until([&] { return use->isEnabled(); }, 10000);
    std::cout << "[final output]\n" << text->toPlainText().toStdString() << "\n";
    w.grab().save(QString::fromStdString((out / "19-stream-done.png").string()));
    return 0;
}
