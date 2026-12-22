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

#include <QPoint>
#include <QRect>
#include <QSize>
#include <QtGlobal>

namespace pin {

constexpr qreal kPinScaleStep = 1.05;
constexpr int kPinMinContentSide = 50;
constexpr qreal kPinMaxScale = 2.0;

inline QRect pinContentRect(const QRect &selectionDevicePx,
                            qreal sourceDpr,
                            const QPoint &widgetOffset)
{
    const qreal dpr = sourceDpr > 0 ? sourceDpr : 1.0;
    return QRect(
        qRound(selectionDevicePx.x() / dpr) + widgetOffset.x(),
        qRound(selectionDevicePx.y() / dpr) + widgetOffset.y(),
        qRound(selectionDevicePx.width() / dpr),
        qRound(selectionDevicePx.height() / dpr));
}

inline qreal pinScaleLowerBound(const QSize &contentSize)
{
    const int shortSide = qMax(1, qMin(contentSize.width(), contentSize.height()));
    return qreal(qMin(kPinMinContentSide, shortSide)) / shortSide;
}

inline qreal pinClampScale(qreal scale, const QSize &contentSize)
{
    return qBound(pinScaleLowerBound(contentSize), scale, kPinMaxScale);
}

} // namespace pin
