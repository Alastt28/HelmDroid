#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include "appinfo.h"

class BinaryWorker : public QObject {
    Q_OBJECT

signals:
    void device_status_changed(bool device_connected_status);
    void bridge_check(bool installed);
    void bridge_install(bool installed);
    void apps_list_loaded(const QList<AppInfo> &apps);
    void ram_text_updated(const QString &button_text);
    void apk_install_lists(const QStringList &installed, const QStringList &install_failed);
    void end_apk_install();

public:
    explicit BinaryWorker(QObject *parent = nullptr);

    void check_device();
    void check_bridge();
    void install_bridge();
    void absolute_solver();
    void clear_cache();
    void load_apps_list();
    void ram_button_text();
    void install_apk(const QStringList &apk_list);

private:
    bool is_system_app(const QString &app_path) const;
    QStringList disabled_apps();
    QString bridge_logs(const QString &logs_std);
    bool device_connected_status = false;
};