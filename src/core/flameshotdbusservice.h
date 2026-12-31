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

#pragma once

#include <QObject>

#include "src/core/controller.h"

// 会话总线方法的具体实现。D-Bus 接口本身由 dbus/org.dharkael.Flameshot.xml 经
// qt5_add_dbus_adaptor 生成的 FlameshotDBusAdaptor 暴露：adaptor 按方法名把调用
// 转发到本对象的同名槽，并自动中继同名信号。因此这里不再重复声明接口元信息，
// 方法名/参数以 XML 为唯一来源（生成期校验，不再维护手写副本）。
class FlameshotDBusService : public QObject {
    Q_OBJECT

public:
    explicit FlameshotDBusService(QObject *parent = nullptr);
    ~FlameshotDBusService() override;

signals:
    void captureTaken(uint id, QByteArray rawImage);
    void captureFailed(uint id);

public slots:
    void graphicCapture(QString path, int delay, uint id);
    // isRaw：对应 CLI -r；为 true 时空 path 不 resolve、不隐式落盘
    void fullScreen(QString path, bool toClipboard, int delay, bool isRaw, uint id);
    // captureWindow：path, toClipboard, delay, isRaw, id；光标只读全局配置
    void captureWindow(QString path, bool toClipboard, int delay, bool isRaw, uint id);
    void captureScreen(int number, QString path, bool toClipboard, int delay, bool isRaw, uint id);
    void openLauncher();
    // 以下三个配置方法要求 reply：CLI 会阻塞等待，reply 返回才表示实例已处理，
    // 失败时也能带出 D-Bus 错误。接口 XML 中对应方法不带 Method.NoReply 注解。
    void openConfig();
    void trayIconEnabled(bool enabled);
    void autostartEnabled(bool enabled);

private slots:
    void handleCaptureTaken(uint id, const QPixmap &p);
};
