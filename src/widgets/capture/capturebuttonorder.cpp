// Copyright(c) 2017-2019 Alejandro Sirgo Rica & Contributors
// Copyright (C) 2026 KylinSec Co., Ltd.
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

#include "capturebutton.h"

// 按钮顺序表单独成文件，供只验证顺序和配置的测试直接编译，避免链接
// ToolFactory；顺序只维护 iterableButtonTypes 一份，优先级由下标得到。
QVector<CaptureButton::ButtonType> CaptureButton::iterableButtonTypes = {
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

int CaptureButton::getPriorityByButton(CaptureButton::ButtonType b) {
    const int index = iterableButtonTypes.indexOf(b);
    return index < 0 ? iterableButtonTypes.size() : index;
}

QVector<CaptureButton::ButtonType> CaptureButton::getIterableButtonTypes() {
    return iterableButtonTypes;
}
