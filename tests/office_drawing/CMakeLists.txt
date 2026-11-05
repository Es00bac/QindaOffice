# SPDX-License-Identifier: GPL-3.0-or-later
add_executable(tst_drawing_doc tst_drawing_doc.cpp)
target_link_libraries(tst_drawing_doc PRIVATE office_drawing Qt6::Test Qt6::Gui)
target_include_directories(tst_drawing_doc PRIVATE ${PROJECT_SOURCE_DIR}/tests)
qqo_set_strict_warnings(tst_drawing_doc)
add_test(NAME tst_drawing_doc COMMAND tst_drawing_doc)
set_tests_properties(tst_drawing_doc PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
