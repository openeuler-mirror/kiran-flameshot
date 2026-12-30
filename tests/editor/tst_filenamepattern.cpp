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

// 文件名模式展开与落盘路径拼接。
//
// 这里只测纯字符串逻辑（默认模式、字段替换、非法字符、超长回退、
// 扩展名与查重），不读配置、不写文件内容，因此不需要 QPA、X server
// 或 D-Bus。

#include <QtTest>

#include "src/utils/filenamepattern.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <ctime>

namespace {

std::time_t fixedTime()
{
    std::tm tm = {};
    tm.tm_year = 2026 - 1900;
    tm.tm_mon = 9;   // 十月
    tm.tm_mday = 24;
    tm.tm_hour = 20;
    tm.tm_min = 5;
    tm.tm_sec = 27;
    tm.tm_isdst = -1;
    return std::mktime(&tm);
}

std::tm localFields(std::time_t t)
{
    const std::tm *fields = std::localtime(&t);
    return fields ? *fields : std::tm();
}

// 期望值按本机时区从时间戳推出来，测试不绑定时区。
QString expectedDefault(std::time_t t)
{
    return QDateTime::fromMSecsSinceEpoch(qint64(t) * 1000)
            .toString(QStringLiteral("yyyy-MM-dd_HH-mm"));
}

QString twoDigits(int value)
{
    return QString("%1").arg(value, 2, 10, QLatin1Char('0'));
}

} // namespace

class TestFilenamePattern : public QObject
{
    Q_OBJECT

private slots:
    void defaultPatternIsMinutesPrecision();
    void emptyPatternUsesDefault();
    void formatsSingleField();
    void keepsLiteralTextAroundFields();
    void replacesColonsWithDashes();
    void replacesSlashesWithFractionSlash();
    void acceptsSeventyAsciiAndCjkCharacters();
    void fallsBackWhenExpansionExceedsLimit();

    void appendsRequestedExtension();
    void usesPngWhenFormatMissing();
    void usesPngWhenFormatContainsPath();
    void rejectsEmptyStem();
    void rejectsEmptyDirectory();
    void deduplicatesByRealExtension();
    void doesNotDeduplicateAgainstOtherFormat();
    void incrementsUntilFreeName();
    void normalizesFormatAliases();

    void appendsSuffixWhenMissing();
    void keepsJpegSuffixFromUserInput();
    void keepsSupportedSuffixCaseInsensitive();
    void keepsUserProvidedSuffixWhenFormatDiffers();
    void appendsAfterUnsupportedSuffix();
    void leavesEmptyPathEmpty();
};

void TestFilenamePattern::defaultPatternIsMinutesPrecision()
{
    QCOMPARE(filenameutils::defaultFilenamePattern(), QStringLiteral("%F_%H-%M"));
}

void TestFilenamePattern::emptyPatternUsesDefault()
{
    const std::time_t now = fixedTime();
    QCOMPARE(filenameutils::parseFilenamePattern(QString(), now), expectedDefault(now));
}

void TestFilenamePattern::formatsSingleField()
{
    const std::time_t now = fixedTime();
    const std::tm f = localFields(now);
    QCOMPARE(filenameutils::parseFilenamePattern(QStringLiteral("%Y"), now),
             QString::number(f.tm_year + 1900));
}

void TestFilenamePattern::keepsLiteralTextAroundFields()
{
    const std::time_t now = fixedTime();
    const std::tm f = localFields(now);
    QCOMPARE(filenameutils::parseFilenamePattern(QStringLiteral("shot-%m"), now),
             QStringLiteral("shot-") + twoDigits(f.tm_mon + 1));
}

void TestFilenamePattern::replacesColonsWithDashes()
{
    const std::time_t now = fixedTime();
    const std::tm f = localFields(now);
    const QString expected = twoDigits(f.tm_hour) + QLatin1Char('-')
            + twoDigits(f.tm_min) + QLatin1Char('-') + twoDigits(f.tm_sec);
    const QString actual = filenameutils::parseFilenamePattern(QStringLiteral("%H:%M:%S"), now);
    QCOMPARE(actual, expected);
    QVERIFY(!actual.contains(QLatin1Char(':')));
}

