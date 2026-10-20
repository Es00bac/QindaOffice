# SPDX-License-Identifier: GPL-3.0-or-later
# office_quick's own contract: the action registry, the panel export
# (validated by the desktop's own validator, offscreen, no D-Bus) and the
# document host's asynchronous flows.
foreach(name IN ITEMS tst_action_model tst_menu_export tst_document_host tst_office_window tst_print_service tst_global_menu_hold tst_recovery_flow)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE office_quick office_quickplugin Qt6::Test)
    qqo_set_strict_warnings(${name})
    qqo_desktop_runtime(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endforeach()
# D-113: no dialog reopens itself inside its own accepted/rejected handler
# (a source lint over apps/ and libs/; Qt Core only).
add_executable(tst_dialog_reopen_lint tst_dialog_reopen_lint.cpp)
target_link_libraries(tst_dialog_reopen_lint PRIVATE Qt6::Core Qt6::Test)
target_compile_definitions(tst_dialog_reopen_lint PRIVATE QQO_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
qqo_set_strict_warnings(tst_dialog_reopen_lint)
add_test(NAME tst_dialog_reopen_lint COMMAND tst_dialog_reopen_lint)

# D-114: Google Drive Open / Save through the real DocumentHost against the
# local fake Drive server (tests/office_cloud).
add_executable(tst_drive_flow tst_drive_flow.cpp)
target_link_libraries(tst_drive_flow PRIVATE office_quick office_quickplugin qqo_fake_drive Qt6::Test)
qqo_set_strict_warnings(tst_drive_flow)
qqo_desktop_runtime(tst_drive_flow)
add_test(NAME tst_drive_flow COMMAND tst_drive_flow)
set_tests_properties(tst_drive_flow PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QQO_MAIL_SECRET_BACKEND=memory")

# D-114: DriveDialog.qml in the real OfficeWindow (open, save, download in
# progress, notices); QQO_GRAB_DIR saves PNGs for review.
add_executable(tst_drive_dialog_ui tst_drive_dialog_ui.cpp)
target_link_libraries(tst_drive_dialog_ui PRIVATE office_quick office_quickplugin qqo_fake_drive Qt6::Test)
target_include_directories(tst_drive_dialog_ui PRIVATE ${PROJECT_SOURCE_DIR}/tests)
qqo_set_strict_warnings(tst_drive_dialog_ui)
qqo_desktop_runtime(tst_drive_dialog_ui)
add_test(NAME tst_drive_dialog_ui COMMAND tst_drive_dialog_ui)
set_tests_properties(tst_drive_dialog_ui PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QQO_MAIL_SECRET_BACKEND=memory")
