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

// 按钮排序表与默认配置。只链接 order 表和 ConfigHandler，不链接 ToolFactory。

#include <QtTest>

#include <QCoreApplication>
#include <QList>
#include <QMetaType>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>

#include "src/utils/confighandler.h"
#include "src/widgets/capture/capturebutton.h"

class TestPinButtons : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void iterableContainsPinOnce();
    void pinPriorityBeforeSaveOption();
    void defaultButtonsIncludePinWhenUnset();
    void migratesSavedButtonsOnce();
    void keepsExistingPinOnMigration();
    void setAllTheButtonsIncludesPin();
    void unknownButtonFallsBackAfterKnownButtons();
};

void TestPinButtons::initTestCase()
{
    QSettings::setDefaultFormat(QSettings::IniFormat);
    qRegisterMetaTypeStreamOperators<QList<int> >("QList<int>");

    QCoreApplication::setOrganizationName(QStringLiteral("Dharkael"));
    QCoreApplication::setApplicationName(
        QStringLiteral("kiran-flameshot-tst-pinbuttons"));

    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    QVERIFY2(home.contains(QStringLiteral("pinbuttons-env")), qPrintable(home));
    QVERIFY2(configDir.contains(QStringLiteral("pinbuttons-env")), qPrintable(configDir));

    ConfigHandler().setDefaults();
}

void TestPinButtons::iterableContainsPinOnce()
{
    const auto types = CaptureButton::getIterableButtonTypes();
    QCOMPARE(types.count(CaptureButton::TYPE_PIN), 1);
    QVERIFY(!types.contains(CaptureButton::TYPE_COPY));
    QVERIFY(!types.contains(CaptureButton::TYPE_REDO));
    QVERIFY(!types.contains(CaptureButton::TYPE_IMAGEUPLOADER));
}

void TestPinButtons::pinPriorityBeforeSaveOption()
{
    const auto types = CaptureButton::getIterableButtonTypes();
    const QVector<CaptureButton::ButtonType> expected = {
        CaptureButton::TYPE_PENCIL,
        CaptureButton::TYPE_DRAWER,
        CaptureButton::TYPE_ARROW,
        CaptureButton::TYPE_SELECTION,
        CaptureButton::TYPE_RECTANGLE,
        CaptureButton::TYPE_CIRCLE,
        CaptureButton::TYPE_MARKER,
        CaptureButton::TYPE_TEXT,
        CaptureButton::TYPE_BLUR,
        CaptureButton::TYPE_UNDO,
        CaptureButton::TYPE_PIN,
        CaptureButton::TYPE_SAVEOPTION,
        CaptureButton::TYPE_EXIT,
        CaptureButton::TYPE_SAVE,
    };
    QCOMPARE(types.size(), expected.size());
    for (int i = 0; i < expected.size(); ++i) {
        QCOMPARE(int(types.at(i)), int(expected.at(i)));
        QCOMPARE(CaptureButton::getPriorityByButton(types.at(i)), i);
    }

    const int pinIdx = types.indexOf(CaptureButton::TYPE_PIN);
    const int optIdx = types.indexOf(CaptureButton::TYPE_SAVEOPTION);
    QVERIFY(pinIdx >= 0);
    QVERIFY(optIdx >= 0);
    QVERIFY(pinIdx < optIdx);

    QSet<int> priorities;
    for (const auto t : types) {
        const int p = CaptureButton::getPriorityByButton(t);
        QVERIFY2(!priorities.contains(p), "button priority must be unique");
        priorities.insert(p);
    }
}

void TestPinButtons::defaultButtonsIncludePinWhenUnset()
{
    ConfigHandler().setDefaults();
    const auto buttons = ConfigHandler().getButtons();
    QVERIFY(buttons.contains(CaptureButton::TYPE_PIN));
    QVERIFY(!QSettings().contains("buttons"));
    QVERIFY(!QSettings().contains("pinButtonMigrated"));
}

void TestPinButtons::migratesSavedButtonsOnce()
{
    ConfigHandler().setDefaults();
    // 直接写入旧版格式，避免新版 setButtons() 提前标记迁移。
    QSettings settings;
    const QList<int> legacy{CaptureButton::TYPE_PENCIL, CaptureButton::TYPE_SAVE};
    settings.setValue("buttons", QVariant::fromValue(legacy));

    const auto migrated = ConfigHandler().getButtons();
    const QVector<CaptureButton::ButtonType> expected{
        CaptureButton::TYPE_PENCIL, CaptureButton::TYPE_PIN, CaptureButton::TYPE_SAVE};
    QCOMPARE(migrated, expected);
    QVERIFY(settings.value("pinButtonMigrated").toBool());
    QVERIFY(settings.value("buttons").value<QList<int> >().contains(CaptureButton::TYPE_PIN));
    QCOMPARE(ConfigHandler().getButtons(), expected);

    ConfigHandler().setButtons({CaptureButton::TYPE_PENCIL, CaptureButton::TYPE_SAVE});
    QVERIFY(!ConfigHandler().getButtons().contains(CaptureButton::TYPE_PIN));

    ConfigHandler().setDefaults();
    QVERIFY(!settings.contains("pinButtonMigrated"));
    QVERIFY(ConfigHandler().getButtons().contains(CaptureButton::TYPE_PIN));
}

void TestPinButtons::keepsExistingPinOnMigration()
{
    ConfigHandler().setDefaults();
    QSettings settings;
    settings.setValue("buttons", QVariant::fromValue(QList<int>{CaptureButton::TYPE_PIN}));
    QCOMPARE(ConfigHandler().getButtons().count(CaptureButton::TYPE_PIN), 1);
    QVERIFY(settings.value("pinButtonMigrated").toBool());
}

void TestPinButtons::setAllTheButtonsIncludesPin()
{
    ConfigHandler().setDefaults();
    ConfigHandler().setAllTheButtons();
    QVERIFY(QSettings().value("pinButtonMigrated").toBool());
    const auto buttons = ConfigHandler().getButtons();
    const auto types = CaptureButton::getIterableButtonTypes();
    QVERIFY(buttons.contains(CaptureButton::TYPE_PIN));
    for (const auto t : types) {
        QVERIFY(buttons.contains(t));
    }
}

void TestPinButtons::unknownButtonFallsBackAfterKnownButtons()
{
    const int fallback = CaptureButton::getIterableButtonTypes().size();
    QCOMPARE(CaptureButton::getPriorityByButton(CaptureButton::TYPE_COPY), fallback);
    QCOMPARE(CaptureButton::getPriorityByButton(CaptureButton::TYPE_REDO), fallback);
}

QTEST_MAIN(TestPinButtons)

#include "tst_pinbuttons.moc"