void TestFilenamePattern::replacesSlashesWithFractionSlash()
{
    const std::time_t now = fixedTime();
    const QString actual = filenameutils::parseFilenamePattern(QStringLiteral("%F/%H"), now);
    QVERIFY(!actual.contains(QLatin1Char('/')));
    QVERIFY(actual.contains(QStringLiteral("\u2044")));
}

void TestFilenamePattern::acceptsSeventyAsciiAndCjkCharacters()
{
    const std::time_t now = fixedTime();
    const QString ascii70(filenameutils::kMaxPatternCharacters, QLatin1Char('a'));
    QCOMPARE(filenameutils::parseFilenamePattern(ascii70, now), ascii70);

    const QString cjk70(filenameutils::kMaxPatternCharacters, QChar(0x4E2D));
    QCOMPARE(filenameutils::parseFilenamePattern(cjk70, now), cjk70);

    const QString yearPattern = QStringLiteral("%Y").repeated(35);
    const QString expectedYears =
            QString::number(localFields(now).tm_year + 1900).repeated(35);
    QCOMPARE(filenameutils::parseFilenamePattern(yearPattern, now), expectedYears);
}

void TestFilenamePattern::fallsBackWhenExpansionExceedsLimit()
{
    const std::time_t now = fixedTime();
    // 35 个 %c 符合编辑器的 70 字符限制，展开后仍会超过字节上限。
    for (const QString &pattern : {QStringLiteral("%c").repeated(35),
                                   QStringLiteral("%Y").repeated(100)}) {
        QTest::ignoreMessage(QtWarningMsg,
                             "Filename pattern expansion failed (limit 280 bytes), using default");
        QCOMPARE(filenameutils::parseFilenamePattern(pattern, now), expectedDefault(now));
    }
}

void TestFilenamePattern::appendsRequestedExtension()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString path = filenameutils::uniqueScreenshotPath(dir.path(), QStringLiteral("shot"),
                                              QStringLiteral("jpg"));
    QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("shot.jpg"));
}

void TestFilenamePattern::usesPngWhenFormatMissing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString path = filenameutils::uniqueScreenshotPath(dir.path(), QStringLiteral("shot"),
                                              QString());
    QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("shot.png"));
}

void TestFilenamePattern::usesPngWhenFormatContainsPath()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString path = filenameutils::uniqueScreenshotPath(
                dir.path(), QStringLiteral("shot"),
                QStringLiteral("jpg/../../../outside.png"));
    QCOMPARE(path, QDir(dir.path()).filePath(QStringLiteral("shot.png")));
}

void TestFilenamePattern::rejectsEmptyStem()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QCOMPARE(filenameutils::uniqueScreenshotPath(dir.path(), QString(), QStringLiteral("jpg")),
             QString());
}

void TestFilenamePattern::rejectsEmptyDirectory()
{
    QCOMPARE(filenameutils::uniqueScreenshotPath(QString(), QStringLiteral("shot"),
                                                 QStringLiteral("png")),
             QString());
}

void TestFilenamePattern::deduplicatesByRealExtension()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QFile existing(QDir(dir.path()).filePath(QStringLiteral("shot.jpg")));
    QVERIFY(existing.open(QIODevice::WriteOnly));
    existing.close();

    const QString path = filenameutils::uniqueScreenshotPath(dir.path(), QStringLiteral("shot"),
                                              QStringLiteral("jpg"));
    QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("shot_1.jpg"));
}

