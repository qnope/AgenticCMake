#include "gui/target_selection_link.h"

#include <utility>

#include <QCoreApplication>
#include <QItemSelectionModel>

#include "gui/project_tree_panel.h"
#include "model/pending_project.h"
#include "model/target_details_model.h"
#include "tool/project_edits.h"
#include "tool/target_structure_edits.h"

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
    session_ = nullptr;
    if (selection_) {
        selection_->clear();
    }
    show_node({});
}

// The listeners of a previous session do nothing once the link shows another one. A destroyed session is left
// while it still lives: the link never keeps it.
void TargetSelectionLink::set_session(tool::EditSession& session) {
    set_project({});
    session_ = &session;
    const auto showing = [alive = std::weak_ptr{alive_}, shown = &session] {
        const auto link = alive.lock();
        return link && (*link)->session_ == shown ? *link : nullptr;
    };
    session.add_listener([showing] {
        if (auto* link = showing()) {
            link->pending_changed();
        }
    });
    session.add_end_listener([showing] {
        if (auto* link = showing()) {
            link->set_project({});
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

const tool::EditSession* TargetSelectionLink::session() const { return session_; }

EditControls TargetSelectionLink::controls(bool removable_selection) const {
    return edit_controls(session_, target_name_, read_only_, removable_selection);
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
    auto done = push(QT_TRANSLATE_NOOP("TargetSelectionLink", "Rename target"), [&](const PendingProject& pending) {
        return tool::rename_target(pending, target_name_, name);
    });
    if (done) {
        show_target(name);
    }
    return done;
}

TargetSelectionLink::EditDone TargetSelectionLink::change_type(model::TargetType type) {
    return push(QT_TRANSLATE_NOOP("TargetSelectionLink", "Change target type"),
                [&](const PendingProject& pending) { return tool::change_type(pending, target_name_, type); });
}

std::expected<QModelIndex, std::string> TargetSelectionLink::add_empty_value(model::SettingCategory category) {
    const auto visibility = new_value_visibility();
    auto done = push(QT_TRANSLATE_NOOP("TargetSelectionLink", "Add value"), [&](const PendingProject& pending) {
        return tool::add_value(pending, target_name_, category, {}, visibility);
    });
    if (!done) {
        return std::unexpected{std::move(done.error())};
    }
    return details_->find([&](const model::DetailsNode& row) {
        return row.category == category && row.text.empty() && row.lock == model::CallLock::None;
    });
}

TargetSelectionLink::EditDone TargetSelectionLink::add_link(const std::string& name) {
    const auto visibility = new_value_visibility();
    return push(QT_TRANSLATE_NOOP("TargetSelectionLink", "Add link"), [&](const PendingProject& pending) {
        return tool::add_value(pending, target_name_, model::SettingCategory::Links, name, visibility);
    });
}

TargetSelectionLink::EditDone TargetSelectionLink::add_source(const std::string& path) {
    return push(QT_TRANSLATE_NOOP("TargetSelectionLink", "Add source"),
                [&](const PendingProject& pending) { return tool::add_source(pending, target_name_, path); });
}

TargetSelectionLink::EditDone TargetSelectionLink::link_package(const model::LinkedPackage& package) {
    const auto visibility = new_value_visibility();
    return push(QT_TRANSLATE_NOOP("TargetSelectionLink", "Link package"), [&](const PendingProject& pending) {
        return tool::link_package(pending, target_name_, package, visibility);
    });
}

TargetSelectionLink::EditDone TargetSelectionLink::remove(const QList<QModelIndex>& rows) {
    if (!details_) {
        return {};
    }
    const auto values = removable_values(*details_, rows);
    if (values.empty()) {
        return {};
    }
    return push(QT_TRANSLATE_NOOP("TargetSelectionLink", "Remove values"), [&](const PendingProject& pending) {
        return remove_values(pending, target_name_, values);
    });
}

void TargetSelectionLink::cancel() {
    if (session_ != nullptr && !read_only_) {
        session_->cancel();
    }
}

model::Visibility TargetSelectionLink::new_value_visibility() const {
    const auto current = target();
    return default_visibility(current ? current->type : model::TargetType::Executable);
}

const model::Project& TargetSelectionLink::project() const {
    return session_ != nullptr ? session_->pending().project : project_;
}

void TargetSelectionLink::show_node(const QModelIndex& current) { show_target(target_name(current)); }

// The previous details live until the panel shows the new ones.
void TargetSelectionLink::show_target(std::string_view name) {
    const auto previous = std::move(details_);
    const auto found = project().find_target(name);
    target_name_ = found ? found->name : std::string{};
    header_ = found ? std::optional{target_header(*found)} : std::nullopt;
    if (found && session_ != nullptr) {
        details_ = std::make_unique<TargetDetailsModel>(session_->pending(), session_->loaded(), found->name,
                                                        [this](const std::string& text, const model::ValueEdit& edit) {
                                                            return push_value_edit(text, edit);
                                                        });
        details_->set_read_only(read_only_);
    } else if (found) {
        details_ = std::make_unique<TargetDetailsModel>(project_, found->name, project_.aliases());
    }
    if (changed_) {
        changed_();
    }
}

// The details show the new pending project in place; a target that is gone shows no target.
void TargetSelectionLink::pending_changed() {
    const auto found = project().find_target(target_name_);
    if (!found) {
        show_target({});
        return;
    }
    if (details_) {
        details_->set_pending(session_->pending(), session_->loaded());
    }
    header_ = target_header(*found);
    if (changed_) {
        changed_();
    }
}

bool TargetSelectionLink::push_value_edit(const std::string& text, const model::ValueEdit& edit) {
    return session_ != nullptr && !read_only_ &&
           session_
               ->push_edit(text, [&](const PendingProject& pending) { return tool::apply_value_edit(pending, edit); })
               .has_value();
}

TargetSelectionLink::EditDone TargetSelectionLink::push(const char* text, const tool::EditSession::Edit& edit) {
    if (session_ == nullptr || read_only_ || target_name_.empty()) {
        return std::unexpected{
            QCoreApplication::translate("TargetSelectionLink", "This target cannot be edited").toStdString()};
    }
    return session_->push_edit(QCoreApplication::translate("TargetSelectionLink", text).toStdString(), edit);
}

}  // namespace agentic_cmake::gui
