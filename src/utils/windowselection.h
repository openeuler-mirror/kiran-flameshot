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

#include <QVector>

namespace windowselection {

// EWMH 窗口栈从底到顶排列，回退时从栈顶寻找第一个合适的窗口。
template <typename WindowId, typename IsValid>
WindowId pickFallbackWindow(const QVector<WindowId> &stacking, IsValid isValid)
{
    for (int i = stacking.size() - 1; i >= 0; --i) {
        const WindowId candidate = stacking.at(i);
        if (candidate != WindowId(0) && isValid(candidate)) {
            return candidate;
        }
    }
    return WindowId(0);
}

} // namespace windowselection
