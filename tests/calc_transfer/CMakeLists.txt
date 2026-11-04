# SPDX-License-Identifier: GPL-3.0-or-later
add_executable(tst_calc_prepared_paste tst_calc_prepared_paste.cpp)
target_link_libraries(tst_calc_prepared_paste PRIVATE calc_transfer Qt6::Test)
qqo_set_strict_warnings(tst_calc_prepared_paste)
add_test(NAME tst_calc_prepared_paste COMMAND tst_calc_prepared_paste)
set_tests_properties(tst_calc_prepared_paste PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
