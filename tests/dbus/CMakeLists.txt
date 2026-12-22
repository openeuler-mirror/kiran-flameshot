# 真实产物 D-Bus 测试只构建，由 QTest 独立编排和执行。

kfs_add_test_executable(TARGET tst_dbusdaemon
    SOURCES
        tst_dbusdaemon.cpp
        dbustestenvironment.cpp
    LIBRARIES
        kfs-test-dbus
        Qt5::Core
        Qt5::Gui
        PkgConfig::X11)
