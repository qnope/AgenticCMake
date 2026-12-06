#include "gui/target_selection_link.h"

#include <utility>
#include <variant>

#include <QCoreApplication>
#include <QItemSelectionModel>

#include "gui/link_package_dialog.h"
#include "gui/project_tree_panel.h"
#include "model/pending_project.h"
#include "model/target_details_model.h"
#include "tool/project_tools.h"

namespace agentic_cmake::gui {

using model::PendingProject;
using model::TargetDetailsModel;

QString no_target_text() { return QCoreApplication::translate("TargetDetailsPanel", "No target selected"); }

TargetSelectionLink::TargetSelectionLink(QItemSelectionModel& selection, Changed changed)
    : selection_(&selection), changed_(std::move(changed)), alive_(std::make_shared<TargetSelectionLink*>(this)) {
    connect(&selection, &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex& current) { show_node(current); });
}

TargetSelectionLink::~TargetSelectionLink() = default;

void TargetSelectionLink::set_project(model::Project project) {
    project_ = std::move(project);
    tools_ = nullptr;
    if (selection_) {
        selection_->clear();
    }
    show_node({});
}

// The listener does nothing once the link is gone or shows other tools.
void TargetSelectionLink::set_tools(tool::ProjectTools& tools) {
    set_project({});
    tools_ = &tools;
    if (listened_ == &tools) {
        return;
    }
    listened_ = &tools;
    tools.add_pending_listener([alive = std::weak_ptr{alive_}, shown = &tools] {
        const auto link = alive.lock();
        if (link && (*link)->tools_ == shown) {
            (*link)->pending_changed();
        }
    });
}

void TargetSelectionLink::set_read_only(bool read_only) {
    read_only_ = read_only;
    if (details_) {
        details_->set_read_only(read_only);
    }
    if (changed_) {
        changed_();
    }
}

const std::optional<TargetHeader>& TargetSelectionLink::header() const { return header_; }

TargetDetailsModel* TargetSelectionLink::details() const { return details_.get(); }

std::optional<model::Target> TargetSelectionLink::target() const { return project().find_target(target_name_); }

const tool::EditSession* TargetSelectionLink::session() const {
    return tools_ != nullptr ? tools_->session() : nullptr;
}

EditControls TargetSelectionLink::controls(bool removable_selection) const {
    return edit_controls(session(), target_name_, read_only_, removable_selection);
}

std::optional<model::QtSwitchStates> TargetSelectionLink::qt_switches() const {
    const bool read_only = read_only_ || session() == nullptr;
    if (root_directory_) {
        return model::project_qt_switches(project().qt_auto(), read_only);
    }
    const auto current = target();
    if (!current) {
        return std::nullopt;
    }
    return model::target_qt_switches(project(), *current, read_only);
}

void TargetSelectionLink::activate(const QModelIndex& details_index) {
    const auto name = details_index.siblingAtColumn(TargetDetailsModel::ValueColumn)
                          .data(TargetDetailsModel::TargetRole)
                          .toString()
                          .toStdString();
    if (name.empty() || !selection_) {
        return;
    }
    if (const auto node = target_index(*selection_->model(), name); node.isValid()) {
        selection_->setCurrentIndex(node, QItemSelectionModel::ClearAndSelect);
    }
}

TargetSelectionLink::EditDone TargetSelectionLink::rename(const std::string& name) {
    auto done = editing_tools().and_then(
        [&](tool::ProjectTools* tools) { return tools->rename_target(target_name_, name); });
    if (done) {
        show_target(name);
    }
    return done;
}

TargetSelectionLink::EditDone TargetSelectionLink::change_type(model::TargetType type) {
    return editing_tools().and_then(
        [&](tool::ProjectTools* tools) { return tools->change_target_type(target_name_, type); });
}

std::expected<QModelIndex, std::string> TargetSelectionLink::add_empty_value(model::SettingCategory category) {
    const auto visibility = new_value_visibility();
    auto done = editing_tools().and_then(
        [&](tool::ProjectTools* tools) { return tools->add_value(target_name_, category, {}, visibility); });
    return added_row(std::move(done), category, {});
}

std::expected<QModelIndex, std::string> TargetSelectionLink::add_alias() {
    auto tools = editing_tools();
    if (!tools) {
        return std::unexpected{std::move(tools.error())};
    }
    const auto alias = proposed_alias((*tools)->session()->pending(), target_name_);
    auto done = (*tools)->add_value(target_name_, model::SettingCategory::Aliases, alias, model::Visibility::None);
    return added_row(std::move(done), model::SettingCategory::Aliases, alias);
}

std::expected<QModelIndex, std::string> TargetSelectionLink::added_row(EditDone done, model::SettingCategory category,
                                                                       const std::string& value) const {
    if (!done) {
        return std::unexpected{std::move(done.error())};
    }
    return details_->find([&](const model::DetailsNode& row) {
        return row.category == category && row.text == value && row.lock == model::CallLock::None;
    });
}

