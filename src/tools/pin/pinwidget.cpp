// Copyright(c) 2017-2019 Alejandro Sirgo Rica & Contributors
//
// This file is part of Flameshot.
//
//     Flameshot is free software: you can redistribute it and/or modify
//     it under the terms of the GNU General Public License as published by
//     the Free Software Foundation, either version 3 of the License, or
//     (at your option) any later version.
//
//     Flameshot is distributed in the hope that it will be useful,
//     but WITHOUT ANY WARRANTY; without even the implied warranty of
//     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//     GNU General Public License for more details.
//
//     You should have received a copy of the GNU General Public License
//     along with Flameshot.  If not, see <http://www.gnu.org/licenses/>.

#include "pinwidget.h"
#include "src/tools/pin/pingeometry.h"
#include "src/utils/confighandler.h"
#include "src/utils/screenshotsaver.h"
#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QPointer>
#include <QScreen>
#include <QShortcut>
#include <QShowEvent>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWindow>

PinWidget::PinWidget(const QPixmap &pixmap, QWidget *parent) :
    QWidget(parent),
    m_pixmap(pixmap),
    m_scale(1.0)
{
    setWindowFlags(Qt::WindowStaysOnTopHint
                   | Qt::FramelessWindowHint);
    setWindowIcon(QIcon(":img/app/kiran128x128.png"));
    //set the bottom widget background transparent
    setAttribute(Qt::WA_TranslucentBackground);

    const qreal srcDpr = m_pixmap.devicePixelRatio() > 0
            ? m_pixmap.devicePixelRatio() : 1.0;
    m_contentSize = QSize(qMax(1, qRound(m_pixmap.width() / srcDpr)),
                          qMax(1, qRound(m_pixmap.height() / srcDpr)));

    ConfigHandler conf;
    m_baseColor = conf.uiMainColorValue();
    m_hoverColor = conf.uiContrastColorValue();

    m_layout = new QVBoxLayout(this);
    const int margin = this->margin();
    m_layout->setContentsMargins(margin, margin, margin, margin);

    m_shadowEffect = new QGraphicsDropShadowEffect(this);
    m_shadowEffect->setColor(m_baseColor);
    m_shadowEffect->setBlurRadius(2 * margin);
    m_shadowEffect->setOffset(0, 0);
    setGraphicsEffect(m_shadowEffect);

    m_label = new QLabel();
    m_layout->addWidget(m_label);
    refreshScaledPixmap();

    m_copyAct = new QAction(tr("Copy"), this);
    m_saveAct = new QAction(tr("Save As"), this);
    m_closeAct = new QAction(tr("Close"), this);

    new QShortcut(QKeySequence(Qt::CTRL + Qt::Key_Q), this, SLOT(close()));
    new QShortcut(Qt::Key_Escape, this, SLOT(close()));
}

PinWidget::~PinWidget()
{
    // 弹出菜单不入本对象树；销毁时主动结束，避免 menu.exec() 卡住。
    if (m_activePopup) {
        m_activePopup->close();
    }
}

int PinWidget::margin() const {
    return 7;
}

QSize PinWidget::logicalContentSize() const
{
    return QSize(qMax(1, qRound(m_contentSize.width() * m_scale)),
                 qMax(1, qRound(m_contentSize.height() * m_scale)));
}

void PinWidget::refreshScaledPixmap()
{
    setScaledPixmap(logicalContentSize());
}

void PinWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (QWindow *win = windowHandle()) {
        connect(win, &QWindow::screenChanged, this, &PinWidget::refreshScaledPixmap,
                Qt::UniqueConnection);
    }
    refreshScaledPixmap();
}

void PinWidget::wheelEvent(QWheelEvent *e) {
    const int delta = e->angleDelta().y();
    if (delta == 0) {
        e->ignore();
        return;
    }

    const qreal factor = delta > 0 ? pin::kPinScaleStep
                                   : (1.0 / pin::kPinScaleStep);
    const qreal newScale = pin::pinClampScale(m_scale * factor, m_contentSize);
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    const QPointF local = e->position();
    const QPoint globalAnchor = e->globalPosition().toPoint();
#else
    const QPointF local = e->posF();
    const QPoint globalAnchor = e->globalPosF().toPoint();
#endif
    const qreal relX = width() > 0 ? local.x() / width() : 0.5;
    const qreal relY = height() > 0 ? local.y() / height() : 0.5;

    m_scale = newScale;
    refreshScaledPixmap();
    adjustSize();
    move(globalAnchor.x() - qRound(relX * width()),
         globalAnchor.y() - qRound(relY * height()));

    e->accept();
}

void PinWidget::enterEvent(QEvent *) {
    m_shadowEffect->setColor(m_hoverColor);
}
void PinWidget::leaveEvent(QEvent *) {
    m_shadowEffect->setColor(m_baseColor);
}

void PinWidget::contextMenuEvent(QContextMenuEvent *event)
{
    // 弹出菜单不得作为本 Pin 的 QObject 子对象：exec() 嵌套循环期间若
    // Pin 被销毁，父对象 deleteChildren 会非法释放栈上菜单。
    QMenu menu;
    menu.addAction(m_copyAct);
    menu.addAction(m_saveAct);
    menu.addAction(m_closeAct);
    QPointer<PinWidget> self(this);
    m_activePopup = &menu;
    QAction *chosen = menu.exec(event->globalPos());
    if (!self) {
        // 对象已销毁，勿再访问成员（含 m_activePopup）。
        return;
    }
    m_activePopup.clear();
    if (chosen == m_copyAct) {
        const QPixmap shot = m_pixmap;
        ScreenshotSaver().saveToClipboard(shot);
    } else if (chosen == m_saveAct) {
        const QPixmap shot = m_pixmap;
        ScreenshotSaver().saveToFilesystemGUI(
            shot, ConfigHandler().PFormatValue());
        if (!self) {
            return;
        }
    } else if (chosen == m_closeAct) {
        close();
    }
}

void PinWidget::mouseDoubleClickEvent(QMouseEvent *) {
    // 有意留空：不再 close()
}

void PinWidget::mousePressEvent(QMouseEvent *e) {
    m_dragStart = e->globalPos();
    m_offsetX =  e->localPos().x() / width();
    m_offsetY = e->localPos().y() / height();
}

void PinWidget::mouseMoveEvent(QMouseEvent *e) {
    const QPoint delta = e->globalPos() - m_dragStart;
    int offsetW = width() * m_offsetX;
    int offsetH = height() * m_offsetY;
    move(m_dragStart.x() + delta.x() - offsetW, m_dragStart.y() + delta.y() - offsetH);
}

void PinWidget::setScaledPixmap(const QSize &logicalContentSize) {
    QScreen *screen = windowHandle() ? windowHandle()->screen() : nullptr;
    if (!screen) {
        const QPoint center = frameGeometry().center();
        for (QScreen *candidate : QApplication::screens()) {
            if (candidate->geometry().contains(center)) {
                screen = candidate;
                break;
            }
        }
    }
    const qreal dpr = screen ? screen->devicePixelRatio() : 1.0;
    QPixmap scaled = m_pixmap.scaled(logicalContentSize * dpr,
                                     Qt::KeepAspectRatio,
                                     Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(dpr);
    m_label->setPixmap(scaled);
}
