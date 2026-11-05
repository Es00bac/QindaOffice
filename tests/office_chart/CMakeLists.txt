# SPDX-License-Identifier: GPL-3.0-or-later

# office_chart gates (M105, D-122): every kind of the catalogue generated,
# validated against dml-chart.xsd, read back and painted; the reader over
# chart parts written the way Excel writes them; the trendline and
# error-bar arithmetic; the edit operations (chart_doc.h) one by one, each
# result schema-valid. Headless: QT_QPA_PLATFORM=offscreen.
foreach(name IN ITEMS tst_chart_kinds tst_chart_doc tst_chart_modern tst_chart_modern_labels tst_chart_native_data)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE office_chart office_ooxml Qt6::Test Qt6::Gui)
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/tests)
    qqo_set_strict_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()
