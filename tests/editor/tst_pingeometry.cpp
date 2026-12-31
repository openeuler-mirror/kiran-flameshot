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

// Pin 几何与缩放下限：设备像素选区 → 逻辑内容矩形，以及缩放 clamp 下限。

#include <QtTest>

#include "src/tools/pin/pingeometry.h"

class TestPinGeometry : public QObject
{
    Q_OBJECT

private slots:
    void dpr1NoOffset();
    void dpr2RoundsAndOffsets();
    void nonPositiveDprTreatedAsOne();
    void keepsNegativeOrigin();
    void thinStripLowerBoundIsOne();
    void largeShortSideLowerBound();
    void tinyClampLoLeHi();
};

void TestPinGeometry::dpr1NoOffset()
{
    const QRect selection(10, 20, 100, 200);
    QCOMPARE(pin::pinContentRect(selection, 1.0, QPoint(0, 0)), QRect(10, 20, 100, 200));
}

void TestPinGeometry::dpr2RoundsAndOffsets()
{
    const QRect selection(11, 21, 101, 201);
    const QPoint offset(5, 10);
    const QRect r = pin::pinContentRect(selection, 2.0, offset);
    QCOMPARE(r.x(), qRound(selection.x() / 2.0) + offset.x());
    QCOMPARE(r.y(), qRound(selection.y() / 2.0) + offset.y());
    QCOMPARE(r.width(), qRound(selection.width() / 2.0));
    QCOMPARE(r.height(), qRound(selection.height() / 2.0));
}

void TestPinGeometry::nonPositiveDprTreatedAsOne()
{
    const QRect selection(10, 20, 100, 200);
    const QRect expected(10, 20, 100, 200);
    QCOMPARE(pin::pinContentRect(selection, 0.0, QPoint(0, 0)), expected);
    QCOMPARE(pin::pinContentRect(selection, -2.0, QPoint(0, 0)), expected);
}

void TestPinGeometry::keepsNegativeOrigin()
{
    const QRect selection(-100, -50, 200, 100);
    QCOMPARE(pin::pinContentRect(selection, 1.0, QPoint(0, 0)), selection);
}

void TestPinGeometry::thinStripLowerBoundIsOne()
{
    // 短边 20 < pin::kPinMinContentSide(50) → 下限为 1，不能再缩小。
    const qreal lo = pin::pinScaleLowerBound(QSize(1000, 20));
    QCOMPARE(lo, 1.0);
}

void TestPinGeometry::largeShortSideLowerBound()
{
    const qreal lo = pin::pinScaleLowerBound(QSize(1000, 500));
    QCOMPARE(lo, 0.1);
}

void TestPinGeometry::tinyClampLoLeHi()
{
    const QSize tiny(1, 1);
    const qreal lo = pin::pinScaleLowerBound(tiny);
    QVERIFY(lo <= pin::kPinMaxScale);
    QCOMPARE(pin::pinClampScale(0.001, tiny), lo);
    QCOMPARE(pin::pinClampScale(100.0, tiny), pin::kPinMaxScale);
}

QTEST_APPLESS_MAIN(TestPinGeometry)
#include "tst_pingeometry.moc"
