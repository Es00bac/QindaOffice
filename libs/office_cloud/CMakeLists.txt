# SPDX-License-Identifier: GPL-3.0-or-later

# office_cloud (D-114; docs/drive.md): Google Drive for every Office app —
# the Drive accounts QindaMail configured, the OAuth session for the
# "drive" scope, a streaming REST client (list, search, download, export,
# create, update), the bounded download cache and the file<->Drive binding.
# Qt Core/Network plus office_mail (AccountStore file format, MailAccount,
# OAuth2Session, MailSecrets). No Quick, no desktop archives (AGENTS.md
# rules 8/9): the tests run offscreen against a local fake Drive server.
#
# AGENT-CONTRACT: office_quick links this library (the dialog and the
# DocumentHost save flow); nothing here may include office_quick headers.
add_library(office_cloud STATIC
    src/drive_accounts.cpp src/drive_accounts.h
    src/drive_cache.cpp src/drive_cache.h
    src/drive_client.cpp src/drive_client.h
    src/drive_client_upload.cpp
    src/drive_hub.cpp src/drive_hub.h
    src/drive_session.cpp src/drive_session.h
    src/drive_transfer.cpp src/drive_transfer.h
    src/drive_types.cpp src/drive_types.h
)

target_include_directories(office_cloud
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
)

target_compile_definitions(office_cloud PRIVATE QT_NO_CAST_FROM_ASCII)

target_link_libraries(office_cloud
    PUBLIC
        Qt6::Core
        Qt6::Network
        office_mail
        office_core
)

qqo_set_strict_warnings(office_cloud)
