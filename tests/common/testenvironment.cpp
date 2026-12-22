// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "testenvironment.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTest>

namespace KfsTest
{

TestEnvironment::TestEnvironment(const QString &root)
    : m_root(root)
{
}

QString TestEnvironment::root() const
{
    return m_root;
}

bool TestEnvironment::createDirectories(const QStringList &paths, QString *error)
{
    for (const QString &relative : paths) {
        if (!QDir().mkpath(path(relative))) {
            *error = "Failed to create isolated directory: " + path(relative);
            return false;
        }
    }
    return true;
}

QString TestEnvironment::path(const QString &relative) const
{
    return m_root + '/' + relative;
}

QProcessEnvironment TestEnvironment::processEnvironment() const
{
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.remove("DBUS_SESSION_BUS_ADDRESS");
    environment.remove("DBUS_SESSION_BUS_PID");
    environment.remove("DISPLAY");
    environment.remove("XAUTHORITY");
    environment.remove("QT_QPA_PLATFORMTHEME");
    environment.remove("SESSION_MANAGER");

    // 固定隔离进程树的诊断语言，不修改宿主会话。
    environment.insert("LC_ALL", "C");
    environment.insert("LANG", "C");
    environment.remove("LANGUAGE");
    environment.insert("HOME", path("home"));
    environment.insert("XDG_CONFIG_HOME", path("config"));
    environment.insert("XDG_CACHE_HOME", path("cache"));
    environment.insert("XDG_DATA_HOME", path("data"));
    environment.insert("XDG_RUNTIME_DIR", path("runtime"));
    environment.insert("XDG_CONFIG_DIRS", path("config"));
    environment.insert("XDG_DATA_DIRS", path("data"));
    environment.insert("GSETTINGS_SCHEMA_DIR", "/usr/share/glib-2.0/schemas");
    environment.insert("NO_AT_BRIDGE", "1");
    environment.insert("QT_ACCESSIBILITY", "0");
    environment.insert("QT_QPA_PLATFORM", "xcb");
    environment.insert("QT_STYLE_OVERRIDE", "Fusion");
    return environment;
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

QByteArray sha256File(const QString &path)
{
    return QCryptographicHash::hash(readFile(path), QCryptographicHash::Sha256).toHex();
}

bool waitUntil(const std::function<bool()> &predicate, int timeoutMs)
{
    QElapsedTimer elapsed;
    elapsed.start();
    do {
        if (predicate())
            return true;
        QCoreApplication::processEvents();
        QTest::qWait(10);
    } while (elapsed.elapsed() < timeoutMs);
    return predicate();
}

} // namespace KfsTest
