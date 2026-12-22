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

// 截取目标选择：激活窗口优先，其次窗口栈里自顶向下的第一个合法窗口。
//
// 这里只测纯选择逻辑（顺序、跳过非法项、全部非法时返回 0）；
// 窗口"是否合法"由调用方注入，X11 下的具体判断不属于本测试。

#include <QtTest>

#include "src/utils/windowselection.h"

#include <QSet>

#include <functional>

namespace {

using WindowId = quint32;

// 用合法窗口集合构造判定函数，模拟 X11 侧的 isValidCaptureTarget。
std::function<bool(WindowId)> validOnly(const QSet<WindowId> &valid)
{
    return [valid](WindowId id) { return valid.contains(id); };
}

} // namespace

class TestWindowSelection : public QObject
{
    Q_OBJECT

private slots:
    void prefersActiveWindow();
    void fallsBackToTopmostValidWindow();
    void skipsInvalidTopmostWindows();
    void returnsNoneWhenNothingIsValid();
    void handlesEmptyStacking();
    void treatsNoneActiveWindowAsNoActive();
    void skipsNoneEntriesInStacking();
};

void TestWindowSelection::prefersActiveWindow()
{
    const QVector<WindowId> stacking = { 1, 2 };
    QCOMPARE(windowselection::pickCaptureWindow<WindowId>(7, stacking, validOnly({ 1, 2, 7 })), WindowId(7));
}

void TestWindowSelection::fallsBackToTopmostValidWindow()
{
    // 栈按 _NET_CLIENT_LIST_STACKING 的顺序（自底向上）：3 最顶层。
    const QVector<WindowId> stacking = { 1, 2, 3 };
    QCOMPARE(windowselection::pickCaptureWindow<WindowId>(99, stacking, validOnly({ 1, 2 })), WindowId(2));
}

void TestWindowSelection::skipsInvalidTopmostWindows()
{
    const QVector<WindowId> stacking = { 10, 20, 30, 40 };
    QCOMPARE(windowselection::pickCaptureWindow<WindowId>(99, stacking, validOnly({ 10 })), WindowId(10));
}

void TestWindowSelection::returnsNoneWhenNothingIsValid()
{
    const QVector<WindowId> stacking = { 1, 2 };
    QCOMPARE(windowselection::pickCaptureWindow<WindowId>(99, stacking, validOnly({})), WindowId(0));
}

void TestWindowSelection::handlesEmptyStacking()
{
    QCOMPARE(windowselection::pickCaptureWindow<WindowId>(99, QVector<WindowId>(), validOnly({})), WindowId(0));
}

void TestWindowSelection::treatsNoneActiveWindowAsNoActive()
{
    const QVector<WindowId> stacking = { 5 };
    QCOMPARE(windowselection::pickCaptureWindow<WindowId>(0, stacking, validOnly({ 5 })), WindowId(5));
}

void TestWindowSelection::skipsNoneEntriesInStacking()
{
    // 栈里的 0（None）不能被当成合法窗口返回。
    const QVector<WindowId> stacking = { 0, 5 };
    QCOMPARE(windowselection::pickCaptureWindow<WindowId>(0, stacking,
                                        [](WindowId) { return true; }),
             WindowId(5));
}

QTEST_GUILESS_MAIN(TestWindowSelection)

#include "tst_windowselection.moc"
