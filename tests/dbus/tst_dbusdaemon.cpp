// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "dbustestenvironment.h"

#include <QCoreApplication>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QSettings>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QtTest>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <csignal>
#include <memory>

namespace
{
QString sourceBinary;
QString artifacts;
QString workerDirectory;
bool strictDependencies = false;
} // namespace

namespace
{
QByteArray contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// 错误名按完整字段匹配；每次配置调用传入日志增量，防止前一次成功掩盖本次失败。
bool hasLog(const QByteArray &log, const QByteArray &method, const QByteArray &classification,
            const QByteArray &error = {})
{
    for (const auto &line : log.split('\n'))
        if (line.contains("method=" + method + " ") &&
            line.contains("resident call " + classification) &&
            (error.isEmpty() || line.contains("error=" + error + " ")))
            return true;
    return false;
}

// 只确认虚拟显示中属于该 PID 的窗口处于 IsViewable，不判断焦点或真实桌面的窗口管理效果。
bool visibleWindowForPid(quint32 pid)
{
    Display *display = XOpenDisplay(nullptr);
    if (!display)
        return false;
    const Atom pidAtom = XInternAtom(display, "_NET_WM_PID", False);
    QList<Window> pending{DefaultRootWindow(display)};
    bool found = false;
    while (!pending.isEmpty() && !found) {
        const Window window = pending.takeLast();
        Atom type = 0;
        int format = 0;
        unsigned long count = 0, remaining = 0;
        unsigned char *data = nullptr;
        if (XGetWindowProperty(display, window, pidAtom, 0, 1, False, XA_CARDINAL, &type, &format,
                               &count, &remaining, &data) == Success &&
            type == XA_CARDINAL && format == 32 && count == 1) {
            XWindowAttributes attributes;
            found = *reinterpret_cast<unsigned long *>(data) == pid &&
                    XGetWindowAttributes(display, window, &attributes) &&
                    attributes.map_state == IsViewable;
        }
        if (data)
            XFree(data);
        Window root = 0, parent = 0, *children = nullptr;
        unsigned int childCount = 0;
        if (XQueryTree(display, window, &root, &parent, &children, &childCount))
            for (unsigned int i = 0; i < childCount; ++i)
                pending << children[i];
        if (children)
            XFree(children);
    }
    XCloseDisplay(display);
    return found;
}
} // namespace

class TestDBusDaemon : public QObject
{
    Q_OBJECT
  private slots:
    void initTestCase();
    void cleanupTestCase();
    void test_cold_activation_autostart();
    void test_warm_autostart_disable();
    void test_tray_configuration();
    void test_open_config();
    void test_terminate_and_restart();
    void test_interface_contract();
    void test_capture_taken_raw();
    void test_capture_failed_signal();
    void test_activation_exec_failure();
    void test_slow_real_activation();
    void test_bus_activation_timeout();
    void test_client_reply_timeout();

  private:
    bool dispatch(const char *name, ActivationMode mode = ActivationMode::Normal,
                  int replyTimeoutMs = 0);
    bool startResident();
    std::unique_ptr<DbusTestEnvironment> m_env;
};

void TestDBusDaemon::initTestCase()
{
    const QFileInfo info(sourceBinary);
    QVERIFY2(info.isFile() && info.isExecutable(),
             "--binary must refer to an executable kiran-flameshot artifact");
    const QString missing = DbusTestEnvironment::missingDependencies();
    if (!missing.isEmpty()) {
        // 只有父进程允许在缺依赖时跳过；worker 跳过会以零退出码被父进程误认为通过。
        if (strictDependencies || !workerDirectory.isEmpty())
            QFAIL(qPrintable(missing));
        QSKIP(qPrintable(missing));
    }
    if (!workerDirectory.isEmpty())
        m_env.reset(new DbusTestEnvironment(sourceBinary, workerDirectory, ActivationMode::Normal));
}

void TestDBusDaemon::cleanupTestCase() { m_env.reset(); }

