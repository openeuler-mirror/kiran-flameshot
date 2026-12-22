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

#include "filenamehandler.h"
#include "src/utils/confighandler.h"
#include "filenamepattern.h"
#include <ctime>
#include <locale>
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QDebug>

FileNameHandler::FileNameHandler(QObject *parent) : QObject(parent) {
    std::locale::global(std::locale(""));
}

QString FileNameHandler::parsedPattern() {
    return parseFilename(ConfigHandler().filenamePatternValue());
}

QString FileNameHandler::parseFilename(const QString &name) {
    // 模式展开与非法字符清洗见 filenamepattern.h：配置了 filenamePattern
    // 时按 strftime 语义展开，未配置时用默认的 %F_%H-%M。
    return filenameutils::parseFilenamePattern(name, std::time(NULL));
}

QString FileNameHandler::screenshotPath(const QString &directory,
                                        const QString &format) {
    const QString target = directory.isEmpty()
            ? resolveDefaultSaveDirectory(true) : directory;
    if (target.isEmpty()) {
        return QString();
    }
    return filenameutils::uniqueScreenshotPath(target, parsedPattern(), format);
}
// path a images si no existe, add numeration
void FileNameHandler::setPattern(const QString &pattern) {
    ConfigHandler().setFilenamePattern(pattern);
}

QString FileNameHandler::resolveDefaultSaveDirectory(bool create) {
    // 仅「已存在且可写」才算可用；不存在留给后续 mkpath，避免误判
    auto usableExisting = [](const QString &dir) -> bool {
        return !dir.isEmpty()
                && QDir(dir).exists()
                && QFileInfo(dir).isWritable();
    };

    QString directory = ConfigHandler().savePathValue();
    if (!usableExisting(directory)) {
        directory = QStandardPaths::writableLocation(
                    QStandardPaths::PicturesLocation);
    }
    // 空路径、或已存在但不可写 → Home；尚不存在则保留，交给下方 mkpath
    // （exists&&!writable：避免把不可写目录当落盘目标，又别把「待创建」误跳过）
    if (directory.isEmpty()
            || (QDir(directory).exists() && !QFileInfo(directory).isWritable())) {
        directory = QStandardPaths::writableLocation(
                    QStandardPaths::HomeLocation);
    }

    if (directory.isEmpty()) {
        return QString();
    }

    if (create) {
        if (!QDir().mkpath(directory) || !QFileInfo(directory).isWritable()) {
            qWarning() << "Failed to create or use save directory:" << directory;
            return QString();
        }
    } else if (!usableExisting(directory)) {
        return QString();
    }

    return directory;
}
