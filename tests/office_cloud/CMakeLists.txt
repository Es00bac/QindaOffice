# SPDX-License-Identifier: GPL-3.0-or-later

# office_cloud tests (D-114). Headless and offline: the Drive REST API and
# Google's token endpoint are a local FakeDriveServer on 127.0.0.1, the keyring
# is in memory (QQO_MAIL_SECRET_BACKEND=memory also keeps a default-built
# MailSecrets away from the user's real keyring).
add_library(qqo_fake_drive STATIC fake_drive_server.cpp fake_drive_server.h drive_harness.h)
target_include_directories(qqo_fake_drive PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(qqo_fake_drive PUBLIC office_cloud office_mailplugin Qt6::Network Qt6::Test)
qqo_set_strict_warnings(qqo_fake_drive)

foreach(name IN ITEMS tst_cloud_client tst_cloud_cache tst_cloud_session)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE qqo_fake_drive)
    qqo_set_strict_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QQO_MAIL_SECRET_BACKEND=memory")
endforeach()
