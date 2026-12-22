# bundled 第三方源码。默认保持上游原样；确有必要时才做最小改动，并在
# 下面登记改动点与原因，便于升级上游时复核。
#
# 已修改（相对上游 3.0.10）：
#   singleapplication
#     - 新增可选参数 applicationIdUserData，参与实例身份哈希；
#     - 移除信号处理函数中的 Qt 析构与 exit，退出由应用事件循环处理；
#
# 这些库保留各自上游的许可证：
#   singleapplication   MIT（见 singleapplication/LICENSE）
#   Qt-Color-Widgets    LGPL-3.0-or-later with exception（见 Qt-Color-Widgets/COPYING）

add_library(kfs-singleapplication STATIC
    singleapplication/singleapplication.cpp
    singleapplication/singleapplication.h
    singleapplication/singleapplication_p.h)
target_include_directories(kfs-singleapplication PUBLIC singleapplication)
target_link_libraries(kfs-singleapplication PUBLIC
    Qt5::Core
    Qt5::Network
    Qt5::Widgets)

# singleapplication.h 在没有该宏时默认继承 QCoreApplication，而本项目需要
# QApplication：宏必须对库自身和所有使用者取同一值，否则同一个类在不同编译单元
# 里基类不同（ODR 违反），表现为无参启动时创建 QMenu 直接 abort。
target_compile_definitions(kfs-singleapplication PUBLIC
    QAPPLICATION_CLASS=QApplication)

add_library(kfs-color-widgets STATIC
    Qt-Color-Widgets/src/color_utils.cpp
    Qt-Color-Widgets/src/color_wheel.cpp
    Qt-Color-Widgets/include/color_wheel.hpp
    Qt-Color-Widgets/src/color_widgets.qrc)
target_include_directories(kfs-color-widgets PUBLIC
    Qt-Color-Widgets/include Qt-Color-Widgets/src)
target_link_libraries(kfs-color-widgets PUBLIC Qt5::Gui Qt5::Widgets)