TargetSelectionLink::EditDone TargetSelectionLink::add_link(const std::string& name) {
    const auto visibility = new_value_visibility();
    return editing_tools().and_then([&](tool::ProjectTools* tools) {
        return tools->add_value(target_name_, model::SettingCategory::Links, name, visibility);
    });
}

TargetSelectionLink::EditDone TargetSelectionLink::add_source(const std::string& path) {
    return editing_tools().and_then(
        [&](tool::ProjectTools* tools) { return tools->add_source(target_name_, path); });
}

TargetSelectionLink::EditDone TargetSelectionLink::link_package(const model::LinkedPackage& package) {
    const auto visibility = new_value_visibility();
    return editing_tools().and_then(
        [&](tool::ProjectTools* tools) { return tools->link_package(target_name_, package, visibility); });
}

TargetSelectionLink::EditDone TargetSelectionLink::link(const LinkPackageFields& fields) {
    if (fields.mode == LinkPackageMode::Vcpkg) {
        return link_package({.port = fields.port,
                             .find_package_name = fields.find_package_name,
                             .imported_target = fields.imported_target});
    }
    const auto visibility = new_value_visibility();
    return editing_tools().and_then([&](tool::ProjectTools* tools) {
        return tools->link_qt_modules(target_name_, fields.qt_modules, visibility, fields.add_to_vcpkg);
    });
}

TargetSelectionLink::EditDone TargetSelectionLink::set_qt_auto(model::QtAuto which, bool on) {
    if (root_directory_ && session() != nullptr && !read_only_) {
        return tools_->set_project_auto(which, on);
    }
    return editing_tools().and_then(
        [&](tool::ProjectTools* tools) { return tools->set_target_auto(target_name_, which, on); });
}

TargetSelectionLink::EditDone TargetSelectionLink::remove(const QList<QModelIndex>& rows) {
    if (!details_) {
        return {};
    }
    auto values = removable_values(*details_, rows);
    if (values.empty()) {
        return {};
    }
    return editing_tools().and_then(
        [&](tool::ProjectTools* tools) { return tools->remove_values(target_name_, std::move(values)); });
}

void TargetSelectionLink::cancel() {
    if (tools_ != nullptr && !read_only_) {
        (void)tools_->cancel();
    }
}

model::Visibility TargetSelectionLink::new_value_visibility() const {
    const auto current = target();
    return default_visibility(current ? current->type : model::TargetType::Executable);
}

const model::Project& TargetSelectionLink::project() const {
    const auto* shown = session();
    return shown != nullptr ? shown->pending().project : project_;
}

// The root directory is the only node at the top of the tree.
void TargetSelectionLink::show_node(const QModelIndex& current) {
    const auto name = target_name(current);
    root_directory_ = current.isValid() && !current.parent().isValid() && name.empty();
    show_target(name);
}

// The previous details live until the panel shows the new ones.
void TargetSelectionLink::show_target(std::string_view name) {
    const auto previous = std::move(details_);
    const auto found = project().find_target(name);
    target_name_ = found ? found->name : std::string{};
    header_ = found ? std::optional{target_header(*found)} : std::nullopt;
    if (const auto* shown = session(); found && shown != nullptr) {
        details_ = std::make_unique<TargetDetailsModel>(
            shown->pending(), shown->loaded(), found->name,
            [this](const std::string&, const model::ValueEdit& edit) { return edit_value(edit); });
        details_->set_read_only(read_only_);
    } else if (found) {
        details_ = std::make_unique<TargetDetailsModel>(project_, found->name, project_.aliases());
    }
    if (changed_) {
        changed_();
    }
}

// The details show the new pending project in place; a target that is gone shows no target. Tools with no session
// any more show no project.
void TargetSelectionLink::pending_changed() {
    const auto* shown = session();
    if (shown == nullptr) {
        set_project({});
        return;
    }
    const auto found = project().find_target(target_name_);
    if (!found) {
        show_target({});
        return;
    }
    if (details_) {
        details_->set_pending(shown->pending(), shown->loaded());
    }
    header_ = target_header(*found);
    if (changed_) {
        changed_();
    }
}

// The tools name the edit of a cell with the text the details give it: "Change value" or "Change visibility".
bool TargetSelectionLink::edit_value(const model::ValueEdit& edit) {
    return editing_tools()
        .and_then([&](tool::ProjectTools* tools) -> EditDone {
            if (const auto* visibility = std::get_if<model::Visibility>(&edit.change)) {
                return tools->change_visibility(edit.target, edit.category, edit.index, *visibility);
            }
            return tools->change_value(edit.target, edit.category, edit.index, std::get<std::string>(edit.change));
        })
        .has_value();
}

std::expected<tool::ProjectTools*, std::string> TargetSelectionLink::editing_tools() const {
    if (session() == nullptr || read_only_ || target_name_.empty()) {
        return std::unexpected{
            QCoreApplication::translate("TargetSelectionLink", "This target cannot be edited").toStdString()};
    }
    return tools_;
}

}  // namespace agentic_cmake::gui
