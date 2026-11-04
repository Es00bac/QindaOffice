// SPDX-License-Identifier: GPL-3.0-or-later
// Workbook, Workbooks, Names and Name (excel_objects.h). The workbook a
// macro runs in is the only one it reaches: other workbooks cannot be
// opened or created from a macro (that would read or write files).

#include "excel_objects.h"

#include "parser.h"
#include "protection.h"

#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

namespace QindaOffice::CalcVba {

WorkbookObject::WorkbookObject(std::shared_ptr<SessionState> st)
    : m_st(std::move(st))
{
}

bool WorkbookObject::hasMember(const QString &name) const
{
    static const QSet<QString> names = {QStringLiteral("NAME"), QStringLiteral("PATH"), QStringLiteral("FULLNAME"),
                                        QStringLiteral("WORKSHEETS"), QStringLiteral("SHEETS"), QStringLiteral("NAMES"),
                                        QStringLiteral("SAVE"), QStringLiteral("SAVED"), QStringLiteral("ACTIVESHEET"),
                                        QStringLiteral("APPLICATION"), QStringLiteral("PARENT"), QStringLiteral("CODENAME"),
                                        QStringLiteral("CLOSE"), QStringLiteral("SAVEAS"), QStringLiteral("PROTECT"),
                                        QStringLiteral("UNPROTECT"), QStringLiteral("PROTECTSTRUCTURE")};
    return names.contains(name);
}

Value WorkbookObject::invoke(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    const QString full = m_st->ui.fullName ? m_st->ui.fullName() : QString();
    if (name == QLatin1String("NAME")) return Value::string(full.isEmpty() ? QStringLiteral("Book1") : QFileInfo(full).fileName());
    if (name == QLatin1String("PATH")) return Value::string(full.isEmpty() ? QString() : QFileInfo(full).absolutePath());
    if (name == QLatin1String("FULLNAME")) return Value::string(full.isEmpty() ? QStringLiteral("Book1") : full);
    if (name == QLatin1String("WORKSHEETS") || name == QLatin1String("SHEETS")) {
        const std::shared_ptr<Object> sheets = m_st->sheetsObject(name == QLatin1String("WORKSHEETS"));
        return args.isEmpty() ? Value::object(sheets) : sheets->defaultGet(vm, args);
    }
    if (name == QLatin1String("NAMES")) {
        const std::shared_ptr<Object> names = m_st->namesObject();
        return args.isEmpty() ? Value::object(names) : names->defaultGet(vm, args);
    }
    if (name == QLatin1String("SAVE")) {
        if (m_st->readOnly) raise(1004);
        if (!m_st->ui.save || !m_st->ui.save()) raise(1004, QStringLiteral("Save method of Workbook class failed"));
        return {};
    }
    if (name == QLatin1String("SAVED")) {
        if (m_st->saved) return Value::boolean(*m_st->saved);
        return Value::boolean(!m_st->changed && (!m_st->ui.isSaved || m_st->ui.isSaved()));
    }
    if (name == QLatin1String("ACTIVESHEET")) return Value::object(m_st->sheetObject(m_st->activeSheetPtr()));
    if (name == QLatin1String("APPLICATION") || name == QLatin1String("PARENT")) return Value::object(m_st->applicationObject());
    if (name == QLatin1String("CODENAME")) return Value::string(m_st->wb->source.codeName);
    if (name == QLatin1String("PROTECTSTRUCTURE")) return Value::boolean(m_st->wb->protection.lockStructure);
    if (name == QLatin1String("PROTECT") || name == QLatin1String("UNPROTECT")) {
        const ArgList a(args, {QStringLiteral("PASSWORD"), QStringLiteral("STRUCTURE"), QStringLiteral("WINDOWS")});
        const QString password = a.has(0) ? vm.scalar(a.at(0)).toString() : QString();
        if (m_st->readOnly) raise(1004);
        Calc::WorkbookProtection &p = m_st->wb->protection;
        if (!m_st->changed) {
            m_st->changed = true;
            if (m_st->ui.aboutToChange) m_st->ui.aboutToChange();
        }
        if (name == QLatin1String("UNPROTECT")) {
            if (p.lockStructure && !Calc::passwordMatches(p, password)) raise(1004, QStringLiteral("The password you supplied is not correct"));
            p.lockStructure = false;
        } else {
            p.lockStructure = !a.has(1) || vm.scalar(a.at(1)).toBool();
            Calc::setPassword(&p, password);
        }
        return {};
    }
    if (name == QLatin1String("CLOSE")) {
        Vba::refuse(QStringLiteral("Closing the workbook from its own macro"));
    }
    if (name == QLatin1String("SAVEAS") || name == QLatin1String("SAVECOPYAS")) {
        Vba::refuse(QStringLiteral("Saving under another file name from a macro (file access)"));
    }
    noMember(name);
}

void WorkbookObject::assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    if (name == QLatin1String("SAVED")) {
        // AGENT-NOTE: the document's modified mark belongs to the window;
        // Saved = … only answers this run's later reads (it must not touch
        // `changed`, which takes the run's undo snapshot).
        m_st->saved = vm.scalar(value).toBool();
        return;
    }
    Object::assign(vm, name, args, value, isSet);
}

