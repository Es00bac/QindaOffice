# SPDX-License-Identifier: GPL-3.0-or-later
# QindaCalc on QtQuick + QindaTK (docs/plans/qindatk-conversion.md §5.2).
# The engine, controllers and the host are one STATIC library with the
# app's QML module (URI QindaOffice.Calc) so the tests instantiate the
# real window; the executable is main.cpp over it.
set(qindacalc_qml
    qml/CalcGrid.qml
    qml/CalcSheetTabs.qml
    qml/CalcWindow.qml
    qml/CalcRibbonLayout.qml
    qml/ChartDialog.qml
    qml/SpellingDialog.qml
    qml/WorkbookStatisticsDialog.qml
    qml/CalcOptionsDialog.qml
    qml/WorkbookPropertiesDialog.qml qml/DocumentThemeDialog.qml qml/CalcWorkbookDialogs.qml
    qml/QuickAnalysisPopover.qml
    qml/CalcTemplateDialogs.qml qml/TemplateGalleryDialog.qml
    qml/AccessibilityDialog.qml
    qml/EditRangesDialog.qml qml/EditRangeUnlockDialog.qml
    qml/EditRangePermissionsDialog.qml
    qml/ThreadCommentsDialog.qml
    qml/CalcReviewDialogs.qml
    qml/CommentDialog.qml
    qml/CondFormatDialog.qml
    qml/FilterPopover.qml
    qml/LinkDialog.qml
    qml/PivotCreateDialog.qml
    qml/PivotFieldDialog.qml
    qml/PivotFieldsPane.qml
    qml/PivotFilterDialog.qml
    qml/PivotGroupDialog.qml
    qml/PivotOptionsDialog.qml
    qml/PivotValueFieldDialog.qml
    qml/ProtectDialog.qml
    qml/UnprotectDialog.qml
    qml/SizeDialog.qml
    qml/ValidationDialog.qml
    # M78 (D-087): Page Setup, what-if analysis, data tools, rule editing.
    qml/CalcToolDialogs.qml
    qml/CondFormatFormatPanel.qml
    qml/CondFormatRuleDialog.qml
    qml/CondFormatScalePanel.qml
    qml/ConsolidateDialog.qml
    qml/DataTableDialog.qml
    qml/GoalSeekDialog.qml
    qml/GoalSeekStatusDialog.qml
    qml/PageSetupDialog.qml
    qml/PageSetupHeaderTab.qml
    qml/PageSetupMarginsTab.qml
    qml/PageSetupPageTab.qml
    qml/PageSetupSheetTab.qml
    qml/RemoveDuplicatesDialog.qml
    qml/ScenarioEditDialog.qml
    qml/ScenarioManagerDialog.qml
    qml/TextToColumnsDialog.qml
    # M82 (D-091): New Window and Custom Views.
    qml/CalcViewWindows.qml
    qml/CustomViewAddDialog.qml
    qml/CustomViewsDialog.qml
    # M90 (D-098): Solver.
    qml/CalcSolverDialogs.qml
    qml/SolverConstraintDialog.qml
    qml/SolverDialog.qml
    qml/SolverOptionsDialog.qml
    qml/SolverProgressDialog.qml
    qml/SolverResultsDialog.qml
    # M90 (D-098): sparklines, Table Design.
    qml/CalcSparklineDialogs.qml
        qml/PivotCalculatedDialog.qml
        qml/PivotCalculatedItemDialog.qml
        qml/PivotSolveOrderDialog.qml
        qml/PivotReportPagesDialog.qml
        qml/PivotChartDialog.qml
    qml/SparklineColorsDialog.qml
    qml/SparklineCreateDialog.qml
    qml/SparklineHiddenDialog.qml
    # M103 (D-119): Data ▸ Edit Links.
    qml/EditLinksDialog.qml
    # M104 (D-121): the Formulas tab.
    qml/AddWatchDialog.qml
    qml/CalcFormulaDialogs.qml
    qml/CreateNamesDialog.qml
    qml/ErrorCheckingDialog.qml
    qml/EvaluateFormulaDialog.qml
    qml/FormulaOptionsDialog.qml
    qml/FunctionArgumentsDialog.qml
    qml/InsertFunctionDialog.qml
    qml/NameEditDialog.qml
    qml/NameManagerDialog.qml
    qml/PasteNamesDialog.qml
    qml/ReferenceField.qml
    qml/WatchWindow.qml
    # M114 (D-131): macros and the Developer tab.
    qml/CalcMacroDialogs.qml
    qml/MacroNoticeBar.qml
    qml/MacroRunDialogs.qml
    qml/MacroSettingsDialogs.qml
    qml/MacrosDialog.qml
    qml/VbaEditorWindow.qml
    # M105 (D-122): charts — Insert Chart, Select Data, Change Chart Type, Move
    # Chart and the Format pane.
    qml/CalcSelectorDialogs.qml qml/SelectorInsertDialog.qml qml/SelectorSettingsDialog.qml qml/SelectorConnectionsDialog.qml
    qml/CalcChartDialogs.qml
    qml/ChartFillEditor.qml
    qml/ChartFormatArea.qml
    qml/ChartFormatAxis.qml
    qml/ChartFormatLines.qml
    qml/ChartFormatPane.qml
    qml/ChartPlacementEditor.qml
    qml/ChartFormatModern.qml
    qml/ChartFormatSeries.qml
    qml/ChartMoveDialog.qml
    qml/PictureFormatDialog.qml
        qml/ShapeInsertDialog.qml qml/ShapeFormatDialog.qml qml/ShapeTextEditor.qml
    qml/ChartSelectDataDialog.qml
    qml/ChartTypeDialog.qml
    # M107 (D-124): Format Cells, Cell Styles, Table Styles, Move or Copy, Default Width.
    qml/CalcFormatDialogs.qml
    qml/CellStyleDialog.qml
    qml/CellStylesGallery.qml
    qml/DefaultWidthDialog.qml
    qml/FillEffectsDialog.qml
    qml/FormatCellsAlignmentTab.qml
    qml/FormatCellsBorderTab.qml
    qml/FormatCellsDialog.qml
    qml/FormatCellsFillTab.qml
    qml/FormatCellsFontTab.qml
    qml/FormatCellsNumberTab.qml
    qml/FormatCellsProtectionTab.qml
    qml/FormatColorButton.qml
    qml/MergeStylesDialog.qml
    qml/MoveCopyDialog.qml
    qml/TableElementDialog.qml
    qml/TableStyleDialog.qml
    qml/TableStylesGallery.qml
    # M106 (D-123): everyday editing — Paste Special, Fill, Go To, Find…
    qml/CalcEditingDialogs.qml
    qml/PasteSpecialDialog.qml
    qml/FillSeriesDialog.qml
    qml/CustomListsDialog.qml
    qml/InsertDeleteCellsDialog.qml
    qml/GoToDialog.qml
    qml/GoToSpecialDialog.qml
    qml/FillAcrossDialog.qml
    qml/FindFormatDialog.qml
    qml/FindReplaceDialog.qml
    # M108 (D-125): Sort, the AutoFilter menus and what the lane's later tools add.
    qml/AdvancedFilterDialog.qml
    qml/CalcDataDialogs.qml
    qml/ConnectionPropertiesDialog.qml
    qml/ConnectionsDialog.qml
    qml/CustomFilterDialog.qml
    qml/DataAnalysisDialog.qml
    qml/DataAnalysisParamsDialog.qml
    qml/FilterValueList.qml
    qml/ForecastDialog.qml
    qml/ForecastPreview.qml
    qml/QueriesNotice.qml
    qml/OutlineSettingsDialog.qml
    qml/SubtotalDialog.qml
    qml/SortDialog.qml
    qml/SortListDialog.qml
    qml/SortOptionsDialog.qml
    qml/TextImportDialog.qml
    qml/Top10FilterDialog.qml
)
foreach(qml_file IN LISTS qindacalc_qml)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()

