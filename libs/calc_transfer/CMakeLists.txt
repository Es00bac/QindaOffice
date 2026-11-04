# SPDX-License-Identifier: GPL-3.0-or-later
# Shared detached cell capture and Paste Special, without application/desktop IO.
add_library(calc_transfer STATIC
    src/cell_clip.h src/cell_clip.cpp src/cell_clip_threads.cpp src/cell_clip_areas.cpp
    src/cell_paste.h src/cell_paste.cpp src/cell_paste_parts.cpp
    src/cell_paste_plan.cpp src/cell_paste_plan_p.h)
target_sources(calc_transfer PRIVATE src/format_brush.h src/format_brush.cpp src/format_paint.cpp
    src/format_paint_p.h src/format_paint_protection.cpp src/format_paint_metadata.cpp src/copy_formula.h src/copy_formula.cpp)
target_include_directories(calc_transfer PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>)
target_link_libraries(calc_transfer PUBLIC calc_engine Qt6::Core)
qqo_set_strict_warnings(calc_transfer)
