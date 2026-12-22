// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "src/core/singleinstance.h"

#include <QApplication>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTest>
#include <QUuid>

#include <cstdio>

namespace
{
const char workerMarker[] = "KFS_SINGLEAPP_TEST_WORKER";
const char applicationNameKey[] = "KFS_SINGLEAPP_TEST_APP_NAME";
const char readyMarker[] = "PRIMARY\n";
const char notifiedMarker[] = "NOTIFIED\n";

class WorkerProcess
{
  public:
    explicit WorkerProcess(const QByteArray &display, bool hasDisplay = true)
    {
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QString::fromLatin1(workerMarker), QStringLiteral("1"));
        environment.insert(QString::fromLatin1(applicationNameKey), applicationName);
        if (hasDisplay) {
            environment.insert(QStringLiteral("DISPLAY"), QString::fromLatin1(display));
        } else {
            environment.remove(QStringLiteral("DISPLAY"));
        }
        environment.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        environment.remove(QStringLiteral("SESSION_MANAGER"));
        process.setProcessEnvironment(environment);
    }

    ~WorkerProcess() { terminate(); }

    void start()
    {
        process.start(QCoreApplication::applicationFilePath(), QStringList());
    }

    QString waitForPrimary()
    {
        return waitForMarker(readyMarker, 5000);
    }

    QString waitForNotified()
    {
        return waitForMarker(notifiedMarker, 5000);
    }

    // 等待子进程输出指定标记。读到的字节累积在 m_output 中：同一进程可能
    // 先输出 PRIMARY、稍后再输出 NOTIFIED，读完即丢会丢掉后面的标记。
    QString waitForMarker(const QByteArray &marker, int timeoutMs)
    {
        if (!process.waitForStarted(5000))
            return QStringLiteral("worker failed to start");

        QElapsedTimer elapsed;
        elapsed.start();
        while (elapsed.elapsed() < timeoutMs) {
            process.waitForReadyRead(50);
            m_output += process.readAllStandardOutput();
            m_output += process.readAllStandardError();
            if (m_output.contains(marker))
                return {};
            if (process.state() == QProcess::NotRunning)
                break;
        }

        return QStringLiteral("worker did not emit %1: %2")
                .arg(QString::fromLatin1(marker).trimmed(),
                     QString::fromLocal8Bit(m_output));
    }

    bool waitForExit(int timeoutMs)
    {
        return process.waitForFinished(timeoutMs);
    }

    void terminate()
    {
        if (process.state() == QProcess::NotRunning)
            return;

        process.terminate();
        if (!process.waitForFinished(2000)) {
            process.kill();
            process.waitForFinished(2000);
        }
    }

    QProcess &instance() { return process; }

    static QString applicationName;

  private:
    QProcess process;
    QByteArray m_output;
};

QString WorkerProcess::applicationName;

class TestSingleApplication : public QObject
{
    Q_OBJECT

  private slots:
    void distinctApplicationIdUserDataStartsTwoPrimaries();
    void emptyDisplayKeepsSingleInstanceIdentity();
    void killedPrimaryIsReplaced();
};

