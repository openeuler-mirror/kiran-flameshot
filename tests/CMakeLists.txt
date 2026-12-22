# CTest 入口。
#
# 集成检查写成普通 CMake 脚本，因此也可以手动执行：
# cmake -DKFS_EXECUTABLE=... -P <script>。

add_test(NAME cmake.cli-smoke
    COMMAND ${CMAKE_COMMAND}
        -DKFS_EXECUTABLE=$<TARGET_FILE:kiran-flameshot>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/integration/cmake/cli-smoke.cmake)

# 常驻实例冷启动：bash 驱动 + C++ 替身，跑在私有会话总线上。
# 进程编排与日志比对放在 shell 里；替身只负责在进程内注册服务名并记录收到的
# 调用，不模拟业务，因此测试不依赖 X server 与托盘。
add_executable(kfs-fake-daemon
    integration/dbus/fake-daemon.cpp)
target_link_libraries(kfs-fake-daemon PRIVATE Qt5::Core Qt5::DBus)

find_program(KFS_DBUS_RUN_SESSION dbus-run-session)
find_program(KFS_BASH NAMES bash)
# 五种时序：正常激活、激活失败、慢启动成功、客户端等待超时、总线激活超时。
set(_kfs_dbus_modes activation unavailable slow client-timeout activation-timeout)
if(KFS_DBUS_RUN_SESSION AND KFS_BASH)
    foreach(_kfs_mode IN LISTS _kfs_dbus_modes)
        add_test(NAME integration.dbus.daemon-${_kfs_mode}
            COMMAND ${KFS_BASH}
                ${CMAKE_CURRENT_SOURCE_DIR}/integration/dbus/run-daemon-activation.sh
                $<TARGET_FILE:kiran-flameshot>
                $<TARGET_FILE:kfs-fake-daemon>
                ${_kfs_mode}
                ${CMAKE_CURRENT_BINARY_DIR}/daemon-${_kfs_mode})
    endforeach()
elseif(CMAKE_VERSION VERSION_GREATER_EQUAL 3.16)
    # 依赖缺失时仍注册测试并标记跳过，让 ctest 能看见覆盖缺口；不再引用不存在的
    # ${KFS_BASH}。SKIP_REGULAR_EXPRESSION 从 CMake 3.16 起可用。
    foreach(_kfs_mode IN LISTS _kfs_dbus_modes)
        add_test(NAME integration.dbus.daemon-${_kfs_mode}
            COMMAND ${CMAKE_COMMAND} -E echo "SKIP: bash 或 dbus-run-session 未找到")
        set_tests_properties(integration.dbus.daemon-${_kfs_mode} PROPERTIES
            SKIP_REGULAR_EXPRESSION "SKIP:")
    endforeach()
else()
    message(STATUS "dbus-run-session 或 bash 未找到，且 CMake < 3.16 无法标记跳过")
endif()

# staging 安装到构建树内部，测试因此自包含，也不会触碰主机上的安装。
set(KFS_INSTALL_STAGE "${CMAKE_BINARY_DIR}/stage/install-layout")
add_test(NAME cmake.install-layout
    COMMAND ${CMAKE_COMMAND}
        -DKFS_BUILD_DIR=${CMAKE_BINARY_DIR}
        -DSTAGE=${KFS_INSTALL_STAGE}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/integration/cmake/install-layout.cmake)

# captureutils 的行为对照。纯函数部分直接断言，光标与绘制部分
# 在 offscreen QPA 下用真实对象驱动，不需要替身，也不需要真实 X server。
add_executable(tst_captureutils
    integration/editor/tst_captureutils.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/captureutils.cpp
    # 光标形状来自 qrc；没有资源时 QCursor 构造会失败并回落为默认箭头，
    # 那样就测不到真实行为。
    ${PROJECT_SOURCE_DIR}/graphics.qrc)
