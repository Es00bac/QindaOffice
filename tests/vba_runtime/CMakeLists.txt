# SPDX-License-Identifier: GPL-3.0-or-later
# M114 (D-131): the VBA language and library (vba_runtime) through a test
# host: tst_vba_language (statements, procedures, classes, error handling,
# refusals, the budget) and tst_vba_library (the VBA functions and Format).
foreach(name IN ITEMS tst_vba_language tst_vba_library)
    add_executable(${name} ${name}.cpp vba_test_host.h)
    target_link_libraries(${name} PRIVATE vba_runtime Qt6::Test)
    qqo_set_strict_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()
