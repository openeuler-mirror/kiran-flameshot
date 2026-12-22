// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "dbustestenvironment.h"

#include "isolatedx11display.h"

#include <QCoreApplication>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QFile>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QSettings>
#include <QStandardPaths>
#include <csignal>
#include <unistd.h>

namespace
{
// 信号处理器只写 sig_atomic_t 标记，不调用 Qt 或执行进程清理；等待循环在主线程处理它。
volatile sig_atomic_t interrupted = 0;
void interruptHandler(int signal) { interrupted = signal; }

// 临时替换父进程的中断处理器，并在所有返回路径恢复原处理器。
class InterruptGuard
{
  public:
    InterruptGuard()
    {
        struct sigaction action = {};
        action.sa_handler = interruptHandler;
        ::sigemptyset(&action.sa_mask);
        ::sigaction(SIGINT, &action, &m_int);
        ::sigaction(SIGTERM, &action, &m_term);
    }
    ~InterruptGuard()
    {
        ::sigaction(SIGINT, &m_int, nullptr);
        ::sigaction(SIGTERM, &m_term, nullptr);
    }

  private:
    struct sigaction m_int = {}, m_term = {};
};

// 启动脚本由 /bin/sh 解析：单引号内部的单引号必须结束引用后以反斜杠转义。
QString shellQuote(QString value)
{
    value.replace('\'', "'\\''");
    return '\'' + value + '\'';
}

} // namespace

DbusTestEnvironment::DbusTestEnvironment(const QString &binary, const QString &workdir,
                                         ActivationMode mode, int replyTimeoutMs)
    : m_source(binary), m_environment(workdir), m_dbusSession(workdir), m_mode(mode),
      m_replyTimeoutMs(replyTimeoutMs)
{
}

DbusTestEnvironment::~DbusTestEnvironment() { stopDaemon(); }

