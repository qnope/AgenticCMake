// Real test of T14: opens NewTargetDialog on a project read by the static reader and drives it with QTest.
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QTest>

#include <iostream>

#include "gui/new_target_dialog.h"
#include "loader/file_fetcher.h"
#include "loader/static_reader.h"

using namespace agentic_cmake;

namespace {
const char* type_name(model::TargetType type) {
    switch (type) {
        case model::TargetType::Executable: return "executable";
        case model::TargetType::StaticLibrary: return "static library";
        case model::TargetType::SharedLibrary: return "shared library";
        case model::TargetType::ModuleLibrary: return "module library";
        case model::TargetType::ObjectLibrary: return "object library";
        case model::TargetType::InterfaceLibrary: return "interface library";
        default: return "other";
    }
}

struct Driver {
    gui::NewTargetDialog& dialog;
    std::string screens;
    QLineEdit* name() { return dialog.findChild<QLineEdit*>("name"); }
    QLineEdit* subdir() { return dialog.findChild<QLineEdit*>("subdirectory"); }
    QComboBox* type() { return dialog.findChild<QComboBox*>("type"); }
    QRadioButton* sel() { return dialog.findChild<QRadioButton*>("selected_directory"); }
    QRadioButton* sub() { return dialog.findChild<QRadioButton*>("new_subdirectory"); }
    QPushButton* ok() { return dialog.findChild<QDialogButtonBox*>("buttons")->button(QDialogButtonBox::Ok); }
    QString error() { return dialog.findChild<QLabel*>("error")->text(); }
    void set_name(const QString& text) { name()->clear(); QTest::keyClicks(name(), text); }
    void set_subdir(const QString& text) { subdir()->clear(); QTest::keyClicks(subdir(), text); }
    void report(const std::string& step) {
        const auto request = dialog.request();
        std::cout << "[" << step << "] request=(" << request.name << ", " << type_name(request.type) << ", directory "
                  << request.directory << ", subdirectory "
                  << (request.subdirectory ? "'" + *request.subdirectory + "'" : std::string{"none"}) << ") OK="
                  << (ok()->isEnabled() ? "enabled" : "disabled") << " subdir field="
                  << (subdir()->isEnabled() ? "enabled" : "disabled") << " error='" << error().toStdString()
                  << "'\n";
        dialog.grab().save(QString::fromStdString(screens + "/" + step + ".png"));
    }
};
}  // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    const std::string root = argv[1];
    auto read = loader::read_project_statically(loader::local_file_reader(root));
    if (!read) { std::cerr << "read error: " << read.error() << "\n"; return 1; }
    model::PendingProject pending{.source_folder = root, .project = read->project};
    std::size_t app_dir = 0;
    const auto& dirs = pending.project.directories();
    for (std::size_t i = 0; i < dirs.size(); ++i) {
        std::cout << "directory " << i << ": '" << dirs[i].source_path << "'\n";
        if (dirs[i].source_path == "app") app_dir = i;
    }
    for (const auto& t : pending.project.targets()) std::cout << "target " << t.name << " editable=" << t.editable << "\n";

    gui::NewTargetDialog dialog(pending, app_dir);
    dialog.show();
    QTest::qWaitForWindowExposed(&dialog);
    Driver d{dialog, argv[2]};
    std::cout << "window title='" << dialog.windowTitle().toStdString() << "' selected radio='"
              << d.sel()->text().toStdString() << "'\n";
    d.report("01_initial");

    // A1
    d.set_name("tool");
    d.type()->setCurrentIndex(d.type()->findText("Static library"));
    QTest::mouseClick(d.sub(), Qt::LeftButton);
    d.report("02_new_subdir_checked_empty");
    d.set_subdir("tools");
    d.report("03_A1_tool_static_tools");
    d.set_name("core");
    d.report("04_used_name_core");
    d.set_name("app");
    d.report("05_used_name_app");
    d.set_name("  tool  ");
    d.report("06_name_with_spaces");
    d.set_name("my tool");
    d.report("07_name_inner_space");
    d.set_name("a$b");
    d.report("08_name_dollar");
    d.set_name("lib.x+y-z_1");
    d.report("09_name_allowed_chars");
    d.set_name("tool");
    d.set_subdir("a/b");
    d.report("10_subdir_slash");
    d.set_subdir("a\\b");
    d.report("11_subdir_backslash");
    d.set_subdir("existing");
    d.report("12_subdir_exists_on_disk");
    d.set_subdir("tools");
    std::cout << "selected radio size " << d.sel()->width() << "x" << d.sel()->height() << "\n";
    QTest::mouseClick(d.sel(), Qt::LeftButton);
    d.report("13_back_to_selected_directory");
    QTest::mouseClick(d.sel(), Qt::LeftButton, {}, QPoint(8, d.sel()->height() / 2));
    d.report("13b_click_on_selected_directory_label");
    QTest::mouseClick(d.sub(), Qt::LeftButton, {}, QPoint(8, d.sub()->height() / 2));
    d.report("13c_click_new_subdirectory_again");
    d.sel()->setFocus();
    QTest::keyClick(d.sel(), Qt::Key_Space);
    d.report("13d_space_on_selected_directory");
    d.set_name("");
    d.report("14_empty_name");
    d.set_name("tool");
    for (int i = 0; i < d.type()->count(); ++i) {
        d.type()->setCurrentIndex(i);
        d.report("15_type_" + std::to_string(i) + "_" + d.type()->currentText().toStdString());
    }
    // Keyboard focus order: tab through the fields
    d.name()->setFocus();
    std::cout << "tab order:";
    for (int i = 0; i < 6; ++i) {
        std::cout << " " << (QApplication::focusWidget() ? QApplication::focusWidget()->objectName().toStdString() : "?");
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
    }
    std::cout << "\n";
    QTest::mouseClick(d.ok(), Qt::LeftButton);
    std::cout << "after OK click: result=" << (dialog.result() == QDialog::Accepted ? "Accepted" : "Rejected")
              << " visible=" << dialog.isVisible() << "\n";
    return 0;
}
