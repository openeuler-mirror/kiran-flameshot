// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>
#include <functional>
#include <memory>

#include "testprocess.h"

namespace KfsTest
{

struct DbusServiceDefinition
{
    QString name;
    QString executable;
};

class IsolatedDbusSession
{
  public:
    explicit IsolatedDbusSession(const QString &workdir);
    ~IsolatedDbusSession();

    bool configure(const QList<DbusServiceDefinition> &services, int activationTimeoutMs,
                   int replyTimeoutMs, QString *error);
    bool start(const QProcessEnvironment &environment, const QString &program,
               const QStringList &arguments, QString *error);
    TestProcessResult wait(int timeoutMs, const std::function<bool()> &cancelled);
    void stop();

  private:
    QString m_workdir;
    std::unique_ptr<SessionProcess> m_process;
};

} // namespace KfsTest