void TestSingleApplication::distinctApplicationIdUserDataStartsTwoPrimaries()
{
    WorkerProcess::applicationName =
            QStringLiteral("kfs-singleapplication-test-%1")
                    .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));

    WorkerProcess first(QByteArrayLiteral(":100"));
    WorkerProcess second(QByteArrayLiteral(":101"));

    first.start();
    const QString firstError = first.waitForPrimary();
    QVERIFY2(firstError.isEmpty(), qPrintable(firstError));

    second.start();
    const QString secondError = second.waitForPrimary();
    QVERIFY2(secondError.isEmpty(), qPrintable(secondError));

    QCOMPARE(first.instance().state(), QProcess::Running);
    QCOMPARE(second.instance().state(), QProcess::Running);

    WorkerProcess duplicate(QByteArrayLiteral(":100"));
    duplicate.start();
    QVERIFY(duplicate.instance().waitForStarted(5000));
    QVERIFY2(duplicate.instance().waitForFinished(5000),
             "same DISPLAY worker did not exit");
    QCOMPARE(duplicate.instance().exitStatus(), QProcess::NormalExit);
    QCOMPARE(duplicate.instance().exitCode(), 0);
    QVERIFY(!duplicate.instance().readAllStandardOutput().contains(readyMarker));

    // 次实例退出只说明它没成为 primary；这里还要确认它把启动事件送达了
    // 原实例（primary 侧 slotConnectionEstablished 会发 instanceStarted）。
    const QString notifiedError = first.waitForNotified();
    QVERIFY2(notifiedError.isEmpty(), qPrintable(notifiedError));
}

void TestSingleApplication::emptyDisplayKeepsSingleInstanceIdentity()
{
    // 无 DISPLAY 时没有会话级扩展数据，两个进程仍命中同一实例身份。
    // 这是改造前的行为，用回归用例固定住，避免“按 DISPLAY 隔离”改变空值语义。
    WorkerProcess::applicationName =
            QStringLiteral("kfs-singleapplication-test-%1")
                    .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));

    WorkerProcess first(QByteArrayLiteral(":0"), /*hasDisplay=*/false);
    first.start();
    const QString firstError = first.waitForPrimary();
    QVERIFY2(firstError.isEmpty(), qPrintable(firstError));

    WorkerProcess second(QByteArrayLiteral(":0"), /*hasDisplay=*/false);
    second.start();
    QVERIFY(second.instance().waitForStarted(5000));
    QVERIFY2(second.instance().waitForFinished(5000),
             "no-display worker did not exit");
    QCOMPARE(second.instance().exitStatus(), QProcess::NormalExit);
    QCOMPARE(second.instance().exitCode(), 0);
    QVERIFY(!second.instance().readAllStandardOutput().contains(readyMarker));
}

void TestSingleApplication::killedPrimaryIsReplaced()
{
    WorkerProcess::applicationName =
            QStringLiteral("kfs-singleapplication-crash-%1")
                    .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));

    WorkerProcess first(QByteArrayLiteral(":100"));
    first.start();
    const QString firstError = first.waitForPrimary();
    QVERIFY2(firstError.isEmpty(), qPrintable(firstError));

    // 模拟主实例异常退出：SIGKILL 不执行析构，共享内存块留下；后续启动应清理残块并接管。
    first.instance().kill();
    QVERIFY(first.instance().waitForFinished(5000));
    QCOMPARE(first.instance().exitStatus(), QProcess::CrashExit);

    WorkerProcess replacement(QByteArrayLiteral(":100"));
    replacement.start();
    const QString replacementError = replacement.waitForPrimary();
    QVERIFY2(replacementError.isEmpty(), qPrintable(replacementError));
    QCOMPARE(replacement.instance().state(), QProcess::Running);
}

int runWorkerApplication(int argc, char *argv[])
{
    QCoreApplication::setApplicationName(
                qEnvironmentVariable(applicationNameKey));
    QCoreApplication::setApplicationVersion(QStringLiteral("test"));

    auto app = kfs::createSingleInstanceApplication(argc, argv);
    if (!app->isPrimary())
        return 2;

    QObject::connect(app.get(), &SingleApplication::instanceStarted, []() {
        std::fwrite(notifiedMarker, 1, sizeof(notifiedMarker) - 1, stdout);
        std::fflush(stdout);
    });

    std::fwrite(readyMarker, 1, sizeof(readyMarker) - 1, stdout);
    std::fflush(stdout);
    return app->exec();
}
} // namespace

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsSet(workerMarker))
        return runWorkerApplication(argc, argv);

    QCoreApplication app(argc, argv);
    TestSingleApplication test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_singleapplication.moc"
