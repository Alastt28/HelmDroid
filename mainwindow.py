import sys, subprocess
from PySide6 import QtCore
from PySide6.QtWidgets import QApplication, QMainWindow, QFileDialog
from PySide6.QtWidgets import QMessageBox
from ui_form import Ui_MainWindow
from binaryworker import BinaryWorker
from appsmodel import AppsModel
from appsproxymodel import AppsProxyModel

class MainWindow(QMainWindow):

    check_device = QtCore.Signal()
    ram_button_text = QtCore.Signal()
    check_bridge = QtCore.Signal()
    load_apps_list = QtCore.Signal()
    install_bridge = QtCore.Signal()
    absolute_solver = QtCore.Signal()
    apk_list = QtCore.Signal(list)

    def __init__(self, parent=None):
        super().__init__(parent)
        self.ui = Ui_MainWindow()
        self.ui.setupUi(self)
        self.ui.tabs.setCurrentIndex(0)

        self.worker_thread = QtCore.QThread()
        self.worker = BinaryWorker()
        self.worker.moveToThread(self.worker_thread)
        self.worker_thread.start()

        # Сигналы из воркера
        self.worker.device_status_changed.connect(self.device_status_changed_gui)
        self.worker.apps_list_loaded.connect(self.load_apps_list_gui)
        self.worker.ram_text_updated.connect(self.ram_button_text_gui)
        self.worker.bridge_check.connect(self.bridge_check_gui)
        self.worker.bridge_install.connect(self.bridge_install_gui)
        self.worker.apk_install_lists.connect(self.install_apk_page_gui)
        self.worker.end_apk_install.connect(self.end_install_apk_gui)

        # Сигналы в воркер
        self.check_device.connect(self.worker.check_device)
        self.ram_button_text.connect(self.worker.ram_button_text)
        self.check_bridge.connect(self.worker.check_bridge)
        self.load_apps_list.connect(self.worker.load_apps_list)
        self.install_bridge.connect(self.worker.install_bridge)
        self.absolute_solver.connect(self.worker.absolute_solver)
        self.apk_list.connect(self.worker.install_apk)

        self.apps_model = AppsModel()
        self.proxy_model = AppsProxyModel(self)
        self.proxy_model.setSourceModel(self.apps_model)
        self.proxy_model.setFilterCaseSensitivity(QtCore.Qt.CaseInsensitive)
        self.ui.apps_list.setModel(self.proxy_model)

        self.apps_model.checked_apps_filter_changed.connect(self.update_apps_action_buttons_state)

        self.ui.search_line.textChanged.connect(self.proxy_model.setFilterFixedString)
        self.ui.all_apps.clicked.connect(lambda: self.proxy_model.set_filter_mode("all"))
        self.ui.system_apps.clicked.connect(lambda: self.proxy_model.set_filter_mode("system"))
        self.ui.user_apps.clicked.connect(lambda: self.proxy_model.set_filter_mode("user"))
        self.ui.off_apps.clicked.connect(lambda: self.proxy_model.set_filter_mode("disabled"))
        self.ui.all_apps.setChecked(True)
        self.ui.apps_list.setIconSize(QtCore.QSize(48, 48)) # 48 - размер иконок из моста

        self.worker_is_busy = False
        self.timer = QtCore.QTimer(self)
        self.timer.timeout.connect(self.timer_tick)
        self.timer.start(500)

        # Кнопки страницы приложений
        self.ui.ram_button.clicked.connect(self.ram_window_gui)
        self.ui.install_apk_button.clicked.connect(self.start_install_apk_gui)
        self.ui.delete_apps_button.clicked.connect(self.delete_apps_gui)
        self.ui.off_apps_button.clicked.connect(self.off_apps_gui)
        self.ui.on_apps_button.clicked.connect(self.on_apps_gui)
        self.ui.mirror_screen_button.clicked.connect(self.mirror_screen)

        # Кнопки страницы прогресса
        self.ui.back_to_apps_page_button.clicked.connect(self.back_to_apps_page)

        # Объединение кнопок в один список для удобства
        self.always_on_device_connected_buttons = [
            self.ui.ram_button,
            self.ui.install_apk_button,
            self.ui.mirror_screen_button,
            self.ui.all_apps,
            self.ui.system_apps,
            self.ui.user_apps,
            self.ui.off_apps,
            self.ui.search_line
        ]

        # Кнопки изначально выключены
        for button in self.always_on_device_connected_buttons: 
            button.setEnabled(False)
        self.update_apps_action_buttons_state(None)

    def timer_tick(self):
        if self.worker_is_busy:
            return
        self.check_device.emit()
        self.ram_button_text.emit()

    def device_status_changed_gui(self, device_connect_status: bool):
        if device_connect_status:
            self.check_bridge.emit()
        else:
            self.apps_model.set_apps([])
            self.ui.ram_button.setText("")
        for button in self.always_on_device_connected_buttons:
            button.setEnabled(device_connect_status)

    def bridge_check_gui(self, installed: bool):
        if installed:
            self.apps_model.set_apps([])
            self.worker_is_busy = True
            self.load_apps_list.emit()
        else:
            reply = QMessageBox.question(
                self,
                "Установка HelmBridge",
                "Для отображения иконок и названий приложений рекомендуется установить HelmBridge.\nУстановить сейчас?",
                QMessageBox.Yes | QMessageBox.No
            )

            if reply == QMessageBox.Yes:
                self.install_bridge.emit()
            else:
                self.apps_model.set_apps([])
                self.worker_is_busy = True
                self.absolute_solver.emit()

    def bridge_install_gui(self, installed: bool):
        if installed:
            self.worker_is_busy = True
            self.load_apps_list.emit()
        else:
            QMessageBox.critical(
                self,
                "Ошибка установки",
                "Не удалось установить HelmBridge на устройство.\nСписок будет загружен без иконок и названий."
            )
            self.worker_is_busy = True
            self.absolute_solver.emit()       


    def load_apps_list_gui(self, apps_data: list):
        self.worker_is_busy = False
        self.apps_model.set_apps(apps_data)

    def get_checked_packages(self):
        checked_packages = []
        for app in self.apps_model._apps:
            if app["is_checked"] == True:
                checked_packages.append(app["package"])
        return checked_packages

    def update_apps_action_buttons_state(self, checked_filter):
        if checked_filter == None:
            self.ui.delete_apps_button.setEnabled(False)
            self.ui.off_apps_button.setEnabled(False)
            self.ui.on_apps_button.setEnabled(False)
            return

        is_system, is_disabled = checked_filter

        if is_system == True and is_disabled == False:
            self.ui.delete_apps_button.setEnabled(False)
            self.ui.off_apps_button.setEnabled(True)
            self.ui.on_apps_button.setEnabled(False)

        if is_system == True and is_disabled == True:
            self.ui.delete_apps_button.setEnabled(False)
            self.ui.off_apps_button.setEnabled(False)
            self.ui.on_apps_button.setEnabled(True)

        if is_system == False:
            self.ui.delete_apps_button.setEnabled(True)
            self.ui.off_apps_button.setEnabled(False)
            self.ui.on_apps_button.setEnabled(False)

    def ram_button_text_gui(self, button_text: str):
        self.ui.ram_button.setText(button_text)

    def ram_window_gui(self):
        pass

    def delete_apps_gui(self):
        pass

    def off_apps_gui(self):
        pass

    def on_apps_gui(self):
        pass

    def start_install_apk_gui(self):
        apk_list = QFileDialog.getOpenFileNames(self,
        "Выбор приложений", "", ".apk (*.apk)"
        )[0]
        if apk_list:
            self.worker_is_busy = True
            self.apps_model.set_apps([])
            self.ui.installed_apk.clear()
            self.ui.install_failed_apk.clear()
            self.ui.stackedWidget.setCurrentWidget(self.ui.progress_page)
            self.ui.back_to_apps_page_button.setVisible(False)
            self.ui.install_apk_progressbar.setVisible(True)
            self.ui.install_apk_progressbar.setMaximum(len(apk_list))
            self.apk_list.emit(apk_list)

    def install_apk_page_gui(self, installed: list, install_failed: list):
        self.ui.installed_apk.setPlainText("\n".join(installed))
        self.ui.install_failed_apk.setPlainText("\n".join(install_failed))
        self.ui.install_apk_progressbar.setValue(len(installed) + len(install_failed))

    def end_install_apk_gui(self):
        self.worker_is_busy = False
        self.ui.back_to_apps_page_button.setVisible(True)
        self.ui.install_apk_progressbar.setVisible(False)

    def back_to_apps_page(self):
        self.worker_is_busy = True
        self.load_apps_list.emit()
        self.ui.stackedWidget.setCurrentWidget(self.ui.apps_page)
        
    def mirror_screen(self):
        try:
            subprocess.Popen(["scrcpy"])
        except FileNotFoundError:
            QMessageBox.warning(
                self, 
                "Ошибка", 
                "Утилита scrcpy не найдена в системе. Убедитесь, что она установлена."
            )

    def closeEvent(self, event):
        self.timer.stop()
        self.worker_thread.terminate()
        self.worker_thread.wait()
        self.worker.clear_cache()
        self.apps_model.set_apps([])
        super().closeEvent(event)

if __name__ == "__main__":
    app = QApplication(sys.argv)
    widget = MainWindow()
    widget.show()
    sys.exit(app.exec())
