# SPDX-License-Identifier: GPL-3.0-or-later

# mail_google (D-114): Google's REST APIs for QindaMail's hosted data -
# today Google Tasks v1, synced two ways with the Tasks board's records in
# QindaTK's LocalProductivityStore. A host adapter with the CalDavProvider
# surface (setStore, setSecret, sync, removeRemote and one signal per
# request) so MailService/ProviderCalls treat it like the other providers.
# Qt Core/Network + QindaTK + mail_exchange (HttpTransport, localIdFor) only:
# no Quick code, no desktop archives, no dependency on office_mail (the
# access token arrives through setSecret()).
qt_add_library(mail_google STATIC
    src/google_calendar_backend.cpp
    src/google_calendar_backend.h
    src/google_calendar_mapping.cpp
    src/google_calendar_mapping.h
    src/google_calendar_provider.cpp
    src/google_calendar_provider.h
    src/google_tasks_client.cpp
    src/google_tasks_client.h
    src/google_tasks_jobs.cpp
    src/google_tasks_jobs.h
    src/google_tasks_mapping.cpp
    src/google_tasks_mapping.h
    src/google_tasks_provider.cpp
    src/google_tasks_provider.h
    src/google_tasks_provider_apply.cpp
)

target_include_directories(mail_google
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
)

target_link_libraries(mail_google
    PUBLIC
        Qt6::Core
        Qt6::Network
        QindaTK::qindatk
        mail_exchange
)

qqo_set_strict_warnings(mail_google)