qt_add_library(qindacalc_app STATIC)
qt_add_qml_module(qindacalc_app
    URI QindaOffice.Calc
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    DEPENDENCIES QtQuick QindaTK QindaOffice.Shell QindaOffice.Ai
    SOURCES
        src/calc_clipboard.cpp src/calc_clipboard.h
        src/calc_spelling.cpp src/calc_spelling.h src/calc_spelling_edit.cpp
        src/calc_proof_text.h src/calc_proof_scan.cpp src/calc_proof_edit.cpp
        src/calc_review.cpp src/calc_review.h
        src/calc_edit_access.cpp src/calc_edit_access.h
        src/calc_edit_ranges.h src/calc_edit_ranges.cpp src/calc_edit_ranges_edit.cpp src/calc_edit_ranges_unlock.cpp
        src/calc_windows_identity.h src/calc_windows_identity.cpp
        src/calc_edit_ranges_permissions.cpp
        src/calc_edit_ranges_refs.h src/calc_edit_ranges_refs.cpp
        src/calc_review_statistics.cpp
        src/calc_accessibility_scan.h src/calc_accessibility_scan.cpp src/calc_accessibility_contrast.cpp
        src/calc_accessibility_eval.h
        src/calc_accessibility.h src/calc_accessibility.cpp src/calc_accessibility_edit.cpp
        src/calc_host.cpp src/calc_host.h
        src/calc_host_ai.cpp
        src/calc_host_completion.cpp
        src/calc_tools.cpp src/calc_tools.h
        src/calc_agent.h src/calc_agent_state.cpp src/calc_agent_actions.cpp
        src/calc_host_format.cpp
        src/calc_host_features.cpp
        src/calc_host_rules.cpp
        src/calc_host_structure.cpp
        src/calc_host_text.cpp
        src/calc_host_tables.cpp
        src/calc_host_pivot.cpp
        src/calc_host_pivot_pane.cpp
        src/calc_host_pivot_workflows.cpp
        src/calc_host_pivot_fields.cpp
        src/calc_recovery.cpp src/calc_recovery.h
        src/calc_recovery_rules.cpp src/calc_recovery_rules.h
        src/calc_recovery_features.cpp src/calc_recovery_features.h
        src/calc_rules_ops.cpp
        src/calc_object_ops.cpp
        src/calc_picture_ops.cpp
        src/calc_shape_ops.cpp
        src/calc_shapes.h src/calc_shapes.cpp src/calc_shape_text.cpp
        src/shape_preview_item.h src/shape_preview_item.cpp
        src/calc_drawing_theme.h src/calc_drawing_theme.cpp
        src/spreadsheet_item_shapes.cpp
        src/spreadsheet_item_drawings.cpp
        src/calc_drawing_gesture.h src/calc_drawing_gesture.cpp
        src/calc_pictures.h src/calc_pictures.cpp
        src/calc_picture_clipboard.h src/calc_picture_clipboard.cpp
        src/calc_shape_clipboard.h src/calc_shape_clipboard.cpp
        src/calc_drawing_clipboard_history.h src/calc_drawing_clipboard_history.cpp
        src/calc_cell_ops.cpp
        src/calc_feature_ops.cpp
        src/calc_table_ops.cpp
        src/calc_pivot_ops.cpp
        src/calc_recovery_pivots.cpp src/calc_recovery_pivots.h
        src/calc_recovery_selectors.cpp src/calc_recovery_selectors.h
        src/calc_selectors.h src/calc_selectors.cpp src/calc_selectors_settings.cpp src/calc_selectors_actions.cpp
        src/spreadsheet_item_selectors.cpp src/calc_print_selectors.cpp
        src/calc_recovery_charts.cpp src/calc_recovery_charts.h
        src/calc_recovery_drawings.cpp src/calc_recovery_drawings.h
    src/calc_structure_ops.cpp
        src/calc_undo.cpp src/calc_undo.h
        src/chart_item.cpp src/chart_item.h
        src/spreadsheet_document.cpp src/spreadsheet_document.h
        src/spreadsheet_item.cpp src/spreadsheet_item.h
        src/spreadsheet_item_input.cpp
        src/spreadsheet_item_paint.cpp
        src/spreadsheet_item_outline.cpp
        src/spreadsheet_item_pivot.cpp
        # M78 (D-087)
        src/calc_cell_look.cpp src/calc_cell_look.h
        src/calc_condformat_maps.cpp src/calc_condformat_maps.h
        src/calc_host_condformat.cpp
        src/calc_host_edit.cpp
        src/calc_host_datatools.cpp
        src/calc_host_pagelayout.cpp
        src/calc_host_pagesetup.cpp
        src/calc_host_whatif.cpp
        src/calc_m78_ops.cpp
        src/calc_print.cpp src/calc_print.h
        src/calc_recovery_m78.cpp src/calc_recovery_m78.h
        src/spreadsheet_item_overlay.cpp
        # M82 (D-091): Excel's text overflow on screen and paper, panes and Split
        src/calc_text_overflow.cpp src/calc_text_overflow.h
        src/calc_print_cells.cpp src/calc_print_charts.cpp
        src/calc_print_pictures.cpp
        src/calc_print_shapes.cpp
    src/calc_print_notes.cpp src/calc_print_internal.h
        src/spreadsheet_item_cells.cpp src/spreadsheet_item_cells.h
        src/spreadsheet_item_text.cpp
        src/spreadsheet_item_panes.cpp
        src/spreadsheet_item_pagelayout.cpp
        src/calc_options.cpp src/calc_options.h src/calc_option_tools.cpp
        src/calc_autocorrect.cpp src/calc_autocorrect.h src/calc_proof_addresses.cpp src/calc_proof_addresses.h
        src/calc_view_tools.cpp src/calc_view_tools.h
        src/calc_view_state.cpp src/calc_header_assets.h
        src/calc_workbook_tools.cpp src/calc_workbook_tools.h src/calc_workbook_themes.cpp
        src/calc_quick_analysis.h src/calc_quick_analysis.cpp src/calc_quick_analysis_totals.cpp
        src/calc_quick_analysis_preview.cpp src/calc_input_batch.cpp
        src/calc_templates.h src/calc_templates.cpp
        src/calc_document_style.cpp src/calc_document_style.h
        src/spreadsheet_item_background.cpp
        src/calc_host_views.cpp
        # M82 (D-091): Custom Views
        src/calc_recovery_views.cpp src/calc_recovery_views.h
        src/spreadsheet_item_views.cpp
        # M90 (D-098): Solver, sparklines, table design, calculated fields
        src/calc_host_m90.cpp
    src/calc_pivot_calculated.cpp
    src/calc_pivot_items.cpp
    src/calc_host_pivot_items.cpp
        src/calc_solver.cpp src/calc_solver.h
        src/calc_m90_ops.cpp
        src/calc_recovery_sparklines.cpp src/calc_recovery_sparklines.h
        src/calc_sparkline_look.cpp src/calc_sparkline_look.h
        src/calc_sparklines.cpp src/calc_sparklines.h
        src/calc_sparklines_edit.cpp
        # M99 (D-115): cell formats and rich text as JSON (recovery, clipboard)
        src/calc_style_json.cpp src/calc_style_json.h
        src/calc_cell_paint.cpp src/calc_cell_paint.h
        src/calc_format_ops.cpp
        src/calc_host_borders.cpp
        src/calc_host_align.cpp
        src/calc_cell_text.cpp src/calc_cell_text.h
        # M103 (D-119): Edit Links, the update notice bar, the links in recovery
        src/calc_link_ops.cpp
        src/calc_links.cpp src/calc_links.h
        src/calc_recovery_links.cpp src/calc_recovery_links.h
        src/calc_recovery_values.cpp src/calc_recovery_values.h
        # M104 (D-121): the Formulas tab - the controller, its document operations and recovery
        src/calc_formulas_ops.cpp
        src/calc_formulas.cpp src/calc_formulas.h
        src/calc_formulas_library.cpp
        src/calc_formulas_names.cpp
        src/calc_formulas_audit.cpp
        src/calc_formulas_errors.cpp
        src/calc_formulas_calc.cpp
        src/calc_audit_view.h
        src/spreadsheet_item_audit.cpp
        src/calc_recovery_formulas.cpp src/calc_recovery_formulas.h
        # M114 (D-131): macros, the Visual Basic editor, macro security
        src/calc_host_output.cpp
        src/calc_host_macros.cpp
        src/calc_macro_security.cpp src/calc_macro_security.h
        src/calc_macros.cpp src/calc_macros.h
        src/calc_macros_editor.cpp
        src/calc_macros_run.cpp
        src/calc_recovery_vba.cpp src/calc_recovery_vba.h
        # M105 (D-122): charts
        src/calc_chart_ops.cpp
        src/calc_charts.cpp src/calc_charts.h
        src/calc_charts_actions.cpp
        src/calc_charts_dialogs.cpp
        src/calc_charts_edit.cpp
        src/calc_charts_format.cpp
        src/calc_charts_tables.h
        src/calc_host_charts.cpp
        src/spreadsheet_item_charts.cpp
        src/spreadsheet_item_pictures.cpp
        # M107 (D-124): cell styles, table styles and default formats in the recovery payload
        src/calc_recovery_formats.cpp src/calc_recovery_formats.h
        # M107 (D-124): Format Cells, Cell Styles, table styles, Format Painter
        src/calc_cell_styles.cpp src/calc_cell_styles.h
        src/calc_format_cells.h
        src/calc_format_cells_actions.cpp
        src/calc_format_cells_apply.cpp
        src/calc_format_cells_numbers.cpp
        src/calc_format_cells_state.cpp
        src/calc_format_colors.cpp src/calc_format_internal.h
        src/calc_format_painter.cpp src/calc_format_painter.h
        src/calc_format_preview.cpp src/calc_format_preview.h
        src/calc_host_m107.cpp
        src/calc_table_styles.cpp src/calc_table_styles.h
        src/calc_table_look.cpp src/calc_table_look.h
        # M106 (D-123): everyday editing — Paste Special and the clipboard's
        # blocks (JSON, HTML, text).
        src/calc_clip_block.cpp src/calc_clip_block.h
        src/calc_clip_json.cpp
        src/calc_clip_html.cpp
        src/calc_clip_html_parse.cpp
        src/calc_clip_css.cpp src/calc_clip_css.h
        src/calc_paste.h
        src/calc_paste_ops.cpp
        src/calc_paste_plan.h src/calc_paste_plan.cpp
        src/calc_custom_lists.cpp src/calc_custom_lists.h
        src/calc_fill_ops.cpp src/calc_fill_ops.h
        src/calc_fill_prepare.cpp src/calc_fill_prepare.h
        src/calc_editing.cpp src/calc_editing.h
        src/calc_editing_paste.cpp
        src/calc_editing_fill.cpp
        src/calc_editing_cells.cpp
        src/calc_editing_select.cpp
        src/calc_editing_find.cpp
        src/calc_editing_group.cpp
        src/calc_clear_ops.cpp
        src/calc_find_ops.cpp
        src/calc_group_ops.cpp
        src/calc_edit_plan.h src/calc_edit_plan.cpp
        src/calc_format_plan.h src/calc_format_plan.cpp src/calc_named_style_ops.cpp src/calc_painter_ops.cpp
        src/calc_cells_ops.cpp
        src/calc_block_plan.h src/calc_block_plan.cpp
        src/spreadsheet_item_drag.cpp
        src/spreadsheet_item_areas.cpp
        src/spreadsheet_item_edit.cpp
        # M108 (D-125): the Data-tab tools - Sort, the AutoFilter menus, and
        # what follows in the lane's later groups.
        src/calc_analysis.cpp src/calc_analysis.h
        src/calc_analysis_fields.cpp
        src/calc_analysis_forecast.cpp
        src/calc_analysis_tools.cpp
        src/calc_queries.cpp src/calc_queries.h
        src/calc_queries_import.cpp
        src/calc_queries_refresh.cpp
        src/calc_data_ops.cpp
        src/calc_data_support.h
        src/calc_host_advanced.cpp
        src/calc_host_subtotal.cpp
        src/calc_host_filter.cpp
        src/calc_host_m108.cpp
        src/calc_host_sort.cpp
        src/calc_recovery_filters.cpp src/calc_recovery_filters.h
    QML_FILES ${qindacalc_qml}
)
target_include_directories(qindacalc_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(qindacalc_app PUBLIC office_quick office_quickplugin office_ai office_aiplugin calc_io calc_vba calc_transfer KF6::SonnetCore)
target_link_libraries(qindacalc_app PRIVATE Qt6::Concurrent)
target_compile_definitions(qindacalc_app PRIVATE QT_NO_CAST_FROM_ASCII)
if(QQO_WITH_CHARTS)
    # The chart surface is the custom ChartItem (D-036); C++ only needs the
    # flag, and QtCharts is not involved anywhere.
    target_compile_definitions(qindacalc_app PUBLIC QQO_WITH_CHARTS)
endif()
qqo_set_strict_warnings(qindacalc_app)

qt_add_executable(qindacalc main.cpp)
target_link_libraries(qindacalc PRIVATE qindacalc_app qindacalc_appplugin)
target_compile_definitions(qindacalc PRIVATE
    QQO_DESKTOP_ID="org.qindaqt.QindaCalc"
    QT_NO_CAST_FROM_ASCII
)
qqo_set_strict_warnings(qindacalc)
qqo_desktop_runtime(qindacalc)
install(TARGETS qindacalc RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ${PROJECT_SOURCE_DIR}/data/templates/QindaCalc
    DESTINATION ${CMAKE_INSTALL_DATADIR}/qindaoffice/templates)
install(FILES ${PROJECT_SOURCE_DIR}/data/org.qindaqt.QindaCalc.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
