# SPDX-License-Identifier: GPL-3.0-or-later
# M114 (D-131): compound files and VBA projects. tst_cfb — the MS-CFB writer
# read back by CfbReader and by python's olefile (an independent reader),
# DIFAT-sized files, invalid names; tst_vba_project — [MS-OVBA] compression
# against the specification's worked examples, the 2.4.3 data encryption,
# the dir stream, a project made from module sources and read back, and an
# Excel-shaped project (performance caches, a UserForm designer, references
# the model does not hold) edited and written back.
find_package(Python3 COMPONENTS Interpreter)

foreach(name IN ITEMS tst_cfb tst_vba_project)
    add_executable(${name} ${name}.cpp vba_test_support.h)
    target_link_libraries(${name} PRIVATE vba_project office_cfb Qt6::Test)
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/libs/vba_project/src)
    target_compile_definitions(${name} PRIVATE
        QQO_OLEFILE_CHECK="${CMAKE_CURRENT_SOURCE_DIR}/olefile_check.py"
        QQO_PYTHON="${Python3_EXECUTABLE}")
    qqo_set_strict_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()
