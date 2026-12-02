module;

#include <QItemSelectionModel>
#include <QWidget>

#include "ui_project_tree_panel.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>

export module agentic_cmake.gui.project_tree_panel;

import agentic_cmake.model.project;
import agentic_cmake.gui.project_tree_model;

export namespace agentic_cmake::gui {

// The panel of the project tree; it reports the directory or target the user selects.
class ProjectTreePanel : public QWidget {
public:
    using Listener = std::function<void(const std::string&)>;

    explicit ProjectTreePanel(QWidget* parent = nullptr) : QWidget(parent) { ui_.setupUi(this); }

    void show_project(const model::Project& project, const std::filesystem::path& source_folder) {
        auto model = std::make_unique<ProjectTreeModel>(project, source_folder);
        ui_.tree->setModel(model.get());
        model_ = std::move(model);
        ui_.tree->expandAll();
        connect(ui_.tree->selectionModel(), &QItemSelectionModel::currentChanged, this,
                [this](const QModelIndex& current) { notify(current); });
    }

    void on_target_selected(Listener listener) { target_listener_ = std::move(listener); }
    void on_directory_selected(Listener listener) { directory_listener_ = std::move(listener); }

    // Selects the target's node without notifying the listeners.
    void select_target(const std::string& name) {
        if (!model_) {
            return;
        }
        const auto index = model_->find_target(name);
        silent_ = true;
        ui_.tree->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
        ui_.tree->scrollTo(index);
        silent_ = false;
    }

private:
    void notify(const QModelIndex& current) const {
        if (silent_ || !current.isValid()) {
            return;
        }
        const auto& listener =
            model_->kind(current) == NodeKind::Target ? target_listener_ : directory_listener_;
        if (listener) {
            listener(model_->value(current));
        }
    }

    Ui::ProjectTreePanel ui_;
    std::unique_ptr<ProjectTreeModel> model_;
    Listener target_listener_;
    Listener directory_listener_;
    bool silent_ = false;
};

}  // namespace agentic_cmake::gui
