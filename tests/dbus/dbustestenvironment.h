// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusConnection>
#include <QStringList>
#include <functional>

#include "isolateddbussession.h"
#include "testenvironment.h"
#include "testprocess.h"

using ProcessResult = KfsTest::TestProcessResult;

enum class ActivationMode { Normal, MissingExecutable, Slow, ActivationTimeout };

// 父进程调用 start/runWorker 创建并驱动沙箱；worker 以同一路径附着，不重复调用 start。
// 这是显示、总线和文件目录隔离，不是 PID namespace 或针对同 UID 进程的安全隔离。
class DbusTestEnvironment
{
  public:
    DbusTestEnvironment(const QString &binary, const QString &workdir, ActivationMode mode,
                        int replyTimeoutMs = 0);
    ~DbusTestEnvironment();
    bool start(QString *error);
    ProcessResult runCli(const QStringList &args, int timeoutMs = 10000);
    quint32 ownerPid() const;
    bool verifyOwner(QString *error) const;
    void stopDaemon();
    QString path(const QString &relative) const;
    QString binary() const;
    QByteArray log() const;
    QDBusConnection bus() const;
    static bool waitUntil(const std::function<bool()> &predicate, int timeoutMs = 10000);
    static QString missingDependencies();
    ProcessResult runWorker(const QString &test, bool strict);

  private:
    QString m_source;
    KfsTest::TestEnvironment m_environment;
    KfsTest::IsolatedDbusSession m_dbusSession;
    ActivationMode m_mode;
    int m_replyTimeoutMs;
};
