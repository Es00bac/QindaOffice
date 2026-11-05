# SPDX-License-Identifier: GPL-3.0-or-later
# DrawingML styles/text and native drawing editing shared across office apps.
add_library(office_drawing STATIC
    src/drawing_doc.h src/drawing_doc.cpp src/drawing_doc_edit.cpp src/drawing_doc_paint.h src/drawing_doc_paint.cpp
    src/drawing_text_edit.h src/drawing_text_edit.cpp
    src/drawing_write.h src/drawing_write.cpp
    src/drawing_context.cpp
    src/drawing_context.h
    src/drawing_style.h
    src/drawing_style_paint.cpp
    src/drawing_style_paint.h
    src/drawing_text.h
    src/drawing_text_paint.cpp
    src/drawing_text_paint.h
    src/drawing_text_read.cpp
    src/drawing_text_read.h
    src/drawing_text_style.cpp
)
target_include_directories(office_drawing PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>)
target_link_libraries(office_drawing PUBLIC office_ooxml Qt6::Core Qt6::Gui)
qqo_set_strict_warnings(office_drawing)
