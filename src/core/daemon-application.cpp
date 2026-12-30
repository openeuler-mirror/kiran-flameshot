// Copyright(c) 2017-2019 Alejandro Sirgo Rica & Contributors
//
// This file is part of Flameshot.
//
//     Flameshot is free software: you can redistribute it and/or modify
//     it under the terms of the GNU General Public License as published by
//     the Free Software Foundation, either version 3 of the License, or
//     (at your option) any later version.
//
//     Flameshot is distributed in the hope that it will be useful,
//     but WITHOUT ANY WARRANTY; without even the implied warranty of
//     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//     GNU General Public License for more details.
//
//     You should have received a copy of the GNU General Public License
//     along with Flameshot.  If not, see <http://www.gnu.org/licenses/>.

#include "src/core/daemon-application.h"

#include "singleapplication.h"
#include "src/core/controller.h"
#include "src/core/singleinstance.h"
#include "org_dharkael_flameshotadaptor.h"
#include "src/core/flameshotdbusservice.h"
#include "src/utils/pathinfo.h"

#include <QByteArray>
#include <QDBusConnection>
#include <QDBusError>
#include <QLibraryInfo>
#include <QTranslator>
#include <qt5-log-i.h>

namespace {

void installTranslations(SingleApplication &app, QTranslator &applicationTranslator,
                         QTranslator &qtTranslator)
{
    const QStringList trPaths = PathInfo::translationsPaths();
    KLOG_DEBUG() << "daemon: translation search paths" << trPaths;

    bool applicationTranslationLoaded = false;
    for (const QString &path : trPaths) {
        const bool match = applicationTranslator.load(
            QLocale(), QStringLiteral("Internationalization"),
            QStringLiteral("_"), path);
        if (match) {
            applicationTranslationLoaded = true;
            KLOG_INFO() << "daemon: application translation loaded from" << path;
            break;
        }
    }
    if (!applicationTranslationLoaded) {
        KLOG_WARNING() << "daemon: no application translation found"
                       << "paths=" << trPaths;
    }

    if (qtTranslator.load(
            QLocale::system(), "qt", "_",
            QLibraryInfo::location(QLibraryInfo::TranslationsPath))) {
        KLOG_DEBUG() << "daemon: qt translation loaded";
    } else {
        KLOG_WARNING() << "daemon: qt translation not loaded from"
                       << QLibraryInfo::location(QLibraryInfo::TranslationsPath);
    }

    app.installTranslator(&applicationTranslator);
    app.installTranslator(&qtTranslator);
}

bool registerDbusService(Controller *controller)
{
    QDBusConnection dbus = QDBusConnection::sessionBus();
    if (!dbus.isConnected()) {
        KLOG_ERROR() << "daemon: session bus is not connected" << dbus.lastError().message();
        return false;
    }

    // 服务实现与生成 adaptor 分离：adaptor 由接口 XML 生成，按方法名转发到
    // FlameshotDBusService 的同名槽；registerObject 默认导出 adaptor。
    auto *service = new FlameshotDBusService(controller);
    new FlameshotDBusAdaptor(service);
    KLOG_DEBUG() << "daemon: dbus service and generated adaptor created";

    if (!dbus.registerObject(QStringLiteral("/"), service)) {
        KLOG_ERROR() << "daemon: failed to register dbus object at /"
                     << dbus.lastError().message();
        return false;
    }
    if (!dbus.registerService(QStringLiteral("org.dharkael.Flameshot"))) {
        const QString reason = dbus.lastError().message();
        KLOG_ERROR() << "daemon: failed to register dbus service org.dharkael.Flameshot"
                     << (reason.isEmpty() ? QStringLiteral("service name unavailable") : reason);
        return false;
    }
    KLOG_INFO() << "daemon: dbus service registered" << "org.dharkael.Flameshot";
    return true;
}

}

int runDaemonApplication(int argc, char *argv[])
{
    // 单实例身份包含 DISPLAY：本地桌面与独立 VNC 会话各有一个 daemon。
    // 等价写法（:0 / :0.0）由 DisplayManager 统一传导，这里不做规范化。
    auto app = kfs::createSingleInstanceApplication(argc, argv);

    const QByteArray display = kfs::displayInstanceUserData();
    const QString displayName = display.isEmpty()
            ? QStringLiteral("<unset>")
            : QString::fromLocal8Bit(display);
    KLOG_INFO() << "daemon: single instance state"
                << "primary=" << app->isPrimary()
                << "secondary=" << app->isSecondary()
                << "display=" << displayName;

    // installTranslator 只保存指针，翻译对象必须活到 app.exec() 返回。
    QTranslator applicationTranslator;
    QTranslator qtTranslator;
    installTranslations(*app, applicationTranslator, qtTranslator);

    app->setAttribute(Qt::AA_DontCreateNativeWidgetSiblings, true);
    app->setApplicationName(QStringLiteral("kiran-flameshot"));
    app->setOrganizationName(QStringLiteral("Dharkael"));
    KLOG_DEBUG() << "daemon: application identity"
                 << app->applicationName() << app->organizationName();

    Controller *controller = Controller::getInstance();
    if (!registerDbusService(controller)) {
        return 1;
    }

    // 导出信号必须在 D-Bus 接口注册后连接，否则会阻塞到导出结束。
    controller->enableExports();
    KLOG_DEBUG() << "daemon: capture exports enabled, entering event loop";

    const int exitCode = app->exec();
    KLOG_INFO() << "daemon: event loop exited with code" << exitCode;
    return exitCode;
}
