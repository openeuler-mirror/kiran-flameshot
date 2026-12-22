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

// 落盘主路径：FileNameHandler::screenshotPath 的目录回退、查重与扩展名归一，
// 以及 ScreenshotSaver::saveToFilesystem 在写入失败时的返回值。
//
// 测试进程由 CTest ENVIRONMENT 注入临时 HOME / XDG_CONFIG_HOME / XDG_DATA_HOME /
// XDG_CACHE_HOME，因此不会读写真实用户目录；QSettings 也随之隔离到临时配置目录。

#include <QtTest>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPixmap>
#include <QSettings>
#include <QStandardPaths>

#include <unistd.h>

#include "src/utils/confighandler.h"

// 测试只覆盖文件名与落盘路径，不链接工具栏按钮实现（该实现到 Pin 提交才拆出）。
// ConfigHandler 只在 buttons 配置存在时才会调用这两个符号，本测试不触及，故提供占位。
QVector<CaptureButton::ButtonType> CaptureButton::getIterableButtonTypes()
{
    return {};
}

int CaptureButton::getPriorityByButton(CaptureButton::ButtonType)
{
    return 0;
}
#include "src/utils/filenamehandler.h"
#include "src/utils/screenshotsaver.h"

class TestFileNameHandler : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void explicitDirectoryBuildsPath();
    void deduplicatesByRealExtension();
    void formatsAliasToJpgSuffix();
    void defaultDirectoryFallsBackToPictures();
    void defaultDirectoryFallsBackToHome();
    void unwritableHomeYieldsEmptyPath();
    void saveToFilesystemEmptyPathSavesResolvedDirectory();
    void saveToFilesystemFailsOnUnwritableTarget();
};

namespace {

// 清掉配置项，保证每个用例从确定的默认状态开始。
void resetConfig(const QString &pattern)
{
    ConfigHandler config;
    config.setSavePath(QString());
    config.setFilenamePattern(pattern);
    config.setDesktopNotification(false);
}

bool removeTree(const QString &path)
{
    QDir dir(path);
    return !dir.exists() || dir.removeRecursively();
}

} // namespace

void TestFileNameHandler::initTestCase()
{
    // ConfigHandler 在构造后才调用 setDefaultFormat：若进程内首个实例用 Native
    // 格式，而后续实例用 Ini 格式，两者会读写不同文件。测试进程开始时先固定
    // 默认格式，保证所有实例落到同一份配置。
    QSettings::setDefaultFormat(QSettings::IniFormat);
    // 断言测试确实跑在 CTest 注入的临时 HOME 下，避免误触真实目录。
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    QVERIFY2(!home.isEmpty(), "HOME 未设置，无法验证目录回退");
    QVERIFY2(home.contains(QStringLiteral("filenamehandler-env")),
             qPrintable(QStringLiteral("测试 HOME 不在临时根下: %1").arg(home)));
}

void TestFileNameHandler::explicitDirectoryBuildsPath()
{
    resetConfig(QStringLiteral("shot"));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString path = FileNameHandler().screenshotPath(dir.path(),
                                                          QStringLiteral("png"));
    QCOMPARE(path, dir.filePath(QStringLiteral("shot.png")));
}

void TestFileNameHandler::deduplicatesByRealExtension()
{
    resetConfig(QStringLiteral("shot"));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile existing(dir.filePath(QStringLiteral("shot.jpg")));
    QVERIFY(existing.open(QIODevice::WriteOnly));
    existing.close();

    const QString path = FileNameHandler().screenshotPath(dir.path(),
                                                          QStringLiteral("jpg"));
    QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("shot_1.jpg"));
}

void TestFileNameHandler::formatsAliasToJpgSuffix()
{
    resetConfig(QStringLiteral("shot"));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString path = FileNameHandler().screenshotPath(dir.path(),
                                                          QStringLiteral("JPEG"));
    QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("shot.jpg"));
}

