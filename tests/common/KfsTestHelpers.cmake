# QTest 与 CMake 脚本测试的公共注册方法。

include(CMakeParseArguments)

function(kfs_add_test_executable)
    set(options)
    set(one_value_args TARGET)
    set(multi_value_args SOURCES LIBRARIES DEFINITIONS)
    cmake_parse_arguments(KFS_TEST
        "${options}"
        "${one_value_args}"
        "${multi_value_args}"
        ${ARGN})

    if(NOT KFS_TEST_TARGET)
        message(FATAL_ERROR "kfs_add_test_executable requires TARGET")
    endif()
    if(NOT KFS_TEST_SOURCES)
        message(FATAL_ERROR
            "kfs_add_test_executable(${KFS_TEST_TARGET}) requires SOURCES")
    endif()

    add_executable(${KFS_TEST_TARGET} ${KFS_TEST_SOURCES})
    target_include_directories(${KFS_TEST_TARGET}
        PRIVATE ${PROJECT_SOURCE_DIR})
    target_link_libraries(${KFS_TEST_TARGET}
        PRIVATE Qt5::Test ${KFS_TEST_LIBRARIES})

    if(KFS_TEST_DEFINITIONS)
        target_compile_definitions(${KFS_TEST_TARGET}
            PRIVATE ${KFS_TEST_DEFINITIONS})
    endif()
endfunction()

function(kfs_add_qtest)
    set(options)
    set(one_value_args TARGET TEST_NAME SKIP_RETURN_CODE)
    set(multi_value_args ENVIRONMENT COMMAND_PREFIX)
    cmake_parse_arguments(KFS_QTEST
        "${options}"
        "${one_value_args}"
        "${multi_value_args}"
        ${ARGN})

    if(NOT KFS_QTEST_TARGET OR NOT KFS_QTEST_TEST_NAME)
        message(FATAL_ERROR "kfs_add_qtest requires TARGET and TEST_NAME")
    endif()
    if(NOT TARGET ${KFS_QTEST_TARGET})
        message(FATAL_ERROR
            "kfs_add_qtest target does not exist: ${KFS_QTEST_TARGET}")
    endif()

    if(KFS_QTEST_COMMAND_PREFIX)
        add_test(NAME ${KFS_QTEST_TEST_NAME}
            COMMAND ${KFS_QTEST_COMMAND_PREFIX}
                    $<TARGET_FILE:${KFS_QTEST_TARGET}>)
    else()
        add_test(NAME ${KFS_QTEST_TEST_NAME}
            COMMAND ${KFS_QTEST_TARGET})
    endif()

    if(KFS_QTEST_ENVIRONMENT)
        set_tests_properties(${KFS_QTEST_TEST_NAME} PROPERTIES
            ENVIRONMENT "${KFS_QTEST_ENVIRONMENT}")
    endif()
    if(KFS_QTEST_SKIP_RETURN_CODE)
        set_tests_properties(${KFS_QTEST_TEST_NAME} PROPERTIES
            SKIP_RETURN_CODE "${KFS_QTEST_SKIP_RETURN_CODE}")
    endif()
endfunction()

function(kfs_add_cmake_script_test)
    set(options)
    set(one_value_args NAME SCRIPT)
    set(multi_value_args ARGUMENTS)
    cmake_parse_arguments(KFS_SCRIPT
        "${options}"
        "${one_value_args}"
        "${multi_value_args}"
        ${ARGN})

    if(NOT KFS_SCRIPT_NAME OR NOT KFS_SCRIPT_SCRIPT)
        message(FATAL_ERROR
            "kfs_add_cmake_script_test requires NAME and SCRIPT")
    endif()

    set(script "${KFS_SCRIPT_SCRIPT}")
    if(NOT IS_ABSOLUTE "${script}")
        set(script "${CMAKE_CURRENT_SOURCE_DIR}/${script}")
    endif()
    add_test(NAME ${KFS_SCRIPT_NAME}
        COMMAND ${CMAKE_COMMAND}
                ${KFS_SCRIPT_ARGUMENTS}
                -P "${script}")
endfunction()

function(kfs_create_test_environment)
    set(options)
    set(one_value_args OUTPUT_VAR NAME)
    set(multi_value_args)
    cmake_parse_arguments(KFS_ENV
        "${options}"
        "${one_value_args}"
        "${multi_value_args}"
        ${ARGN})

    if(NOT KFS_ENV_OUTPUT_VAR OR NOT KFS_ENV_NAME)
        message(FATAL_ERROR
            "kfs_create_test_environment requires OUTPUT_VAR and NAME")
    endif()

    set(root "${CMAKE_CURRENT_BINARY_DIR}/${KFS_ENV_NAME}")
    file(MAKE_DIRECTORY
        "${root}/home"
        "${root}/config"
        "${root}/data"
        "${root}/cache")
    set(${KFS_ENV_OUTPUT_VAR}
        "HOME=${root}/home;XDG_CONFIG_HOME=${root}/config;XDG_DATA_HOME=${root}/data;XDG_CACHE_HOME=${root}/cache"
        PARENT_SCOPE)
endfunction()
