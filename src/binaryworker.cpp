#include "binaryworker.h"
#include <QProcess>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QThread>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDebug>
#include "miniz.h"

struct AdbResult {
    int returncode = -1;
    QString stdout_text;
    QString stderr_text;
};

static AdbResult adb(const QStringList &args) {
    QProcess process;
    process.start("adb", args);
    process.waitForFinished();
    AdbResult result;
    result.returncode = process.exitCode();
    result.stdout_text = QString::fromUtf8(process.readAllStandardOutput());
    result.stderr_text = QString::fromUtf8(process.readAllStandardError());
    return result;
}

BinaryWorker::BinaryWorker(QObject *parent)
    : QObject(parent) {
}

void BinaryWorker::check_device() {
    AdbResult check_device_text = adb({"get-state"});
    bool raw_device_connected_status = check_device_text.stdout_text.contains("device");
    if (device_connected_status != raw_device_connected_status) {
        device_connected_status = raw_device_connected_status;
        emit device_status_changed(device_connected_status);
    }
}

void BinaryWorker::check_bridge() {
    AdbResult check_installed_bridge = adb({"shell", "pm", "list", "packages", "com.helmdroid.helmbridge"});
    bool installed = check_installed_bridge.stdout_text.contains("com.helmdroid.helmbridge");
    emit bridge_check(installed);
}

void BinaryWorker::install_bridge() {
    QString apk_path = QFileInfo("bin/HelmBridge.apk").absoluteFilePath();
    AdbResult install_apk = adb({"install", "-r", apk_path});
    bool installed = (install_apk.returncode == 0);
    emit bridge_install(installed);
}

void BinaryWorker::clear_cache() {
    QDir local_dir("./cache");
    if (local_dir.exists()) {
        local_dir.removeRecursively();
    }
    local_dir.mkpath(".");
}

bool BinaryWorker::is_system_app(const QString &app_path) const {
    const QStringList system_app_path = {
        "/system",
        "/system_ext",
        "/product",
        "/vendor",
        "/odm",
        "/oem"
    };
    bool result = false;

    for (const QString &system_app : system_app_path) {
        if (app_path.contains(system_app)) {
            result = true;
            break;
        }
    }

    return result;
}

QStringList BinaryWorker::disabled_apps() {
    AdbResult raw_disabled_apps = adb({"shell", "pm", "list", "packages", "-d"});
    QStringList disabled_apps_list;
    QStringList lines = raw_disabled_apps.stdout_text.split('\n', Qt::SkipEmptyParts);
    for (const QString &x : lines) {
        QString disabled_app = x;
        disabled_app.replace("package:", "");
        disabled_app = disabled_app.trimmed();
        if (!disabled_app.isEmpty()) {
            disabled_apps_list.append(disabled_app);
        }
    }
    return disabled_apps_list;
}

void BinaryWorker::absolute_solver() {
    qDebug() << "[BinaryWorker] HelmBridge is not working. Starting fallback";
    AdbResult raw_apps_list = adb({"shell", "pm", "list", "packages", "-f"});

    QStringList apps_list = raw_apps_list.stdout_text.split('\n', Qt::SkipEmptyParts);
    QList<AppInfo> apps_data_fallback;
    QStringList disabled_list = disabled_apps();

    for (const QString &x : apps_list) {
        QString clean_line = x;
        clean_line.replace("package:", "");
        clean_line = clean_line.trimmed();
        if (clean_line.isEmpty()) {
            continue;
        }

        int line_parts = clean_line.lastIndexOf('=');
        if (line_parts != -1) {
            QString app_path = clean_line.left(line_parts);
            QString pkg_name = clean_line.mid(line_parts + 1);
            AppInfo info;
            info.name = pkg_name;
            info.package = pkg_name;
            info.icon_path = "";
            info.app_path = app_path;
            info.is_checked = false;
            info.is_system = is_system_app(app_path);
            info.is_disabled = disabled_list.contains(pkg_name);
            apps_data_fallback.append(info);
        }
    }

    emit apps_list_loaded(apps_data_fallback);
}

