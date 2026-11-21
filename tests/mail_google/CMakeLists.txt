# SPDX-License-Identifier: GPL-3.0-or-later

# mail_google tests (D-114): the Google Tasks adapter against an in-process
# Google Tasks service on 127.0.0.1 only (no real network). The HTTP server
# and the secret-leak helpers come from the mail_exchange test support.
add_library(mail_google_test_support STATIC
    google_calendar_fake_server.cpp
    google_calendar_fake_server.h
    google_tasks_fake_server.cpp
    google_tasks_fake_server.h
)
target_include_directories(mail_google_test_support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mail_google_test_support PUBLIC mail_google mail_exchange_test_support)
qqo_set_strict_warnings(mail_google_test_support)

add_executable(tst_mail_google_tasks tst_mail_google_tasks.cpp)
target_link_libraries(tst_mail_google_tasks PRIVATE mail_google_test_support)
qqo_set_strict_warnings(tst_mail_google_tasks)
add_test(NAME tst_mail_google_tasks COMMAND tst_mail_google_tasks)
set_tests_properties(tst_mail_google_tasks PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)

add_executable(tst_mail_google_calendar tst_mail_google_calendar.cpp)
target_link_libraries(tst_mail_google_calendar PRIVATE mail_google_test_support)
qqo_set_strict_warnings(tst_mail_google_calendar)
add_test(NAME tst_mail_google_calendar COMMAND tst_mail_google_calendar)
set_tests_properties(tst_mail_google_calendar PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
