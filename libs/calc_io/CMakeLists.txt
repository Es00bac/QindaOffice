# SPDX-License-Identifier: GPL-3.0-or-later

# calc_io: the QXlsx <-> calc_engine bridge (plan section 7.2). Reads and
# writes formulas (shared formulas reconstructed by shifting the master's
# AST), values, merges, column widths, number formats and the full style
# set; xlsx_package normalises packages QXlsx cannot read as they are.
# Split in M33: xlsx_read / xlsx_write / xlsx_style. M61 (D-069): typed
# cells straight from the package, Excel's function prefixes, the honest
# writer and its workbook-level post-pass; office_ooxml (D-068) supplies the
# document-properties writer and the XML tree. M66 (D-075): hyperlinks,
# outlines, protection and dynamic arrays (xlsx_read_features,
# xlsx_write_features, xlsx_post_sheet), and the carry stage that keeps the
# parts the engine does not model (xlsx_carry*, through office_ooxml's
# RelationshipCopier). M69 (D-078): structured references and '@' in
# Excel's spelling (xlsx_formula_tokens), table parts with calculated
# columns and totals rows, legacy array formulas, chart sheets carried
# whole (xlsx_carry_chartsheet). M74 (D-083): PivotTables read into the
# model and written as Excel's parts (xlsx_read_pivot*, xlsx_write_pivot*),
# untouched ones carried byte for byte. M78 (D-087): every conditional-format
# and validation kind, kept rules byte for byte, every print setting,
# scenarios and data tables. Qt Core+Gui + KArchive.
add_library(calc_io STATIC
    src/xlsx_selectors.h src/xlsx_selector_xml.h src/xlsx_selector_xml.cpp
    src/xlsx_read_selector_caches.cpp src/xlsx_read_selector_views.cpp
    src/xlsx_plan_selectors.cpp src/xlsx_selector_drawing.cpp
    src/xlsx_selector_parts.h src/xlsx_selector_parts.cpp
    src/xlsx_write_selectors.cpp src/xlsx_write_selector_views.cpp
    src/xlsx_write_selector_cache.h src/xlsx_write_selector_cache.cpp
    src/xlsx_protected_ranges.h src/xlsx_protected_ranges.cpp
    src/xlsx_drawing_info.h src/xlsx_drawing_info.cpp
    src/xlsx_picture.h src/xlsx_picture.cpp
    src/xlsx_object_anchor.h src/xlsx_object_anchor.cpp
    src/xlsx_drawing_ids.h src/xlsx_drawing_ids.cpp
    src/xlsx_shapes.h src/xlsx_shapes.cpp
    src/picture_package.h src/picture_package.cpp
    src/drawing_fragment_style.h src/drawing_fragment_style.cpp
    src/shape_package.h src/shape_package.cpp
    src/xlsx_drawing_anchor.h src/xlsx_drawing_anchor.cpp
    src/xlsx_chart_anchor.h src/xlsx_chart_fallback.h src/xlsx_chart_fallback.cpp
    src/xlsx_chart_anchor.cpp
    src/xlsx_accessibility_edit.h src/xlsx_accessibility_edit.cpp
    src/xlsx_inventory.h src/xlsx_inventory.cpp src/xlsx_inventory_drawing.cpp src/xlsx_inventory_internal.h
    src/xlsx_bridge.h
    src/xlsx_theme.cpp src/xlsx_theme.h src/xlsx_theme_internal.h
    src/xlsx_cf_theme.cpp src/xlsx_cf_theme.h src/xlsx_theme_rules.cpp
    src/xlsx_background.cpp src/xlsx_background.h
    src/xlsx_threads.h src/xlsx_read_threads.cpp src/xlsx_write_threads.cpp
    src/xlsx_print_assets.cpp
    src/xlsx_print_assets.h
    src/xlsx_carry.h
    src/xlsx_carry_book.cpp
    src/xlsx_carry_chartsheet.cpp
    src/xlsx_carry_context.cpp
    src/xlsx_carry_context.h
    src/xlsx_carry_drawing.cpp
    src/xlsx_carry_pictures.cpp
    src/xlsx_carry_chart_anchors.cpp
    src/xlsx_vml_parts.h src/xlsx_vml_parts.cpp
    src/xlsx_carry_phases.h
    src/xlsx_carry_read.cpp
    src/xlsx_carry_sheet.cpp
    src/xlsx_carry_types.h
    src/xlsx_carry_chart_assets.h src/xlsx_carry_chart_assets.cpp
    src/xlsx_carry_write.cpp
    src/xlsx_carry_xml.cpp
    src/xlsx_carry_xml.h
    # M103 (D-119): Excel's externalLink parts.
    src/xlsx_extlinks.h
    src/xlsx_read_extlinks.cpp
    src/xlsx_write_extlinks.cpp
    src/xlsx_formula.cpp
    src/xlsx_formula.h
    src/xlsx_formulas.cpp
    src/xlsx_formulas.h
    src/xlsx_formula_tokens.cpp
    src/xlsx_formula_tokens.h
    src/xlsx_manifest.h
    src/xlsx_package.cpp
    src/xlsx_package.h
    src/xlsx_parts.cpp
    src/xlsx_parts.h
    src/xlsx_pivot_names.cpp
    src/xlsx_pivot_names.h
    src/xlsx_post.cpp
    src/xlsx_post_book.cpp
    src/xlsx_post_book.h
    src/xlsx_post_cells.cpp
    src/xlsx_post_cells.h
    src/xlsx_post_images.cpp
    src/xlsx_post_images.h
    src/xlsx_post_sheet.cpp
    src/xlsx_post_sheet.h
    src/xlsx_post.h
    src/xlsx_read.cpp
    src/xlsx_noise_filter.h
    src/xlsx_read_book.cpp
    src/xlsx_read_cells.cpp
    src/xlsx_read_cells.h
    src/xlsx_read_drawings.cpp
    src/xlsx_read_features.cpp
    src/xlsx_read_features.h
    src/xlsx_read_parts.cpp
    src/xlsx_read_pivot.cpp
    src/xlsx_read_pivot.h
    src/xlsx_read_pivot_cache.cpp
    src/xlsx_pivot_items.h src/xlsx_pivot_items.cpp
    src/xlsx_read_xml.cpp
    src/xlsx_read_xml.h
    src/xlsx_sparklines.cpp
    src/xlsx_sparklines.h
    src/xlsx_style.cpp
    src/xlsx_style.h
    # M99 (D-115): cell formats and rich text read and written in full
    src/xlsx_strings_write.cpp
    src/xlsx_strings_write.h
    src/xlsx_styles_elements.cpp
    # M107 (D-124): table styles, cell styles and whole-row and -column formats
    src/xlsx_table_styles.cpp
    src/xlsx_table_styles.h
    src/xlsx_styles_elements.h
    src/xlsx_styles_read.cpp
    src/xlsx_styles_read.h
    src/xlsx_styles_xf.cpp
    src/xlsx_styles_xf.h
    src/xlsx_styles_write.cpp
    src/xlsx_styles_write.h
    src/xlsx_text.cpp
    src/xlsx_text.h
    src/xlsx_write.cpp
    src/xlsx_write_book.cpp
    src/xlsx_write_book.h
    src/xlsx_write_charts.cpp
    src/xlsx_write_chart_objects.cpp
    src/xlsx_write_charts.h
    src/xlsx_write_features.cpp
    src/xlsx_write_features.h
    src/xlsx_write_pivot.cpp
    src/xlsx_write_pivot.h
    src/xlsx_write_pivot_cache.cpp
    src/xlsx_write_pivot_table.cpp
    src/xlsx_write_rules.cpp
    src/xlsx_write_rules.h
    src/xlsx_write_xml.cpp
    src/xlsx_write_xml.h
    src/xlsx_xml.cpp
    src/xlsx_xml.h
    # M78 (D-087): every conditional-format and validation kind with the
    # rules the model cannot hold kept as written (xlsx_rules.h), every
    # print setting (xlsx_print.h), scenarios and data tables
    # (xlsx_whatif.h), and the post-pass that places them (xlsx_post_m78).
    src/xlsx_dxf.cpp
    src/xlsx_post_m78.cpp
    src/xlsx_post_m78.h
    src/xlsx_print.h
    src/xlsx_read_cfrule.cpp
    src/xlsx_read_condformat.cpp
    src/xlsx_read_print.cpp
    src/xlsx_read_validation.cpp
    src/xlsx_read_whatif.cpp
    src/xlsx_rules.h
    src/xlsx_rules_internal.h
    src/xlsx_rules_names.cpp
    src/xlsx_rules_scan.cpp
    src/xlsx_whatif.h
    src/xlsx_write_cfrule.cpp
    src/xlsx_write_condformat.cpp
    src/xlsx_write_print.cpp
    src/xlsx_write_validation.cpp
    src/xlsx_write_whatif.cpp
    # M82 (D-091): Excel's Custom Views (xlsx_views.h)
    src/xlsx_views.cpp
    src/xlsx_views.h
    # M114 (D-131): VBA projects read into the model and written back
    # when their code changed (xlsx_vba.h, over vba_project).
    src/xlsx_vba.cpp
    src/xlsx_vba.h
)

target_include_directories(calc_io
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/qindaoffice>
)

target_link_libraries(calc_io
    PUBLIC
        calc_engine
        QXlsx::QXlsx
        KF6::Archive
    PRIVATE
        office_ooxml
        vba_project
)

qqo_set_strict_warnings(calc_io)


# M108 (D-125): <autoFilter> and <sortState> in full - every criterion kind
# and sort condition read and written as Excel spells them.
target_sources(calc_io PRIVATE
    src/xlsx_filter.h
    src/xlsx_read_filter.cpp
    src/xlsx_write_filter.cpp
    # M108 (D-125): the legacy text queries (connections.xml textPr + queryTable parts).
    src/xlsx_queries.h
    src/xlsx_read_queries.cpp
    src/xlsx_write_queries.cpp
)
