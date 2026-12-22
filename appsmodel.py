from PySide6 import QtCore, QtGui

class AppsModel(QtCore.QAbstractListModel):

    checked_apps_filter_changed = QtCore.Signal(object)

    def __init__(self, parent=None):
        super().__init__(parent)
        self._apps = []
        self._checked_apps_filter = None

    def set_apps(self, apps_data):
        self.beginResetModel()
        self._apps = apps_data
        self._checked_apps_filter = None
        self.endResetModel()
        self.checked_apps_filter_changed.emit(self._checked_apps_filter)

    def local_refresh_apps_list(self):
        if not self._apps:
            return
        self.dataChanged.emit(self.index(0, 0), self.index(len(self._apps) - 1, 0))

    def rowCount(self, parent=QtCore.QModelIndex()):
        return len(self._apps)

    def flags(self, index):
        if not index.isValid():
            return QtCore.Qt.NoItemFlags

        if self._checked_apps_filter != None:
            app = self._apps[index.row()]
            app_state = (app["is_system"], app["is_disabled"])
            if app_state != self._checked_apps_filter:
                return QtCore.Qt.NoItemFlags

        return (
            QtCore.Qt.ItemIsEnabled
            | QtCore.Qt.ItemIsSelectable
            | QtCore.Qt.ItemIsUserCheckable
        )

    def data(self, index, role=QtCore.Qt.DisplayRole):
        if not index.isValid() or not (0 <= index.row() < len(self._apps)):
            return None

        app = self._apps[index.row()]

        if role == QtCore.Qt.DisplayRole:
            name = app.get("name", "")
            pkg = app.get("package", "")
            return f"{name}\n{pkg}"

        elif role == QtCore.Qt.DecorationRole:
            icon_path = app.get("icon_path", "")
            if icon_path:
                return QtGui.QIcon(icon_path)
            return QtGui.QIcon.fromTheme("application-x-executable")

        elif role == QtCore.Qt.CheckStateRole:
            return (
                QtCore.Qt.Checked
                if app.get("is_checked", False)
                else QtCore.Qt.Unchecked
            )

        return None

    def setData(self, index, value, role=QtCore.Qt.EditRole):
        if not index.isValid() or not (0 <= index.row() < len(self._apps)):
            return False

        if role == QtCore.Qt.CheckStateRole:
            is_checked = (value == QtCore.Qt.CheckState.Checked.value)
            app = self._apps[index.row()]
            app["is_checked"] = is_checked

            if is_checked == True:
                if self._checked_apps_filter is None:
                    self._checked_apps_filter = (app["is_system"], app["is_disabled"])
                    self.checked_apps_filter_changed.emit(self._checked_apps_filter)

            else:
                checked = False
                for a in self._apps:
                    if a["is_checked"]:
                        checked = True
                        break

                if checked == False:
                    self._checked_apps_filter = None
                    self.checked_apps_filter_changed.emit(self._checked_apps_filter)

            self.local_refresh_apps_list()
            return True

        return False