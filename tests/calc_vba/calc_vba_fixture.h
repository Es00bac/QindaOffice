// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A workbook with a VBA project and a session over it, for tst_calc_vba
// (M114, D-131): Sheet1 (code name Sheet1) and ThisWorkbook, Module1 from
// the test, Debug.Print and the status bar collected, MsgBox and InputBox
// answered from scripts, aboutToChange counted.

#include "excel_session.h"

#include <QtTest>

namespace CalcVbaTest {

namespace Calc = QindaOffice::Calc;
namespace Vba = QindaOffice::Vba;
using QindaOffice::CalcVba::ExcelSession;
using QindaOffice::CalcVba::SessionUi;

struct Fixture {
    Calc::Workbook wb;
    QStringList printed;
    QStringList status;
    QStringList boxes;
    QList<int> answers;
    QStringList inputs;
    int changes = 0;
    int saves = 0;
    std::function<bool(qint32, const Calc::CellRange &)> authorizeCells;
    std::function<void(qint32)> protectionChanging;
    std::function<bool(qint32, const QByteArray &, const std::optional<QString> &)> unlockEditRange;
    std::function<QString(const QString &)> resolveWindowsPrincipal, windowsPrincipalName;
    std::unique_ptr<ExcelSession> session;

    Fixture()
    {
        Calc::Sheet &sheet = wb.addSheet(QStringLiteral("Sheet1"));
        Calc::SheetSource source = sheet.source();
        source.codeName = QStringLiteral("Sheet1");
        sheet.setSource(source);
        wb.source.codeName = QStringLiteral("ThisWorkbook");
    }

    // Loads Module1 (and the sheet's and workbook's modules) into a new
    // session; false with the first compile error printed.
    bool load(const QString &module, const QString &sheetModule = {}, const QString &bookModule = {})
    {
        wb.vba.state = Calc::WorkbookVba::State::Editable;
        wb.vba.modules = {
            {QStringLiteral("ThisWorkbook"), Calc::VbaModuleSource::Kind::Document, bookModule},
            {QStringLiteral("Sheet1"), Calc::VbaModuleSource::Kind::Document, sheetModule},
            {QStringLiteral("Module1"), Calc::VbaModuleSource::Kind::Standard, module},
        };
        SessionUi ui;
        ui.authorizeCells = authorizeCells;
        ui.protectionChanging = protectionChanging;
        ui.unlockEditRange = unlockEditRange;
        ui.resolveWindowsPrincipal = resolveWindowsPrincipal;
        ui.windowsPrincipalName = windowsPrincipalName;
        ui.immediate = [this](const QString &line) { printed.append(line); };
        ui.statusBar = [this](const QString &text) { status.append(text); };
        ui.msgBox = [this](const QString &prompt, int buttons, const QString &title) {
            boxes.append(QStringLiteral("%1|%2|%3").arg(prompt).arg(buttons).arg(title));
            return answers.isEmpty() ? 1 : answers.takeFirst();
        };
        ui.inputBox = [this](const QString &prompt, const QString &, const QString &) -> std::optional<QString> {
            boxes.append(prompt);
            if (inputs.isEmpty()) return std::nullopt;
            return inputs.takeFirst();
        };
        ui.aboutToChange = [this] { ++changes; };
        ui.save = [this] {
            ++saves;
            return true;
        };
        ui.fullName = [] { return QStringLiteral("/home/user/Budget.xlsm"); };
        session = std::make_unique<ExcelSession>(&wb, ui);
        QList<Vba::CompileError> errors;
        if (!session->loadProject(&errors)) {
            printed.append(QStringLiteral("COMPILE %1:%2 %3").arg(errors.first().module).arg(errors.first().line).arg(errors.first().message));
            return false;
        }
        return true;
    }

    // Runs `macro`; Debug.Print lines, then the error if the run failed.
    QStringList run(const QString &macro = QStringLiteral("Main"))
    {
        printed.clear();
        const Vba::RunResult r = session->runMacro(macro);
        QStringList out = printed;
        if (!r.ok) out.append(QStringLiteral("ERROR %1: %2").arg(r.errorNumber).arg(r.errorText));
        if (qEnvironmentVariableIsSet("QQO_VBA_TRACE")) qInfo().noquote() << out.join(QLatin1Char('\n'));
        return out;
    }

    [[nodiscard]] Calc::Value cell(int row, int col, int sheet = 0) const { return wb.cellValue(sheet, row, col); }
    [[nodiscard]] double number(int row, int col, int sheet = 0) const
    {
        return Calc::toNumber(cell(row, col, sheet)).value_or(-999999);
    }
    [[nodiscard]] QString text(int row, int col, int sheet = 0) const { return Calc::toText(cell(row, col, sheet)); }
    [[nodiscard]] QString formula(int row, int col, int sheet = 0) const
    {
        const Calc::Cell *c = wb.sheetAt(sheet).cellAt({row, col});
        return c && c->hasFormula() ? c->formula : QString();
    }
};

inline QString macro(const QString &body)
{
    return QStringLiteral("Sub Main()\n") + body + QStringLiteral("\nEnd Sub\n");
}

} // namespace CalcVbaTest
