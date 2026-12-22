# 独立执行或由 CTest 驱动的 CMake 集成检查。

kfs_add_cmake_script_test(NAME cmake.cli-smoke
    SCRIPT cli-smoke.cmake
    ARGUMENTS -DKFS_EXECUTABLE=$<TARGET_FILE:kiran-flameshot>)

# staging 安装到构建树内部，测试因此自包含，也不会触碰主机上的安装。
set(KFS_INSTALL_STAGE "${CMAKE_BINARY_DIR}/stage/install-layout")
kfs_add_cmake_script_test(NAME cmake.install-layout
    SCRIPT install-layout.cmake
    ARGUMENTS
        -DKFS_BUILD_DIR=${CMAKE_BINARY_DIR}
        -DSTAGE=${KFS_INSTALL_STAGE})
