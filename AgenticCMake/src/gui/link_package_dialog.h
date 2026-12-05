#pragma once

#include <string>

#include <QDialog>

#include "gui/fwd_decls.h"
#include "ui_link_package_dialog.h"

namespace agentic_cmake::gui {

// The three fields of the link package dialog, and whether the user edited the two guessed ones.
struct LinkPackageFields {
    std::string port;
    std::string find_package_name;
    std::string imported_target;
    bool find_package_name_edited = false;
    bool imported_target_edited = false;
};

// The fields after the port is typed: each guessed field the user did not edit gets the guess of the port.
LinkPackageFields fill_link_package(LinkPackageFields fields);

// Whether OK may be pressed: none of the three fields is empty or blank.
bool link_package_complete(const LinkPackageFields& fields);

// Asks for a vcpkg port, its find_package name and the imported target to link.
class LinkPackageDialog : public QDialog {
public:
    explicit LinkPackageDialog(QWidget* parent = nullptr);

    // The three fields, without their surrounding spaces.
    LinkPackageFields fields() const;

private:
    void port_typed();
    void validate();

    Ui::LinkPackageDialog ui_;
    bool find_package_name_edited_ = false;
    bool imported_target_edited_ = false;
};

}  // namespace agentic_cmake::gui
