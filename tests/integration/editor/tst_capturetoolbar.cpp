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

// 截图工具栏回归：按配置生成的真实按钮必须完整放进工具栏且互不重叠，
// 选区贴近屏幕边缘时工具栏不得越出屏幕。

#include <QtTest>

#include <QApplication>
#include <QHBoxLayout>
#include <QList>
#include <QMetaType>
#include <QSettings>
#include <QString>
#include <QVector>
#include <QWidget>

#include "src/utils/confighandler.h"
#include "src/widgets/capture/capturebutton.h"
#include "src/widgets/capture/capturetoolbarlayout.h"

namespace {

const QSize kScreen(1920, 1080);

// 用真实 CaptureButton 按 CaptureWidget::updateButtons() 的同一套接口搭按钮行。
void buildToolbar(QWidget *bar, const QVector<CaptureButton::ButtonType> &types,
                  QVector<CaptureButton *> *buttons)
{
    QHBoxLayout *layout = CaptureToolbarLayout::createLayout();
    for (const auto t : types) {
        CaptureButton *button = new CaptureButton(t, bar);
        CaptureToolbarLayout::appendButton(
            layout, button, t == CaptureButton::TYPE_SAVEOPTION);
        buttons->append(button);
    }
    layout->addStretch();
    bar->setLayout(layout);
}

int toolbarWidthFor(const QVector<CaptureButton::ButtonType> &types)
{
    QWidget bar;
    QVector<CaptureButton *> buttons;
    buildToolbar(&bar, types, &buttons);
    const QHBoxLayout *layout = qobject_cast<QHBoxLayout *>(bar.layout());
    return layout ? CaptureToolbarLayout::widthFor(*layout) : 0;
}

bool verifyToolbarGeometry(QWidget *bar, const QVector<CaptureButton *> &buttons,
                           int *widthOut, QString *error)
{
    QHBoxLayout *layout = qobject_cast<QHBoxLayout *>(bar->layout());
    if (!layout) {
        *error = QStringLiteral("toolbar has no box layout");
        return false;
    }

    const int minimumWidth = layout->minimumSize().width();
    const int width = CaptureToolbarLayout::widthFor(*layout);
    if (width < CaptureToolbarLayout::kMinimumWidth) {
        *error = QStringLiteral("toolbar width %1 below minimum %2")
                     .arg(width).arg(CaptureToolbarLayout::kMinimumWidth);
        return false;
    }
    if (width < minimumWidth) {
        *error = QStringLiteral("toolbar width %1 below layout minimum %2")
                     .arg(width).arg(minimumWidth);
        return false;
    }

    bar->resize(width, CaptureToolbarLayout::kHeight);
    bar->show();
    QCoreApplication::processEvents();

    QRect previous;
    int seenButtons = 0;
    for (int i = 0; i < layout->count(); ++i) {
        QWidget *widget = layout->itemAt(i)->widget();
        if (!widget) {
            continue;
        }
        const QRect geometry = widget->geometry();
        if (geometry.width() <= 0 || geometry.height() <= 0) {
            *error = QStringLiteral("widget at %1 has empty geometry").arg(i);
            return false;
        }
        if (geometry.left() < 0 || geometry.right() >= bar->width()) {
            *error = QStringLiteral("widget at %1 out of toolbar: %2..%3 / width %4")
                         .arg(i).arg(geometry.left()).arg(geometry.right())
                         .arg(bar->width());
            return false;
        }
        if (previous.isValid() && geometry.left() <= previous.right()) {
            *error = QStringLiteral("widget at %1 overlaps previous: %2..%3 after %4..%5")
                         .arg(i).arg(geometry.left()).arg(geometry.right())
                         .arg(previous.left()).arg(previous.right());
            return false;
        }
        previous = geometry;
        if (widget->inherits("CaptureButton")) {
            ++seenButtons;
        }
    }
    if (seenButtons != buttons.size()) {
        *error = QStringLiteral("toolbar shows %1 of %2 buttons")
                     .arg(seenButtons).arg(buttons.size());
        return false;
    }
    *widthOut = width;
    return true;
}

}  // namespace

class TestCaptureToolbar : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void defaultButtonsGrowToolbarWithoutOverlap();
    void allButtonsGrowToolbarWithoutOverlap();
    void fewerButtonsKeepMinimumWidth();
    void rightEdgeSelectionStaysOnScreen();
    void leftEdgeSelectionAlignsWithSelection();
    void centeredSelectionCentersToolbar();
};

void TestCaptureToolbar::initTestCase()
{
    qRegisterMetaTypeStreamOperators<QList<int> >("QList<int>");

    QCoreApplication::setOrganizationName(QStringLiteral("Dharkael"));
    QCoreApplication::setApplicationName(
        QStringLiteral("kiran-flameshot-tst-capturetoolbar"));

    // 与 isolate 的 XDG_CONFIG_HOME 配合，配置全部落在测试临时目录。
    QSettings::setDefaultFormat(QSettings::IniFormat);
    ConfigHandler().setDefaults();
}

