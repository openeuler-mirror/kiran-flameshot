// Copyright (C) 2026 KylinSec Co., Ltd.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.

// 测试替身：在私有会话总线上冒充 kiran-flameshot 常驻实例。
//
// 用途：验证 CLI 在常驻实例未运行时是否通过阻塞调用触发会话总线激活，并把配置
// 请求送达；同时制造慢启动与不回复两种时序，覆盖客户端等待超时分支。
// 本替身只注册服务名与对象路径，把收到的调用追加到 --log 指定的文件。
//
// 退出码：2 缺少 --log；3 会话总线不可用；4 注册对象失败；5 注册服务名失败；
//         6 打开日志文件失败。

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusContext>
#include <QDBusReply>
#include <QFile>
#include <QStringList>
#include <QTextStream>
#include <QThread>
#include <QTimer>

namespace {

const char *kServiceName = "org.dharkael.Flameshot";
const char *kObjectPath = "/";

class FakeDaemon : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.dharkael.Flameshot")

public:
    FakeDaemon(const QString &logPath, int noReplyMs, QObject *parent = nullptr)
        : QObject(parent)
        , m_logPath(logPath)
        , m_noReplyMs(noReplyMs)
    {
    }

public slots:
    void autostartEnabled(bool enabled)
    {
        appendLine(QStringLiteral("autostart %1").arg(enabled ? 1 : 0));
        if (m_noReplyMs > 0) {
            // 延迟回复并永不发送：客户端会在自己的超时后得到 NoReply，
            // 用于覆盖「未收到 reply」分类；不模拟业务语义。
            setDelayedReply(true);
        }
    }

    // 同一接口上的其它方法：只为让对象完整，不记录。
    void trayIconEnabled(bool) {}
    void openConfig() {}
    void openLauncher() {}

private:
    void appendLine(const QString &line)
    {
        QFile file(m_logPath);
        if (!file.open(QIODevice::Append | QIODevice::WriteOnly)) {
            return;
        }
        QTextStream stream(&file);
        stream << line << '\n';
    }

    QString m_logPath;
    int m_noReplyMs;
};

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QStringList arguments = app.arguments();
    auto intOption = [&arguments](const QString &name) -> int {
        const int index = arguments.indexOf(name);
        if (index < 0 || index + 1 >= arguments.size()) {
            return 0;
        }
        bool ok = false;
        const int value = arguments.at(index + 1).toInt(&ok);
        return ok ? value : 0;
    };

    const int logIndex = arguments.indexOf(QStringLiteral("--log"));
    if (logIndex < 0 || logIndex + 1 >= arguments.size()) {
        return 2;
    }
    const QString logPath = arguments.at(logIndex + 1);
    const int delayRegisterMs = intOption(QStringLiteral("--delay-register"));
    const int noReplyMs = intOption(QStringLiteral("--no-reply"));

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return 3;
    }

    // 慢启动：注册服务名之前等待，制造「激活中但尚未就绪」的窗口。
    if (delayRegisterMs > 0) {
        QThread::msleep(static_cast<unsigned long>(delayRegisterMs));
    }

    FakeDaemon daemon(logPath, noReplyMs);
    if (!bus.registerObject(QLatin1String(kObjectPath), &daemon,
                            QDBusConnection::ExportAllSlots)) {
        return 4;
    }
    if (!bus.registerService(QLatin1String(kServiceName))) {
        return 5;
    }

    // 激活成功的标记行：测试据此确认实例确实由总线拉起。
    QFile marker(logPath);
    if (!marker.open(QIODevice::Append | QIODevice::WriteOnly)) {
        return 6;
    }
    QTextStream(&marker) << "started\n";
    marker.close();

    // 总线退出后随之退出，避免测试结束后残留进程。
    QTimer watchdog;
    QObject::connect(&watchdog, &QTimer::timeout, &app, [&bus, &app]() {
        QDBusConnectionInterface *busIface = bus.interface();
        if (busIface == nullptr) {
            app.quit();
            return;
        }
        const QDBusReply<bool> alive =
                busIface->isServiceRegistered(QStringLiteral("org.freedesktop.DBus"));
        if (!alive.isValid() || !alive.value()) {
            app.quit();
        }
    });
    watchdog.start(200);

    return app.exec();
}

#include "fake-daemon.moc"
