# SPDX-License-Identifier: GPL-3.0-or-later
# QindaBooks (M47, D-047): bookkeeping for one company per window over
# books_engine / books_document / books_io. The C++ side is the host
# (commands, menus, print source) and BooksService (the QML API over the
# engine); the QML module is the window and its views.
#
# AGENT-NOTE (runtime dependency): the company file is SQLite through Qt
# Sql's QSQLITE driver plugin. It is loaded at run time, so a Qt built
# without it links fine and fails on the first open — packaging must
# require qtbase[sql,sqlite] (docs/books.md "QindaBooks (app)").
find_package(Qt6 REQUIRED COMPONENTS Sql)
include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_LIBRARIES QindaTK::agent)
unset(QQO_BOOKS_AGENT_SDK CACHE)
check_cxx_source_compiles("#include <agent_service.h>\nint main() { QindaTK::AgentServiceCatalog c; return c.contains(QStringLiteral(\"probe\")); }"
    QQO_BOOKS_AGENT_SDK)
unset(CMAKE_REQUIRED_LIBRARIES)
if(NOT QQO_BOOKS_AGENT_SDK)
    message(FATAL_ERROR "QindaBooks requires QindaTK D-362 AgentServiceCatalog; install dev-libs/qindatk-0.1.0-r22 or later through Portage")
endif()

set(qindabooks_qml
    qml/BooksWindow.qml
    qml/BooksNavigation.qml
    qml/BooksRibbonLayout.qml
    qml/CompanySetupDialog.qml
    qml/DashboardView.qml
    qml/KpiCard.qml
    qml/SalesView.qml
    qml/ExpensesView.qml
    qml/DocumentTable.qml
    qml/DocumentEditor.qml
    qml/LineItemsTable.qml
    qml/PaymentDialog.qml
    qml/CreditDialog.qml
    qml/PartyDialog.qml
    qml/PartyCenter.qml
    qml/ItemDialog.qml
    qml/BankingView.qml
    qml/ReconcileView.qml
    qml/AccountsView.qml
    qml/AccountDialog.qml
    qml/JournalEntryDialog.qml
    qml/ReportsView.qml
    qml/ReportTableView.qml
    qml/BooksPreferencesPage.qml
    qml/ConnectionsDialog.qml
    qml/ListsDialog.qml
    qml/LogoDialog.qml
    qml/StatementDialog.qml
    qml/RecurringDialog.qml
    qml/RecurringEditor.qml
    qml/BudgetDialog.qml
    qml/SalesTaxPaymentDialog.qml
    qml/IifImportDialog.qml
    # M68 (D-077): purchase orders, time, the check queue and alignment.
    qml/PurchaseOrderEditor.qml
    qml/OrderLinesTable.qml
    qml/ReceiveOrderDialog.qml
    qml/BillableTimeDialog.qml
    qml/PrintChecksDialog.qml
    qml/CheckAlignmentDialog.qml
    qml/TimeView.qml
    qml/TimeActivityDialog.qml
    qml/TimesheetDialog.qml
    qml/EmployeeDialog.qml
    # M71 (D-081): owner pay, estimated taxes and payroll.
    qml/PayrollView.qml
    qml/PayrollPeoplePane.qml
    qml/PayrollLiabilitiesPane.qml
    qml/EstimatedTaxesPane.qml
    qml/WorksheetLines.qml
    qml/PayrollSetupDialog.qml
    qml/PayrollItemsDialog.qml
    qml/PayOwnerDialog.qml
    qml/EstimateProfileDialog.qml
    qml/EstimatedPaymentDialog.qml
    qml/EmployeePayrollDialog.qml
    qml/RunPayrollDialog.qml
    qml/PaycheckDialog.qml
    qml/PayLiabilitiesDialog.qml
)
foreach(qml_file IN LISTS qindabooks_qml)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()

# AGENT-CONTRACT: the app's QML module is a STATIC library so the tests can
# instantiate BooksWindow.qml and the host; the executable is main.cpp.
qt_add_library(qindabooks_app STATIC)
qt_add_qml_module(qindabooks_app
    URI QindaOffice.Books.App
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    DEPENDENCIES QtQuick QindaTK QindaOffice.Shell
    SOURCES
        src/books_format.cpp src/books_format.h
        src/books_host.cpp src/books_host.h
        src/books_host_actions.cpp
        src/books_host_navigation.cpp
        src/books_agent.cpp src/books_agent.h
        src/books_agent_catalog.cpp
        src/books_agent_schemas.cpp
        src/books_agent_results.cpp
        src/books_agent_print.cpp
        src/books_agent_workflow.cpp
        src/books_service.cpp src/books_service.h
        src/books_service_analysis.cpp
        src/books_service_banking.cpp
        src/books_service_connections.cpp
        src/books_service_credits.cpp
        src/books_service_checks.cpp
        src/books_service_document_map.cpp
        src/books_service_documents.cpp
        src/books_service_kinds.h
        src/books_service_journal.cpp
        src/books_service_lists.cpp
        src/books_service_migration.cpp
        src/books_service_orders.cpp
        src/books_service_payments.cpp
        src/books_service_reconcile.cpp
        src/books_service_recurring.cpp
        src/books_service_reports.cpp
        src/books_service_budgets.cpp
        src/books_service_statements.cpp
        src/books_service_tax.cpp
        src/books_service_time.cpp
        src/payroll_service.cpp src/payroll_service.h
        src/payroll_service_items.cpp
        src/payroll_service_owner.cpp
        src/payroll_service_pay.cpp
    QML_FILES ${qindabooks_qml}
)
target_include_directories(qindabooks_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(qindabooks_app PUBLIC
    office_quick office_quickplugin books_document books_io books_connect Qt6::Sql Qt6::PrintSupport)
target_compile_definitions(qindabooks_app PRIVATE QT_NO_CAST_FROM_ASCII)
qqo_set_strict_warnings(qindabooks_app)

qt_add_executable(qindabooks main.cpp)
target_link_libraries(qindabooks PRIVATE qindabooks_app qindabooks_appplugin)
target_compile_definitions(qindabooks PRIVATE
    QQO_DESKTOP_ID="org.qindaqt.QindaBooks"
    QT_NO_CAST_FROM_ASCII
)
qqo_set_strict_warnings(qindabooks)
qqo_desktop_runtime(qindabooks)
install(TARGETS qindabooks RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${PROJECT_SOURCE_DIR}/data/org.qindaqt.QindaBooks.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(DIRECTORY ${PROJECT_SOURCE_DIR}/docs/ DESTINATION ${CMAKE_INSTALL_DOCDIR})
