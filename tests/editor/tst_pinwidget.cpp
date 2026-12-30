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

// PinWidget：双击不关；右键菜单文案；滚轮缩放受 pinClampScale 约束。

#include <QtTest>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QMenu>
#include <QPixmap>
#include <QPointer>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QWheelEvent>

#include "src/tools/pin/pingeometry.h"
#include "src/tools/pin/pinwidget.h"
#include "src/utils/confighandler.h"

namespace {

QAction *findMenuAction(QMenu *menu, const QString &text)
{
    for (QAction *action : menu->actions()) {
        if (action->text() == text) {
            return action;
        }
    }
    return nullptr;
}

// 打开真实右键菜单并选中指定动作。带兜底关窗，避免回归时卡在 menu.exec()。
bool chooseFromContextMenu(QWidget *widget, const QString &actionText)
{
    bool menuSeen = false;
    bool triggered = false;

    QTimer picker;
    picker.setSingleShot(true);
    QObject::connect(&picker, &QTimer::timeout, [&]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (!menu) {
            return;
        }
        menuSeen = true;
        QAction *action = findMenuAction(menu, actionText);
        if (!action) {
            menu->close();
            return;
        }
        menu->setActiveAction(action);
        triggered = true;
        QTest::keyClick(menu, Qt::Key_Return);
    });
    picker.start(10);

    QTimer fallback;
    fallback.setSingleShot(true);
    QObject::connect(&fallback, &QTimer::timeout, []() {
        if (QWidget *popup = QApplication::activePopupWidget()) {
            popup->close();
        }
    });
    fallback.start(2000);

    QContextMenuEvent event(QContextMenuEvent::Mouse,
                            QPoint(10, 10),
                            widget->mapToGlobal(QPoint(10, 10)));
    QApplication::sendEvent(widget, &event);
    return menuSeen && triggered;
}

}  // namespace

class TestPinWidget : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void doubleClickKeepsVisible();
    void contextMenuProvidesCopySaveClose();
    void contextMenuCopyCopiesShotToClipboard();
    void contextMenuCloseClosesAndDeletesPin();
    void pinDestroyedDuringMenuExecReturnsSafely();
    void nonVerticalWheelKeepsGeometry();
    void shrinkThinStripStopsAtOriginalShortSide();
    void growDoesNotExceedMaxScale();
    void contextMenuClosesOnPopupClose();
    void windowIconIsAppIcon();

private:
    static QPixmap thinStrip();
    static QSize innerContent(const PinWidget &pin);
    static QSize displayedContentSize(const PinWidget &pin);
    static void wheel(PinWidget *pin, QPoint angleDelta, int times);
};

QPixmap TestPinWidget::thinStrip()
{
    QPixmap pix(1000, 20);
    pix.fill(Qt::red);
    return pix;
}

QSize TestPinWidget::innerContent(const PinWidget &pin)
{
    const int m = pin.margin();
    return pin.size() - QSize(2 * m, 2 * m);
}

QSize TestPinWidget::displayedContentSize(const PinWidget &pin)
{
    const QLabel *label = pin.findChild<QLabel *>();
    if (!label) {
        return QSize();
    }
    const QPixmap *shown = label->pixmap();
    if (!shown || shown->isNull()) {
        return QSize();
    }
    const qreal dpr = shown->devicePixelRatio();
    return QSize(qRound(shown->width() / dpr), qRound(shown->height() / dpr));
}

void TestPinWidget::wheel(PinWidget *pin, QPoint angleDelta, int times)
{
    const QPoint local(pin->width() / 2, pin->height() / 2);
    const QPoint global = pin->mapToGlobal(local);
    for (int i = 0; i < times; ++i) {
#if QT_VERSION >= QT_VERSION_CHECK(5, 12, 0)
        QWheelEvent ev(local, global, QPoint(), angleDelta,
                       Qt::NoButton, Qt::NoModifier,
                       Qt::NoScrollPhase, false);
#else
        QWheelEvent ev(local, global, QPoint(), angleDelta,
                       angleDelta.y(), Qt::Vertical, Qt::NoButton, Qt::NoModifier);
#endif
        QApplication::sendEvent(pin, &ev);
    }
}