bool DbusTestEnvironment::start(QString *error)
{
    if (!m_environment.createDirectories(
            {"bin", "home/.config/autostart", "config/Dharkael", "cache", "data", "runtime",
             "services"},
            error))
        return false;
    QFile::setPermissions(path("runtime"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    // SingleApplication 的身份包含 applicationFilePath；独立路径避免复用用户正在运行的实例。
    // SHA-256 只验证副本内容未变，不能代替后面的 D-Bus owner 与环境校验。
    if (!QFile::copy(m_source, binary())) {
        *error = "Failed to copy artifact from " + m_source + " to " + binary();
        return false;
    }
    if (KfsTest::sha256File(m_source) != KfsTest::sha256File(binary())) {
        *error = "Artifact checksum mismatch between " + m_source + " and " + binary();
        return false;
    }
    if (!KfsTest::writeFile(path("artifact.txt"),
                            m_source.toUtf8() + '\n' + KfsTest::sha256File(m_source) + '\n')) {
        *error = "Failed to write artifact metadata: " + path("artifact.txt");
        return false;
    }
    QSettings config(path("config/Dharkael/kiran-flameshot.ini"), QSettings::IniFormat);
    config.setValue("showDesktopNotification", false);
    config.setValue("disabledTrayIcon", true);
    config.setValue("closeAfterScreenshot", false);
    config.setValue("startupLaunch", false);
    config.sync();
    if (config.status() != QSettings::NoError) {
        *error =
            "Failed to write initial configuration: " + path("config/Dharkael/kiran-flameshot.ini");
        return false;
    }

    // 包装器只记录身份并控制真实进程的启动时间，不提供任何服务接口。
    const QString delay = m_mode == ActivationMode::Slow                ? "sleep 0.3 &\n"
                          : m_mode == ActivationMode::ActivationTimeout ? "sleep 3 &\n"
                                                                        : QString();
    // 延迟期间用 trap 终止并等待 sleep 子进程；exec 之后同一 PID 才变为真实 daemon。
    // launcher.pid 也覆盖“尚未注册 D-Bus 服务就被中断”的清理路径。
    const QByteArray launcher =
        ("#!/bin/sh\nprintf '%s\\n' \"$$\" > " + shellQuote(path("launcher.pid")) + '\n' +
         (delay.isEmpty() ? QString()
                          : delay + "delay_pid=$!\ntrap 'kill \"$delay_pid\" 2>/dev/null; wait "
                                    "\"$delay_pid\" 2>/dev/null; exit 0' INT TERM HUP\nwait "
                                    "\"$delay_pid\"\ntrap - INT TERM HUP\n") +
         "exec " + shellQuote(binary()) + " > " + shellQuote(path("daemon.out")) + " 2> " +
         shellQuote(path("daemon.err")) + '\n')
            .toUtf8();
    if (!KfsTest::writeFile(path("launch-daemon"), launcher) ||
        !QFile::setPermissions(path("launch-daemon"),
                               QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        *error = "Failed to write or make launcher executable: " + path("launch-daemon");
        return false;
    }
    const QString executable = m_mode == ActivationMode::MissingExecutable
                                   ? path("nonexistent-daemon")
                                   : path("launch-daemon");
    const int activationTimeoutMs = m_mode == ActivationMode::ActivationTimeout ? 500 : 10000;
    const QList<KfsTest::DbusServiceDefinition> services{
        {"org.dharkael.Flameshot", executable}};
    if (!m_dbusSession.configure(services, activationTimeoutMs, m_replyTimeoutMs, error))
        return false;
    return true;
}

ProcessResult DbusTestEnvironment::runWorker(const QString &test, bool strict)
{
    InterruptGuard signalGuard;
    const auto fail = [this](const QByteArray &message) {
        ProcessResult result;
        result.err = message;
        KfsTest::writeFile(path("worker.err"), message);
        return result;
    };
    if (interrupted)
        return fail("Test execution was interrupted");
    QProcessEnvironment environment = m_environment.processEnvironment();
    KfsTest::IsolatedX11Display display(m_environment.root());
    QString displayError;
    if (!display.start(&environment, &displayError, [] { return interrupted != 0; }))
        return fail(displayError.toUtf8());

    // 总线在显示就绪后启动，激活服务继承完整的隔离环境。
    QStringList args{"--binary", m_source, "--worker", m_environment.root()};
    if (strict)
        args << "--require-deps";
    args << test;
    QString sessionError;
    ProcessResult result;
    if (!m_dbusSession.start(environment, QCoreApplication::applicationFilePath(), args,
                             &sessionError)) {
        display.stop();
        return fail(sessionError.toUtf8());
    }

    // 45 秒是 worker 的外层兜底，不改变 CLI 回复期限或总线激活期限。
    result = m_dbusSession.wait(45000, [] { return interrupted != 0; });
    // 超时或中断时先清理激活的服务，再结束私有总线和显示。
    stopDaemon();
    if (result.timedOut)
        m_dbusSession.stop();

    KfsTest::writeFile(path("worker.out"), result.out);
    KfsTest::writeFile(path("worker.err"), result.err);
    m_dbusSession.stop();
    display.stop();
    return result;
}

ProcessResult DbusTestEnvironment::runCli(const QStringList &args, int timeoutMs)
{
    QProcess process;
    process.start(binary(), args);
    ProcessResult result;
    if (process.waitForStarted(5000)) {
        result.timedOut = !process.waitForFinished(timeoutMs);
        if (result.timedOut) {
            process.kill();
            process.waitForFinished(2000);
        }
        result.exitCode = process.exitCode();
        result.exitStatus = process.exitStatus();
    }
    result.out = process.readAllStandardOutput();
    result.err = process.readAllStandardError();
    // 按调用序号留证，不混合不同方法的输出。
    int number = 1;
    while (QFile::exists(path(QString("cli-%1.out").arg(number))))
        ++number;
    KfsTest::writeFile(path(QString("cli-%1.out").arg(number)), result.out);
    KfsTest::writeFile(path(QString("cli-%1.err").arg(number)), result.err);
    KfsTest::writeFile(path(QString("cli-%1.args").arg(number)), args.join('\n').toUtf8());
    return result;
}

quint32 DbusTestEnvironment::ownerPid() const
{
    auto *interface = bus().interface();
    if (!interface)
        return 0;
    // 查询 owner/PID 不会触发服务激活，冷启动用例可据此检查调用前服务确实不存在。
    const QDBusReply<QString> owner = interface->serviceOwner("org.dharkael.Flameshot");
    if (!owner.isValid())
        return 0;
    const QDBusReply<uint> pid = interface->servicePid(owner.value());
    return pid.isValid() ? pid.value() : 0;
}

bool DbusTestEnvironment::verifyOwner(QString *error) const
{
    const quint32 pid = ownerPid();
    const QString executable = QFileInfo(QString("/proc/%1/exe").arg(pid)).symLinkTarget();
    if (pid <= 1 || executable != binary()) {
        *error = QString("D-Bus owner executable mismatch; pid=%1 expected=%2 actual=%3")
                     .arg(pid)
                     .arg(binary(), executable);
        return false;
    }
    // 私有总线并不能单独保证显示和配置隔离，必须核对被激活进程实际继承的环境。
    const QList<QByteArray> environment =
        KfsTest::readFile(QString("/proc/%1/environ").arg(pid)).split('\0');
    for (const QByteArray &name :
         {QByteArray("DISPLAY"), QByteArray("XAUTHORITY"), QByteArray("DBUS_SESSION_BUS_ADDRESS"),
          QByteArray("HOME"), QByteArray("XDG_CONFIG_HOME"), QByteArray("XDG_CACHE_HOME"),
          QByteArray("XDG_DATA_HOME"), QByteArray("XDG_RUNTIME_DIR")}) {
        if (!environment.contains(name + '=' + qgetenv(name.constData()))) {
            *error = "Daemon did not inherit isolated environment variable: " +
                     QString::fromLatin1(name);
            return false;
        }
    }
    KfsTest::writeFile(path("daemon.pid"), QByteArray::number(pid));
    return true;
}

void DbusTestEnvironment::stopDaemon()
{
    for (const QString &file : {"daemon.pid", "launcher.pid"}) {
        const qint64 pid = KfsTest::readFile(path(file)).trimmed().toLongLong();
        if (pid <= 1)
            continue;
        const QString proc = QString("/proc/%1/").arg(pid);
        // daemon.pid 来自 owner 校验；launcher.pid 来自启动脚本，后者可能仍处于延迟阶段。
        // 发信号前复核 exe/cmdline，降低 PID 复用误杀风险；该检查与 kill 并非原子操作。
        const bool ours = QFileInfo(proc + "exe").symLinkTarget() == binary() ||
                          KfsTest::readFile(proc + "cmdline").contains(
                              path("launch-daemon").toUtf8());
        if (!ours)
            continue;
        ::kill(pid, SIGCONT);
        ::kill(pid, SIGTERM);
        if (!KfsTest::waitUntil(
                [pid] {
                    return ::kill(pid, 0) != 0 ||
                           KfsTest::readFile(QString("/proc/%1/stat").arg(pid))
                               .contains(") Z");
                },
                2000))
            ::kill(pid, SIGKILL);
    }
}

QString DbusTestEnvironment::path(const QString &relative) const
{
    return m_environment.path(relative);
}
QString DbusTestEnvironment::binary() const { return path("bin/kiran-flameshot"); }
QByteArray DbusTestEnvironment::log() const
{
    return KfsTest::readFile(path("home/.cache/kylinsec/kiran-flameshot/flameshot.log"));
}
QDBusConnection DbusTestEnvironment::bus() const { return QDBusConnection::sessionBus(); }

bool DbusTestEnvironment::waitUntil(const std::function<bool()> &predicate, int timeoutMs)
{
    return KfsTest::waitUntil(predicate, timeoutMs);
}

QString DbusTestEnvironment::missingDependencies()
{
    QStringList missing;
    for (const QString &command : {"dbus-run-session", "Xvfb", "xauth", "sh", "sleep"})
        if (QStandardPaths::findExecutable(command).isEmpty())
            missing << command;
    if (!QFile::exists("/usr/share/glib-2.0/schemas/gschemas.compiled"))
        missing << "GSettings schemas";
    return missing.isEmpty() ? QString()
                             : "Missing isolated-test dependencies: " + missing.join(", ");
}