void TestFileNameHandler::defaultDirectoryFallsBackToPictures()
{
    resetConfig(QStringLiteral("shot"));
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    QVERIFY(!pictures.isEmpty());
    QVERIFY(removeTree(pictures));
    QVERIFY(QDir().mkpath(pictures));

    const QString path = FileNameHandler().screenshotPath(QString(),
                                                          QStringLiteral("png"));
    QCOMPARE(QFileInfo(path).absolutePath(), pictures);
}

void TestFileNameHandler::defaultDirectoryFallsBackToHome()
{
    resetConfig(QStringLiteral("shot"));
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    QVERIFY(removeTree(pictures));
    // 目录存在但不可写 → 回退到 Home。
    QVERIFY(QDir().mkpath(pictures));
    QVERIFY(QFile::setPermissions(pictures,
                                  QFileDevice::ReadOwner | QFileDevice::ExeOwner));

    const QString path = FileNameHandler().screenshotPath(QString(),
                                                          QStringLiteral("png"));
    QCOMPARE(QFileInfo(path).absolutePath(), home);

    QVERIFY(QFile::setPermissions(pictures,
                                  QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                  | QFileDevice::ExeOwner));
    QVERIFY(removeTree(pictures));
}

void TestFileNameHandler::unwritableHomeYieldsEmptyPath()
{
    if (::geteuid() == 0) {
        QSKIP("root 不受权限位限制，无法构造 mkpath 失败");
    }

    resetConfig(QStringLiteral("shot"));
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    QVERIFY(removeTree(pictures));
    QVERIFY(QFile::setPermissions(home,
                                  QFileDevice::ReadOwner | QFileDevice::ExeOwner));

    const QString path = FileNameHandler().screenshotPath(QString(),
                                                          QStringLiteral("png"));
    QCOMPARE(path, QString());

    QVERIFY(QFile::setPermissions(home,
                                  QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                  | QFileDevice::ExeOwner));
}

void TestFileNameHandler::saveToFilesystemEmptyPathSavesResolvedDirectory()
{
    resetConfig(QStringLiteral("shot"));
    QTemporaryDir previousDir;
    QVERIFY(previousDir.isValid());
    ConfigHandler().setSavePath(previousDir.path());

    const QString expected = FileNameHandler().screenshotPath(QString(),
                                                              QStringLiteral("png"));
    QVERIFY(!expected.isEmpty());

    QPixmap pixmap(8, 8);
    pixmap.fill(Qt::green);
    const bool ok = ScreenshotSaver().saveToFilesystem(pixmap, QString(),
                                                       QStringLiteral("png"));
    QCOMPARE(ok, true);
    QVERIFY(QFile::exists(expected));
    QCOMPARE(ConfigHandler().savePathValue(), QFileInfo(expected).absolutePath());
    QVERIFY(!ConfigHandler().savePathValue().isEmpty());
    QVERIFY(QFile::remove(expected));
}

void TestFileNameHandler::saveToFilesystemFailsOnUnwritableTarget()
{
    if (::geteuid() == 0) {
        QSKIP("root 不受权限位限制，无法构造写入失败");
    }

    resetConfig(QStringLiteral("shot"));
    QTemporaryDir sentinelDir;
    QVERIFY(sentinelDir.isValid());
    ConfigHandler().setSavePath(sentinelDir.path());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QFile::setPermissions(dir.path(),
                                  QFileDevice::ReadOwner | QFileDevice::ExeOwner));

    QPixmap pixmap(8, 8);
    pixmap.fill(Qt::red);
    const bool ok = ScreenshotSaver().saveToFilesystem(pixmap, dir.path(),
                                                       QStringLiteral("png"));
    QCOMPARE(ok, false);
    QCOMPARE(ConfigHandler().savePathValue(), sentinelDir.path());

    QVERIFY(QFile::setPermissions(dir.path(),
                                  QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                  | QFileDevice::ExeOwner));
}

QTEST_MAIN(TestFileNameHandler)
#include "tst_filenamehandler.moc"
