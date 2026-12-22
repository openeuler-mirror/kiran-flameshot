// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "isolatedx11display.h"

#include <QElapsedTimer>
#include <QFile>
#include <QUuid>
#include <csignal>
#include <sys/prctl.h>
#include <unistd.h>

#include "testenvironment.h"

namespace
{

// 测试被信号终止时不会执行析构，显示进程也必须随父线程退出。
class DisplayProcess : public KfsTest::SessionProcess
{
  protected:
    void setupChildProcess() override
    {
        KfsTest::SessionProcess::setupChildProcess();
        if (::prctl(PR_SET_PDEATHSIG, SIGTERM) < 0 || ::getppid() != m_parentPid)
            ::_exit(127);
    }

  private:
    const pid_t m_parentPid = ::getpid();
};

QString path(const QString &workdir, const QString &relative)
{
    return workdir + '/' + relative;
}

bool authorize(const QString &authority, const QString &cookie,
               const QProcessEnvironment &environment, const QString &display)
{
    QProcess auth;
    auth.setProcessEnvironment(environment);
    auth.start("xauth", {"-f", authority, "add", display, "MIT-MAGIC-COOKIE-1", cookie});
    if (!auth.waitForStarted(5000) || !auth.waitForFinished(5000)) {
        auth.kill();
        auth.waitForFinished(2000);
        return false;
    }
    return auth.exitStatus() == QProcess::NormalExit && auth.exitCode() == 0;
}

} // namespace

namespace KfsTest
{

IsolatedX11Display::IsolatedX11Display(const QString &workdir)
    : m_workdir(workdir)
{
}

IsolatedX11Display::~IsolatedX11Display() { stop(); }

bool IsolatedX11Display::start(QProcessEnvironment *environment, QString *error,
                               const std::function<bool()> &cancelled)
{
    if (m_process) {
        *error = "Xvfb is already running";
        return false;
    }

    const QString authority = path(m_workdir, "Xauthority");
    const QString cookie = QString::fromLatin1(QUuid::createUuid().toRfc4122().toHex());
    if (!writeFile(authority, {}) ||
        !QFile::setPermissions(authority, QFile::ReadOwner | QFile::WriteOwner)) {
        *error = "Failed to create private Xauthority file";
        return false;
    }

    m_process.reset(new DisplayProcess);
    m_process->setProcessEnvironment(*environment);
    m_process->setStandardErrorFile(path(m_workdir, "xvfb.err"));
    // -displayfd 1 让 Xvfb 选择空闲显示号并写到 stdout；拿到编号后再添加认证项。
    if (!m_process->launch("Xvfb",
                           {"-displayfd", "1", "-screen", "0", "1280x800x24", "-nolisten", "tcp",
                            "-auth", authority})) {
        stop();
        *error = "Failed to start Xvfb";
        return false;
    }

    QByteArray displayNumber;
    QElapsedTimer displayWait;
    displayWait.start();
    while (!displayNumber.contains('\n') && displayWait.elapsed() < 5000 &&
           m_process->state() != QProcess::NotRunning) {
        if (cancelled && cancelled()) {
            stop();
            *error = "Test execution was interrupted";
            return false;
        }
        m_process->waitForReadyRead(50);
        displayNumber += m_process->readAllStandardOutput();
    }
    if (cancelled && cancelled()) {
        stop();
        *error = "Test execution was interrupted";
        return false;
    }

    bool validDisplay = false;
    const int number = displayNumber.trimmed().toInt(&validDisplay);
    if (!validDisplay || number < 0 || m_process->state() == QProcess::NotRunning) {
        stop();
        *error = "Xvfb did not provide a valid display number";
        return false;
    }

    const QString display = ':' + QString::number(number);
    if (!authorize(authority, cookie, *environment, display)) {
        stop();
        *error = "Failed to authorize the allocated Xvfb display";
        return false;
    }
    environment->insert("DISPLAY", display);
    environment->insert("XAUTHORITY", authority);
    writeFile(path(m_workdir, "display.txt"), display.toUtf8());
    return true;
}

void IsolatedX11Display::stop()
{
    if (!m_process)
        return;
    m_process->stop();
    m_process.reset();
}

} // namespace KfsTest
