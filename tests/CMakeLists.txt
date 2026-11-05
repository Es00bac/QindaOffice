# SPDX-License-Identifier: GPL-3.0-or-later
add_subdirectory(office_core)
add_subdirectory(office_ooxml)
add_subdirectory(office_drawing)
# M105 (D-122): the DrawingML chart stack.
add_subdirectory(office_chart)
add_subdirectory(office_docx)
# M92 (D-100): Office equations.
add_subdirectory(office_math)
add_subdirectory(office_quick)
add_subdirectory(calc_engine)
add_subdirectory(calc_transfer)
add_subdirectory(calc_io)
# M114 (D-131): compound files and VBA projects, the VBA language.
add_subdirectory(vba_project)
add_subdirectory(vba_runtime)
add_subdirectory(calc_vba)
add_subdirectory(office_ai)
add_subdirectory(office_speech)
add_subdirectory(office_mail)
# D-114: Google Drive client, session and cache against a fake Drive server.
add_subdirectory(office_cloud)
add_subdirectory(office_ink)
add_subdirectory(qindanote)
add_subdirectory(qindacalc)
add_subdirectory(show_model)
add_subdirectory(qindawrite)
add_subdirectory(qindashow)
add_subdirectory(qindalauncher)
add_subdirectory(mail_exchange)
add_subdirectory(mail_google)
add_subdirectory(qindamail)
add_subdirectory(books_engine)
# M71 (D-081): payroll and estimated-tax arithmetic.
add_subdirectory(books_payroll)
add_subdirectory(books_io)
add_subdirectory(books_connect)
add_subdirectory(qindabooks)
# QindaDiagram (M50, D-050).
add_subdirectory(diagram_engine)
add_subdirectory(qindadiagram)
# QindaPlan (M51, D-051).
add_subdirectory(plan_engine)
add_subdirectory(plan_output)
add_subdirectory(qindaplan)
# QindaBase (M49, D-049).
add_subdirectory(base_engine)
add_subdirectory(qindabase)
