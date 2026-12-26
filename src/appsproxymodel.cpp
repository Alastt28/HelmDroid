#include "appsproxymodel.h"
#include "appsmodel.h"
#include "appinfo.h"

AppsProxyModel::AppsProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent) {
}

void AppsProxyModel::set_filter_mode(const QString &mode) {
    beginFilterChange();
    filter_mode = mode;
    endFilterChange();
}

bool AppsProxyModel::filterAcceptsRow(int source_row, const QModelIndex &source_parent) const {
    if (!QSortFilterProxyModel::filterAcceptsRow(source_row, source_parent)) {
        return false;
    }
    
    if (filter_mode == "all") {
        return true;
    }

    AppsModel *model = qobject_cast<AppsModel *>(sourceModel());
    if (!model) {
        return true;
    }

    QModelIndex index = model->index(source_row, 0, source_parent);
    if (!index.isValid()) {
        return false;
    }

    const AppInfo &app = model->get_app(source_row);

    if (filter_mode == "system") {
        return app.is_system;
    }
    if (filter_mode == "user") {
        return !app.is_system;
    }
    if (filter_mode == "disabled") {
        return app.is_disabled;
    }

    return true;
}