bool TestDBusDaemon::dispatch(const char *name, ActivationMode mode, int replyTimeoutMs)
{
    // 父模式负责创建沙箱并执行同名 worker；返回 true 让父模式的测试槽停止执行正文。
    // worker 返回 false，在自己的新进程中运行断言，避免 Qt 缓存 sessionBus 连接导致串线。
    if (!workerDirectory.isEmpty())
        return false;
    const QString root = artifacts.isEmpty() ? QDir::tempPath() : artifacts;
    QDir().mkpath(root);
    QTemporaryDir dir(root + '/' + QString::fromLatin1(name) + "-XXXXXX");
    if (!dir.isValid()) {
        QTest::qFail("Failed to create test directory", __FILE__, __LINE__);
        return true;
    }
    DbusTestEnvironment env(sourceBinary, dir.path(), mode, replyTimeoutMs);
    QString error;
    if (!env.start(&error)) {
        dir.setAutoRemove(false);
        QTest::qFail(qPrintable(error + "; evidence: " + dir.path()), __FILE__, __LINE__);
        return true;
    }
    const ProcessResult result = env.runWorker(QString::fromLatin1(name), strictDependencies);
    if (result.timedOut || result.exitStatus != QProcess::NormalExit || result.exitCode != 0) {
        dir.setAutoRemove(false);
        QTest::qFail(
            qPrintable(QString::fromUtf8(result.out + result.err) + "; evidence: " + dir.path()),
            __FILE__, __LINE__);
    } else if (!artifacts.isEmpty()) {
        dir.setAutoRemove(false);
    }
    return true;
}

