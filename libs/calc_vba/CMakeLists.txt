# SPDX-License-Identifier: GPL-3.0-or-later

# calc_vba (M114, D-131): Excel's object model for VBA over a calc_engine
# workbook — Application and its globals, Workbook, Worksheets, Worksheet,
# Range (values, formulas, navigation, edits, formats), Font, Interior,
# Names, WorksheetFunction — the session that runs macros and event
# handlers, and the user-defined functions the workbook calls. Qt Core
# only; no UI (the application answers MsgBox and the rest through
# SessionUi), no desktop archives (AGENTS.md rule 8).
add_library(calc_vba STATIC
    src/excel_application.cpp
    src/excel_book.cpp
    src/excel_convert.cpp
    src/excel_functions.cpp
    src/excel_functions.h
    src/excel_objects.h
    src/excel_protection.h src/excel_protection.cpp src/excel_range_users.cpp
    src/excel_sheet_protection.cpp
    src/excel_workbook_protection.cpp
    src/excel_range.cpp
    src/excel_range_areas.cpp
    src/excel_range_transfer.cpp
    src/excel_range_data.cpp
    src/excel_range_edit.cpp
    src/excel_range_structure.cpp
    src/excel_range_format.cpp
    src/excel_range_members.cpp
    src/excel_session.cpp
    src/excel_session.h
    src/excel_sheet.cpp
    src/excel_state.cpp
    src/excel_state.h
)

target_include_directories(calc_vba
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
)

target_link_libraries(calc_vba PUBLIC calc_engine calc_transfer vba_runtime Qt6::Core)

qqo_set_strict_warnings(calc_vba)
