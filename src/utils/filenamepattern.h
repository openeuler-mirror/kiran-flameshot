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

#pragma once

#include <QString>
#include <ctime>

namespace filenameutils {

// 用户配置中文件名模式的输入上限（字符数），配置界面也引用该常量。
// 内部展开缓冲按 UTF-8 最大 4 字节/字符预留（280 内容字节 + NUL），
// 保证 70 个 ASCII 或中文字符输入都能正常展开，不会误回退到默认模式。
constexpr int kMaxPatternCharacters = 70;

// 把用户配置的文件名模式（strftime 格式）展开成实际文件名。
//
// pattern 为空时使用默认模式；展开结果里的 '/' 与 ':' 会替换成文件系统
// 安全的字符（U+2044 分数斜杠与 '-'）。展开失败（模式过长等）时回退到
// 默认模式，仍失败则返回空串，由调用方决定如何处理。
QString parseFilenamePattern(const QString &pattern, std::time_t now);

// 默认文件名模式，等价于上游的 %F_%H-%M（2026-10-24_20-05）。
QString defaultFilenamePattern();

// 扩展名白名单归一：png → png，jpg/jpeg → jpg，bmp → bmp，其余（含空）→ png。
// 比较前统一转小写，避免配置里出现 PNG/JPEG 时两条落盘路径得到不同后缀。
QString normalizedFormatSuffix(const QString &format);

// 补全保存路径的扩展名：已带受支持的图片后缀（.png/.bmp/.jpg/.jpeg，大小写
// 不敏感）时原样返回，否则追加 "." + normalizedFormatSuffix(format)。
// 空路径原样返回，由调用方决定如何处理。
QString ensureFormatSuffix(const QString &path, const QString &format);

// 在 directory 下为 stem 找不冲突的完整路径：补上 .suffix 扩展名，
// 同名文件已存在时追加 _1、_2……
//
// 查重按归一后的真实扩展名进行。旧实现写死 .png，配置 jpg/bmp 时会误判：
// 要么覆盖已存在的同名文件，要么凭空加出 _1。directory 或 stem 为空时返回空串。
QString uniqueScreenshotPath(const QString &directory, const QString &stem,
                             const QString &format = QString());

} // namespace filenameutils
