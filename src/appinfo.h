#pragma once

#include <QString>

struct AppInfo {
    QString name;
    QString package;
    QString icon_path;
    QString app_path;
    bool is_checked = false;
    bool is_system = false;
    bool is_disabled = false;
};