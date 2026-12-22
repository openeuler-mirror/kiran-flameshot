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

#include "pintool.h"
#include "src/tools/pin/pingeometry.h"
#include "src/tools/pin/pinwidget.h"

PinTool::PinTool(QObject *parent) : AbstractActionTool(parent) {

}

bool PinTool::closeOnButtonPressed() const
{
    return m_closeAfterThisPress;
}

QIcon PinTool::icon(const QColor &background, bool inEditor) const {
    Q_UNUSED(inEditor);
    return QIcon(iconPath(background) + "pin.svg");
}

QString PinTool::name() const {
    return tr("Pin Tool");
}

QString PinTool::nameID() {
    return QLatin1String("");
}

QMenu *PinTool::initMenu(){
    return NULL;
}

QString PinTool::description() const {
    return tr("Pin image on the desktop");
}

QWidget* PinTool::widget() {
    PinWidget *w = new PinWidget(m_pixmap);
    const int &&m = w->margin();
    QRect adjusted_pos = m_geometry + QMargins(m, m, m, m);
    w->setGeometry(adjusted_pos);
    return w;
}

CaptureTool* PinTool::copy(QObject *parent) {
    return new PinTool(parent);
}

void PinTool::pressed(const CaptureContext &context)
{
    // 失败早退时勿关截图窗
    m_closeAfterThisPress = false;

    if (context.selection.isEmpty()) {
        return;
    }

    const QPixmap shot = context.screenshot.copy(context.selection);
    if (shot.isNull()) {
        return;
    }

    m_pixmap = shot;
    m_geometry = pin::pinContentRect(
        context.selection,
        context.screenshot.devicePixelRatio(),
        context.widgetOffset);

    // 须在关窗前创建独立顶层 Pin（非 Capture 子控件，否则随截图窗销毁）
    emit requestAction(REQ_ADD_EXTERNAL_WIDGETS);
    // 成功后才允许关窗，并标 captureDone，避免析构成 captureFailed
    m_closeAfterThisPress = true;
    emit requestAction(REQ_CAPTURE_DONE_OK);
}
