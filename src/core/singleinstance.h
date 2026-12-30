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

#pragma once

#include "singleapplication.h"

#include <QByteArray>
#include <QSocketNotifier>
#include <cerrno>
#include <csignal>
#include <memory>
#include <sys/eventfd.h>
#include <unistd.h>

namespace kfs {

// 参与单实例身份的会话级扩展数据：当前图形会话的 DISPLAY。
//
// 同一用户的本地桌面会话与独立 VNC 会话因此各有一个 daemon；:0 与 :0.0
// 等等价写法不做规范化，由 DisplayManager 统一传导。
inline QByteArray displayInstanceUserData()
{
    return qgetenv("DISPLAY");
}

// 构造 SingleApplication 的唯一入口：daemon 与跨进程测试都从这里构造，
// 避免测试自行复刻「实例身份包含 DISPLAY」的接线，导致 daemon 侧删掉该
// 参数后测试仍然通过。
//
// 每个进程只调用一次，调用方负责在 exec() 期间持有返回对象。
inline std::unique_ptr<SingleApplication> createSingleInstanceApplication(int &argc,
                                                                         char *argv[])
{
    std::unique_ptr<SingleApplication> app(
        new SingleApplication(argc,
                              argv,
                              /*allowSecondary=*/false,
                              SingleApplication::Mode::User,
                              /*timeout=*/100,
                              displayInstanceUserData()));

    // 信号可能落在任意线程。提前创建非阻塞 eventfd，处理函数只用异步信号安全的
    // write() 通知主循环，保留被中断线程的 errno，不在处理函数中调用 Qt。
    // fd 与信号处理函数同进程寿命，避免退出期间写入已关闭或复用的描述符。
    static const int quitFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (quitFd < 0) {
        qErrnoWarning("Cannot create daemon shutdown eventfd");
        return app;
    }
    auto *notifier = new QSocketNotifier(quitFd, QSocketNotifier::Read, app.get());
    QObject::connect(notifier, &QSocketNotifier::activated, app.get(), [notifier] {
        // 只请求一次正常退出。后续信号不打断单实例清理，若清理卡住需从外部强制终止。
        notifier->setEnabled(false);
        QCoreApplication::quit();
    });
    const auto requestQuit = [](int) {
        const int savedErrno = errno;
        const uint64_t value = 1;
        const ssize_t written = ::write(quitFd, &value, sizeof(value));
        (void)written; // 非阻塞计数器已满时，主循环已有退出通知。
        errno = savedErrno;
    };
    for (int sig : {SIGTERM, SIGINT, SIGHUP}) {
        if (std::signal(sig, requestQuit) == SIG_ERR)
            qErrnoWarning("Cannot install handler for signal %d", sig);
    }
    return app;
}

} // namespace kfs