void TestPinWidget::initTestCase()
{
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QCoreApplication::setOrganizationName(QStringLiteral("Dharkael"));
    QCoreApplication::setApplicationName(
        QStringLiteral("kiran-flameshot-tst-pinwidget"));

    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    QVERIFY2(home.contains(QStringLiteral("pinwidget-env")), qPrintable(home));
    QVERIFY2(configDir.contains(QStringLiteral("pinwidget-env")), qPrintable(configDir));

    ConfigHandler config;
    config.setDefaults();
    config.setDesktopNotification(false);
}

void TestPinWidget::doubleClickKeepsVisible()
{
    PinWidget pin(thinStrip());
    pin.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pin));
    QVERIFY(pin.isVisible());
    QTest::mouseDClick(&pin, Qt::LeftButton);
    QVERIFY(pin.isVisible());
}

void TestPinWidget::contextMenuProvidesCopySaveClose()
{
    PinWidget pin(thinStrip());
    pin.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pin));

    QStringList actionTexts;
    QTimer reader;
    reader.setSingleShot(true);
    connect(&reader, &QTimer::timeout, [&actionTexts]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (!menu) {
            return;
        }
        const auto actions = menu->actions();
        for (QAction *act : actions) {
            actionTexts << act->text();
        }
        menu->close();
    });
    reader.start(10);

    QContextMenuEvent event(QContextMenuEvent::Mouse,
                            QPoint(10, 10),
                            pin.mapToGlobal(QPoint(10, 10)));
    QApplication::sendEvent(&pin, &event);

    const QStringList expected = QStringList() << QObject::tr("Copy")
                                               << QObject::tr("Save As")
                                               << QObject::tr("Close");
    QCOMPARE(actionTexts, expected);
}

// 右键 Copy 将当前 Pin 图像写入剪贴板。
void TestPinWidget::contextMenuCopyCopiesShotToClipboard()
{
    QApplication::clipboard()->clear();
    const QPixmap pix = thinStrip();
    PinWidget pin(pix);
    pin.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pin));

    QVERIFY2(chooseFromContextMenu(&pin, QObject::tr("Copy")),
             "context menu Copy action was not triggered");

    const QImage copied = QApplication::clipboard()->pixmap()
                              .toImage().convertToFormat(QImage::Format_ARGB32);
    QCOMPARE(copied, pix.toImage().convertToFormat(QImage::Format_ARGB32));
}

// 右键 Close 关闭 Pin；WA_DeleteOnClose 下对象在事件处理后删除。
void TestPinWidget::contextMenuCloseClosesAndDeletesPin()
{
    QPointer<PinWidget> pin = new PinWidget(thinStrip());
    pin->setAttribute(Qt::WA_DeleteOnClose);
    pin->show();
    QVERIFY(QTest::qWaitForWindowExposed(pin));

    QVERIFY2(chooseFromContextMenu(pin.data(), QObject::tr("Close")),
             "context menu Close action was not triggered");

    QVERIFY(pin.isNull() || !pin->isVisible());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(pin.isNull());
}

// menu.exec() 嵌套循环期间 Pin 被销毁：析构关闭弹出菜单，contextMenuEvent 安全返回。
void TestPinWidget::pinDestroyedDuringMenuExecReturnsSafely()
{
    QPointer<PinWidget> pin = new PinWidget(thinStrip());
    pin->setAttribute(Qt::WA_DeleteOnClose);
    pin->show();
    QVERIFY(QTest::qWaitForWindowExposed(pin));

    bool destroyed = false;
    QObject::connect(pin.data(), &QObject::destroyed,
                     [&destroyed]() { destroyed = true; });

    QTimer destroyer;
    destroyer.setSingleShot(true);
    QObject::connect(&destroyer, &QTimer::timeout, [&pin]() {
        if (pin) {
            pin->close();
        }
    });
    destroyer.start(10);

    QTimer fallback;
    fallback.setSingleShot(true);
    QObject::connect(&fallback, &QTimer::timeout, []() {
        if (QWidget *popup = QApplication::activePopupWidget()) {
            popup->close();
        }
    });
    fallback.start(2000);

    QContextMenuEvent event(QContextMenuEvent::Mouse,
                            QPoint(10, 10),
                            pin->mapToGlobal(QPoint(10, 10)));
    QApplication::sendEvent(pin, &event);

    QVERIFY2(destroyed,
             "PinWidget must be destroyed inside the nested menu event loop");
    QVERIFY(pin.isNull());
    QCOMPARE(QApplication::activePopupWidget(), static_cast<QWidget *>(nullptr));
}

