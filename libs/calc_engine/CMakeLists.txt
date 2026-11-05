# SPDX-License-Identifier: GPL-3.0-or-later

# calc_engine: sparse spreadsheet model, hand-written formula lexer/Pratt
# parser, evaluator with dependency-tracked recalculation, number formats
# and RFC 4180 CSV. M69 (D-078): structured references and Excel tables as
# they are edited (structured_ref, table_refs, table_edit,
# structure_tables), array constants, lifting and implicit intersection
# (eval_lift), legacy array formulas (spill.cpp). M74 (D-083): PivotTables
# (pivot*: caches, grouping, compute, Show Values As, compact / outline /
# tabular layout, the built-in styles, GETPIVOTDATA). M78 (D-087): what-if
# analysis, data tools, sheet printing, every conditional-format and
# validation kind. Qt Core only - never
# links Qt Widgets or the desktop archives (AGENTS.md rules 8/9); every
# behavior here is testable offscreen.
add_library(calc_engine STATIC
    src/protected_range.h src/protected_range.cpp src/protected_range_json.cpp
    src/range_permissions.h src/range_permissions.cpp
    src/cell_protection.h src/cell_protection.cpp
    src/drawing_info.h src/drawing_info.cpp
    src/comment_threads.cpp src/comment_threads.h src/comment_threads_json.cpp
    src/cell.cpp
    src/cell.h
    # M99 (D-115): the cell format model (borders, fills, rich text, ...)
    src/cell_style.cpp
    src/cell_style.h
    src/workbook_styles.cpp
    src/csv.cpp
    src/csv.h
    src/dependencies.cpp
    src/dependencies.h
    src/eval.cpp
    src/eval.h
    src/eval_array.cpp
    src/eval_array.h
    src/eval_lift.cpp
    src/eval_lift.h
    src/eval_refs.cpp
    src/eval_refs.h
    src/formula_print.cpp
    src/hyperlink.cpp
    src/hyperlink.h
    src/image_spec.cpp
    src/drawing_anchor.h src/drawing_objects.h src/drawing_geometry.h
    src/drawing_order.h src/drawing_order.cpp
    src/shape_spec.h src/shape_spec.cpp
    src/shape_paint.h src/shape_paint.cpp
    src/drawing_anchor_json.h src/drawing_anchor_json.cpp
    src/image_spec.h
    src/image_geometry.h src/image_geometry.cpp
    src/image_paint.h src/image_paint.cpp
    src/functions/array_more.cpp
    src/functions/array_shape.cpp
    src/functions/criteria.cpp
    src/functions/database.cpp
    src/functions/engineering.cpp
    src/functions/stats_m69.cpp
    src/functions/date.cpp
    src/functions/date_more.cpp
    src/functions/dynamic_array.cpp
    src/functions/financial.cpp
    src/functions/financial_more.cpp
    src/functions/functions.cpp
    src/functions/functions.h
    # M100 (D-116): bond, discount-security and depreciation functions, the
    # complex-number, Bessel and CONVERT engineering functions, and the maths
    # additions; day_count is the one copy of Excel's day-count conventions.
    src/functions/convert_units.cpp
    src/functions/convert_units.h
    src/functions/complex_number.cpp
    src/functions/complex_number.h
    src/functions/day_count.cpp
    src/functions/day_count.h
    src/functions/engineering_complex.cpp
    src/functions/engineering_convert.cpp
    src/functions/engineering_special.cpp
    src/functions/financial_bonds.cpp
    src/functions/financial_depr.cpp
    src/functions/financial_odd.cpp
    src/functions/m100_args.h
    src/functions/math_m100.cpp
    src/functions/yield_solver.h
    src/functions/logical.cpp
    src/chart_copy.h src/chart_copy.cpp
    src/chart_data.cpp
    src/chart_resolver.h src/chart_resolver.cpp src/chart_resolver_host.h
    src/chart_data.h
    src/chart_spec.cpp
    src/chart_spec.h
    src/functions/lookup.cpp
    src/functions/lookup_more.cpp
    src/functions/conditional_agg.cpp
    src/functions/math_extra.cpp
    src/functions/math_more.cpp
    src/functions/regression.cpp
    src/functions/statistical.cpp
    src/functions/stats_more.cpp
    src/functions/subtotal.cpp
    src/functions/text.cpp
    src/functions/text_more.cpp
    src/lexer.cpp
    src/lexer.h
    src/number_format.cpp
    src/number_format.h
    # M107 (D-124): the whole of Excel's format grammar (tokens, numbers and
    # fractions, dates), the Format Cells categories over it
    src/number_format_catalog.cpp
    src/number_format_catalog.h
    src/number_format_date.cpp
    src/number_format_internal.h
    src/number_format_render.cpp
    src/number_format_tokens.cpp
    src/outline.cpp
    src/outline.h
    src/parser.cpp
    src/parser.h
    src/pivot.h
    src/pivot_workflows.h src/pivot_workflows.cpp
    src/pivot_chart.h src/pivot_chart.cpp
    src/pivot_areas.cpp
    src/pivot_cache.cpp
    src/pivot_cache.h
    src/pivot_compute.cpp
    src/pivot_compute.h
    src/pivot_edit.cpp
    src/pivot_edit.h
    src/pivot_edit_internal.h
    src/pivot_filters.cpp
    src/pivot_dates.cpp
    src/pivot_calculated.cpp
    src/pivot_item_formula.h src/pivot_item_formula.cpp
    src/pivot_item.h src/pivot_item_compute.h src/pivot_item_compute.cpp
    src/pivot_items.h src/pivot_items.cpp
    src/pivot_source_filter.h src/pivot_source_filters.h src/pivot_source_filters.cpp
    src/selector_paint.h src/selector_layout.cpp src/selector_paint.cpp src/selector_paint_styles.cpp
    src/selector_sync.h src/selector_sync.cpp
    src/selector_remap.h src/selector_remap.cpp
    src/selector.h src/selector_query.cpp src/selector_timeline.cpp
    src/selector_edit.h src/selector_edit.cpp
    src/selector_author.h src/selector_author.cpp
    src/pivot_acc.cpp
    src/pivot_group.cpp
    src/pivot_remap.cpp
    src/pivot_layout.cpp
    src/pivot_ops.cpp
    src/pivot_query.cpp
    src/pivot_showas.cpp
    src/pivot_structure.cpp
    src/pivot_style.cpp
    src/pivot_style.h
    src/protection.cpp
    src/protection.h
    src/sheet.cpp
    src/sheet.h
    src/sheet_view.h
    src/range_revision.h src/range_revision.cpp
    src/formula_names.h src/formula_names.cpp
    src/sheet_rules.cpp
    src/sheet_rules.h
    src/sheet_rules_eval.cpp
    src/sheet_source.cpp
    src/sheet_source.h
    src/spill.cpp
    src/structure.cpp
    src/structure.h
    src/insertion_formats.h src/insertion_formats.cpp
    src/line_edits.h src/line_edits.cpp
    src/structure_features.cpp
    src/structure_internal.h
    src/structure_sheets.cpp
    # M107 (D-124): whole-row and whole-column default formats, cell and table styles
    src/structure_styles.cpp
    src/style_edit.cpp
    src/style_edit.h
    src/cell_style_groups.cpp
    src/cell_style_groups.h
    src/named_style_catalog.cpp
    src/named_styles.cpp
    src/named_styles.h
    src/table_style_catalog.cpp
    src/table_styles.cpp
    src/table_styles.h
    src/structure_tables.cpp
    src/structured_ref.cpp
    src/structured_ref.h
    src/table_edit.cpp
    src/table_options.cpp
    src/table_options.h
    src/table_edit.h
    src/table_refs.cpp
    src/table_refs.h
    src/value.cpp
    src/value.h
    src/workbook.cpp
    src/workbook.h
    # M78 (D-087): what-if analysis (goal seek, scenarios, data tables),
    # the data tools (Text to Columns, Flash Fill, Remove Duplicates,
    # Consolidate), sheet printing (pages, headers and footers), every
    # conditional-format and validation kind, and the moves of all of it.
    src/cond_format_internal.h
    src/cond_format_stats.cpp
    # M82 (D-091): Excel's Custom Views
    src/custom_view.cpp
    src/custom_view.h
    src/data_table.cpp
    src/data_table.h
    src/data_tools.cpp
    src/data_tools.h
    src/flash_fill.cpp
    src/flash_fill.h
    src/flash_fill_atoms.cpp
    src/flash_fill_internal.h
    src/goal_seek.cpp
    src/goal_seek.h
    src/header_footer.cpp
    src/header_footer.h
    src/page_layout.cpp
    src/page_layout.h
    src/page_setup.cpp
    src/scenario.cpp
    src/scenario.h
    src/structure_print.cpp
    src/structure_rules.cpp
    src/structure_whatif.cpp
    src/text_to_columns.cpp
    src/text_to_columns.h
    src/validation_eval.cpp
    src/what_if_cells.cpp
    src/what_if_internal.h
    # M90 (D-098): Data ▸ Solver — the model in Excel's names, Simplex LP,
    # GRG Nonlinear, Evolutionary, branch and bound, the Answer Report.
    src/solver.cpp
    src/solver_status.cpp
    src/row_visibility.cpp
    src/solver.h
    src/solver_bnb.cpp
    src/solver_cells.cpp
    src/solver_evolve.cpp
    src/solver_internal.h
    src/solver_lp.cpp
    src/solver_math.h
    src/solver_model.cpp
    src/solver_model.h
    src/solver_nlp.cpp
    src/solver_report.cpp
    # M90 (D-098): sparklines, the theme's colours, kept rules' formulas
    # through structural edits.
    src/sparkline.cpp
    src/sparkline.h
    src/sparkline_values.cpp
    src/structure_kept.cpp
    src/table_design.cpp
    src/table_design.h
    src/document_theme.cpp src/document_theme.h src/sheet_background.h
    src/cond_theme.cpp src/cond_theme.h
    src/theme_colors.cpp
    src/theme_colors.h
    # M102 (D-118): LAMBDA and the 365 formula language - closures and their
    # application, the union / intersection reference operators, the
    # LAMBDA helpers; later files of this milestone are listed below them.
    src/eval_lambda.cpp
    src/eval_lambda.h
    src/eval_lazy.cpp
    src/eval_refops.cpp
    src/node.cpp
    src/functions/lambda_helpers.cpp
    src/functions/areas.cpp
    src/functions/trimrange.cpp
    src/functions/text_split.cpp
    src/functions/regex.cpp
    src/functions/text_bytes.cpp
    src/functions/text_width.cpp
    src/functions/text_m102.h
    src/functions/bahttext.cpp
    src/functions/cell_info.cpp
    src/functions/euro.cpp
    src/functions/filterxml.cpp
    src/functions/groupby.cpp
    src/functions/groupby_axis.cpp
    src/functions/groupby_axis.h
    src/functions/groupby_common.cpp
    src/functions/groupby_common.h
    src/functions/pivotby.cpp
    src/functions/xml_tree.cpp
    src/functions/xpath.h
    src/functions/xpath_ast.h
    src/functions/xpath_eval.cpp
    src/functions/xpath_parse.cpp
)