// ---- Workbooks ----

WorkbooksObject::WorkbooksObject(std::shared_ptr<SessionState> st)
    : m_st(std::move(st))
{
}

bool WorkbooksObject::hasMember(const QString &name) const
{
    return name == QLatin1String("COUNT") || name == QLatin1String("ITEM") || name == QLatin1String("OPEN") || name == QLatin1String("ADD");
}

Value WorkbooksObject::invoke(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    if (name == QLatin1String("COUNT")) return Value::longValue(1);
    if (name == QLatin1String("ITEM")) return defaultGet(vm, args);
    if (name == QLatin1String("OPEN") || name == QLatin1String("ADD")) {
        Vba::refuse(QStringLiteral("Opening or creating other workbooks from a macro (file access)"));
    }
    noMember(name);
}

Value WorkbooksObject::defaultGet(Vba::Interpreter &vm, const Args &args)
{
    const ArgList a(args, {QStringLiteral("INDEX")});
    const Value key = vm.scalar(a.at(0));
    if (key.type() == Vba::VType::String) {
        const QString full = m_st->ui.fullName ? m_st->ui.fullName() : QString();
        const QString mine = full.isEmpty() ? QStringLiteral("Book1") : QFileInfo(full).fileName();
        if (key.rawString().compare(mine, Qt::CaseInsensitive) != 0 && key.rawString().compare(QFileInfo(mine).completeBaseName(), Qt::CaseInsensitive) != 0)
            raise(9);
    } else if (key.toLong() != 1) {
        raise(9);
    }
    return Value::object(m_st->workbookObject());
}

QList<Value> WorkbooksObject::enumerate(Vba::Interpreter &vm)
{
    Q_UNUSED(vm);
    return {Value::object(m_st->workbookObject())};
}

// ---- Names ----

NamesObject::NamesObject(std::shared_ptr<SessionState> st)
    : m_st(std::move(st))
{
}

bool NamesObject::hasMember(const QString &name) const
{
    return name == QLatin1String("COUNT") || name == QLatin1String("ITEM") || name == QLatin1String("ADD");
}

Value NamesObject::invoke(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    if (name == QLatin1String("COUNT")) return Value::longValue(m_st->wb->namedRanges().size());
    if (name == QLatin1String("ITEM")) return defaultGet(vm, args);
    if (name == QLatin1String("ADD")) {
        const ArgList a(args, {QStringLiteral("NAME"), QStringLiteral("REFERSTO"), QStringLiteral("VISIBLE"), QStringLiteral("MACROTYPE"),
                               QStringLiteral("SHORTCUTKEY"), QStringLiteral("CATEGORY"), QStringLiteral("NAMELOCAL"),
                               QStringLiteral("REFERSTOLOCAL")});
        const QString text = vm.scalar(a.at(0)).toString();
        const Value refersTo = a.at(1);
        m_st->beforeStructureChange(nullptr);
        QPair<const Calc::Sheet *, Calc::CellRange> target;
        if (refersTo.isObject()) {
            target = m_st->rangeArg(refersTo, m_st->activeSheetPtr());
        } else {
            QString formula = vm.scalar(refersTo).toString();
            if (formula.startsWith(QLatin1Char('='))) formula = formula.mid(1);
            target = m_st->parseAddress(formula, m_st->activeSheetPtr());
        }
        static const QRegularExpression shape(QStringLiteral("^[A-Za-z_][A-Za-z0-9_.]*$"));
        if (!shape.match(text).hasMatch()) raise(1004, QStringLiteral("The name that you entered is not valid: %1").arg(text));
        Calc::RangeRef ref;
        ref.sheet = Calc::quotedSheetName(m_st->sheet(target.first).name());
        ref.range = target.second;
        ref.absRow0 = ref.absCol0 = ref.absRow1 = ref.absCol1 = true;
        m_st->wb->defineName(text, ref);
        return Value::object(std::make_shared<NameObject>(m_st, text));
    }
    noMember(name);
}

