#include "mainwindow.h"
#include "ui_form.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QProcess>
#include <QCloseEvent>
#include <QSize>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow) {
    ui->setupUi(this);
    ui->tabs->setCurrentIndex(0);

    worker_thread = new QThread(this);
    worker = new BinaryWorker();
    worker->moveToThread(worker_thread);
    worker_thread->start();

    // Сигналы из воркера
    connect(worker, &BinaryWorker::device_status_changed, this, &MainWindow::device_status_changed_gui);
    connect(worker, &BinaryWorker::apps_list_loaded, this, &MainWindow::load_apps_list_gui);
    connect(worker, &BinaryWorker::ram_text_updated, this, &MainWindow::ram_button_text_gui);
    connect(worker, &BinaryWorker::bridge_check, this, &MainWindow::bridge_check_gui);
    connect(worker, &BinaryWorker::bridge_install, this, &MainWindow::bridge_install_gui);
    connect(worker, &BinaryWorker::apk_install_lists, this, &MainWindow::install_apk_page_gui);
    connect(worker, &BinaryWorker::end_apk_install, this, &MainWindow::end_install_apk_gui);

    // Сигналы в воркер
    connect(this, &MainWindow::check_device, worker, &BinaryWorker::check_device);
    connect(this, &MainWindow::ram_button_text, worker, &BinaryWorker::ram_button_text);
    connect(this, &MainWindow::check_bridge, worker, &BinaryWorker::check_bridge);
    connect(this, &MainWindow::load_apps_list, worker, &BinaryWorker::load_apps_list);
    connect(this, &MainWindow::install_bridge, worker, &BinaryWorker::install_bridge);
    connect(this, &MainWindow::absolute_solver, worker, &BinaryWorker::absolute_solver);
    connect(this, &MainWindow::apk_list, worker, &BinaryWorker::install_apk);

    apps_model = new AppsModel(this);
    proxy_model = new AppsProxyModel(this);
    proxy_model->setSourceModel(apps_model);
    proxy_model->setFilterCaseSensitivity(Qt::CaseInsensitive);
    ui->apps_list->setModel(proxy_model);

    connect(apps_model, &AppsModel::checked_apps_filter_changed, this, &MainWindow::update_apps_action_buttons_state);

    connect(ui->search_line, &QLineEdit::textChanged, proxy_model, &AppsProxyModel::setFilterFixedString);
    connect(ui->all_apps, &QPushButton::clicked, this, [this]() { proxy_model->set_filter_mode("all"); });
    connect(ui->system_apps, &QPushButton::clicked, this, [this]() { proxy_model->set_filter_mode("system"); });
    connect(ui->user_apps, &QPushButton::clicked, this, [this]() { proxy_model->set_filter_mode("user"); });
    connect(ui->off_apps, &QPushButton::clicked, this, [this]() { proxy_model->set_filter_mode("disabled"); });
    ui->all_apps->setChecked(true);
    ui->apps_list->setIconSize(QSize(48, 48)); // 48 - размер иконок из моста

    worker_is_busy = false;
    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::timer_tick);
    timer->start(500);

    // Кнопки страницы приложений
    connect(ui->ram_button, &QPushButton::clicked, this, &MainWindow::ram_window_gui);
    connect(ui->install_apk_button, &QPushButton::clicked, this, &MainWindow::start_install_apk_gui);
    connect(ui->delete_apps_button, &QPushButton::clicked, this, &MainWindow::delete_apps_gui);
    connect(ui->off_apps_button, &QPushButton::clicked, this, &MainWindow::off_apps_gui);
    connect(ui->on_apps_button, &QPushButton::clicked, this, &MainWindow::on_apps_gui);
    connect(ui->mirror_screen_button, &QPushButton::clicked, this, &MainWindow::mirror_screen);

    // Кнопки страницы прогресса
    connect(ui->back_to_apps_page_button, &QPushButton::clicked, this, &MainWindow::back_to_apps_page);

    // Объединение кнопок в один список для удобства
    always_on_device_connected_buttons = {
        ui->ram_button,
        ui->install_apk_button,
        ui->mirror_screen_button,
        ui->all_apps,
        ui->system_apps,
        ui->user_apps,
        ui->off_apps,
        ui->search_line
    };

    // Кнопки изначально выключены
    for (QWidget *button : always_on_device_connected_buttons) {
        button->setEnabled(false);
    }
    update_apps_action_buttons_state(false, false, false);
}

MainWindow::~MainWindow() {
    delete ui;
}

void MainWindow::timer_tick() {
    if (worker_is_busy) {
        return;
    }
    emit check_device();
    emit ram_button_text();
}

void MainWindow::device_status_changed_gui(bool device_connect_status) {
    if (device_connect_status) {
        emit check_bridge();
    }
    else {
        apps_model->set_apps({});
        ui->ram_button->setText("");
    }
    for (QWidget *button : always_on_device_connected_buttons) {
        button->setEnabled(device_connect_status);
    }
}