target_include_directories(calc_engine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/qindaoffice>
)

# M105 (D-122): a chart is its DrawingML tree (office_chart over office_ooxml).
target_link_libraries(calc_engine PUBLIC Qt6::Core office_chart office_drawing)

# M101 (D-117): the statistical functions Excel has that QindaCalc lacked
# (distributions and inverses, tests, regression, forecasting).
target_sources(calc_engine PRIVATE
    src/functions/forecast_ets.cpp
    src/functions/forecast_ets.h
    src/functions/forecast_ets_model.cpp
    src/functions/forecast_ets_series.cpp
    src/functions/regression_fit.cpp
    src/functions/regression_fit.h
    src/functions/regression_m101.cpp
    src/functions/stats_args.h
    src/functions/stats_discrete.cpp
    src/functions/stats_discrete_m101.cpp
    src/functions/stats_dist_m101.cpp
    src/functions/stats_distributions.cpp
    src/functions/stats_m101.cpp
    src/functions/stats_m101.h
    src/functions/stats_math.h
    src/functions/stats_special.cpp
    src/functions/stats_tests_m101.cpp
)

qqo_set_strict_warnings(calc_engine)

# M106 (D-123): everyday editing — AutoFill and Edit ▸ Fill ▸ Series (series
# kinds, the day and month lists and the owner's lists), cell-block shifts
# (Insert / Delete Cells), Find with Excel's options and Go To Special.
target_sources(calc_engine PRIVATE
    src/custom_lists.cpp
    src/custom_lists.h
    src/fill_math.cpp
    src/fill_math.h
    src/fill_number_kind.cpp
    src/fill_series.cpp
    src/fill_series.h
    src/find.cpp
    src/find.h
    src/goto_special.cpp
    src/goto_special.h
    src/range_math.h
    src/structure_cells.cpp
    src/structure_cells.h
    src/structure_cells_internal.h
    src/structure_cells_refs.cpp
    src/structure_cross.cpp
    src/structure_cross_refs.cpp
    src/structure_cross_rules.cpp
    src/structure_cross_internal.h
)


