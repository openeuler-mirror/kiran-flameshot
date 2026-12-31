// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QProcess>
#include <QString>
#include <QStringList>

namespace KfsTest
{

struct TestProcessResult
{
    int exitCode = -1;
    QProcess::ExitStatus exitStatus = QProcess::CrashExit;
    bool timedOut = false;
    QByteArray out;
    QByteArray err;
};

class SessionProcess : public QProcess
{
  public:
    ~SessionProcess() override;
    bool launch(const QString &program, const QStringList &args);
    void stop();

  protected:
    void setupChildProcess() override;

  private:
    qint64 m_group = 0;
};

} // namespace KfsTest
