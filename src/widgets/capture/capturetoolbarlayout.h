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

// 截图工具栏的按钮行布局与定位。
//
// 工具栏按钮由用户配置决定，数量可变。布局宽度必须容纳全部按钮的最小尺寸，
// 并保持在既有最小宽度之上，避免按钮重叠、被裁切或默认外观发生变化。
// 定位需保证工具栏不越出目标屏幕，并在贴近屏幕边缘时与选区对齐。
// CaptureWidget 与回归测试共用本文件的实现。

#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QRect>
#include <QWidget>
#include <QtGlobal>

namespace CaptureToolbarLayout
{

// 最小宽度维持既有默认外观；高度与槽位间距保持既有工具栏尺寸。
constexpr int kMinimumWidth = 530;
constexpr int kHeight = 30;
constexpr int kSlotSpacing = 9;

// 创建工具栏布局：无边距、无项间距，开头留出第一个按钮前的空隙。
inline QHBoxLayout *createLayout()
{
    QHBoxLayout *layout = new QHBoxLayout;
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addSpacing(kSlotSpacing);
    return layout;
}

// 追加一个按钮槽位；保存选项按钮前再插入与按钮等高的分隔线。
inline void appendButton(QHBoxLayout *layout, QWidget *button, bool withSeparator)
{
    if (withSeparator) {
        QLabel *separator = new QLabel;
        separator->setFixedSize(1, 20);
        separator->setStyleSheet(QStringLiteral(
            "QLabel{border: 1px solid rgb(199,199,199);}"));
        layout->addSpacing(kSlotSpacing);
        layout->addWidget(separator);
    }
    layout->addSpacing(kSlotSpacing);
    layout->addWidget(button);
}

// 返回工具栏宽度：不小于既有最小宽度，同时容纳布局的最小宽度。
inline int widthFor(const QLayout &layout)
{
    return qMax(kMinimumWidth, layout.minimumSize().width());
}

// 选区和目标屏幕均为截图窗口坐标。跨屏选区仍按完整选区居中，再限制到目标屏。
inline QPoint position(const QRect &selection, int toolbarWidth, const QRect &screen)
{
    const int center = selection.x() + selection.width() / 2;
    const int leftHalf = toolbarWidth / 2;
    const int rightHalf = toolbarWidth - leftHalf;
    const int screenEnd = screen.x() + screen.width();
    int x = center - leftHalf;
    int aboveLimit = 220;
    if (selection.width() <= toolbarWidth) {
        if (center <= screen.x() + leftHalf) {
            x = selection.x();
        } else if (center >= screenEnd - rightHalf) {
            x = selection.x() + selection.width() - toolbarWidth;
            aboveLimit = 265;  // 沿用右对齐时的选区高度阈值。
        }
    }

    const int bottom = selection.y() + selection.height();
    const int screenBottom = screen.y() + screen.height();
    int y = bottom + 2;
    if (bottom >= screenBottom - 100) {
        y = (selection.height() <= aboveLimit ? selection.y() : bottom) - 35;
    }

    // 工具栏放不下时优先保留左上角。
    return QPoint(qBound(screen.x(), x, qMax(screen.x(), screenEnd - toolbarWidth)),
                  qBound(screen.y(), y, qMax(screen.y(), screenBottom - kHeight)));
}

}  // namespace CaptureToolbarLayout
