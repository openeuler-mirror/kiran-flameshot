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

// 全选后走真实 itemClicked：只取消 Pin，配置与列表勾选保持一致。

#include <QtTest>

#include <QCoreApplication>
#include <QList>
#include <QListWidgetItem>
#include <QMetaType>
#include <QSettings>
#include <QStandardPaths>

#include "src/config/buttonlistview.h"
#include "src/tools/pin/pintool.h"
#include "src/utils/confighandler.h"
#include "src/widgets/capture/capturebutton.h"

class TestPinButtonListView : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void selectAllThenUncheckPinViaItemClicked();
};

void TestPinButtonListView::initTestCase()
{
    QSettings::setDefaultFormat(QSettings::IniFormat);
    qRegisterMetaTypeStreamOperators<QList<int> >("QList<int>");

    QCoreApplication::setOrganizationName(QStringLiteral("Dharkael"));
    QCoreApplication::setApplicationName(
        QStringLiteral("kiran-flameshot-tst-pinbuttonlistview"));

    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    QVERIFY2(home.contains(QStringLiteral("pinbuttonlistview-env")), qPrintable(home));
    QVERIFY2(configDir.contains(QStringLiteral("pinbuttonlistview-env")), qPrintable(configDir));

    ConfigHandler().setDefaults();
}

void TestPinButtonListView::selectAllThenUncheckPinViaItemClicked()
{
    ConfigHandler().setDefaults();

    ButtonListView view;
    view.selectAll();

    const auto iterable = CaptureButton::getIterableButtonTypes();
    QCOMPARE(view.count(), iterable.size());

    const auto allButtons = ConfigHandler().getButtons();
    for (const auto t : iterable) {
        QVERIFY(allButtons.contains(t));
    }
    QVERIFY(allButtons.contains(CaptureButton::TYPE_PIN));

    QListWidgetItem *pinItem = nullptr;
    const QString pinName = PinTool().name();
    for (int i = 0; i < view.count(); ++i) {
        QListWidgetItem *item = view.item(i);
        QCOMPARE(item->checkState(), Qt::Checked);
        if (item->text() == pinName) {
            pinItem = item;
        }
    }
    QVERIFY(pinItem);
    QCOMPARE(pinItem->checkState(), Qt::Checked);

    emit view.itemClicked(pinItem);

    QCOMPARE(pinItem->checkState(), Qt::Unchecked);
    for (int i = 0; i < view.count(); ++i) {
        QListWidgetItem *item = view.item(i);
        if (item == pinItem) {
            continue;
        }
        QCOMPARE(item->checkState(), Qt::Checked);
    }

    const auto after = ConfigHandler().getButtons();
    QVERIFY(!after.contains(CaptureButton::TYPE_PIN));
    for (const auto t : iterable) {
        if (t == CaptureButton::TYPE_PIN) {
            continue;
        }
        QVERIFY(after.contains(t));
    }
}

QTEST_MAIN(TestPinButtonListView)

#include "tst_pinbuttonlistview.moc"
