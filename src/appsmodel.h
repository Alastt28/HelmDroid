#pragma once

#include <QAbstractListModel>
#include <QList>
#include "appinfo.h"

class AppsModel : public QAbstractListModel {
    Q_OBJECT

signals:
    void checked_apps_filter_changed(bool checked_filter, bool checked_system, bool checked_disabled);

public:
    explicit AppsModel(QObject *parent = nullptr);

    void set_apps(const QList<AppInfo> &apps_data);
    void local_refresh_apps_list();
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    const AppInfo &get_app(int row) const;

private:
    QList<AppInfo> _apps;
    bool _checked_filter = false;
    bool _checked_system = false;
    bool _checked_disabled = false;
};