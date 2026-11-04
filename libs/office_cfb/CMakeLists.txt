# SPDX-License-Identifier: GPL-3.0-or-later

# office_cfb (M114, D-131): MS-CFB compound files — the container of an
# Outlook .msg (office_mail) and of a macro workbook's VBA project
# (vba_project, calc_io). The reader moved here from office_mail so calc_io
# never depends on the mail library; the writer is new (VBA projects are
# written back when their code changes). Qt Core only; no Gui, no Quick,
# no desktop archives (AGENTS.md rule 8).
add_library(office_cfb STATIC
    src/cfb_reader.cpp
    src/cfb_reader.h
    src/cfb_writer.cpp
    src/cfb_writer.h
)

target_include_directories(office_cfb
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
)

target_link_libraries(office_cfb PUBLIC Qt6::Core)

qqo_set_strict_warnings(office_cfb)
