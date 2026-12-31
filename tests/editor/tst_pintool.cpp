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

// PinTool：空选区不关闭；有效选区信号顺序 ADD_EXTERNAL → DONE_OK，并按 pinContentRect + margin 建窗。

#include <QtTest>

#include <QCoreApplication>
#include <QPixmap>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QWidget>

#include "src/tools/capturetool.h"
#include "src/tools/pin/pingeometry.h"
#include "src/tools/pin/pintool.h"
#include "src/tools/pin/pinwidget.h"
#include "src/utils/confighandler.h"

Q_DECLARE_METATYPE(CaptureTool::Request)

class TestPinTool : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void emptySelectionDoesNotClose();
    void validSelectionSignalsAndGeometry();
    void hidpiSelectionMapsToLogicalGeometry();
};

void TestPinTool::initTestCase()
{
    QSettings::setDefaultFormat(QSettings::IniFormat);
    qRegisterMetaType<CaptureTool::Request>("CaptureTool::Request");

    QCoreApplication::setOrganizationName(QStringLiteral("Dharkael"));
    QCoreApplication::setApplicationName(
        QStringLiteral("kiran-flameshot-tst-pintool"));

    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    QVERIFY2(home.contains(QStringLiteral("pintool-env")), qPrintable(home));
    QVERIFY2(configDir.contains(QStringLiteral("pintool-env")), qPrintable(configDir));

    ConfigHandler().setDefaults();
}

void TestPinTool::emptySelectionDoesNotClose()
{
    PinTool tool;
    QSignalSpy spy(&tool, SIGNAL(requestAction(CaptureTool::Request)));
    QVERIFY(spy.isValid());

    CaptureContext empty;
    empty.selection = QRect();
    tool.pressed(empty);
    QCOMPARE(spy.count(), 0);
    QCOMPARE(tool.closeOnButtonPressed(), false);
}

void TestPinTool::validSelectionSignalsAndGeometry()
{
    PinTool tool;
    QSignalSpy spy(&tool, SIGNAL(requestAction(CaptureTool::Request)));
    QVERIFY(spy.isValid());

    CaptureContext ok;
    ok.screenshot = QPixmap(200, 100);
    ok.screenshot.fill(Qt::red);
    ok.screenshot.setDevicePixelRatio(1.0);
    ok.selection = QRect(10, 10, 40, 30);
    ok.widgetOffset = QPoint(5, 5);
    tool.pressed(ok);
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy.at(0).at(0).value<CaptureTool::Request>(),
             CaptureTool::REQ_ADD_EXTERNAL_WIDGETS);
    QCOMPARE(spy.at(1).at(0).value<CaptureTool::Request>(),
             CaptureTool::REQ_CAPTURE_DONE_OK);
    QCOMPARE(tool.closeOnButtonPressed(), true);
    QWidget *w = tool.widget();
    QVERIFY(w);
    const QRect content = pin::pinContentRect(
        ok.selection,
        ok.screenshot.devicePixelRatio(),
        ok.widgetOffset);
    const PinWidget *pin = qobject_cast<PinWidget *>(w);
    QVERIFY(pin);
    const int m = pin->margin();
    QCOMPARE(w->geometry(), content + QMargins(m, m, m, m));
    delete w;
}

// 设备像素选区 + DPR=2：逻辑几何应折半后再叠加控件偏移，别按设备像素直接建窗。
void TestPinTool::hidpiSelectionMapsToLogicalGeometry()
{
    PinTool tool;
    QSignalSpy spy(&tool, SIGNAL(requestAction(CaptureTool::Request)));
    QVERIFY(spy.isValid());

    CaptureContext ctx;
    ctx.screenshot = QPixmap(400, 200);
    ctx.screenshot.fill(Qt::blue);
    ctx.screenshot.setDevicePixelRatio(2.0);
    ctx.selection = QRect(20, 40, 200, 100);   // 设备像素
    ctx.widgetOffset = QPoint(7, 9);
    tool.pressed(ctx);
    QCOMPARE(spy.count(), 2);

    QWidget *w = tool.widget();
    QVERIFY(w);
    const QRect content = pin::pinContentRect(ctx.selection, 2.0, ctx.widgetOffset);
    const PinWidget *pin = qobject_cast<PinWidget *>(w);
    QVERIFY(pin);
    QCOMPARE(content, QRect(qRound(20 / 2.0) + 7, qRound(40 / 2.0) + 9,
                            qRound(200 / 2.0), qRound(100 / 2.0)));
    QCOMPARE(w->geometry(), content + QMargins(pin->margin(), pin->margin(),
                                               pin->margin(), pin->margin()));
    delete w;
}

QTEST_MAIN(TestPinTool)
#include "tst_pintool.moc"
