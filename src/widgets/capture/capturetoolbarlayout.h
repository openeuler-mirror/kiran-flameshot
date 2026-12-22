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

// 截图工具栏的按钮行布局与水平定位。
//
// 工具栏按钮由用户配置决定，数量可变。布局宽度必须容纳全部按钮的最小尺寸，
// 并保持在既有最小宽度之上，避免按钮重叠、被裁切或默认外观发生变化。
// 水平定位需保证工具栏不越出屏幕，并在贴近屏幕边缘时与选区对齐。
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

// 返回工具栏相对选区与屏幕的水平坐标：
// 选区放得下工具栏且贴近屏幕左右边缘时与选区对齐，其余情况以选区中线居中。
inline int horizontalPosition(const QRect &selection, int toolbarWidth, int screenWidth)
{
    const int center = selection.x() + selection.width() / 2;
    const int leftHalf = toolbarWidth / 2;
    const int rightHalf = toolbarWidth - leftHalf;

    if (selection.width() <= toolbarWidth) {
        if (center <= leftHalf) {
            return selection.x();
        }
        if (center >= screenWidth - rightHalf) {
            return selection.x() + selection.width() - toolbarWidth;
        }
    }
    return center - leftHalf;
}

}  // namespace CaptureToolbarLayout
