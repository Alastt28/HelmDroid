#include "appsmodel.h"
#include <QIcon>

AppsModel::AppsModel(QObject *parent)
    : QAbstractListModel(parent) {
}

void AppsModel::set_apps(const QList<AppInfo> &apps_data) {
    beginResetModel();
    _apps = apps_data;
    _checked_filter = false;
    _checked_system = false;
    _checked_disabled = false;
    endResetModel();
    emit checked_apps_filter_changed(_checked_filter, _checked_system, _checked_disabled);
}

void AppsModel::local_refresh_apps_list() {
    if (_apps.isEmpty()) {
        return;
    }
    emit dataChanged(index(0, 0), index(_apps.size() - 1, 0));
}

int AppsModel::rowCount(const QModelIndex &parent) const {
    return _apps.size();
}

Qt::ItemFlags AppsModel::flags(const QModelIndex &index) const {
    if (!index.isValid()) {
        return Qt::NoItemFlags;
    }

    if (_checked_filter) {
        const AppInfo &app = _apps[index.row()];
        if (app.is_system != _checked_system || app.is_disabled != _checked_disabled) {
            return Qt::NoItemFlags;
        }
    }

    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable;
}

QVariant AppsModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid()) {
        return QVariant();
    }

    const AppInfo &app = _apps[index.row()];

    if (role == Qt::DisplayRole) {
        return app.name + "\n" + app.package;
    } 
    if (role == Qt::DecorationRole) {
        if (!app.icon_path.isEmpty()) {
            return QIcon(app.icon_path);
        }
        return QIcon::fromTheme("application-x-executable");
    }
    if (role == Qt::CheckStateRole) {
        if (app.is_checked) {
            return Qt::Checked;
        }
        return Qt::Unchecked;
    }

    return QVariant();
}

bool AppsModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || role != Qt::CheckStateRole) {
        return false;
    }

    AppInfo &app = _apps[index.row()];
    bool is_checked = (value.toInt() == Qt::Checked);
    app.is_checked = is_checked;

    if (is_checked) {
        if (!_checked_filter) {
            _checked_filter = true;
            _checked_system = app.is_system;
            _checked_disabled = app.is_disabled;
            emit checked_apps_filter_changed(_checked_filter, _checked_system, _checked_disabled);
            emit dataChanged(this->index(0, 0), this->index(_apps.size() - 1, 0));
        }
    }
    else {
        bool checked = false;
        for (const AppInfo &a : _apps) {
            if (a.is_checked) {
                checked = true;
                break;
            }
        }
        if (!checked) {
            _checked_filter = false;
            _checked_system = false;
            _checked_disabled = false;
            emit checked_apps_filter_changed(_checked_filter, _checked_system, _checked_disabled);
            emit dataChanged(this->index(0, 0), this->index(_apps.size() - 1, 0));
        }
    }

    emit dataChanged(index, index);
    return true;
}

const AppInfo &AppsModel::get_app(int row) const {
    return _apps[row];
}