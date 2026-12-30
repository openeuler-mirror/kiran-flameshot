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

#include "filenamepattern.h"

#include <QFileInfo>

namespace filenameutils {

namespace {

constexpr int kMaxExpandedBytes = 280;

// 展开单个模式；失败（缓冲不足、模式为空等）时返回空串。
QString expandPattern(const QString &pattern, std::time_t now) {
    if (pattern.isEmpty()) {
        return QString();
    }

    const QByteArray format = pattern.toLocal8Bit();
    std::tm local = {};
    localtime_r(&now, &local);

    char buffer[kMaxExpandedBytes + 1] = {0};
    const size_t written = std::strftime(buffer, sizeof(buffer),
                                         format.constData(), &local);
    if (written == 0) {
        return QString();
    }
    return QString::fromLocal8Bit(buffer, static_cast<int>(written));
}

// 文件名里不允许出现路径分隔符和冒号：'/' 换成 U+2044 分数斜杠，
// ':' 换成 '-'。与上游行为保持一致。
QString sanitize(const QString &name) {
    QString result = name;
    result.replace(QLatin1String("/"), QStringLiteral("\u2044"));
    result.replace(QLatin1String(":"), QLatin1String("-"));
    return result;
}

// 用户手输的保存路径可能已经带了扩展名。这里接受与 normalizedFormatSuffix
// 相同的别名集合（png/bmp/jpg/jpeg），否则 foo.jpeg 会被补成 foo.jpeg.jpg。
bool hasImageSuffix(const QString &path) {
    static const char *const kSuffixes[] = { ".png", ".bmp", ".jpg", ".jpeg" };
    for (const char *suffix : kSuffixes) {
        if (path.endsWith(QLatin1String(suffix), Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

} // namespace

QString defaultFilenamePattern() {
    return QStringLiteral("%F_%H-%M");
}

QString parseFilenamePattern(const QString &pattern, std::time_t now) {
    const QString effective = pattern.isEmpty() ? defaultFilenamePattern()
                                                : pattern;

    QString expanded = expandPattern(effective, now);
    if (expanded.isEmpty() && effective != defaultFilenamePattern()) {
        qWarning("Filename pattern expansion failed (limit %d bytes), using default", kMaxExpandedBytes);
        expanded = expandPattern(defaultFilenamePattern(), now);
    }
    return sanitize(expanded);
}

QString normalizedFormatSuffix(const QString &format) {
    const QString normalized = format.trimmed().toLower();
    if (normalized == QLatin1String("jpg")
            || normalized == QLatin1String("jpeg")) {
        return QStringLiteral("jpg");
    }
    if (normalized == QLatin1String("bmp")) {
        return QStringLiteral("bmp");
    }
    return QStringLiteral("png");
}

QString ensureFormatSuffix(const QString &path, const QString &format) {
    if (path.isEmpty() || hasImageSuffix(path)) {
        return path;
    }
    return path + QLatin1Char('.') + normalizedFormatSuffix(format);
}

QString uniqueScreenshotPath(const QString &directory, const QString &stem,
                             const QString &format) {
    if (directory.isEmpty() || stem.isEmpty()) {
        return QString();
    }

    const QString suffix = normalizedFormatSuffix(format);

    QString dir = directory;
    if (!dir.endsWith(QLatin1Char('/'))) {
        dir += QLatin1Char('/');
    }

    QString name = stem;
    QFileInfo checkFile(dir + name + QLatin1Char('.') + suffix);
    if (checkFile.exists()) {
        name += QLatin1Char('_');
        int i = 1;
        while (true) {
            checkFile.setFile(dir + name + QString::number(i)
                              + QLatin1Char('.') + suffix);
            if (!checkFile.exists()) {
                name += QString::number(i);
                break;
            }
            ++i;
        }
    }
    return dir + name + QLatin1Char('.') + suffix;
}

} // namespace filenameutils
