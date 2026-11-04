# SPDX-License-Identifier: GPL-3.0-or-later

# vba_project (M114, D-131): VBA projects as Office stores them — [MS-OVBA]
# compression, the dir / PROJECT / PROJECTwm streams, module sources in the
# project's code page — read from and written to an MS-CFB compound file
# (office_cfb). calc_io reads xl/vbaProject.bin with it and writes a project
# whose code changed. Qt Core only; no Gui, no Quick, no desktop archives.
add_library(vba_project STATIC
    src/ovba_compression.cpp
    src/ovba_compression.h
    src/ovba_crypt.cpp
    src/ovba_crypt.h
    src/vba_codepage.cpp
    src/vba_codepage.h
    src/vba_dir.cpp
    src/vba_dir.h
    src/vba_project.cpp
    src/vba_project.h
    src/vba_project_text.cpp
)

target_include_directories(vba_project
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
)

target_link_libraries(vba_project PUBLIC Qt6::Core PRIVATE office_cfb)

qqo_set_strict_warnings(vba_project)