void TestPinWidget::nonVerticalWheelKeepsGeometry()
{
    QPixmap pix(320, 240);
    pix.fill(Qt::red);
    PinWidget pin(pix);
    pin.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pin));

    const QRect original = pin.geometry();
    wheel(&pin, QPoint(120, 0), 1);
    QCOMPARE(pin.geometry(), original);
    wheel(&pin, QPoint(), 1);
    QCOMPARE(pin.geometry(), original);
}

void TestPinWidget::shrinkThinStripStopsAtOriginalShortSide()
{
    const QPixmap pix = thinStrip();
    const QSize orig = pix.size();
    const int origShort = qMin(orig.width(), orig.height());
    const int minShort = qMin(pin::kPinMinContentSide, origShort);

    PinWidget pin(pix);
    pin.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pin));

    wheel(&pin, QPoint(0, -120), 40);

    const QSize inner = innerContent(pin);
    QCOMPARE(displayedContentSize(pin), inner);
    const int shortSide = qMin(inner.width(), inner.height());
    const int longSide = qMax(inner.width(), inner.height());
    QVERIFY(shortSide >= minShort);
    const qreal expectedLong = shortSide * (qreal(orig.width()) / orig.height());
    QVERIFY(qAbs(longSide - expectedLong) <= 1.0);
}

void TestPinWidget::growDoesNotExceedMaxScale()
{
    const QPixmap pix = thinStrip();
    const int origShort = qMin(pix.width(), pix.height());
    const int maxShort = qRound(pin::kPinMaxScale * origShort);

    PinWidget pin(pix);
    pin.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pin));

    wheel(&pin, QPoint(0, 120), 40);

    const QSize inner = innerContent(pin);
    QCOMPARE(displayedContentSize(pin), inner);
    const int shortSide = qMin(inner.width(), inner.height());
    const int longSide = qMax(inner.width(), inner.height());
    QVERIFY(shortSide <= maxShort);
    const qreal expectedLong = shortSide * (qreal(pix.width()) / pix.height());
    QVERIFY(qAbs(longSide - expectedLong) <= 1.0);
}

// 弹出菜单关闭后 exec 应返回，Pin 保持存活。
// 不在 PinWidget 自己的事件处理栈内 delete 对象（那是 Qt 不建议的 UB 模式）；
// 生产侧的自销毁走 WA_DeleteOnClose → deleteLater，析构里关闭弹出菜单。
void TestPinWidget::contextMenuClosesOnPopupClose()
{
    PinWidget pin(QPixmap(30, 30));
    pin.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pin));

    QTimer closer;
    closer.setSingleShot(true);
    connect(&closer, &QTimer::timeout, []() {
        if (QWidget *popup = QApplication::activePopupWidget()) {
            popup->close();
        }
    });
    closer.start(50);

    QElapsedTimer timer;
    timer.start();
    QContextMenuEvent event(QContextMenuEvent::Mouse,
                            QPoint(10, 10),
                            pin.mapToGlobal(QPoint(10, 10)));
    QApplication::sendEvent(&pin, &event);
    QVERIFY(timer.elapsed() < 2000);
    QCOMPARE(QApplication::activePopupWidget(), static_cast<QWidget *>(nullptr));
    QVERIFY(pin.isVisible());
}

void TestPinWidget::windowIconIsAppIcon()
{
    PinWidget pin(thinStrip());
    QVERIFY(!pin.windowIcon().isNull());

    const QIcon expectedIcon(":img/app/kiran128x128.png");
    const QImage actual = pin.windowIcon()
                            .pixmap(128, 128)
                            .toImage()
                            .convertToFormat(QImage::Format_ARGB32);
    const QImage expected = expectedIcon.pixmap(128, 128)
                              .toImage()
                              .convertToFormat(QImage::Format_ARGB32);
    QCOMPARE(actual.size(), QSize(128, 128));
    QCOMPARE(actual, expected);
}

QTEST_MAIN(TestPinWidget)
#include "tst_pinwidget.moc"
