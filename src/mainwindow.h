#pragma once

#include <QMainWindow>
#include <QStringList>
#include <QList>
#include <QThread>
#include <QTimer>
#include <QWidget>
#include <QCloseEvent>
#include "appinfo.h"
#include "binaryworker.h"
#include "appsmodel.h"
#include "appsproxymodel.h"

namespace Ui {
    class MainWindow;
}

class MainWindow : public QMainWindow {
    Q_OBJECT

signals:
    void check_device();
    void ram_button_text();
    void check_bridge();
    void load_apps_list();
    void install_bridge();
    void absolute_solver();
    void apk_list(const QStringList &apk_list);

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    void timer_tick();
    void device_status_changed_gui(bool device_connect_status);
    void bridge_check_gui(bool installed);
    void bridge_install_gui(bool installed);
    void load_apps_list_gui(const QList<AppInfo> &apps_data);
    QStringList get_checked_packages();
    void update_apps_action_buttons_state(bool checked_filter, bool checked_system, bool checked_disabled);
    void ram_button_text_gui(const QString &button_text);
    void ram_window_gui();
    void delete_apps_gui();
    void off_apps_gui();
    void on_apps_gui();
    void start_install_apk_gui();
    void install_apk_page_gui(const QStringList &installed, const QStringList &install_failed);
    void end_install_apk_gui();
    void back_to_apps_page();
    void mirror_screen();

    Ui::MainWindow *ui = nullptr;
    QThread *worker_thread = nullptr;
    BinaryWorker *worker = nullptr;
    AppsModel *apps_model = nullptr;
    AppsProxyModel *proxy_model = nullptr;
    QTimer *timer = nullptr;
    bool worker_is_busy = false;
    QList<QWidget *> always_on_device_connected_buttons;
protected:
    void closeEvent(QCloseEvent *event) override;
};