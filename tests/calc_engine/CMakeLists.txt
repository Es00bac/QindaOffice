# SPDX-License-Identifier: GPL-3.0-or-later

function(qqo_add_calc_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE calc_engine Qt6::Test)
    target_compile_definitions(${name} PRIVATE SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    qqo_set_strict_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

qqo_add_calc_test(tst_calc_parser)
qqo_add_calc_test(tst_calc_functions)
qqo_add_calc_test(tst_calc_recalc)
qqo_add_calc_test(tst_calc_numfmt)
# M107 (D-124): the whole of Excel's number format grammar and the Format Cells categories.
qqo_add_calc_test(tst_calc_numfmt_m107)
# M107 (D-124): named cell styles, the 60 table styles and their layering, whole-row and -column formats.
qqo_add_calc_test(tst_calc_styles_m107)
qqo_add_calc_test(tst_calc_table_styles_m107)
qqo_add_calc_test(tst_calc_csv)
qqo_add_calc_test(tst_calc_structure)
qqo_add_calc_test(tst_calc_chart_copy)
qqo_add_calc_test(tst_calc_chart_anchors)
qqo_add_calc_test(tst_calc_chart_sources)
qqo_add_calc_test(tst_calc_images)
qqo_add_calc_test(tst_calc_rules)
# M66 (D-075): dynamic arrays spill.
qqo_add_calc_test(tst_calc_spill)
# M66 (D-075): links, outlines, protection and the source journal.
qqo_add_calc_test(tst_calc_features)
qqo_add_calc_test(tst_calc_protected_ranges)
qqo_add_calc_test(tst_calc_range_permissions)
# M69 (D-078): Excel tables and structured references; array constants,
# lifting, implicit intersection, legacy array formulas, relative names.
qqo_add_calc_test(tst_calc_tables)
qqo_add_calc_test(tst_calc_arrays)
# M74 (D-083): PivotTables — layouts, summaries and Show Values As against
# hand-worked grids (pivot_fixture.h), grouping, sort, filters, refresh,
# GETPIVOTDATA, structural edits, Show Details and the styles.
qqo_add_calc_test(tst_calc_pivot)
qqo_add_calc_test(tst_calc_pivot_values)
qqo_add_calc_test(tst_calc_pivot_edit)
# M78 (D-087): the data tools — Text to Columns, Remove Duplicates and
# Consolidate (tst_calc_datatools) and Flash Fill's patterns
# (tst_calc_flashfill).
qqo_add_calc_test(tst_calc_datatools)
qqo_add_calc_test(tst_calc_flashfill)
# M78 (D-087): Goal Seek and the Scenario Manager; data tables.
qqo_add_calc_test(tst_calc_whatif)
qqo_add_calc_test(tst_calc_datatables)
# M78 (D-087): sheet printing — pages cut by Excel's rules (paper, margins,
# scale, Fit to, breaks, titles, headings, page order, print areas), the
# Breaks commands, print settings through structural edits, and the header
# and footer codes.
qqo_add_calc_test(tst_calc_pagelayout)
# M78 (D-087): every conditional-format kind (cellIs with formula operands,
# text, blanks, errors, Top 10, averages, duplicates, dates occurring, colour
# scales, Excel 2007 and 2010 data bars, icon sets) over a rule's whole
# sqref, and every validation kind and operator.
qqo_add_calc_test(tst_calc_condformat)
qqo_add_calc_test(tst_calc_validation)
# M82 (D-091): Excel's Custom Views — Add, Show, Delete, the table refusal
# and structural edits.
qqo_add_calc_test(tst_calc_views)
# M89 (D-097): the formula bar's completion — functions with their
# arguments, names, tables and columns.
qqo_add_calc_test(tst_calc_completion)

# M90 (D-098): Data ▸ Solver — textbook LPs, branch and bound, GRG
# Nonlinear, Evolutionary, Excel's statuses and refusals, the model as
# Excel's solver_* names and the Answer Report.
qqo_add_calc_test(tst_calc_solver)
qqo_add_calc_test(tst_calc_solver_model)
# M90 (D-098): sparklines (ranges, values, axes, theme colours, structural
# edits), Table Design's rename and resize, kept rules' formulas through
# structural edits.
qqo_add_calc_test(tst_calc_sparklines)

qqo_add_calc_test(tst_calc_aggregate_visibility)

qqo_add_calc_test(tst_calc_pivot_m90)

# M100 (D-116): the financial functions - Microsoft's examples, the identities
# they keep and the hand-worked rows where LibreOffice differs - and the
# engineering and maths functions the same way.
qqo_add_calc_test(tst_calc_functions_m100)
qqo_add_calc_test(tst_calc_functions_m100_eng)

# M101 (D-117): the statistical functions Excel has that QindaCalc lacked -
# Microsoft's printed examples, the rows LibreOffice cannot answer, inverses
# in the tails, large degrees of freedom, dynamic-array behaviour; regression
# (LINEST, LOGEST, TREND, GROWTH) and FORECAST.ETS in their own suites.
qqo_add_calc_test(tst_calc_stats)
qqo_add_calc_test(tst_calc_regression)
qqo_add_calc_test(tst_calc_forecast)

# M102 (D-118): LAMBDA and the 365 formula language - closures, defined-name
# LAMBDAs and recursion, the helpers (MAP ... MAKEARRAY), the union /
# intersection / trim reference operators.
qqo_add_calc_test(tst_calc_lambda)
qqo_add_calc_test(tst_calc_refops)
qqo_add_calc_test(tst_calc_text_m102)
qqo_add_calc_test(tst_calc_info_m102)
qqo_add_calc_test(tst_calc_groupby)
# M99 (D-115): the cell format model, rich text, PHONETIC, tab colours.
qqo_add_calc_test(tst_calc_style_model)
# M103 (D-119): 3-D references (tst_calc_3d) and external workbook links
# (tst_calc_extlinks).
qqo_add_calc_test(tst_calc_3d)
qqo_add_calc_test(tst_calc_extlinks)

# M104 (D-121): the Formulas tab's engine — the function catalogue, Evaluate
# Formula's stepping evaluator (equal to the real one on a corpus), calculation
# modes, iterative calculation and precision as displayed, formula auditing,
# Excel's error-checking rules and defined names.
qqo_add_calc_test(tst_calc_catalogue)
qqo_add_calc_test(tst_calc_evalsteps)
qqo_add_calc_test(tst_calc_calcmodes)
qqo_add_calc_test(tst_calc_audit)
qqo_add_calc_test(tst_calc_errorrules)
qqo_add_calc_test(tst_calc_names)

# M106 (D-123): AutoFill's series kinds, the Series dialog's maths and the
# custom lists.
qqo_add_calc_test(tst_calc_fill)
# M106 (D-123): Insert / Delete Cells and moves — Excel's reference rules and what follows.
qqo_add_calc_test(tst_calc_cells)
# M106 (D-123): Go To Special's predicates, Find and Replace's options.
qqo_add_calc_test(tst_calc_find_select)
# M108 (D-125): Data-tab tools - Sort (levels on values, colours, icons and
# custom lists; what moves with a row; filtered rows) and AutoFilter.
qqo_add_calc_test(tst_calc_sort)
qqo_add_calc_test(tst_calc_filter)
qqo_add_calc_test(tst_calc_filter_state)
qqo_add_calc_test(tst_calc_advanced_filter)
qqo_add_calc_test(tst_calc_subtotal)
qqo_add_calc_test(tst_calc_forecast_sheet)
qqo_add_calc_test(tst_calc_toolpak)
qqo_add_calc_test(tst_calc_toolpak_tables)
qqo_add_calc_test(tst_calc_text_query)

# M111: comment identities, replies, resolution and structural movement.
qqo_add_calc_test(tst_calc_threads)
qqo_add_calc_test(tst_calc_cross_move)

qqo_add_calc_test(tst_calc_line_edits)
qqo_add_calc_test(tst_calc_pivot_workflows)
qqo_add_calc_test(tst_calc_pivot_item_formula)
qqo_add_calc_test(tst_calc_pivot_items)
qqo_add_calc_test(tst_calc_drawing_order)
qqo_add_calc_test(tst_calc_selectors)
qqo_add_calc_test(tst_calc_selector_paint)