void MainWindow::bridge_check_gui(bool installed) {
    if (installed) {
        apps_model->set_apps({});
        worker_is_busy = true;
        emit load_apps_list();
    }
    else {
        QMessageBox::StandardButton reply = QMessageBox::question(
            this,
            "Установка HelmBridge",
            "Для отображения иконок и названий приложений рекомендуется установить HelmBridge.\nУстановить сейчас?",
            QMessageBox::Yes | QMessageBox::No
        );

        if (reply == QMessageBox::Yes) {
            emit install_bridge();
        }
        else {
            apps_model->set_apps({});
            worker_is_busy = true;
            emit absolute_solver();
        }
    }
}

void MainWindow::bridge_install_gui(bool installed) {
    if (installed) {
        worker_is_busy = true;
        emit load_apps_list();
    }
    else {
        QMessageBox::critical(
            this,
            "Ошибка установки",
            "Не удалось установить HelmBridge на устройство.\nСписок будет загружен без иконок и названий."
        );
        worker_is_busy = true;
        emit absolute_solver();
    }
}

void MainWindow::load_apps_list_gui(const QList<AppInfo> &apps_data) {
    worker_is_busy = false;
    apps_model->set_apps(apps_data);
}

QStringList MainWindow::get_checked_packages() {
    QStringList checked_packages;
    for (int i = 0; i < apps_model->rowCount(); ++i) {
        const AppInfo &app = apps_model->get_app(i);
        if (app.is_checked) {
            checked_packages.append(app.package);
        }
    }
    return checked_packages;
}

void MainWindow::update_apps_action_buttons_state(bool checked_filter, bool checked_system, bool checked_disabled) {
    if (!checked_filter) {
        ui->delete_apps_button->setEnabled(false);
        ui->off_apps_button->setEnabled(false);
        ui->on_apps_button->setEnabled(false);
        return;
    }

    bool is_system = checked_system;
    bool is_disabled = checked_disabled;

    if (is_system && !is_disabled) {
        ui->delete_apps_button->setEnabled(false);
        ui->off_apps_button->setEnabled(true);
        ui->on_apps_button->setEnabled(false);
    }

    if (is_system && is_disabled) {
        ui->delete_apps_button->setEnabled(false);
        ui->off_apps_button->setEnabled(false);
        ui->on_apps_button->setEnabled(true);
    }

    if (!is_system) {
        ui->delete_apps_button->setEnabled(true);
        ui->off_apps_button->setEnabled(false);
        ui->on_apps_button->setEnabled(false);
    }
}

void MainWindow::ram_button_text_gui(const QString &button_text) {
    ui->ram_button->setText(button_text);
}

void MainWindow::ram_window_gui() {
}

void MainWindow::delete_apps_gui() {
}

void MainWindow::off_apps_gui() {
}

void MainWindow::on_apps_gui() {
}

void MainWindow::start_install_apk_gui() {
    QStringList apk_list = QFileDialog::getOpenFileNames(
        this,
        "Выбор приложений", "", ".apk (*.apk)"
    );
    if (!apk_list.isEmpty()) {
        worker_is_busy = true;
        apps_model->set_apps({});
        ui->installed_apk->clear();
        ui->install_failed_apk->clear();
        ui->stackedWidget->setCurrentWidget(ui->progress_page);
        ui->back_to_apps_page_button->setVisible(false);
        ui->install_apk_progressbar->setVisible(true);
        ui->install_apk_progressbar->setMaximum(apk_list.size());
        emit this->apk_list(apk_list);
    }
}

void MainWindow::install_apk_page_gui(const QStringList &installed, const QStringList &install_failed) {
    ui->installed_apk->setPlainText(installed.join("\n"));
    ui->install_failed_apk->setPlainText(install_failed.join("\n"));
    ui->install_apk_progressbar->setValue(installed.size() + install_failed.size());
}

void MainWindow::end_install_apk_gui() {
    worker_is_busy = false;
    ui->back_to_apps_page_button->setVisible(true);
    ui->install_apk_progressbar->setVisible(false);
}

void MainWindow::back_to_apps_page() {
    worker_is_busy = true;
    emit load_apps_list();
    ui->stackedWidget->setCurrentWidget(ui->apps_page);
}

void MainWindow::mirror_screen() {
    if (!QProcess::startDetached("scrcpy", {})) {
        QMessageBox::warning(
            this,
            "Ошибка",
            "Утилита scrcpy не найдена в системе. Убедитесь, что она установлена."
        );
    }
}

void MainWindow::closeEvent(QCloseEvent *event) {
    timer->stop();
    worker_thread->terminate();
    worker_thread->wait();
    worker->clear_cache();
    apps_model->set_apps({});
    QMainWindow::closeEvent(event);
}