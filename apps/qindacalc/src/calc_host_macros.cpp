// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's M114 (D-131) save and close hooks: Workbook_BeforeSave and
// Workbook_BeforeClose (calc_macros.h), and Excel's question before a
// workbook with a VBA project is saved in a format that keeps no macros.

#include "calc_host.h"
#include "calc_macros.h"

#include <QFileInfo>

namespace QindaOffice::Apps::QindaCalc {

bool CalcHost::beforeSave(const QString &path, bool saveAs)
{
    Q_UNUSED(path);
    return (!m_shapes || m_shapes->finishText(true)) && m_macros->beforeSave(saveAs);
}

QString CalcHost::saveFormatQuestion(const QString &path) const
{
    if (!m_document->workbook()->vba.present()) return {};
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix != QLatin1String("xlsx") && suffix != QLatin1String("xltx") && suffix != QLatin1String("ods")) return {};
    return tr("The following features cannot be saved in macro-free workbooks or templates:\n\n• VB project\n\n"
              "To save a file with these features, click No, and then choose a macro-enabled file type (.xlsm or .xltm) in the "
              "File Type list.\nTo continue saving as a macro-free workbook or template, click Yes.");
}

bool CalcHost::beforeClose()
{
    return (!m_shapes || m_shapes->finishText(true)) && m_macros->beforeClose();
}

} // namespace QindaOffice::Apps::QindaCalc