target_include_directories(tst_captureutils PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_captureutils PRIVATE Qt5::Test Qt5::Widgets)
add_test(NAME integration.editor.captureutils COMMAND tst_captureutils)
set_tests_properties(integration.editor.captureutils PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# TextSizeButton 组件测试（offscreen，真实控件）。
add_executable(tst_textsizebutton
    integration/editor/tst_textsizebutton.cpp
    ${PROJECT_SOURCE_DIR}/src/tools/text/textsizebutton.cpp)
target_include_directories(tst_textsizebutton PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_textsizebutton PRIVATE Qt5::Test Qt5::Widgets)
add_test(NAME integration.editor.textsizebutton COMMAND tst_textsizebutton)
set_tests_properties(integration.editor.textsizebutton PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# SaveMenuController 组件测试（offscreen，真实 QMenu 与 QAction）。
add_executable(tst_savemenucontroller
    integration/editor/tst_savemenucontroller.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/capture/savemenucontroller.cpp)
target_include_directories(tst_savemenucontroller PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_savemenucontroller PRIVATE Qt5::Test Qt5::Widgets)
add_test(NAME integration.editor.savemenucontroller COMMAND tst_savemenucontroller)
set_tests_properties(integration.editor.savemenucontroller PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# SelectionHintLabel 组件测试（offscreen，真实父 widget 与几何）。
add_executable(tst_selectionhintlabel
    integration/editor/tst_selectionhintlabel.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/capture/selectionhintlabel.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/captureutils.cpp
    ${PROJECT_SOURCE_DIR}/graphics.qrc)
target_include_directories(tst_selectionhintlabel PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_selectionhintlabel PRIVATE Qt5::Test Qt5::Widgets)
add_test(NAME integration.editor.selectionhintlabel COMMAND tst_selectionhintlabel)
set_tests_properties(integration.editor.selectionhintlabel PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# 截取目标选择：纯函数（激活窗口优先，其次窗口栈自顶向下的第一个合法窗口），
# 不依赖 X server，也不需要 QPA。
add_executable(tst_windowselection
    integration/editor/tst_windowselection.cpp)
target_include_directories(tst_windowselection PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_windowselection PRIVATE Qt5::Test Qt5::Core)
add_test(NAME integration.editor.windowselection COMMAND tst_windowselection)

# 文件名模式展开：默认模式、strftime 字段、非法字符清洗、超长回退。
# 纯函数，不读配置，因此不需要 QPA、X server 或 D-Bus。
add_executable(tst_filenamepattern
    integration/editor/tst_filenamepattern.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/filenamepattern.cpp)
target_include_directories(tst_filenamepattern PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_filenamepattern PRIVATE Qt5::Test Qt5::Core)
add_test(NAME integration.editor.filenamepattern COMMAND tst_filenamepattern)

# 落盘主路径：目录回退链、查重、扩展名归一与写入失败。
# 目录回退依赖 QStandardPaths，因此用 ENVIRONMENT 注入临时 HOME/XDG_*，
# 保证测试不会读写真实用户目录。
set(_kfs_filename_env "${CMAKE_CURRENT_BINARY_DIR}/filenamehandler-env")
file(MAKE_DIRECTORY
    "${_kfs_filename_env}/home"
    "${_kfs_filename_env}/config"
    "${_kfs_filename_env}/data"
    "${_kfs_filename_env}/cache")
add_executable(tst_filenamehandler
    integration/editor/tst_filenamehandler.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/filenamehandler.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/filenamehandler.h
    ${PROJECT_SOURCE_DIR}/src/utils/filenamepattern.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/screenshotsaver.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/systemnotification.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/systemnotification.h
    ${PROJECT_SOURCE_DIR}/src/utils/confighandler.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/capture/capturebuttonorder.cpp)
target_include_directories(tst_filenamehandler PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_filenamehandler PRIVATE Qt5::Test Qt5::Widgets Qt5::DBus)
add_test(NAME integration.editor.filenamehandler COMMAND tst_filenamehandler)
set_tests_properties(integration.editor.filenamehandler PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;DBUS_SESSION_BUS_ADDRESS=;HOME=${_kfs_filename_env}/home;XDG_CONFIG_HOME=${_kfs_filename_env}/config;XDG_DATA_HOME=${_kfs_filename_env}/data;XDG_CACHE_HOME=${_kfs_filename_env}/cache")

# Pin 几何与缩放下限纯函数（header-only，不依赖 QPA）。
add_executable(tst_pingeometry integration/editor/tst_pingeometry.cpp)
target_include_directories(tst_pingeometry PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_pingeometry PRIVATE Qt5::Test Qt5::Gui)
add_test(NAME integration.editor.pingeometry COMMAND tst_pingeometry)

# ZoomMagnifier。纯几何部分直接断言；绘制部分把真实控件渲染到
# QImage，而控件在构造期取整屏快照，因此与编辑器基线一样需要 Xvfb。
add_executable(tst_zoommagnifier
    integration/editor/tst_zoommagnifier.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/capture/zoommagnifier.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/captureutils.cpp
    ${PROJECT_SOURCE_DIR}/graphics.qrc)
target_include_directories(tst_zoommagnifier PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_zoommagnifier PRIVATE Qt5::Test Qt5::Widgets)
add_test(NAME integration.editor.zoommagnifier
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/integration/editor/run-legacy-editor.sh
            $<TARGET_FILE:tst_zoommagnifier>)
set_tests_properties(integration.editor.zoommagnifier PROPERTIES SKIP_RETURN_CODE 77)

# Pin 按钮表与默认配置（不链接 ToolFactory）。
set(_kfs_pinbuttons_env "${CMAKE_CURRENT_BINARY_DIR}/pinbuttons-env")
file(MAKE_DIRECTORY
    "${_kfs_pinbuttons_env}/home"
    "${_kfs_pinbuttons_env}/config"
    "${_kfs_pinbuttons_env}/data"
    "${_kfs_pinbuttons_env}/cache")
add_executable(tst_pinbuttons
    integration/editor/tst_pinbuttons.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/confighandler.cpp
    ${PROJECT_SOURCE_DIR}/src/widgets/capture/capturebuttonorder.cpp)
target_include_directories(tst_pinbuttons PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_pinbuttons PRIVATE Qt5::Test Qt5::Widgets)
add_test(NAME integration.editor.pinbuttons COMMAND tst_pinbuttons)
set_tests_properties(integration.editor.pinbuttons PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${_kfs_pinbuttons_env}/home;XDG_CONFIG_HOME=${_kfs_pinbuttons_env}/config;XDG_DATA_HOME=${_kfs_pinbuttons_env}/data;XDG_CACHE_HOME=${_kfs_pinbuttons_env}/cache")

include(${CMAKE_CURRENT_SOURCE_DIR}/integration/cmake/kfs-pin-toolfactory-sources.cmake)
set(_kfs_pinbuttonlistview_env "${CMAKE_CURRENT_BINARY_DIR}/pinbuttonlistview-env")
file(MAKE_DIRECTORY
    "${_kfs_pinbuttonlistview_env}/home"
    "${_kfs_pinbuttonlistview_env}/config"
    "${_kfs_pinbuttonlistview_env}/data"
    "${_kfs_pinbuttonlistview_env}/cache")
add_executable(tst_pinbuttonlistview
    integration/editor/tst_pinbuttonlistview.cpp
    ${KFS_PIN_TOOLFACTORY_SOURCES}
    ${KFS_PIN_TOOLFACTORY_MOC_HEADERS})
target_include_directories(tst_pinbuttonlistview PRIVATE ${PROJECT_SOURCE_DIR})
target_compile_definitions(tst_pinbuttonlistview PRIVATE ${KFS_PIN_TOOLFACTORY_DEFS})
target_link_libraries(tst_pinbuttonlistview PRIVATE ${KFS_PIN_TOOLFACTORY_LIBS})
add_test(NAME integration.editor.pinbuttonlistview COMMAND tst_pinbuttonlistview)
set_tests_properties(integration.editor.pinbuttonlistview PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${_kfs_pinbuttonlistview_env}/home;XDG_CONFIG_HOME=${_kfs_pinbuttonlistview_env}/config;XDG_DATA_HOME=${_kfs_pinbuttonlistview_env}/data;XDG_CACHE_HOME=${_kfs_pinbuttonlistview_env}/cache")

# 截图工具栏宽度与边缘定位：默认 13 个、全选 14 个按钮都不重叠、不越界。
set(_kfs_capturetoolbar_env "${CMAKE_CURRENT_BINARY_DIR}/capturetoolbar-env")
file(MAKE_DIRECTORY
    "${_kfs_capturetoolbar_env}/home"
    "${_kfs_capturetoolbar_env}/config"
    "${_kfs_capturetoolbar_env}/data"
    "${_kfs_capturetoolbar_env}/cache")
add_executable(tst_capturetoolbar
    integration/editor/tst_capturetoolbar.cpp
    ${KFS_PIN_TOOLFACTORY_SOURCES}
    ${KFS_PIN_TOOLFACTORY_MOC_HEADERS})
target_include_directories(tst_capturetoolbar PRIVATE ${PROJECT_SOURCE_DIR})
target_compile_definitions(tst_capturetoolbar PRIVATE ${KFS_PIN_TOOLFACTORY_DEFS})
target_link_libraries(tst_capturetoolbar PRIVATE ${KFS_PIN_TOOLFACTORY_LIBS})
add_test(NAME integration.editor.capturetoolbar COMMAND tst_capturetoolbar)
set_tests_properties(integration.editor.capturetoolbar PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${_kfs_capturetoolbar_env}/home;XDG_CONFIG_HOME=${_kfs_capturetoolbar_env}/config;XDG_DATA_HOME=${_kfs_capturetoolbar_env}/data;XDG_CACHE_HOME=${_kfs_capturetoolbar_env}/cache")

include(${CMAKE_CURRENT_SOURCE_DIR}/integration/cmake/kfs-pin-pintool-sources.cmake)
set(_kfs_pintool_env "${CMAKE_CURRENT_BINARY_DIR}/pintool-env")
file(MAKE_DIRECTORY
    "${_kfs_pintool_env}/home"
    "${_kfs_pintool_env}/config"
    "${_kfs_pintool_env}/data"
    "${_kfs_pintool_env}/cache")
add_executable(tst_pintool
    integration/editor/tst_pintool.cpp
    ${KFS_PIN_PINTOOL_SOURCES}
    ${KFS_PIN_PINTOOL_MOC_HEADERS})
target_include_directories(tst_pintool PRIVATE ${PROJECT_SOURCE_DIR})
target_compile_definitions(tst_pintool PRIVATE ${KFS_PIN_PINTOOL_DEFS})
target_link_libraries(tst_pintool PRIVATE ${KFS_PIN_PINTOOL_LIBS})
add_test(NAME integration.editor.pintool COMMAND tst_pintool)
set_tests_properties(integration.editor.pintool PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${_kfs_pintool_env}/home;XDG_CONFIG_HOME=${_kfs_pintool_env}/config;XDG_DATA_HOME=${_kfs_pintool_env}/data;XDG_CACHE_HOME=${_kfs_pintool_env}/cache")

set(_kfs_pinwidget_env "${CMAKE_CURRENT_BINARY_DIR}/pinwidget-env")
file(MAKE_DIRECTORY
    "${_kfs_pinwidget_env}/home"
    "${_kfs_pinwidget_env}/config"
    "${_kfs_pinwidget_env}/data"
    "${_kfs_pinwidget_env}/cache")
add_executable(tst_pinwidget
    integration/editor/tst_pinwidget.cpp
    ${KFS_PIN_PINTOOL_SOURCES}
    ${KFS_PIN_PINTOOL_MOC_HEADERS})
target_include_directories(tst_pinwidget PRIVATE ${PROJECT_SOURCE_DIR})
target_compile_definitions(tst_pinwidget PRIVATE ${KFS_PIN_PINTOOL_DEFS})
target_link_libraries(tst_pinwidget PRIVATE ${KFS_PIN_PINTOOL_LIBS})
add_test(NAME integration.editor.pinwidget COMMAND tst_pinwidget)
set_tests_properties(integration.editor.pinwidget PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;DBUS_SESSION_BUS_ADDRESS=;HOME=${_kfs_pinwidget_env}/home;XDG_CONFIG_HOME=${_kfs_pinwidget_env}/config;XDG_DATA_HOME=${_kfs_pinwidget_env}/data;XDG_CACHE_HOME=${_kfs_pinwidget_env}/cache")
