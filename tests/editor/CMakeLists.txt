# 编辑器组件和纯函数测试。

# captureutils 的行为对照。纯函数部分直接断言，光标与绘制部分
# 在 offscreen QPA 下用真实对象驱动，不需要替身，也不需要真实 X server。
kfs_add_test_executable(TARGET tst_captureutils
    SOURCES
        tst_captureutils.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/captureutils.cpp
        # 光标形状来自 qrc；没有资源时 QCursor 构造会失败并回落为默认箭头。
        ${PROJECT_SOURCE_DIR}/graphics.qrc
    LIBRARIES Qt5::Widgets)
kfs_add_qtest(TARGET tst_captureutils
    TEST_NAME integration.editor.captureutils
    ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# TextSizeButton 组件测试（offscreen，真实控件）。
kfs_add_test_executable(TARGET tst_textsizebutton
    SOURCES
        tst_textsizebutton.cpp
        ${PROJECT_SOURCE_DIR}/src/tools/text/textsizebutton.cpp
    LIBRARIES Qt5::Widgets)
kfs_add_qtest(TARGET tst_textsizebutton
    TEST_NAME integration.editor.textsizebutton
    ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# SaveMenuController 组件测试（offscreen，真实 QMenu 与 QAction）。
kfs_add_test_executable(TARGET tst_savemenucontroller
    SOURCES
        tst_savemenucontroller.cpp
        ${PROJECT_SOURCE_DIR}/src/widgets/capture/savemenucontroller.cpp
    LIBRARIES Qt5::Widgets)
kfs_add_qtest(TARGET tst_savemenucontroller
    TEST_NAME integration.editor.savemenucontroller
    ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# SelectionHintLabel 组件测试（offscreen，真实父 widget 与几何）。
kfs_add_test_executable(TARGET tst_selectionhintlabel
    SOURCES
        tst_selectionhintlabel.cpp
        ${PROJECT_SOURCE_DIR}/src/widgets/capture/selectionhintlabel.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/captureutils.cpp
        ${PROJECT_SOURCE_DIR}/graphics.qrc
    LIBRARIES Qt5::Widgets)
kfs_add_qtest(TARGET tst_selectionhintlabel
    TEST_NAME integration.editor.selectionhintlabel
    ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# 截取目标选择：纯函数，不依赖 X server，也不需要 QPA。
kfs_add_test_executable(TARGET tst_windowselection
    SOURCES tst_windowselection.cpp
    LIBRARIES Qt5::Core)
kfs_add_qtest(TARGET tst_windowselection
    TEST_NAME integration.editor.windowselection)

# 文件名模式展开：纯函数，不读配置，因此不需要 QPA、X server 或 D-Bus。
kfs_add_test_executable(TARGET tst_filenamepattern
    SOURCES
        tst_filenamepattern.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/filenamepattern.cpp
    LIBRARIES Qt5::Core)
kfs_add_qtest(TARGET tst_filenamepattern
    TEST_NAME integration.editor.filenamepattern)

# 落盘主路径依赖 QStandardPaths，用 CTest ENVIRONMENT 注入临时 HOME/XDG_*。
kfs_create_test_environment(OUTPUT_VAR _kfs_filename_env
    NAME filenamehandler-env)
kfs_add_test_executable(TARGET tst_filenamehandler
    SOURCES
        tst_filenamehandler.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/filenamehandler.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/filenamehandler.h
        ${PROJECT_SOURCE_DIR}/src/utils/filenamepattern.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/screenshotsaver.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/systemnotification.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/systemnotification.h
        ${PROJECT_SOURCE_DIR}/src/utils/confighandler.cpp
        ${PROJECT_SOURCE_DIR}/src/widgets/capture/capturebuttonorder.cpp
    LIBRARIES
        Qt5::Widgets
        Qt5::DBus)
kfs_add_qtest(TARGET tst_filenamehandler
    TEST_NAME integration.editor.filenamehandler
    ENVIRONMENT
        ${_kfs_filename_env}
        QT_QPA_PLATFORM=offscreen
        DBUS_SESSION_BUS_ADDRESS=)

# Pin 几何与缩放下限纯函数（header-only，不依赖 QPA）。
kfs_add_test_executable(TARGET tst_pingeometry
    SOURCES tst_pingeometry.cpp
    LIBRARIES Qt5::Gui)
kfs_add_qtest(TARGET tst_pingeometry
    TEST_NAME integration.editor.pingeometry)

# ZoomMagnifier 在自定义 main 中通过公共模块准备隔离 X11 显示。
kfs_add_test_executable(TARGET tst_zoommagnifier
    SOURCES
        tst_zoommagnifier.cpp
        ${PROJECT_SOURCE_DIR}/src/widgets/capture/zoommagnifier.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/captureutils.cpp
        ${PROJECT_SOURCE_DIR}/graphics.qrc
    LIBRARIES Qt5::Widgets kfs-test-common)
kfs_add_qtest(TARGET tst_zoommagnifier
    TEST_NAME integration.editor.zoommagnifier
    ENVIRONMENT XDG_SESSION_TYPE=wayland WAYLAND_DISPLAY=wayland-1 QT_SCALE_FACTOR=2
    SKIP_RETURN_CODE 77)

# Pin 按钮表与默认配置（不链接 ToolFactory）。
kfs_create_test_environment(OUTPUT_VAR _kfs_pinbuttons_env
    NAME pinbuttons-env)
kfs_add_test_executable(TARGET tst_pinbuttons
    SOURCES
        tst_pinbuttons.cpp
        ${PROJECT_SOURCE_DIR}/src/widgets/capture/capturebuttonorder.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/confighandler.cpp
    LIBRARIES Qt5::Widgets)
kfs_add_qtest(TARGET tst_pinbuttons
    TEST_NAME integration.editor.pinbuttons
    ENVIRONMENT
        ${_kfs_pinbuttons_env}
        QT_QPA_PLATFORM=offscreen)

include(${CMAKE_CURRENT_SOURCE_DIR}/kfs-pin-toolfactory-sources.cmake)
kfs_create_test_environment(OUTPUT_VAR _kfs_pinbuttonlistview_env
    NAME pinbuttonlistview-env)
kfs_add_test_executable(TARGET tst_pinbuttonlistview
    SOURCES
        tst_pinbuttonlistview.cpp
        ${KFS_PIN_TOOLFACTORY_SOURCES}
        ${KFS_PIN_TOOLFACTORY_MOC_HEADERS}
    LIBRARIES ${KFS_PIN_TOOLFACTORY_LIBS}
    DEFINITIONS ${KFS_PIN_TOOLFACTORY_DEFS})
kfs_add_qtest(TARGET tst_pinbuttonlistview
    TEST_NAME integration.editor.pinbuttonlistview
    ENVIRONMENT
        ${_kfs_pinbuttonlistview_env}
        QT_QPA_PLATFORM=offscreen)

# 截图工具栏宽度与边缘定位：默认 13 个、全选 14 个按钮都不重叠、不越界。
kfs_create_test_environment(OUTPUT_VAR _kfs_capturetoolbar_env
    NAME capturetoolbar-env)
kfs_add_test_executable(TARGET tst_capturetoolbar
    SOURCES
        tst_capturetoolbar.cpp
        ${KFS_PIN_TOOLFACTORY_SOURCES}
        ${KFS_PIN_TOOLFACTORY_MOC_HEADERS}
    LIBRARIES ${KFS_PIN_TOOLFACTORY_LIBS}
    DEFINITIONS ${KFS_PIN_TOOLFACTORY_DEFS})
kfs_add_qtest(TARGET tst_capturetoolbar
    TEST_NAME integration.editor.capturetoolbar
    ENVIRONMENT
        ${_kfs_capturetoolbar_env}
        QT_QPA_PLATFORM=offscreen)

include(${CMAKE_CURRENT_SOURCE_DIR}/kfs-pin-pintool-sources.cmake)
kfs_create_test_environment(OUTPUT_VAR _kfs_pintool_env
    NAME pintool-env)
kfs_add_test_executable(TARGET tst_pintool
    SOURCES
        tst_pintool.cpp
        ${KFS_PIN_PINTOOL_SOURCES}
        ${KFS_PIN_PINTOOL_MOC_HEADERS}
    LIBRARIES ${KFS_PIN_PINTOOL_LIBS}
    DEFINITIONS ${KFS_PIN_PINTOOL_DEFS})
kfs_add_qtest(TARGET tst_pintool
    TEST_NAME integration.editor.pintool
    ENVIRONMENT
        ${_kfs_pintool_env}
        QT_QPA_PLATFORM=offscreen)

kfs_create_test_environment(OUTPUT_VAR _kfs_pinwidget_env
    NAME pinwidget-env)
kfs_add_test_executable(TARGET tst_pinwidget
    SOURCES
        tst_pinwidget.cpp
        ${KFS_PIN_PINTOOL_SOURCES}
        ${KFS_PIN_PINTOOL_MOC_HEADERS}
    LIBRARIES ${KFS_PIN_PINTOOL_LIBS}
    DEFINITIONS ${KFS_PIN_PINTOOL_DEFS})
kfs_add_qtest(TARGET tst_pinwidget
    TEST_NAME integration.editor.pinwidget
    ENVIRONMENT
        ${_kfs_pinwidget_env}
        QT_QPA_PLATFORM=offscreen
        DBUS_SESSION_BUS_ADDRESS=)
