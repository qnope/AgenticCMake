#pragma once

#include <string>
#include <vector>

#include <QDialog>

#include "gui/fwd_decls.h"
#include "gui/qt_modules_model.h"
#include "ui_link_package_dialog.h"

namespace agentic_cmake::gui {

// What the link package dialog links: a vcpkg package, or Qt modules.
enum class LinkPackageMode { Vcpkg, Qt };

// The fields of the link package dialog. In vcpkg mode: the three fields, and whether the user
// edited the two guessed ones. In Qt mode: the checked modules, and whether to add them to vcpkg.json.
struct LinkPackageFields {
    LinkPackageMode mode = LinkPackageMode::Vcpkg;
    std::vector<std::string> qt_modules{};
    bool add_to_vcpkg = false;
    std::string port{};
    std::string find_package_name{};
    std::string imported_target{};
    bool find_package_name_edited = false;
    bool imported_target_edited = false;
};

// The fields after the port is typed: each guessed field the user did not edit gets the guess of the port.
LinkPackageFields fill_link_package(LinkPackageFields fields);

// Whether OK may be pressed: in vcpkg mode, none of the three fields is empty or blank;
// in Qt mode, one module or more is checked.
bool link_package_complete(const LinkPackageFields& fields);

// The fields of the Qt mode: the checked modules of `modules`, in the order of the list.
LinkPackageFields qt_module_fields(const QtModulesModel& modules, bool add_to_vcpkg);

// Asks for a vcpkg port, its find_package name and the imported target to link,
// or for the Qt modules to link.
class LinkPackageDialog : public QDialog {
public:
    explicit LinkPackageDialog(QWidget* parent = nullptr);

    // The fields of the chosen mode, the vcpkg ones without their surrounding spaces.
    LinkPackageFields fields() const;

private:
    LinkPackageFields vcpkg_fields() const;
    void mode_chosen();
    void port_typed();
    void validate();

    Ui::LinkPackageDialog ui_;
    QtModulesModel qt_modules_;
    bool find_package_name_edited_ = false;
    bool imported_target_edited_ = false;
};

}  // namespace agentic_cmake::gui
