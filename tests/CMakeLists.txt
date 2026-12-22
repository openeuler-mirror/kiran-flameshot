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
    ${PROJECT_SOURCE_DIR}/src/utils/confighandler.cpp)
target_include_directories(tst_filenamehandler PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(tst_filenamehandler PRIVATE Qt5::Test Qt5::Widgets Qt5::DBus)
add_test(NAME integration.editor.filenamehandler COMMAND tst_filenamehandler)
set_tests_properties(integration.editor.filenamehandler PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;DBUS_SESSION_BUS_ADDRESS=;HOME=${_kfs_filename_env}/home;XDG_CONFIG_HOME=${_kfs_filename_env}/config;XDG_DATA_HOME=${_kfs_filename_env}/data;XDG_CACHE_HOME=${_kfs_filename_env}/cache")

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
