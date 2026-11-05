# SPDX-License-Identifier: GPL-3.0-or-later
# M114 (D-131): MS-CFB compound files (Outlook .msg, VBA projects).
add_subdirectory(office_cfb)
# M114 (D-131): VBA projects ([MS-OVBA]) over office_cfb, and the VBA
# language (vba_runtime).
add_subdirectory(vba_project)
add_subdirectory(vba_runtime)
# The DrawingML chart stack (M105, D-122): model, reader, painter and editor.
add_subdirectory(office_chart)
add_subdirectory(calc_engine)
add_subdirectory(calc_transfer)
# M114 (D-131): Excel's object model for VBA over calc_engine.
add_subdirectory(calc_vba)
add_subdirectory(calc_io)
add_subdirectory(office_core)
# Office Open XML foundation (M60, D-068): packages, XML, themes.
add_subdirectory(office_ooxml)
add_subdirectory(office_drawing)
# Word documents natively (M60, D-068).
add_subdirectory(office_docx)
# Office equations: OMML model, OpenType MATH layout, linear formats (M92, D-100).
add_subdirectory(office_math)
add_subdirectory(office_quick)
add_subdirectory(office_ai)
# Live audio to text for QindaNote's live notes (D-057).
add_subdirectory(office_speech)
add_subdirectory(office_mail)
# Google Drive for every Office app (D-114): accounts, OAuth session, REST
# client, cache. Links office_mail; office_quick links it.
add_subdirectory(office_cloud)
add_subdirectory(office_ink)
add_subdirectory(show_model)
add_subdirectory(mail_exchange)
# Google Tasks sync for QindaMail's Tasks board (D-114).
add_subdirectory(mail_google)
# QindaBooks payroll and estimated-tax arithmetic (M71, D-081); books_engine
# links it for the payroll records, so it comes first.
add_subdirectory(books_payroll)
add_subdirectory(books_engine)
add_subdirectory(books_document)
add_subdirectory(books_io)
add_subdirectory(books_connect)
# QindaDiagram's engine (M50, D-050): drawings, stencils, routing, painter.
add_subdirectory(diagram_engine)
# QindaPlan (M51, D-051): the scheduling engine and its paged output.
add_subdirectory(plan_engine)
add_subdirectory(plan_output)
# QindaBase's database engine (M49, D-049).
add_subdirectory(base_engine)
