# 测试入口只负责公共方法和子项目装配。

include(${CMAKE_CURRENT_SOURCE_DIR}/common/KfsTestHelpers.cmake)

add_subdirectory(common)
add_subdirectory(cmake)
add_subdirectory(core)
add_subdirectory(dbus)
add_subdirectory(editor)