void TestDBusDaemon::test_cold_activation_autostart()
{
    if (dispatch(__func__))
        return;
    QCOMPARE(m_env->ownerPid(), quint32(0));
    const auto result = m_env->runCli({"config", "--autostart", "true"});
    QVERIFY(!result.timedOut);
    QCOMPARE(result.exitStatus, QProcess::NormalExit);
    QCOMPARE(result.exitCode, 0);
    QVERIFY(result.out.isEmpty());
    QVERIFY(DbusTestEnvironment::waitUntil([this] { return m_env->ownerPid() != 0; }));
    QString error;
    QVERIFY2(m_env->verifyOwner(&error), qPrintable(error));
    QFile file(m_env->path("home/.config/autostart/Flameshot.desktop"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY(file.readAll().contains("Exec=kiran-flameshot"));
    QVERIFY(m_env->log().contains("resident call succeeded method=autostartEnabled"));
}

void TestDBusDaemon::test_warm_autostart_disable()
{
    if (dispatch(__func__))
        return;
    QCOMPARE(m_env->runCli({"config", "--autostart", "true"}).exitCode, 0);
    const quint32 pid = m_env->ownerPid();
    QVERIFY(pid != 0);
    QString error;
    QVERIFY2(m_env->verifyOwner(&error), qPrintable(error));
    QVERIFY(QFile::exists(m_env->path("home/.config/autostart/Flameshot.desktop")));
    // CLI 在 D-Bus 错误时仍可能返回 0；配置变化与本次成功 reply 必须分别验证。
    const int logOffset = m_env->log().size();
    const auto result = m_env->runCli({"config", "--autostart", "false"});
    QVERIFY(!result.timedOut);
    QCOMPARE(result.exitStatus, QProcess::NormalExit);
    QCOMPARE(result.exitCode, 0);
    QVERIFY(result.out.isEmpty());
    QCOMPARE(m_env->ownerPid(), pid);
    QVERIFY(!QFile::exists(m_env->path("home/.config/autostart/Flameshot.desktop")));
    QSettings settings(m_env->path("config/Dharkael/kiran-flameshot.ini"), QSettings::IniFormat);
    QVERIFY(settings.contains("startupLaunch"));
    QCOMPARE(settings.value("startupLaunch").toBool(), false);
    const QByteArray log = m_env->log().mid(logOffset);
    QVERIFY(hasLog(log, "autostartEnabled", "succeeded"));
    QVERIFY(!hasLog(log, "autostartEnabled", "failed"));
    QVERIFY(!hasLog(log, "autostartEnabled", "not confirmed"));
}

// 仅订阅真实服务信号，不注册 D-Bus 服务对象。
class CaptureObserver : public QObject
{
    Q_OBJECT
  public slots:
    void failed(uint id) { emit failure(id); }
    void taken(uint id, const QByteArray &image) { emit success(id, image); }
  signals:
    void failure(uint id);
    void success(uint id, QByteArray image);
};

bool TestDBusDaemon::startResident()
{
    const auto result = m_env->runCli({"config", "--trayicon", "false"});
    QString error;
    if (result.timedOut || result.exitCode != 0 || !m_env->verifyOwner(&error)) {
        QTest::qFail(qPrintable("Failed to start the real daemon: " + error), __FILE__, __LINE__);
        return false;
    }
    return true;
}

void TestDBusDaemon::test_tray_configuration()
{
    if (dispatch(__func__))
        return;
    for (bool enabled : {true, false}) {
        const int logOffset = m_env->log().size();
        const auto result = m_env->runCli({"config", "--trayicon", enabled ? "true" : "false"});
        QVERIFY(!result.timedOut);
        QCOMPARE(result.exitStatus, QProcess::NormalExit);
        QCOMPARE(result.exitCode, 0);
        QVERIFY(result.out.isEmpty());
        QVERIFY(DbusTestEnvironment::waitUntil([this, enabled] {
            QSettings settings(m_env->path("config/Dharkael/kiran-flameshot.ini"),
                               QSettings::IniFormat);
            return settings.contains("disabledTrayIcon") &&
                   settings.value("disabledTrayIcon").toBool() == !enabled;
        }));
        const QByteArray log = m_env->log().mid(logOffset);
        QVERIFY(hasLog(log, "trayIconEnabled", "succeeded"));
        QVERIFY(!hasLog(log, "trayIconEnabled", "failed"));
        QVERIFY(!hasLog(log, "trayIconEnabled", "not confirmed"));
    }
    QString error;
    QVERIFY2(m_env->verifyOwner(&error), qPrintable(error));
}

void TestDBusDaemon::test_terminate_and_restart()
{
    if (dispatch(__func__))
        return;

    // 直接持有进程，区分正常退出、信号终止和崩溃。复用同一显示和总线验证接管。
    for (int attempt = 0; attempt < 2; ++attempt) {
        QProcess daemon;
        daemon.start(m_env->binary(), QStringList());
        QVERIFY(daemon.waitForStarted());
        QVERIFY(DbusTestEnvironment::waitUntil([&] {
            return m_env->ownerPid() == daemon.processId();
        }));
        daemon.terminate();
        QVERIFY(daemon.waitForFinished(5000));
        QCOMPARE(daemon.exitStatus(), QProcess::NormalExit);
        QCOMPARE(daemon.exitCode(), 0);
    }
}

void TestDBusDaemon::test_open_config()
{
    if (dispatch(__func__))
        return;
    QVERIFY(startResident());
    const uint pid = m_env->ownerPid();
    QVERIFY(!visibleWindowForPid(pid));
    const auto result = m_env->runCli({"config"});
    QVERIFY(!result.timedOut);
    QCOMPARE(result.exitStatus, QProcess::NormalExit);
    QCOMPARE(result.exitCode, 0);
    QVERIFY(result.out.isEmpty());
    QVERIFY(hasLog(m_env->log(), "openConfig", "succeeded"));
    QVERIFY(DbusTestEnvironment::waitUntil([pid] { return visibleWindowForPid(pid); }));
}

void TestDBusDaemon::test_interface_contract()
{
    if (dispatch(__func__))
        return;
    QVERIFY(startResident());
    QDBusInterface introspection("org.dharkael.Flameshot", "/",
                                 "org.freedesktop.DBus.Introspectable", m_env->bus());
    const QDBusReply<QString> reply = introspection.call("Introspect");
    QVERIFY2(reply.isValid(), qPrintable(reply.error().message()));
    QXmlStreamReader xml(reply.value());
    QMap<QString, QString> methods, signalSignatures;
    bool inInterface = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == "interface")
            inInterface = xml.attributes().value("name") == "org.dharkael.Flameshot";
        if (xml.isEndElement() && xml.name() == "interface")
            inInterface = false;
        if (!inInterface || !xml.isStartElement() ||
            (xml.name() != "method" && xml.name() != "signal"))
            continue;
        const bool isSignal = xml.name() == "signal";
        const QString name = xml.attributes().value("name").toString();
        QString input, output;
        bool noReply = false;
        while (xml.readNextStartElement()) {
            if (xml.name() == "arg") {
                const QString type = xml.attributes().value("type").toString();
                if (isSignal || xml.attributes().value("direction") == "out")
                    output += type;
                else
                    input += type;
            } else if (xml.name() == "annotation" &&
                       xml.attributes().value("name") == "org.freedesktop.DBus.Method.NoReply") {
                noReply = xml.attributes().value("value") == "true";
            }
            xml.skipCurrentElement();
        }
        if (isSignal)
            signalSignatures.insert(name, output);
        else
            methods.insert(name, input + '/' + output + '/' + (noReply ? '1' : '0'));
    }
    QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
    // 编码为“输入签名/输出签名/NoReply(0或1)”；期望值独立列出，不能直接复制被测 XML。
    const QMap<QString, QString> expectedMethods{
        {"graphicCapture", "siu//1"},   {"fullScreen", "sbibu//1"},  {"captureWindow", "sbibu//1"},
        {"captureScreen", "isbibu//1"}, {"openLauncher", "//1"},     {"openConfig", "//0"},
        {"trayIconEnabled", "b//0"},    {"autostartEnabled", "b//0"}};
    const QMap<QString, QString> expectedSignals{{"captureTaken", "uay"}, {"captureFailed", "u"}};
    QCOMPARE(methods, expectedMethods);
    QCOMPARE(signalSignatures, expectedSignals);
}

