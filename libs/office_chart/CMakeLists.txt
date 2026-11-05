# SPDX-License-Identifier: GPL-3.0-or-later

# office_chart (M105, D-122): the one DrawingML chart stack of the suite —
# the read model of a chart part (every classic Excel chart type and element,
# chart_model.h), the reader that derives it from the part's XML tree
# (chart_read.h), the painter that draws it (chart_paint.h), the trendline
# and error-bar arithmetic, the catalogue of Excel's chart kinds, the edit
# operations that change a chart by patching a COPY of its XML tree
# (chart_doc.h) and the generator for a chart made here, written as Excel
# writes one (chart_new.h). QindaCalc draws charts from live cells through
# it, QindaShow and QindaWrite read and paint their charts through it. Qt
# Core/Gui + office_ooxml only: no Quick, no desktop archives, no
# calc_engine (QindaCalc hands in its number formatter).
add_library(office_chart STATIC
    src/chart_ex_axis.cpp
    src/chart_ex_axis.h
    src/chart_ex.cpp
    src/chart_ex.h
    src/chart_ex_write.cpp
    src/chart_ex_data.cpp
    src/chart_ex_series.h
    src/chart_modern_stats.cpp
    src/chart_modern_stats.h
    src/chart_build.cpp
    src/chart_build.h
    src/chart_catalog.cpp
    src/chart_catalog.h
    src/chart_doc.cpp
    src/chart_doc_query.cpp
    src/chart_doc.h
    src/chart_doc_convert.cpp
    src/chart_doc_data.cpp
    src/chart_doc_internal.h
    src/chart_doc_kind.cpp
    src/chart_doc_series.cpp
    src/chart_doc_style.cpp
    src/chart_model.h
    src/chart_new.cpp
    src/chart_new.h
    src/chart_numfmt.cpp
    src/chart_numfmt.h
    src/chart_snapshot.h
    src/chart_snapshot.cpp
    src/chart_paint_modern.cpp
    src/chart_paint.cpp
    src/chart_paint.h
    src/chart_paint_axes.cpp
    src/chart_paint_cartesian.cpp
    src/chart_paint_groups.cpp
    src/chart_paint_internal.h
    src/chart_paint_labels.cpp
    src/chart_paint_legend.cpp
    src/chart_paint_polar.cpp
    src/chart_paint_stock.cpp
    src/chart_paint_table.cpp
    src/chart_paint_surface.cpp
    src/chart_paint_util.cpp
    src/chart_read.h
    src/chart_refs.cpp
    src/chart_refs.h
    src/chart_read_internal.h
    src/chart_read_plot.cpp
    src/chart_read_series.cpp
    src/chart_read_style.cpp
    src/chart_stats.cpp
    src/chart_stats.h
    src/chart_style.h
    src/chart_xml.cpp
    src/chart_xml.h
)

target_include_directories(office_chart
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/qindaoffice>
)

target_link_libraries(office_chart PUBLIC Qt6::Core Qt6::Gui office_ooxml)

qqo_set_strict_warnings(office_chart)
