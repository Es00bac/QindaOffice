# SPDX-License-Identifier: GPL-3.0-or-later
# QindaCalc's gates over the QtQuick app: the document and host
# (tst_calc_window), the grid, strips, clipboard, find/replace and
# structural commands through the real window (tst_calc_ui), the rule
# commands (tst_calc_rules_ui), links / outlines / protection / spills
# (tst_calc_features_ui, M66), tables, array formulas and chart sheets
# (tst_calc_tables_ui, M69), PivotTables (tst_calc_pivot_ui, M74), M78's
# what-if, printing, data tools and conditional formats (tst_calc_whatif_ui,
# tst_calc_print_ui, tst_calc_datatools_ui, tst_calc_condformat_ui), M82's
# text overflow on screen and paper (tst_calc_overflow_ui), Split, New
# Window and Custom Views, M89 Formula AutoComplete, M90 Solver and the
# panel export through the desktop's validator (tst_calc_menu_export), M99's
# cell formatting — commands, painting and the paper / clipboard / recovery
# paths (tst_calc_format_ui, _paint_ui, _data_ui). Every test links the app's static QML
# module, so a source added to apps/qindacalc/CMakeLists.txt is in every test.
find_package(PkgConfig REQUIRED)
pkg_check_modules(POPPLER_QT6 REQUIRED poppler-qt6)

