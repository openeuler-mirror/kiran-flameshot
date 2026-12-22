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

# 供需要 ToolFactory::CreateTool / ButtonListView 的 Pin 测试。禁止 GLOB。
set(KFS_PIN_TOOLFACTORY_SOURCES
    ${PROJECT_SOURCE_DIR}/src/tools/toolfactory.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/abstractactiontool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/abstracttwopointtool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/abstractpathtool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/capturecontext.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/arrow/arrowtool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/circle/circletool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/copy/copytool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/exit/exittool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/imgur/imguruploadertool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/imgur/imguruploader.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/line/linetool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/marker/markertool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/move/movetool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/pencil/penciltool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/rectangle/rectangletool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/save/savetool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/selection/selectiontool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/sizeindicator/sizeindicatortool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/undo/undotool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/launcher/applaunchertool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/launcher/applauncherwidget.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/launcher/launcheritemdelegate.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/launcher/terminallauncher.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/blur/blurtool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/redo/redotool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/pin/pintool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/pin/pinwidget.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/text/texttool.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/text/textconfig.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/text/textwidget.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/text/textsizebutton.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/saveoption.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/capture/capturebutton.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/capture/capturebuttonorder.cpp
    ${PROJECT_SOURCE_DIR}/src/config/buttonlistview.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/confighandler.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/colorutils.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/globalvalues.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/captureutils.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/filenamehandler.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/filenamepattern.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/screenshotsaver.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/systemnotification.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/desktopfileparse.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/pathinfo.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/loadspinner.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/imagelabel.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/notificationwidget.cpp
    ${PROJECT_SOURCE_DIR}/graphics.qrc)

# 无对应 .cpp 的 QObject 头：必须进 SOURCES，否则 AUTOMOC 不生成 moc_capturetool.cpp
set(KFS_PIN_TOOLFACTORY_MOC_HEADERS
    ${PROJECT_SOURCE_DIR}/src/tools/capturetool.h)

set(KFS_PIN_TOOLFACTORY_LIBS
    Qt5::Test
    Qt5::Widgets
    Qt5::Svg
    Qt5::Network
    Qt5::DBus
    kfs-platform-kiran)

set(KFS_PIN_TOOLFACTORY_DEFS
    IMGUR_CLIENT_ID="test-imgur-client-id"
    APP_PREFIX="/usr")
