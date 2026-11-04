// SPDX-License-Identifier: GPL-3.0-or-later
// Application and the global namespace (excel_objects.h): ActiveSheet,
// ActiveCell, Selection, Range, Cells, Worksheets, WorksheetFunction,
// ScreenUpdating, Calculation, StatusBar, EnableEvents, Run, InputBox,
// Evaluate, Intersect, Union, Caller, Wait; OnTime, Quit and the file
// dialogs are refused.

#include "excel_objects.h"

#include <QDateTime>
#include <QSet>
#include <QThread>

namespace QindaOffice::CalcVba {
namespace {

const QSet<QString> &globalNames()
{
    static const QSet<QString> names = {
        QStringLiteral("ACTIVECELL"), QStringLiteral("ACTIVESHEET"), QStringLiteral("ACTIVEWORKBOOK"), QStringLiteral("APPLICATION"),
        QStringLiteral("CELLS"), QStringLiteral("COLUMNS"), QStringLiteral("ROWS"), QStringLiteral("RANGE"), QStringLiteral("SELECTION"),
        QStringLiteral("SHEETS"), QStringLiteral("WORKSHEETS"), QStringLiteral("THISWORKBOOK"), QStringLiteral("WORKBOOKS"),
        QStringLiteral("NAMES"), QStringLiteral("WORKSHEETFUNCTION"), QStringLiteral("CALCULATE"), QStringLiteral("EVALUATE"),
        QStringLiteral("INTERSECT"), QStringLiteral("UNION"), QStringLiteral("RUN")};
    return names;
}

const QSet<QString> &applicationOnly()
{
    static const QSet<QString> names = {
        QStringLiteral("SCREENUPDATING"), QStringLiteral("CALCULATION"), QStringLiteral("STATUSBAR"), QStringLiteral("ENABLEEVENTS"),
        QStringLiteral("DISPLAYALERTS"), QStringLiteral("INPUTBOX"), QStringLiteral("VOLATILE"), QStringLiteral("CUTCOPYMODE"),
        QStringLiteral("CALLER"), QStringLiteral("VERSION"), QStringLiteral("NAME"), QStringLiteral("WAIT"), QStringLiteral("ONTIME"),
        QStringLiteral("QUIT"), QStringLiteral("GETOPENFILENAME"), QStringLiteral("GETSAVEASFILENAME"), QStringLiteral("SENDKEYS"),
        QStringLiteral("INTERACTIVE"), QStringLiteral("ENABLECANCELKEY"), QStringLiteral("CURSOR"), QStringLiteral("PARENT")};
    return names;
}

Calc::CellRange intersect(const Calc::CellRange &a, const Calc::CellRange &b)
{
    return {{qMax(a.topLeft.row, b.topLeft.row), qMax(a.topLeft.col, b.topLeft.col)},
            {qMin(a.bottomRight.row, b.bottomRight.row), qMin(a.bottomRight.col, b.bottomRight.col)}};
}

} // namespace

ApplicationObject::ApplicationObject(std::shared_ptr<SessionState> st, bool global)
    : m_st(std::move(st))
    , m_global(global)
{
}

bool ApplicationObject::hasMember(const QString &name) const
{
    return globalNames().contains(name) || (!m_global && applicationOnly().contains(name));
}

Value ApplicationObject::defaultGet(Vba::Interpreter &vm, const Args &args)
{
    Q_UNUSED(vm);
    Q_UNUSED(args);
    return Value::string(QStringLiteral("QindaCalc"));
}

Value ApplicationObject::invoke(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    SessionState &st = *m_st;
    const Calc::Sheet *active = st.activeSheetPtr();
    const auto sheetCall = [&](const QString &member) {
        SheetObject sheet(m_st, active);
        return sheet.invoke(vm, member, args);
    };
    if (name == QLatin1String("ACTIVECELL")) return Value::object(st.range(active, {st.activeCell, st.activeCell}));
    if (name == QLatin1String("ACTIVESHEET")) return Value::object(st.sheetObject(active));
    if (name == QLatin1String("ACTIVEWORKBOOK") || name == QLatin1String("THISWORKBOOK")) return Value::object(st.workbookObject());
    if (name == QLatin1String("APPLICATION") || name == QLatin1String("PARENT")) return Value::object(st.applicationObject());
    if (name == QLatin1String("SELECTION")) return Value::object(st.multiRange(active, st.selectionAreas));
    if (name == QLatin1String("RANGE") || name == QLatin1String("CELLS") || name == QLatin1String("ROWS")
        || name == QLatin1String("COLUMNS")) {
        return sheetCall(name);
    }
    if (name == QLatin1String("WORKSHEETS") || name == QLatin1String("SHEETS")) {
        const std::shared_ptr<Object> sheets = st.sheetsObject(name == QLatin1String("WORKSHEETS"));
        return args.isEmpty() ? Value::object(sheets) : sheets->defaultGet(vm, args);
    }
    if (name == QLatin1String("WORKBOOKS")) {
        auto books = std::make_shared<WorkbooksObject>(m_st);
        return args.isEmpty() ? Value::object(books) : books->defaultGet(vm, args);
    }
    if (name == QLatin1String("NAMES")) {
        const std::shared_ptr<Object> names = st.namesObject();
        return args.isEmpty() ? Value::object(names) : names->defaultGet(vm, args);
    }
    if (name == QLatin1String("WORKSHEETFUNCTION")) return Value::object(std::make_shared<FunctionsObject>(m_st));
    if (name == QLatin1String("CALCULATE")) {
        st.wb->recalcAll();
        return {};
    }
    if (name == QLatin1String("EVALUATE")) return evaluateFormula(st, vm.scalar(args.value(0).value).toString());
    if (name == QLatin1String("INTERSECT") || name == QLatin1String("UNION")) {
        QStringList parameters;
        for (int i = 1; i <= 30; ++i) parameters.append(QStringLiteral("ARG%1").arg(i));
        const ArgList a(args, parameters);
        auto [sheet, areas] = st.areaArg(a.at(0), active);
        (void)a.at(1); // both required arguments must be supplied
        for (int i = 1; i < 30; ++i) {
            if (!a.has(i)) continue;
            const auto [otherSheet, other] = st.areaArg(a.at(i), active);
            if (otherSheet != sheet) raise(1004, QStringLiteral("The ranges are on different sheets"));
            if (name == QLatin1String("UNION")) areas += other;
            else {
                QList<Calc::CellRange> shared;
                for (const auto &left : std::as_const(areas)) for (const auto &right : other) {
                    const auto common = intersect(left, right);
                    if (common.isValid()) shared.append(common);
                }
                areas = shared;
            }
            areas = unionAreas(areas);
        }
        return areas.isEmpty() ? Value::object(nullptr) : Value::object(st.multiRange(sheet, areas));
    }

    if (name == QLatin1String("RUN")) {
        if (args.isEmpty()) raise(449);
        const QString macro = vm.scalar(args.first().value).toString();
        return vm.runProcedure(macro, args.mid(1));
    }
    if (m_global) noMember(name);
    if (name == QLatin1String("SCREENUPDATING")) return Value::boolean(st.screenUpdating);
    if (name == QLatin1String("CALCULATION")) return Value::longValue(st.manualCalc ? -4135 : -4105);
    if (name == QLatin1String("STATUSBAR")) return st.statusBar.isEmpty() ? Value::boolean(false) : Value::string(st.statusBar);
    if (name == QLatin1String("ENABLEEVENTS")) return Value::boolean(st.enableEvents);
    if (name == QLatin1String("DISPLAYALERTS")) return Value::boolean(st.displayAlerts);
    if (name == QLatin1String("INTERACTIVE")) return Value::boolean(true);
    if (name == QLatin1String("ENABLECANCELKEY")) return Value::longValue(1); // xlInterrupt: Stop always works here
    if (name == QLatin1String("CURSOR")) return Value::longValue(-4143);    // xlDefault
    if (name == QLatin1String("VERSION")) return Value::string(QStringLiteral("16.0"));
    if (name == QLatin1String("NAME")) return Value::string(QStringLiteral("QindaCalc"));
    if (name == QLatin1String("CUTCOPYMODE")) return Value::longValue(st.clip.cut || (st.ui.clipboardCutSource && st.ui.clipboardCutSource().has_value()) ? 2 : st.clip.copy ? 1 : 0);
    if (name == QLatin1String("VOLATILE")) return {}; // read from the code when the functions are loaded
    if (name == QLatin1String("CALLER")) {
        if (st.callerSheet < 0) raise(1004, QStringLiteral("Application.Caller is a cell only inside a function used in a cell"));
        return Value::object(st.range(&st.wb->sheetAt(st.callerSheet), {st.callerCell, st.callerCell}));
    }
    if (name == QLatin1String("INPUTBOX")) {
        const ArgList a(args, {QStringLiteral("PROMPT"), QStringLiteral("TITLE"), QStringLiteral("DEFAULT"), QStringLiteral("LEFT"),
                               QStringLiteral("TOP"), QStringLiteral("HELPFILE"), QStringLiteral("HELPCONTEXTID"), QStringLiteral("TYPE")});
        const QString prompt = vm.scalar(a.at(0)).toString();
        const QString title = a.has(1) ? vm.scalar(a.at(1)).toString() : QStringLiteral("Input");
        const QString initial = a.has(2) ? vm.scalar(a.at(2)).toString() : QString();
        const qint64 type = a.has(7) ? vm.scalar(a.at(7)).toLong() : 2;
        if (!st.ui.inputBox) raise(1004);
        const std::optional<QString> answer = st.ui.inputBox(prompt, title, initial);
        if (!answer) return Value::boolean(false);
        if (type & 8) {
            const auto [target, areas] = st.parseAreas(*answer, active);
            return Value::object(st.multiRange(target, areas));
        }
        if (type & 1) {
            const auto n = Vba::parseNumber(*answer);
            if (!n) raise(13, QStringLiteral("Number is not valid"));
            return Value::number(*n);
        }
        if (type & 4) return Value::boolean(Value::string(*answer).toBool());
        return Value::string(*answer);
    }
    if (name == QLatin1String("WAIT")) {
        const double until = vm.scalar(args.value(0).value).toDate();
        const QDateTime target = QDate(1899, 12, 30).startOfDay().addMSecs(qint64(until * 86400000.0));
        while (QDateTime::currentDateTime() < target) {
            if (st.ui.checkpoint && st.ui.checkpoint()) {
                raise(18); // User interrupt occurred
            }
            QThread::msleep(20);
        }
        return Value::boolean(true);
    }
    if (name == QLatin1String("ONTIME")) Vba::refuse(QStringLiteral("Application.OnTime (code that runs later, outside the macro)"));
    if (name == QLatin1String("QUIT")) Vba::refuse(QStringLiteral("Application.Quit"));
    if (name == QLatin1String("GETOPENFILENAME") || name == QLatin1String("GETSAVEASFILENAME")) Vba::refuse(QStringLiteral("File dialogs"));
    if (name == QLatin1String("SENDKEYS")) Vba::refuse(QStringLiteral("SendKeys"));
    noMember(name);
}

void ApplicationObject::assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    SessionState &st = *m_st;
    if (m_global) {
        Object::assign(vm, name, args, value, isSet);
        return;
    }
    const Value v = vm.scalar(value);
    if (name == QLatin1String("SCREENUPDATING")) {
        st.screenUpdating = v.toBool();
        if (st.screenUpdating) st.noteViewChanged();
    } else if (name == QLatin1String("CALCULATION")) {
        const bool manual = v.toLong() == -4135;
        if (manual && !st.manualCalc) st.wb->beginBatch();
        if (!manual && st.manualCalc) st.wb->endBatch();
        st.manualCalc = manual;
    } else if (name == QLatin1String("STATUSBAR")) {
        st.statusBar = v.type() == Vba::VType::Boolean && !v.toBool() ? QString() : v.toString();
        if (st.ui.statusBar) st.ui.statusBar(st.statusBar);
    } else if (name == QLatin1String("ENABLEEVENTS")) {
        st.enableEvents = v.toBool();
    } else if (name == QLatin1String("DISPLAYALERTS")) {
        st.displayAlerts = v.toBool();
    } else if (name == QLatin1String("CUTCOPYMODE")) {
        if(st.readOnly) raise(1004,QStringLiteral("A worksheet function cannot change the clipboard"));
        if (!v.toBool()) { st.clip = {}; if(st.ui.clipboardCutCancelled) st.ui.clipboardCutCancelled(); }
    } else if (name == QLatin1String("INTERACTIVE") || name == QLatin1String("ENABLECANCELKEY") || name == QLatin1String("CURSOR")) {
        // AGENT-NOTE: accepted and not acted on — the window takes no input
        // during a run anyway, and Stop always works (the owner's way out).
    } else {
        Object::assign(vm, name, args, value, isSet);
    }
}

} // namespace QindaOffice::CalcVba