foreach(name IN ITEMS tst_calc_autocorrect tst_calc_options_ui tst_calc_window tst_calc_sample tst_calc_ui tst_calc_rules_ui
                      tst_calc_menu_export tst_calc_tools tst_calc_agent tst_calc_features_ui
                      tst_calc_tables_ui tst_calc_pivot_ui tst_calc_pivot_m112_ui tst_calc_selectors_ui tst_calc_pivot_protection tst_calc_pivot_items_ui
                      tst_calc_whatif_ui tst_calc_print_ui tst_calc_datatools_ui tst_calc_condformat_ui
                      tst_calc_overflow_ui tst_calc_views_ui tst_calc_display_ui tst_calc_workbook_ui tst_calc_templates_ui tst_calc_quick_analysis_ui tst_calc_completion_ui
                      tst_calc_solver_ui tst_calc_sparklines_ui tst_calc_m90_ui
                      tst_calc_lambda_ui tst_calc_format_ui tst_calc_format_paint_ui
                      tst_calc_format_data_ui tst_calc_links_ui tst_calc_3d_ui
                      tst_calc_formulas_library_ui tst_calc_formulas_names_ui
                      tst_calc_formulas_audit_ui tst_calc_formulas_errors_ui tst_calc_formulas_calc_ui
                      tst_calc_format_dialog_ui tst_calc_styles_ui tst_calc_table_styles_ui
                      tst_calc_format_number_ui tst_calc_data_ui tst_calc_analysis_ui tst_calc_review_ui tst_calc_spelling_ui
                      tst_calc_statistics_ui tst_calc_accessibility_ui tst_calc_accessibility_scan tst_calc_protected_ranges_ui tst_calc_range_permissions_ui tst_calc_sheet_protection_ui tst_calc_vba_areas_ui tst_calc_group_transactions tst_calc_group_transfers tst_calc_block_transactions tst_calc_group_formats tst_calc_painter_transactions tst_calc_pictures_ui tst_calc_picture_edit_ui tst_calc_picture_clipboard tst_calc_shapes tst_calc_shape_edit_ui tst_calc_shape_clipboard tst_calc_drawing_order_ui)
    add_executable(${name} ${name}.cpp calc_test_support.h calc_m78_support.h calc_format_support.h
                   calc_formulas_support.h)
    target_link_libraries(${name} PRIVATE qindacalc_app qindacalc_appplugin Qt6::Test)
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/apps ${PROJECT_SOURCE_DIR}/tests)
    target_compile_definitions(${name} PRIVATE QQO_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/tests/qml_fixtures")
    qqo_set_strict_warnings(${name})
    qqo_desktop_runtime(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endforeach()

if(QQO_AGENT_SOURCE_DIR)
    set(QQO_AGENT_CLI "${QQO_AGENT_SOURCE_DIR}/tools/agent/qinda-agent")
else()
    find_program(QQO_AGENT_CLI NAMES qinda-agent REQUIRED)
endif()
target_compile_definitions(tst_calc_agent PRIVATE QQO_AGENT_CLI="${QQO_AGENT_CLI}")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME calc_agent_process
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/agent_process_smoke.py
            $<TARGET_FILE:qindacalc> ${QQO_AGENT_CLI})
set_tests_properties(calc_agent_process PROPERTIES TIMEOUT 120)

# M69 (D-078): tables, array formulas and chart sheets through the window;
# its chart-sheet workbook is built with calc_io's Excel package builder.
target_link_libraries(tst_calc_tables_ui PRIVATE office_ooxml KF6::Archive)
# M74 (D-083): the hand-built Excel PivotTables come from the same builder.
target_link_libraries(tst_calc_pivot_ui PRIVATE office_ooxml KF6::Archive)

# The print-path gates in tst_calc_window and tst_calc_print_ui (M78) and
# the overflow on paper (tst_calc_overflow_ui, M82) read the produced PDF back.
foreach(name IN ITEMS tst_calc_window tst_calc_print_ui tst_calc_overflow_ui tst_calc_m90_ui tst_calc_format_data_ui tst_calc_pictures_ui tst_calc_workbook_ui tst_calc_drawing_order_ui tst_calc_selectors_ui)
    target_link_libraries(${name} PRIVATE ${POPPLER_QT6_LIBRARIES})
    target_include_directories(${name} PRIVATE ${POPPLER_QT6_INCLUDE_DIRS})
    target_compile_options(${name} PRIVATE ${POPPLER_QT6_CFLAGS_OTHER})
endforeach()

target_link_libraries(tst_calc_m90_ui PRIVATE office_ooxml KF6::Archive)
# M103 (D-119): the notice bar and Edit Links over hand-built Excel packages.
target_link_libraries(tst_calc_links_ui PRIVATE office_ooxml KF6::Archive)

# M114 (D-131): macros, the Visual Basic editor, macro security and the
# Developer tab through the window; its .xlsm is calc_io's Excel package
# builder around a project vba_project writes.
add_executable(tst_calc_macros_ui tst_calc_macros_ui.cpp calc_test_support.h calc_m78_support.h)
target_link_libraries(tst_calc_macros_ui PRIVATE qindacalc_app qindacalc_appplugin Qt6::Test office_ooxml KF6::Archive vba_project)
target_include_directories(tst_calc_macros_ui PRIVATE ${PROJECT_SOURCE_DIR}/apps ${PROJECT_SOURCE_DIR}/tests)
target_compile_definitions(tst_calc_macros_ui PRIVATE QQO_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/tests/qml_fixtures")
qqo_set_strict_warnings(tst_calc_macros_ui)
qqo_desktop_runtime(tst_calc_macros_ui)
add_test(NAME tst_calc_macros_ui COMMAND tst_calc_macros_ui)
set_tests_properties(tst_calc_macros_ui PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# M105 (D-122): charts through the window — the same fixture as every Calc UI
# test; the schema check reuses the office_chart tests' xmllint helper.
foreach(name IN ITEMS tst_calc_charts_ui tst_calc_charts_sheet)
    add_executable(${name} ${name}.cpp calc_test_support.h calc_m78_support.h)
    target_link_libraries(${name} PRIVATE qindacalc_app qindacalc_appplugin Qt6::Test office_ooxml)
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/apps ${PROJECT_SOURCE_DIR}/tests)
    target_compile_definitions(${name} PRIVATE QQO_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/tests/qml_fixtures")
    qqo_set_strict_warnings(${name})
    qqo_desktop_runtime(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endforeach()

# M106 (D-123): everyday editing through the real window — Paste Special and the
# Paste gallery, the clipboard's HTML and text (tst_calc_paste_ui); AutoFill and
# the Fill menu, Insert / Delete Cells and drag and drop, multi-area selections,
# Go To, Find and Replace, the Clear menu and sheet grouping.
foreach(name IN ITEMS tst_calc_paste_ui tst_calc_clip_html_ui tst_calc_fill_ui tst_calc_edit_ui tst_calc_group_ui tst_calc_edit_grabs tst_calc_copy_areas_ui)
    add_executable(${name} ${name}.cpp calc_test_support.h calc_m78_support.h)
    target_link_libraries(${name} PRIVATE qindacalc_app qindacalc_appplugin Qt6::Test)
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/apps ${PROJECT_SOURCE_DIR}/tests)
    target_compile_definitions(${name} PRIVATE QQO_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/tests/qml_fixtures")
    qqo_set_strict_warnings(${name})
    qqo_desktop_runtime(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endforeach()

# Selection-filter commands save real packages and validate their filter markup.
target_link_libraries(tst_calc_data_ui PRIVATE office_ooxml KF6::Archive)

# M111: legacy-source and recovery fixtures use the OPC package builder.
target_link_libraries(tst_calc_review_ui PRIVATE office_ooxml KF6::Archive)

# Picture editing validates its authored XLSX package against ECMA-376.
target_link_libraries(tst_calc_picture_edit_ui PRIVATE office_ooxml KF6::Archive)
target_link_libraries(tst_calc_picture_clipboard PRIVATE office_ooxml KF6::Archive)

target_link_libraries(tst_calc_display_ui PRIVATE office_ooxml KF6::Archive)

target_link_libraries(tst_calc_workbook_ui PRIVATE office_ooxml KF6::Archive)
# D-153 native shapes: XML inspection and schema-validated saves.
target_link_libraries(tst_calc_shapes PRIVATE office_ooxml KF6::Archive)
target_link_libraries(tst_calc_shape_edit_ui PRIVATE office_ooxml KF6::Archive)
target_link_libraries(tst_calc_shape_clipboard PRIVATE office_ooxml KF6::Archive)

target_link_libraries(tst_calc_templates_ui PRIVATE office_ooxml KF6::Archive)

target_link_libraries(tst_calc_quick_analysis_ui PRIVATE office_ooxml KF6::Archive)