Value NamesObject::defaultGet(Vba::Interpreter &vm, const Args &args)
{
    const ArgList a(args, {QStringLiteral("INDEX")});
    const Value key = vm.scalar(a.at(0));
    const QStringList names = m_st->wb->namedRanges().keys();
    if (key.type() == Vba::VType::String) {
        for (const QString &n : names) {
            if (n.compare(key.rawString(), Qt::CaseInsensitive) == 0) return Value::object(std::make_shared<NameObject>(m_st, n));
        }
        raise(1004, QStringLiteral("There is no name %1").arg(key.rawString()));
    }
    QStringList sorted = names;
    sorted.sort(Qt::CaseInsensitive);
    const qint64 n = key.toLong();
    if (n < 1 || n > sorted.size()) raise(9);
    return Value::object(std::make_shared<NameObject>(m_st, sorted.at(n - 1)));
}

QList<Value> NamesObject::enumerate(Vba::Interpreter &vm)
{
    Q_UNUSED(vm);
    QStringList sorted = m_st->wb->namedRanges().keys();
    sorted.sort(Qt::CaseInsensitive);
    QList<Value> out;
    for (const QString &n : std::as_const(sorted)) out.append(Value::object(std::make_shared<NameObject>(m_st, n)));
    return out;
}

NameObject::NameObject(std::shared_ptr<SessionState> st, QString name)
    : m_st(std::move(st))
    , m_name(std::move(name))
{
}

bool NameObject::hasMember(const QString &name) const
{
    static const QSet<QString> names = {QStringLiteral("NAME"), QStringLiteral("REFERSTO"), QStringLiteral("REFERSTORANGE"),
                                        QStringLiteral("VALUE"), QStringLiteral("DELETE"), QStringLiteral("VISIBLE")};
    return names.contains(name);
}

Value NameObject::invoke(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    const auto target = m_st->wb->namedRange(m_name);
    if (name == QLatin1String("NAME")) return Value::string(m_name);
    if (!target) raise(1004, QStringLiteral("The name %1 was deleted").arg(m_name));
    if (name == QLatin1String("REFERSTO") || name == QLatin1String("VALUE")) return Value::string(QLatin1Char('=') + Calc::rangeRefText(*target));
    if (name == QLatin1String("VISIBLE")) return Value::boolean(true);
    if (name == QLatin1String("REFERSTORANGE")) return Value::object(m_st->range(
        m_st->parseAddress(Calc::rangeRefText(*target), m_st->activeSheetPtr()).first,
        m_st->parseAddress(Calc::rangeRefText(*target), m_st->activeSheetPtr()).second));
    if (name == QLatin1String("DELETE")) {
        m_st->beforeStructureChange(nullptr);
        m_st->wb->removeName(m_name);
        m_st->wb->reindexAll();
        return {};
    }
    return Object::invoke(vm, name, args);
}

void NameObject::assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    if (name == QLatin1String("REFERSTO")) {
        m_st->beforeStructureChange(nullptr);
        QString formula = vm.scalar(value).toString();
        if (formula.startsWith(QLatin1Char('='))) formula = formula.mid(1);
        const auto target = m_st->parseAddress(formula, m_st->activeSheetPtr());
        Calc::RangeRef ref;
        ref.sheet = Calc::quotedSheetName(m_st->sheet(target.first).name());
        ref.range = target.second;
        ref.absRow0 = ref.absCol0 = ref.absRow1 = ref.absCol1 = true;
        m_st->wb->defineName(m_name, ref);
        m_st->wb->reindexAll();
        return;
    }
    Object::assign(vm, name, args, value, isSet);
}

Value NameObject::defaultGet(Vba::Interpreter &vm, const Args &args)
{
    return invoke(vm, QStringLiteral("REFERSTO"), args);
}

} // namespace QindaOffice::CalcVba