QString BinaryWorker::bridge_logs(const QString &logs_std) {
    AdbResult logs = adb({"logcat", "-d", "-t", "15000", "HelmBridge:D", "*:S"});
    for (const QString &line : logs.stdout_text.split('\n', Qt::SkipEmptyParts)) {
        if (line.contains(logs_std)) {
            return line;
        }
    }
    return "";
}

void BinaryWorker::load_apps_list() {
    clear_cache();

    QString remote_zip = "";
    QDir local_dir("./cache");
    local_dir.mkpath(".");
    QString local_zip = local_dir.filePath("data.zip");
    QString json_file = local_dir.filePath("apps.json");
    QString session_id = QString::number(QDateTime::currentSecsSinceEpoch());

    try {
        adb({"shell", "am", "start", "-n", "com.helmdroid.helmbridge/.MainActivity", "-e", "session_id", session_id});

        qDebug() << "[BinaryWorker] Starting HelmBridge";
        bool bridge_start = false;
        for (int log = 0; log < 100; ++log) {
            QString start_line = bridge_logs("Session:" + session_id + ". Start working");
            if (!start_line.isEmpty()) {
                bridge_start = true;
                break;
            }
            QThread::msleep(100);
        }

        if (!bridge_start) {
            qDebug() << "[BinaryWorker] HelmBridge is not responding";
            throw std::runtime_error("HelmBridge start timeout");
        }

        qDebug() << "[BinaryWorker] Waiting HelmBridge";
        bool bridge_stop = false;
        for (int log = 0; log < 600; ++log) {
            QString stop_line = bridge_logs("Session:" + session_id + ". Stop working");
            if (!stop_line.isEmpty()) {
                remote_zip = stop_line.split("Path:")[1].trimmed();
                bridge_stop = true;
                break;
            }
            QThread::msleep(100);
        }

        if (!bridge_stop) {
            qDebug() << "[BinaryWorker] HelmBridge is not responding";
            throw std::runtime_error("HelmBridge stop timeout");
        }

        AdbResult data_pull = adb({"pull", remote_zip, local_zip});
        qDebug() << "[BinaryWorker] Downloading data.zip";
        if (data_pull.returncode != 0) {
            QString error = data_pull.stderr_text.trimmed();
            if (error.isEmpty()) {
                error = data_pull.stdout_text.trimmed();
            }
            qDebug() << "[BinaryWorker] Failed to load data.zip:" << error;
            throw std::runtime_error("adb pull failed");
        }

        mz_zip_archive zip_archive;
        memset(&zip_archive, 0, sizeof(zip_archive));

        if (!mz_zip_reader_init_file(&zip_archive, local_zip.toUtf8().constData(), 0)) {
            qDebug() << "[BinaryWorker] Failed to open zip:" << local_zip
                     << "error:" << mz_zip_get_error_string(mz_zip_get_last_error(&zip_archive));
            throw std::runtime_error("miniz init failed");
        }

        int file_count = static_cast<int>(mz_zip_reader_get_num_files(&zip_archive));
        for (int i = 0; i < file_count; ++i) {
            mz_zip_archive_file_stat file_stat;
            if (!mz_zip_reader_file_stat(&zip_archive, i, &file_stat)) {
                qDebug() << "[BinaryWorker] Failed to read zip entry" << i;
                continue;
            }

            QString entry_name = QString::fromUtf8(file_stat.m_filename);
            QString out_path = local_dir.filePath(entry_name);

            if (mz_zip_reader_is_file_a_directory(&zip_archive, i)) {
                QDir().mkpath(out_path);
                continue;
            }

            QDir().mkpath(QFileInfo(out_path).path());

            if (!mz_zip_reader_extract_to_file(&zip_archive, i, out_path.toUtf8().constData(), 0)) {
                qDebug() << "[BinaryWorker] Failed to extract:" << entry_name
                         << "error:" << mz_zip_get_error_string(mz_zip_get_last_error(&zip_archive));
                mz_zip_reader_end(&zip_archive);
                throw std::runtime_error("miniz extract failed");
            }
        }

        mz_zip_reader_end(&zip_archive);

        if (QFile::exists(local_zip)) {
            QFile::remove(local_zip);
        }

        if (QFile::exists(json_file)) {
            QFile f(json_file);
            if (!f.open(QIODevice::ReadOnly)) {
                qDebug() << "[BinaryWorker] Failed to open json";
                throw std::runtime_error("json open failed");
            }
            QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
            f.close();

            QJsonArray raw_json_data = doc.array();
            QList<AppInfo> apps_data_bridge;

            for (const QJsonValue &val : raw_json_data) {
                QJsonObject item = val.toObject();
                QString icon_filename = item["icon"].toString();
                QString icon_path = "";
                if (!icon_filename.isEmpty()) {
                    icon_path = local_dir.filePath("icons/" + icon_filename);
                }

                AppInfo info;
                info.name = item["name"].toString();
                info.package = item["package"].toString();
                info.icon_path = icon_path;
                info.app_path = "";
                info.is_checked = false;
                info.is_system = item["system"].toBool();
                info.is_disabled = item["disabled"].toBool();
                apps_data_bridge.append(info);
            }

            emit apps_list_loaded(apps_data_bridge);
            qDebug() << "[BinaryWorker] No errors, loading apps list";
        }
        else {
            qDebug() << "[BinaryWorker] Failed to load json";
            throw std::runtime_error("json missing");
        }

    } catch (const std::exception &e) {
        if (QFile::exists(local_zip)) {
            QFile::remove(local_zip);
        }
        qDebug() << "[BinaryWorker] Load apps list error:" << e.what();
        absolute_solver();
    }
}

