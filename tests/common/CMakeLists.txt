# 供所有测试项目复用的进程和隔离环境支持。

add_library(kfs-test-common STATIC
    isolatedx11display.cpp
    testprocess.cpp
    testenvironment.cpp)
target_include_directories(kfs-test-common
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(kfs-test-common
    PUBLIC Qt5::Core Qt5::Test)

add_library(kfs-test-dbus STATIC
    isolateddbussession.cpp)
target_include_directories(kfs-test-dbus
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(kfs-test-dbus
    PUBLIC kfs-test-common Qt5::DBus)
