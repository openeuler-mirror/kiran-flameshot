// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "isolateddbussession.h"

#include <QElapsedTimer>
#include <QProcess>

#include "testenvironment.h"

namespace
{

QString path(const QString &workdir, const QString &relative)
{
    return workdir + '/' + relative;
}

// .service 的 Exec 由 D-Bus 参数解析器读取，不经过 shell。
QString execQuote(QString value)
{
    value.replace('\\', "\\\\");
    value.replace('"', "\\\"");
    return '"' + value + '"';
}

} // namespace

namespace KfsTest
{

IsolatedDbusSession::IsolatedDbusSession(const QString &workdir)
    : m_workdir(workdir)
{
}

IsolatedDbusSession::~IsolatedDbusSession() { stop(); }

bool IsolatedDbusSession::configure(const QList<DbusServiceDefinition> &services,
                                    int activationTimeoutMs, int replyTimeoutMs, QString *error)
{
    TestEnvironment environment(m_workdir);
    if (!environment.createDirectories({"services"}, error))
        return false;

    for (const DbusServiceDefinition &service : services) {
        const QString servicePath = path(m_workdir, "services/" + service.name + ".service");
        const QByteArray contents =
            ("[D-BUS Service]\nName=" + service.name + "\nExec=" +
             execQuote(service.executable) + '\n')
                .toUtf8();
        if (!writeFile(servicePath, contents)) {
            *error = "Failed to write D-Bus activation file: " + servicePath;
            return false;
        }
    }

    // 只扫描本用例的 activation 目录，禁止从宿主服务目录拉起其他桌面服务。
    const QString escaped = path(m_workdir, "services").toHtmlEscaped();
    const QString replyLimit =
        replyTimeoutMs > 0
            ? "<limit name=\"reply_timeout\">" + QString::number(replyTimeoutMs) + "</limit>"
            : QString();
    const QString busConfig =
        "<busconfig><type>session</type><listen>unix:tmpdir=/tmp</listen><auth>EXTERNAL</auth>"
        "<policy context=\"default\"><allow send_destination=\"*\"/><allow "
        "receive_sender=\"*\"/><allow own=\"*\"/></policy>"
        "<servicedir>" +
        escaped + "</servicedir><limit name=\"service_start_timeout\">" +
        QString::number(activationTimeoutMs) + "</limit>" + replyLimit + "</busconfig>";
    if (!writeFile(path(m_workdir, "bus.conf"), busConfig.toUtf8())) {
        *error = "Failed to write private bus configuration: " + path(m_workdir, "bus.conf");
        return false;
    }
    return true;
}

bool IsolatedDbusSession::start(const QProcessEnvironment &environment, const QString &program,
                                const QStringList &arguments, QString *error)
{
    if (m_process) {
        *error = "Private D-Bus session is already running";
        return false;
    }

    m_process.reset(new SessionProcess);
    m_process->setProcessEnvironment(environment);
    QStringList fullArguments{"--config-file=" + path(m_workdir, "bus.conf"), "--"};
    fullArguments << program << arguments;
    if (!m_process->launch("dbus-run-session", fullArguments)) {
        stop();
        *error = "Failed to start private D-Bus session";
        return false;
    }
    return true;
}

TestProcessResult IsolatedDbusSession::wait(int timeoutMs,
                                            const std::function<bool()> &cancelled)
{
    TestProcessResult result;
    if (!m_process) {
        result.err = "Private D-Bus session is not running";
        return result;
    }

    QElapsedTimer elapsed;
    elapsed.start();
    while (!m_process->waitForFinished(50) && elapsed.elapsed() < timeoutMs &&
           (!cancelled || !cancelled())) {
    }
    result.timedOut = m_process->state() != QProcess::NotRunning;
    result.exitCode = m_process->exitCode();
    result.exitStatus = m_process->exitStatus();
    result.out = m_process->readAllStandardOutput();
    result.err = m_process->readAllStandardError();
    return result;
}

void IsolatedDbusSession::stop()
{
    if (!m_process)
        return;
    m_process->stop();
    m_process.reset();
}

} // namespace KfsTest