void BinaryWorker::ram_button_text() {
    if (!device_connected_status) {
        return;
    }

    AdbResult raw_ram_text = adb({"shell", "cat", "/proc/meminfo"});

    if (raw_ram_text.returncode != 0) {
        return;
    }

    QStringList list_ram_text = raw_ram_text.stdout_text.split('\n', Qt::SkipEmptyParts);
    QString raw_mem_total_line = "";
    QString raw_mem_available_line = "";
    QString raw_mem_free_line = "";
    QString raw_cached_line = "";

    for (const QString &mem_line : list_ram_text) {
        if (mem_line.contains("MemTotal:")) {
            raw_mem_total_line = mem_line;
        }
        if (mem_line.contains("MemAvailable:")) {
            raw_mem_available_line = mem_line;
        }
        if (mem_line.contains("MemFree:")) {
            raw_mem_free_line = mem_line;
        }
        if (mem_line.startsWith("Cached:")) {
            raw_cached_line = mem_line;
        }
    }

    QStringList mem_total_line_parts = raw_mem_total_line.split(' ', Qt::SkipEmptyParts);
    int mem_total = mem_total_line_parts[1].toInt();
    int mem_available = 0;

    if (!raw_mem_available_line.isEmpty()) {
        QStringList mem_available_line_parts = raw_mem_available_line.split(' ', Qt::SkipEmptyParts);
        mem_available = mem_available_line_parts[1].toInt();
    }
    else {
        QStringList mem_free_line_parts = raw_mem_free_line.split(' ', Qt::SkipEmptyParts);
        int mem_free = mem_free_line_parts[1].toInt();
        QStringList cached_line_parts = raw_cached_line.split(' ', Qt::SkipEmptyParts);
        int mem_cached = cached_line_parts[1].toInt();
        mem_available = mem_free + mem_cached;
    }

    int mem_used = mem_total - mem_available;

    double mem_total_gb = mem_total / (1024.0 * 1024.0);
    double mem_used_gb = mem_used / (1024.0 * 1024.0);

    QString button_text = QString("ОЗУ: %1 / %2 ГБ")
        .arg(mem_used_gb, 0, 'f', 2)
        .arg(mem_total_gb, 0, 'f', 2);

    emit ram_text_updated(button_text);
}

void BinaryWorker::install_apk(const QStringList &apk_list) {
    QStringList installed;
    QStringList install_failed;

    for (const QString &apk_path : apk_list) {
        AdbResult result = adb({"install", apk_path});
        QString file_apk_name = QFileInfo(apk_path).fileName();

        if (result.stdout_text.contains("Success")) {
            installed.append(file_apk_name);
        }
        else {
            install_failed.append(file_apk_name + ": " + result.stderr_text);
        }

        emit apk_install_lists(installed, install_failed);
    }

    emit end_apk_install();
}