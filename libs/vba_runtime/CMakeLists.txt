# SPDX-License-Identifier: GPL-3.0-or-later

# vba_runtime (M114, D-131): the VBA language — values and coercions,
# lexer (conditional compilation, line continuations), parser, a
# tree-walking interpreter with VBA's error handling, class modules and
# the VBA library (strings, math, conversion, dates, Format, arrays,
# MsgBox / InputBox through the host, Collection, Scripting.Dictionary).
# No UI and no spreadsheet: calc_vba puts Excel's object model on top.
# Qt Core only (AGENTS.md rule 8). Exceptions stay inside the library.
add_library(vba_runtime STATIC
    src/vba_assign.cpp
    src/vba_ast.h
    src/vba_builtins.cpp
    src/vba_builtins.h
    src/vba_classes.cpp
    src/vba_date.cpp
    src/vba_date.h
    src/vba_eval.cpp
    src/vba_exec.cpp
    src/vba_highlight.cpp
    src/vba_interp_p.h
    src/vba_interpreter.cpp
    src/vba_interpreter.h
    src/vba_lexer.cpp
    src/vba_lexer.h
    src/vba_lib_date.cpp
    src/vba_lib_format.cpp
    src/vba_lib_info.cpp
    src/vba_lib_math.cpp
    src/vba_lib_text.cpp
    src/vba_object.cpp
    src/vba_object.h
    src/vba_ops.cpp
    src/vba_ops.h
    src/vba_parser.cpp
    src/vba_parser.h
    src/vba_parser_expr.cpp
    src/vba_parser_p.h
    src/vba_parser_stmt.cpp
    src/vba_source.cpp
    src/vba_source.h
    src/vba_value.cpp
    src/vba_value.h
)

target_include_directories(vba_runtime
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
)

target_link_libraries(vba_runtime PUBLIC Qt6::Core)

qqo_set_strict_warnings(vba_runtime)
