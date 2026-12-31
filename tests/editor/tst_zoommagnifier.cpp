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

// ZoomMagnifier 测试，分两层：
//   - 边缘翻转与裁剪区域是纯几何运算，直接断言返回值；
//   - 绘制结果必须驱动真实控件，这里把真实 ZoomMagnifier 渲染到 QImage。
//
// 控件在构造期取一次整屏快照，因此 main 在 QApplication 之前准备隔离 Xvfb。
// 缺少 Xvfb 或 xauth 时返回 77，由 CTest 记为 Skipped。

#include <QtTest>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QScreen>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "isolatedx11display.h"
#include "testenvironment.h"

#include "src/widgets/capture/zoommagnifier.h"

namespace {

const QSize kScreen(800, 600);
// 46 / 2；边界判定与裁剪都基于它。
const int kHalf = 23;

bool prepareAuthCallProbe(const KfsTest::TestEnvironment &fixture,
                          QProcessEnvironment *environment, const QString &authCalls,
                          QString *error)
{
    const QString realAuth = QStandardPaths::findExecutable(QStringLiteral("xauth"));
    if (realAuth.isEmpty()) {
        *error = QStringLiteral("xauth executable not found");
        return false;
    }

    const QString wrapper = fixture.path(QStringLiteral("bin/xauth"));
    const QByteArray script =
        "#!/bin/sh\n"
        "printf '%s\\n' \"$*\" >> \"$KFS_XAUTH_LOG\"\n"
        "exec \"$KFS_REAL_XAUTH\" \"$@\"\n";
    if (!KfsTest::writeFile(wrapper, script) ||
        !QFile::setPermissions(wrapper, QFile::ReadOwner | QFile::WriteOwner |
                                            QFile::ExeOwner) ||
        !KfsTest::writeFile(authCalls, {})) {
        *error = QStringLiteral("Failed to prepare xauth call probe");
        return false;
    }

    const QString currentPath = environment->value(QStringLiteral("PATH"));
    environment->insert(QStringLiteral("KFS_REAL_XAUTH"), realAuth);
    environment->insert(QStringLiteral("KFS_XAUTH_LOG"), authCalls);
    environment->insert(
        QStringLiteral("PATH"),
        fixture.path(QStringLiteral("bin")) +
            (currentPath.isEmpty() ? QString() : QLatin1Char(':') + currentPath));
    // QProcess 解析不带路径的命令时使用父进程 PATH，因此在启动显示前同步。
    qputenv("PATH", environment->value(QStringLiteral("PATH")).toLocal8Bit());
    return true;
}

bool verifyOnlyAllocatedAuthEntry(const QProcessEnvironment &environment,
                                  const QString &authCalls, QString *error)
{
    const QByteArray output = KfsTest::readFile(authCalls);
    int entryCount = 0;
    QByteArray lastEntry;
    for (const QByteArray &line : output.split('\n')) {
        if (line.trimmed().isEmpty())
            continue;
        ++entryCount;
        lastEntry = line;
    }

    const QByteArray display = environment.value(QStringLiteral("DISPLAY")).toLatin1();
    const QByteArray expectedCall = " add " + display + " ";
    if (entryCount != 1 || !lastEntry.contains(expectedCall)) {
        *error = QStringLiteral(
                     "Private Xauthority must contain only allocated display %1; "
                     "xauth calls=%2 output=%3")
                     .arg(QString::fromLatin1(display))
                     .arg(entryCount)
                     .arg(QString::fromLatin1(output));
        return false;
    }
    return true;
}

}  // namespace

class TestZoomMagnifier : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    void centerKeepsFullSource();
    void rightEdgeShrinksWidth();
    void leftEdgeShiftsTargetRight();
    void bottomEdgeShrinksHeight();
    void bottomRightCornerShrinksBothSides();
    void rendersRealWidget();
};

