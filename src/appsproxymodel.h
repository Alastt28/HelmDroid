#pragma once

#include <QSortFilterProxyModel>
#include <QString>

class AppsProxyModel : public QSortFilterProxyModel {
    Q_OBJECT

public:
    explicit AppsProxyModel(QObject *parent = nullptr);

    void set_filter_mode(const QString &mode);

protected:
    bool filterAcceptsRow(int source_row, const QModelIndex &source_parent) const override;

private:
    QString filter_mode = "all";
};