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

#pragma once

#include "src/utils/filenamepattern.h"

#include <QObject>

class FileNameHandler : public QObject {
    Q_OBJECT
public:
    explicit FileNameHandler(QObject *parent = nullptr);

    QString parsedPattern();
    QString parseFilename(const QString &name);
    // 落盘路径的统一出口：目录 + 文件名模式 + 扩展名 + 查重一次算完。
    // directory 为空时回退到 resolveDefaultSaveDirectory(true)；
    // format 为空按 png 处理；目录不可用时返回空串。
    QString screenshotPath(const QString &directory, const QString &format);
    // 裸 full/screen 等无 -p 时的默认落盘目录：savePath → Pictures → Home；
    // create 时 mkpath，失败返回空串
    QString resolveDefaultSaveDirectory(bool create = true);

    // 与 filenameutils::kMaxPatternCharacters 共用同一常量，避免两处漂移。
    static const int MAX_CHARACTERS = filenameutils::kMaxPatternCharacters;

public slots:
    void setPattern(const QString &pattern);
};
