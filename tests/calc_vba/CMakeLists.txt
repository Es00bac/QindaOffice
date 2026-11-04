# SPDX-License-Identifier: GPL-3.0-or-later
# M114 (D-131): Excel's object model for VBA (calc_vba) against a
# calc_engine workbook — values, formulas, navigation, edits, formats,
# sheets, names, WorksheetFunction, Application, events, user-defined
# functions with their budget, protection and refusals.
add_executable(tst_calc_vba tst_calc_vba.cpp calc_vba_fixture.h)
target_link_libraries(tst_calc_vba PRIVATE calc_vba Qt6::Test)
qqo_set_strict_warnings(tst_calc_vba)
add_test(NAME tst_calc_vba COMMAND tst_calc_vba)
set_tests_properties(tst_calc_vba PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
add_executable(tst_calc_vba_protection tst_calc_vba_protection.cpp calc_vba_fixture.h)
target_link_libraries(tst_calc_vba_protection PRIVATE calc_vba Qt6::Test)
qqo_set_strict_warnings(tst_calc_vba_protection)
add_test(NAME tst_calc_vba_protection COMMAND tst_calc_vba_protection)
set_tests_properties(tst_calc_vba_protection PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
add_executable(tst_calc_vba_areas tst_calc_vba_areas.cpp calc_vba_fixture.h)
target_link_libraries(tst_calc_vba_areas PRIVATE calc_vba Qt6::Test)
qqo_set_strict_warnings(tst_calc_vba_areas)
add_test(NAME tst_calc_vba_areas COMMAND tst_calc_vba_areas)
set_tests_properties(tst_calc_vba_areas PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
add_executable(tst_calc_vba_transfer tst_calc_vba_transfer.cpp calc_vba_fixture.h)
target_link_libraries(tst_calc_vba_transfer PRIVATE calc_vba Qt6::Test)
qqo_set_strict_warnings(tst_calc_vba_transfer)
add_test(NAME tst_calc_vba_transfer COMMAND tst_calc_vba_transfer)
set_tests_properties(tst_calc_vba_transfer PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
