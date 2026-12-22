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

// 截取目标选择：激活窗口优先，其次窗口栈自顶向下的第一个合法窗口。
//
// 拆成纯函数是为了可单测：X11 的可见性/窗口类型判断由调用方以 isValid 注入，
// 本文件不依赖 X server，也不做任何 X 调用。
//
// stacking 必须按 _NET_CLIENT_LIST_STACKING 的 EWMH 顺序传入（自底向上），
// 因此从尾部向前扫才是"自顶向下"。
// 全部不合法时返回 WindowId(0)（X11 的 None），最终兜底由调用方决定。

#pragma once

#include <QVector>

namespace windowselection {

template <typename WindowId, typename IsValid>
WindowId pickCaptureWindow(WindowId active,
                           const QVector<WindowId> &stacking,
                           IsValid isValid)
{
    if (active != WindowId(0) && isValid(active)) {
        return active;
    }
    for (int i = stacking.size() - 1; i >= 0; --i) {
        const WindowId candidate = stacking.at(i);
        if (candidate != WindowId(0) && isValid(candidate)) {
            return candidate;
        }
    }
    return WindowId(0);
}

} // namespace windowselection
