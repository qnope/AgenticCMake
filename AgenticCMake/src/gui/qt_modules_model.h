#pragma once

#include <string>
#include <vector>

#include <QAbstractListModel>

#include "gui/fwd_decls.h"

namespace agentic_cmake::gui {

// The Qt modules a target can link, one checkable row each, in the order of vcpkg::qt_modules(),
// all unchecked at first.
class QtModulesModel : public QAbstractListModel {
public:
    explicit QtModulesModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;

    // The names of the checked modules, in the order of the list.
    std::vector<std::string> checked() const;

private:
    struct Row {
        std::string module;
        bool checked = false;
    };

    std::vector<Row> rows_;
};

}  // namespace agentic_cmake::gui
