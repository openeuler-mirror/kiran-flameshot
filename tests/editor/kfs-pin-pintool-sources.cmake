# Copyright (C) 2026 KylinSec Co., Ltd.
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.

# PinTool / PinWidget（含右键 ScreenshotSaver）测试清单。禁止 GLOB。
set(KFS_PIN_PINTOOL_SOURCES
    ${PROJECT_SOURCE_DIR}/src/tools/pin/pintool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/pin/pinwidget.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/abstractactiontool.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/confighandler.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/colorutils.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/globalvalues.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/pathinfo.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/capture/capturebuttonorder.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/screenshotsaver.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/systemnotification.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/filenamehandler.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/filenamepattern.cpp
    ${PROJECT_SOURCE_DIR}/graphics.qrc)

set(KFS_PIN_PINTOOL_MOC_HEADERS
    ${PROJECT_SOURCE_DIR}/src/tools/capturetool.h)

set(KFS_PIN_PINTOOL_LIBS Qt5::Test Qt5::Widgets Qt5::Svg Qt5::DBus)

set(KFS_PIN_PINTOOL_DEFS APP_PREFIX="/usr")