void TestDBusDaemon::test_capture_taken_raw()
{
    if (dispatch(__func__))
        return;
    QVERIFY(startResident());
    const auto result = m_env->runCli({"full", "--raw"});
    QVERIFY(!result.timedOut);
    QCOMPARE(result.exitStatus, QProcess::NormalExit);
    QCOMPARE(result.exitCode, 0);
    // 解码及固定虚拟屏幕尺寸同时校验信号数据和截图来源，不能只匹配 PNG 文件头。
    const QImage image = QImage::fromData(result.out, "PNG");
    QVERIFY(!image.isNull());
    QCOMPARE(image.size(), QSize(1280, 800));
    QVERIFY(!QDir(m_env->path("home")).entryList({"*.png"}, QDir::Files).size());
}

void TestDBusDaemon::test_capture_failed_signal()
{
    if (dispatch(__func__))
        return;
    QVERIFY(startResident());
    CaptureObserver observer;
    QSignalSpy failed(&observer, &CaptureObserver::failure);
    QSignalSpy taken(&observer, &CaptureObserver::success);
    auto bus = m_env->bus();
    // 先建立真实服务的信号订阅，再发出请求；以 uint 请求 ID 关联结果，不等待方法回复。
    QVERIFY(bus.connect("org.dharkael.Flameshot", "/", "org.dharkael.Flameshot", "captureFailed",
                        &observer, SLOT(failed(uint))));
    QVERIFY(bus.connect("org.dharkael.Flameshot", "/", "org.dharkael.Flameshot", "captureTaken",
                        &observer, SLOT(taken(uint, QByteArray))));
    const uint id = 4242;
    QDBusMessage message = QDBusMessage::createMethodCall(
        "org.dharkael.Flameshot", "/", "org.dharkael.Flameshot", "captureScreen");
    message << 999999 << QString() << false << 0 << true << id;
    QVERIFY(bus.send(message));
    QVERIFY(DbusTestEnvironment::waitUntil([&failed] { return failed.count() != 0; }));
    QCOMPARE(failed.count(), 1);
    QCOMPARE(failed.first().first().toUInt(), id);
    QCOMPARE(taken.count(), 0);
}

void TestDBusDaemon::test_activation_exec_failure()
{
    if (dispatch(__func__, ActivationMode::MissingExecutable))
        return;
    const auto result = m_env->runCli({"config", "--autostart", "true"});
    QVERIFY(!result.timedOut);
    QCOMPARE(result.exitStatus, QProcess::NormalExit);
    QCOMPARE(result.exitCode, 0);
    QVERIFY(result.out.isEmpty());
    QCOMPARE(m_env->ownerPid(), uint(0));
    QVERIFY(hasLog(m_env->log(), "autostartEnabled", "failed",
                   "org.freedesktop.DBus.Error.Spawn.ExecFailed"));
    QVERIFY(!hasLog(m_env->log(), "autostartEnabled", "succeeded"));
}

