# SingleApplication 跨进程身份测试，无须真实 X server 或 D-Bus。
kfs_add_test_executable(TARGET tst_singleapplication
    SOURCES tst_singleapplication.cpp
    LIBRARIES Qt5::Widgets kfs-singleapplication)
kfs_add_qtest(TARGET tst_singleapplication
    TEST_NAME integration.core.singleapplication
    ENVIRONMENT QT_QPA_PLATFORM=offscreen)