// 默认配置包含新增按钮后，工具栏应随布局伸展且按钮不重叠。
void TestCaptureToolbar::defaultButtonsGrowToolbarWithoutOverlap()
{
    ConfigHandler().setDefaults();
    const auto types = ConfigHandler().getButtons();
    QVERIFY(types.contains(CaptureButton::TYPE_PIN));
    QCOMPARE(types.size(), 13);

    QWidget bar;
    QVector<CaptureButton *> buttons;
    buildToolbar(&bar, types, &buttons);

    int width = 0;
    QString error;
    QVERIFY2(verifyToolbarGeometry(&bar, buttons, &width, &error),
             qPrintable(error));
    QVERIFY2(width > CaptureToolbarLayout::kMinimumWidth,
             qPrintable(QStringLiteral("expected the default buttons to exceed the minimum width 530, got %1")
                            .arg(width)));
}

// 配置页全选后按钮最多，工具栏仍应完整容纳且不重叠。
void TestCaptureToolbar::allButtonsGrowToolbarWithoutOverlap()
{
    ConfigHandler().setAllTheButtons();
    const auto types = ConfigHandler().getButtons();
    QCOMPARE(types.size(), CaptureButton::getIterableButtonTypes().size());
    QVERIFY(types.size() > 13);

    QWidget bar;
    QVector<CaptureButton *> buttons;
    buildToolbar(&bar, types, &buttons);

    int width = 0;
    QString error;
    QVERIFY2(verifyToolbarGeometry(&bar, buttons, &width, &error),
             qPrintable(error));
    QVERIFY2(width > CaptureToolbarLayout::kMinimumWidth,
             qPrintable(QStringLiteral("expected all buttons to exceed the minimum width 530, got %1")
                            .arg(width)));
}

// 按钮较少时工具栏宽度保持最小宽度，不随按钮数量收缩。
void TestCaptureToolbar::fewerButtonsKeepMinimumWidth()
{
    ConfigHandler().setDefaults();
    auto types = ConfigHandler().getButtons();
    types.removeAll(CaptureButton::TYPE_PIN);
    ConfigHandler().setButtons(types);

    const auto configured = ConfigHandler().getButtons();
    QVERIFY(!configured.contains(CaptureButton::TYPE_PIN));

    QWidget bar;
    QVector<CaptureButton *> buttons;
    buildToolbar(&bar, configured, &buttons);

    int width = 0;
    QString error;
    QVERIFY2(verifyToolbarGeometry(&bar, buttons, &width, &error),
             qPrintable(error));
    QCOMPARE(width, CaptureToolbarLayout::kMinimumWidth);
}

// 选区右缘贴住屏幕右缘时，工具栏右缘与选区右缘对齐且不越界。
void TestCaptureToolbar::rightEdgeSelectionStaysOnScreen()
{
    ConfigHandler().setDefaults();
    const int defaultWidth = toolbarWidthFor(ConfigHandler().getButtons());
    QVERIFY(defaultWidth > CaptureToolbarLayout::kMinimumWidth);

    const QRect defaultSelection(kScreen.width() - 100, 100, 100, 80);
    const int defaultX = CaptureToolbarLayout::horizontalPosition(
        defaultSelection, defaultWidth, kScreen.width());
    QCOMPARE(defaultX, kScreen.width() - defaultWidth);
    QCOMPARE(defaultX + defaultWidth, kScreen.width());

    ConfigHandler().setAllTheButtons();
    const int allWidth = toolbarWidthFor(ConfigHandler().getButtons());
    QVERIFY(allWidth > defaultWidth);

    const QRect allSelection(kScreen.width() - 120, 100, 120, 80);
    const int allX = CaptureToolbarLayout::horizontalPosition(
        allSelection, allWidth, kScreen.width());
    QCOMPARE(allX, kScreen.width() - allWidth);
    QCOMPARE(allX + allWidth, kScreen.width());
}

// 选区贴近屏幕左缘时，工具栏左缘与选区左缘对齐。
void TestCaptureToolbar::leftEdgeSelectionAlignsWithSelection()
{
    ConfigHandler().setDefaults();
    const int width = toolbarWidthFor(ConfigHandler().getButtons());
    QVERIFY(width > CaptureToolbarLayout::kMinimumWidth);

    const QRect selection(10, 100, 80, 60);
    const int x = CaptureToolbarLayout::horizontalPosition(
        selection, width, kScreen.width());
    QCOMPARE(x, selection.x());
    QVERIFY(x + width <= kScreen.width());
}

// 选区位于屏幕中部时，工具栏以选区中线居中。
void TestCaptureToolbar::centeredSelectionCentersToolbar()
{
    ConfigHandler().setDefaults();
    const int width = toolbarWidthFor(ConfigHandler().getButtons());
    QVERIFY(width > CaptureToolbarLayout::kMinimumWidth);

    const QRect selection(900, 100, 40, 40);
    const int x = CaptureToolbarLayout::horizontalPosition(
        selection, width, kScreen.width());
    QCOMPARE(x, selection.x() + selection.width() / 2 - width / 2);
    QVERIFY(x >= 0);
    QVERIFY(x + width <= kScreen.width());
}

QTEST_MAIN(TestCaptureToolbar)

#include "tst_capturetoolbar.moc"