void TestZoomMagnifier::initTestCase()
{
    if (QApplication::primaryScreen() == 0) {
        QSKIP("没有可用的屏幕。");
    }
    // Xvfb 应与宿主的 Wayland 会话和 Qt 缩放设置隔离。
    QCOMPARE(qgetenv("XDG_SESSION_TYPE"), QByteArray("x11"));
    QVERIFY(qgetenv("WAYLAND_DISPLAY").isNull());
    QCOMPARE(QApplication::primaryScreen()->devicePixelRatio(), qreal(1));
}

void TestZoomMagnifier::centerKeepsFullSource()
{
    const zoommagnifier::Placement placement =
        zoommagnifier::placementFor(QPoint(400, 300), kScreen);

    QCOMPARE(placement.source, QRect(400 - kHalf, 300 - kHalf, 46, 46));
    QCOMPARE(placement.target, QRect(5, 5, 89, 89));
    QVERIFY(placement.secondClip.isNull());
}

void TestZoomMagnifier::rightEdgeShrinksWidth()
{
    const QPoint center(790, 300);
    const zoommagnifier::Placement placement = zoommagnifier::placementFor(center, kScreen);

    QCOMPARE(placement.source,
             QRect(center.x() - kHalf, center.y() - kHalf,
                   kHalf + kScreen.width() - center.x(), 46));
    // 89 - 2 * (23 + 790 - 800) == 63
    QCOMPARE(placement.target.size(), QSize(63, 89));
    QCOMPARE(placement.target.topLeft(), QPoint(5, 5));
    QVERIFY(placement.secondClip.isNull());
}

void TestZoomMagnifier::leftEdgeShiftsTargetRight()
{
    const QPoint center(10, 300);
    const zoommagnifier::Placement placement = zoommagnifier::placementFor(center, kScreen);

    QCOMPARE(placement.source, QRect(center.x(), center.y() - kHalf, kHalf + center.x(), 46));
    // 89 - (23 - 10) == 76，并且整体右移 2 * (23 - 10) == 26
    QCOMPARE(placement.target, QRect(5 + 26, 5, 76, 89));
    QVERIFY(!placement.secondClip.isNull());
    QCOMPARE(placement.secondClip.width(), 76);
}

void TestZoomMagnifier::bottomEdgeShrinksHeight()
{
    const QPoint center(400, 590);
    const zoommagnifier::Placement placement = zoommagnifier::placementFor(center, kScreen);

    QCOMPARE(placement.source,
             QRect(center.x() - kHalf, center.y() - kHalf,
                   46, kHalf + kScreen.height() - center.y()));
    // 89 - 2 * (23 + 590 - 600) == 63
    QCOMPARE(placement.target.size(), QSize(89, 63));
    QVERIFY(placement.secondClip.isNull());
}

void TestZoomMagnifier::bottomRightCornerShrinksBothSides()
{
    const QPoint center(790, 590);
    const zoommagnifier::Placement placement = zoommagnifier::placementFor(center, kScreen);

    QCOMPARE(placement.source,
             QRect(center.x() - kHalf, center.y() - kHalf,
                   kHalf + kScreen.width() - center.x(),
                   kHalf + kScreen.height() - center.y()));
    QCOMPARE(placement.target.size(), QSize(63, 63));
    QVERIFY(placement.secondClip.isNull());
}

void TestZoomMagnifier::rendersRealWidget()
{
    ZoomMagnifier magnifier;
    QCOMPARE(magnifier.size(), QSize(99, 99));

    magnifier.showMagnifier(QPoint(120, 120));
    QVERIFY(magnifier.isVisible());

    QImage canvas(magnifier.size(), QImage::Format_ARGB32);
    canvas.fill(Qt::transparent);
    magnifier.render(&canvas);

    QCOMPARE(canvas.size(), QSize(99, 99));
    // 放大内容来自真实屏幕快照，因此渲染结果不应是整块透明。
    bool sawPixel = false;
    for (int y = 0; y < canvas.height() && !sawPixel; ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            if (qAlpha(canvas.pixel(x, y)) != 0) {
                sawPixel = true;
                break;
            }
        }
    }
    QVERIFY(sawPixel);
}

