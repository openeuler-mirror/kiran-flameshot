// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "testprocess.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTest>
#include <QThread>
#include <csignal>
#include <unistd.h>

namespace
{

QByteArray readProcFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool hasLiveGroup(qint64 group)
{
    const QStringList entries = QDir("/proc").entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        bool numeric = false;
        entry.toUInt(&numeric);
        if (!numeric)
            continue;
        const QByteArray stat = readProcFile("/proc/" + entry + "/stat");
        const int endName = stat.lastIndexOf(')');
        if (endName < 0)
            continue;
        // /proc/PID/stat 的 comm 可含空格或右括号，状态字段必须从最后一个 ')' 后解析。
        const auto fields = stat.mid(endName + 2).split(' ');
        if (fields.size() > 2 && fields.at(0) != "Z" &&
            fields.at(2).toLongLong() == group)
            return true;
    }
    return false;
}

void terminateGroup(QProcess &process, qint64 group)
{
    if (group <= 1)
        return;
    // 先恢复暂停成员，才能执行其终止处理和析构清理。
    ::kill(-group, SIGCONT);
    ::kill(-group, SIGTERM);
    const auto waitGroup = [&process, group] {
        QElapsedTimer elapsed;
        elapsed.start();
        while (hasLiveGroup(group) && elapsed.elapsed() < 2000) {
            if (process.state() != QProcess::NotRunning)
                process.waitForFinished(20);
            // GUI 测试在应用创建前或销毁后也会清理显示，此时不能调用 qWait。
            if (QCoreApplication::instance())
                QTest::qWait(10);
            else
                QThread::msleep(10);
        }
        return !hasLiveGroup(group);
    };
    if (!waitGroup()) {
        ::kill(-group, SIGKILL);
        if (!waitGroup())
            qWarning() << "Test process group did not exit after SIGKILL; pgid=" << group;
    }
    if (process.state() != QProcess::NotRunning)
        process.waitForFinished(2000);
}

} // namespace

namespace KfsTest
{

SessionProcess::~SessionProcess() { stop(); }

bool SessionProcess::launch(const QString &program, const QStringList &args)
{
    start(program, args);
    if (!waitForStarted(5000))
        return false;
    // setsid 使子进程成为会话和进程组组长；组长退出前必须保存 PGID。
    m_group = processId();
    return true;
}

void SessionProcess::stop()
{
    terminateGroup(*this, m_group);
    m_group = 0;
}

void SessionProcess::setupChildProcess()
{
    // fork 后、exec 前建立独立会话，负 PGID 信号不会发送给父测试进程所在组。
    if (::setsid() < 0)
        ::_exit(127);
}

} // namespace KfsTest