void TestDBusDaemon::test_slow_real_activation()
{
    if (dispatch(__func__, ActivationMode::Slow))
        return;
    QCOMPARE(m_env->ownerPid(), uint(0));
    const auto result = m_env->runCli({"config", "--autostart", "true"});
    QVERIFY(!result.timedOut);
    QCOMPARE(result.exitStatus, QProcess::NormalExit);
    QCOMPARE(result.exitCode, 0);
    QVERIFY(result.out.isEmpty());
    QString error;
    QVERIFY2(m_env->verifyOwner(&error), qPrintable(error));
    QVERIFY(QFile::exists(m_env->path("home/.config/autostart/Flameshot.desktop")));
    QVERIFY(hasLog(m_env->log(), "autostartEnabled", "succeeded"));
}

void TestDBusDaemon::test_bus_activation_timeout()
{
    if (dispatch(__func__, ActivationMode::ActivationTimeout))
        return;
    const auto result = m_env->runCli({"config", "--autostart", "true"});
    QVERIFY(!result.timedOut);
    QCOMPARE(result.exitStatus, QProcess::NormalExit);
    QCOMPARE(result.exitCode, 0);
    QVERIFY(result.out.isEmpty());
    QVERIFY(
        hasLog(m_env->log(), "autostartEnabled", "failed", "org.freedesktop.DBus.Error.TimedOut"));
    QVERIFY(!hasLog(m_env->log(), "autostartEnabled", "not confirmed"));
    QVERIFY(!hasLog(m_env->log(), "autostartEnabled", "succeeded"));
}

void TestDBusDaemon::test_client_reply_timeout()
{
    if (dispatch(__func__, ActivationMode::Normal, 500))
        return;
    QVERIFY(startResident());
    const uint pid = m_env->ownerPid();
    const int initialSize = m_env->log().size();
    QCOMPARE(::kill(pid, SIGSTOP), 0);
    QVERIFY(DbusTestEnvironment::waitUntil(
        [pid] { return contents(QString("/proc/%1/status").arg(pid)).contains("State:\tT"); }));
    // 私有总线配置 reply_timeout=500ms；暂停真实服务制造 NoReply，不代表请求已取消或未被执行。
    const auto result = m_env->runCli({"config", "--autostart", "true"});
    // 后续断言失败也由沙箱析构恢复暂停的真实 daemon。
    QVERIFY(!result.timedOut);
    QCOMPARE(result.exitStatus, QProcess::NormalExit);
    QCOMPARE(result.exitCode, 0);
    QVERIFY(result.out.isEmpty());
    const QByteArray log = m_env->log().mid(initialSize);
    QVERIFY(hasLog(log, "autostartEnabled", "not confirmed", "org.freedesktop.DBus.Error.NoReply"));
    QVERIFY(!hasLog(log, "autostartEnabled", "failed"));
    QVERIFY(!hasLog(log, "autostartEnabled", "succeeded"));
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QStringList args{app.arguments().first()};
    const QStringList all = app.arguments();
    for (int i = 1; i < all.size(); ++i) {
        const QString arg = all.at(i);
        if (arg == "--require-deps") {
            strictDependencies = true;
            continue;
        }
        // 只消费隔离测试的自定义参数，其余保持原顺序交给 QTest 处理用例选择和报告选项。
        QString *value = arg == "--binary"      ? &sourceBinary
                         : arg == "--artifacts" ? &artifacts
                         : arg == "--worker"    ? &workerDirectory
                                                : nullptr;
        if (value) {
            if (++i == all.size()) {
                qCritical() << "Missing value for argument:" << arg;
                return 2;
            }
            *value = QFileInfo(all.at(i)).absoluteFilePath();
        } else
            args << arg;
    }
    if (!sourceBinary.isEmpty())
        sourceBinary = QFileInfo(sourceBinary).canonicalFilePath();
    TestDBusDaemon test;
    return QTest::qExec(&test, args);
}

#include "tst_dbusdaemon.moc"