void TestFilenamePattern::doesNotDeduplicateAgainstOtherFormat()
{
    // 目录里只有同名 .jpg 时，保存 .png 不应被当成重复：
    // 旧实现按固定 .png 查重，这正是覆盖与误加编号的来源。
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QFile existing(QDir(dir.path()).filePath(QStringLiteral("shot.jpg")));
    QVERIFY(existing.open(QIODevice::WriteOnly));
    existing.close();

    const QString path = filenameutils::uniqueScreenshotPath(dir.path(), QStringLiteral("shot"),
                                              QStringLiteral("png"));
    QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("shot.png"));
}

void TestFilenamePattern::incrementsUntilFreeName()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    for (const QString &name : { QStringLiteral("shot.jpg"),
                                 QStringLiteral("shot_1.jpg") }) {
        QFile existing(QDir(dir.path()).filePath(name));
        QVERIFY(existing.open(QIODevice::WriteOnly));
        existing.close();
    }

    const QString path = filenameutils::uniqueScreenshotPath(dir.path(), QStringLiteral("shot"),
                                              QStringLiteral("jpg"));
    QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("shot_2.jpg"));
}

void TestFilenamePattern::normalizesFormatAliases()
{
    // 两条落盘路径（对话框默认名与手输补全）共用同一映射，大小写与别名要一致。
    QCOMPARE(filenameutils::normalizedFormatSuffix(QStringLiteral("png")),
             QStringLiteral("png"));
    QCOMPARE(filenameutils::normalizedFormatSuffix(QStringLiteral("PNG")),
             QStringLiteral("png"));
    QCOMPARE(filenameutils::normalizedFormatSuffix(QStringLiteral("jpg")),
             QStringLiteral("jpg"));
    QCOMPARE(filenameutils::normalizedFormatSuffix(QStringLiteral("JPEG")),
             QStringLiteral("jpg"));
    QCOMPARE(filenameutils::normalizedFormatSuffix(QStringLiteral("bmp")),
             QStringLiteral("bmp"));
    QCOMPARE(filenameutils::normalizedFormatSuffix(QString()),
             QStringLiteral("png"));
}

void TestFilenamePattern::appendsSuffixWhenMissing()
{
    QCOMPARE(filenameutils::ensureFormatSuffix(QStringLiteral("/tmp/foo"),
                                               QStringLiteral("jpg")),
             QStringLiteral("/tmp/foo.jpg"));
}

void TestFilenamePattern::keepsJpegSuffixFromUserInput()
{
    // .jpeg 是合法后缀，不能因为配置格式是 jpg 就再补一个，变成 foo.jpeg.jpg。
    QCOMPARE(filenameutils::ensureFormatSuffix(QStringLiteral("/tmp/foo.jpeg"),
                                               QStringLiteral("jpg")),
             QStringLiteral("/tmp/foo.jpeg"));
}

void TestFilenamePattern::keepsSupportedSuffixCaseInsensitive()
{
    QCOMPARE(filenameutils::ensureFormatSuffix(QStringLiteral("/tmp/foo.JPEG"),
                                               QStringLiteral("bmp")),
             QStringLiteral("/tmp/foo.JPEG"));
}

void TestFilenamePattern::keepsUserProvidedSuffixWhenFormatDiffers()
{
    // 配置格式是 bmp，用户明确写了 .png：尊重用户输入，不改成 .bmp。
    QCOMPARE(filenameutils::ensureFormatSuffix(QStringLiteral("/tmp/foo.png"),
                                               QStringLiteral("bmp")),
             QStringLiteral("/tmp/foo.png"));
}

void TestFilenamePattern::appendsAfterUnsupportedSuffix()
{
    // 不认识的扩展名不当作图片后缀，追加配置格式。
    QCOMPARE(filenameutils::ensureFormatSuffix(QStringLiteral("/tmp/foo.txt"),
                                               QStringLiteral("png")),
             QStringLiteral("/tmp/foo.txt.png"));
}

void TestFilenamePattern::leavesEmptyPathEmpty()
{
    QCOMPARE(filenameutils::ensureFormatSuffix(QString(), QStringLiteral("png")),
             QString());
}

QTEST_GUILESS_MAIN(TestFilenamePattern)
#include "tst_filenamepattern.moc"