# M89 (D-097): the formula bar's completion — functions with Excel's
# argument names (data/function_signatures.txt, a resource), defined names,
# tables and their columns.
target_sources(calc_engine PRIVATE
    src/formula_completion.cpp
    src/formula_completion.h
)
# M114 (D-131): the workbook's VBA project as the document holds it, and
# the user-defined functions hook (calc_vba provides them).
target_sources(calc_engine PRIVATE
    src/user_functions.h
    src/vba_store.h
    src/workbook_udf.cpp
)
qt_add_resources(calc_engine calc_function_signatures
    PREFIX /qindaoffice/calc
    BASE data
    FILES data/function_signatures.txt
)

# M103 (D-119): 3-D references (sheet_qualifier, eval_span, structure_spans)
# and external workbook links (external_links*).
target_sources(calc_engine PRIVATE
    src/eval_span.cpp
    src/external_links.cpp
    src/external_links.h
    src/external_links_ops.cpp
    src/sheet_qualifier.cpp
    src/sheet_qualifier.h
    src/structure_spans.cpp
)
# M104 (D-121): the Formulas tab's engine — calculation modes, iterative
# calculation and precision as displayed (calc_iterate), the catalogue of
# every function with its category and description (function_catalogue,
# data/function_catalogue.txt), audit queries, Excel's error-checking rules,
# the stepping evaluator behind Evaluate Formula, and defined-name edits.
target_sources(calc_engine PRIVATE
    src/calc_iterate.cpp
    src/calc_settings.h
    src/function_catalogue.cpp
    src/function_catalogue.h
    src/audit.cpp
    src/audit.h
    src/defined_names.cpp
    src/defined_names_labels.cpp
    src/defined_names_internal.h
    src/defined_names.h
    src/error_check.cpp
    src/error_check.h
    src/error_rules.h
    src/eval_steps.cpp
    src/eval_steps_find.cpp
    src/eval_steps_text.cpp
    src/eval_steps_internal.h
    src/eval_steps.h
    src/structure_audit.cpp
)
qt_add_resources(calc_engine calc_function_catalogue
    PREFIX /qindaoffice/calc
    BASE data
    FILES data/function_catalogue.txt
)