namespace {

struct X11TestContext
{
    X11TestContext()
        : directory(QDir::tempPath() + "/kfs-zoommagnifier-XXXXXX"),
          display(directory.path())
    {
    }

    // 按声明逆序销毁：先 QApplication，再显示，最后目录。
    QTemporaryDir directory;
    KfsTest::IsolatedX11Display display;
    std::unique_ptr<QApplication> application;
};

X11TestContext *exitContext = nullptr;

void cleanupX11Test()
{
    // 正常返回与 QtTest 直接 exit 共用一次清理，不使用静态 QApplication。
    X11TestContext *context = exitContext;
    exitContext = nullptr;
    delete context;
}

}  // namespace

int main(int argc, char *argv[])
{
    for (const QString &command : {QStringLiteral("Xvfb"), QStringLiteral("xauth")}) {
        if (QStandardPaths::findExecutable(command).isEmpty()) {
            std::fprintf(stderr, "SKIP: missing %s\n", qPrintable(command));
            return 77;
        }
    }

    std::unique_ptr<X11TestContext> context(new X11TestContext);
    if (!context->directory.isValid()) {
        std::fprintf(stderr, "Failed to create isolated test directory\n");
        return 1;
    }
    KfsTest::TestEnvironment fixture(context->directory.path());
    QString error;
    if (!fixture.createDirectories({"bin", "home", "config", "cache", "data", "runtime"},
                                   &error)) {
        std::fprintf(stderr, "%s\n", qPrintable(error));
        return 1;
    }
    if (!QFile::setPermissions(fixture.path("runtime"),
                              QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        std::fprintf(stderr, "Failed to set isolated runtime permissions\n");
        return 1;
    }

    QProcessEnvironment environment = fixture.processEnvironment();
    // 认证调用必须只针对自动分配到的显示号，防止写死 :0 的占位项回归。
    const QString authCalls = fixture.path("xauth-calls.log");
    if (!prepareAuthCallProbe(fixture, &environment, authCalls, &error)) {
        std::fprintf(stderr, "%s\n", qPrintable(error));
        return 1;
    }
    // 纯 GUI 测试不需要总线；显式地址阻止 Qt 插件通过 dbus-launch 自动拉起总线。
    environment.insert("DBUS_SESSION_BUS_ADDRESS", "unix:path=" + fixture.path("no-session-bus"));
    if (!context->display.start(&environment, &error)) {
        const QByteArray diagnostics = KfsTest::readFile(fixture.path("xvfb.err"));
        std::fprintf(stderr, "%s\n%s", qPrintable(error), diagnostics.constData());
        return 1;
    }
    if (!verifyOnlyAllocatedAuthEntry(environment, authCalls, &error)) {
        std::fprintf(stderr, "%s\n", qPrintable(error));
        return 1;
    }

    // processEnvironment 返回子进程环境；此处必须同时应用删除项和新增项。
    const QProcessEnvironment inherited = QProcessEnvironment::systemEnvironment();
    for (const QString &name : inherited.keys())
        if (!environment.contains(name))
            qunsetenv(name.toLocal8Bit().constData());
    for (const QString &name : environment.keys())
        qputenv(name.toLocal8Bit().constData(), environment.value(name).toLocal8Bit());

    context->application.reset(new QApplication(argc, argv));
    context->application->setAttribute(Qt::AA_Use96Dpi, true);
    QTEST_DISABLE_KEYPAD_NAVIGATION
    // QtTest 的枚举、帮助、非法参数等分支会直接 exit；在 Qt 初始化之后注册，
    // 确保退出回调先于相关 Qt 静态资源的销毁执行。
    if (std::atexit(cleanupX11Test) != 0) {
        std::fprintf(stderr, "Failed to register isolated test cleanup\n");
        return 1;
    }
    exitContext = context.release();

    int result;
    {
        TestZoomMagnifier test;
#ifdef QTEST_SET_MAIN_SOURCE_PATH
        QTEST_SET_MAIN_SOURCE_PATH
#endif
        result = QTest::qExec(&test, argc, argv);
    }
    cleanupX11Test();
    return result;
}

#include "tst_zoommagnifier.moc"