# M108 (D-125): Data-tab tools - AutoFilter (the full criteria model, dates,
# colours, icons, applying and re-applying), the Sort dialog's engine, and
# what follows in the lane's later groups.
target_sources(calc_engine PRIVATE
    src/advanced_filter.cpp
    src/advanced_filter.h
    src/auto_outline.cpp
    src/forecast_preview.cpp
    src/forecast_sheet.cpp
    src/forecast_sheet.h
    src/subtotal.cpp
    src/text_query.cpp
    src/text_query_types.cpp
    src/text_query.h
    src/text_query_apply.cpp
    src/toolpak.h
    src/toolpak_anova.cpp
    src/toolpak_common.cpp
    src/toolpak_internal.h
    src/toolpak_random.cpp
    src/toolpak_regression.cpp
    src/toolpak_series.cpp
    src/toolpak_summary.cpp
    src/toolpak_tests.cpp
    src/subtotal.h
    src/cell_colors.cpp
    src/cell_colors.h
    src/filter_apply.cpp
    src/filter_apply.h
    src/filter_dates.cpp
    src/filter_dates.h
    src/filter_eval.cpp
    src/filter_eval.h
    src/filter_items.cpp
    src/filter_model.h
    src/filter_structure.cpp
    src/filter_text.cpp
    src/filter_text.h
    src/sort_internal.h
    src/sort_lists.cpp
    src/sort_move.cpp
    src/sort_range.cpp
    src/sort_range.h
)
