// SPDX-License-Identifier: GPL-3.0-or-later
// Worksheet and Sheets/Worksheets (excel_objects.h): a sheet's ranges,
// name, visibility, activation, Add/Delete/Copy/Move through calc_engine's
// sheet operations (structure.h), protection, AutoFilterMode, Paste.

#include "excel_objects.h"
#include <QScopedValueRollback>
#include "excel_protection.h"

#include "parser.h"
#include "protection.h"
#include "structure.h"

#include <QSet>

namespace QindaOffice::CalcVba {
namespace {

QString freeSheetName(const Calc::Workbook &wb, const QString &stem)
{
    for (int n = 1;; ++n) {
        const QString name = stem + QString::number(n);
        if (wb.sheetIndex(name) < 0) return name;
    }
}

// Before / After of Add, Copy and Move: the index the new or moved sheet takes.
qint32 placement(SessionState &st, const ArgList &a, int before, int after, qint32 fallback)
{
    if (a.has(before)) {
        const auto *sheet = dynamic_cast<const SheetObject *>(a.at(before).toObject().get());
        if (!sheet) raise(13);
        return st.indexOf(sheet->sheetPtr());
    }
    if (a.has(after)) {
        const auto *sheet = dynamic_cast<const SheetObject *>(a.at(after).toObject().get());
        if (!sheet) raise(13);
        return st.indexOf(sheet->sheetPtr()) + 1;
    }
    return fallback;
}

} // namespace

SheetObject::SheetObject(std::shared_ptr<SessionState> st, const Calc::Sheet *sheet)
    : m_st(std::move(st))
    , m_sheet(sheet)
{
    if (m_st->indexOf(sheet) >= 0) m_sheetIdentity = sheet->identity();
}

void SheetObject::relocate() { m_sheet = sheetPtr(); }

bool SheetObject::hasMember(const QString &name) const
{
    static const QSet<QString> names = {
        QStringLiteral("NAME"), QStringLiteral("INDEX"), QStringLiteral("CODENAME"), QStringLiteral("RANGE"), QStringLiteral("CELLS"),
        QStringLiteral("ROWS"), QStringLiteral("COLUMNS"), QStringLiteral("USEDRANGE"), QStringLiteral("ACTIVATE"),
        QStringLiteral("SELECT"), QStringLiteral("VISIBLE"), QStringLiteral("DELETE"), QStringLiteral("COPY"), QStringLiteral("MOVE"),
        QStringLiteral("CALCULATE"), QStringLiteral("PARENT"), QStringLiteral("APPLICATION"), QStringLiteral("PROTECT"),
        QStringLiteral("UNPROTECT"), QStringLiteral("PROTECTCONTENTS"), QStringLiteral("AUTOFILTERMODE"), QStringLiteral("SHOWALLDATA"),
        QStringLiteral("PASTE"), QStringLiteral("EVALUATE"), QStringLiteral("PROTECTION")};
    return names.contains(name) || isSheetProtectionMember(name);
}

Value SheetObject::invoke(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    relocate();
    Calc::Sheet &s = m_st->sheet(m_sheet);
    const qint32 index = m_st->indexOf(m_sheet);
    const auto whole = [&](RangeObject::View view) {
        auto all = std::make_shared<RangeObject>(m_st, m_sheet, Calc::CellRange{{0, 0}, {kMaxRow, kMaxCol}});
        all->setView(view);
        return all;
    };
    if (name == QLatin1String("NAME")) return Value::string(s.name());
    if (name == QLatin1String("INDEX")) return Value::longValue(index + 1);
    if (name == QLatin1String("CODENAME")) return Value::string(s.source().codeName);
    if (name == QLatin1String("RANGE")) {
        const ArgList a(args, {QStringLiteral("CELL1"), QStringLiteral("CELL2")});
        if (!a.has(1)) {
            const auto [target, areas] = m_st->areaArg(a.at(0), m_sheet);
            return Value::object(m_st->multiRange(target, areas));
        }
        auto [sheet, range] = m_st->rangeArg(a.at(0), m_sheet);
        if (a.has(1)) {
            const auto [otherSheet, second] = m_st->rangeArg(a.at(1), m_sheet);
            if (sheet != otherSheet) raise(1004, QStringLiteral("The ranges are on different sheets"));
            range = {{qMin(range.topLeft.row, second.topLeft.row), qMin(range.topLeft.col, second.topLeft.col)},
                     {qMax(range.bottomRight.row, second.bottomRight.row), qMax(range.bottomRight.col, second.bottomRight.col)}};
        }
        return Value::object(m_st->range(sheet, range));
    }
    if (name == QLatin1String("CELLS")) {
        if (args.isEmpty()) return Value::object(whole(RangeObject::View::Cells));
        return whole(RangeObject::View::Cells)->defaultGet(vm, args);
    }
    if (name == QLatin1String("ROWS") || name == QLatin1String("COLUMNS")) {
        const bool rows = name == QLatin1String("ROWS");
        if (args.isEmpty()) return Value::object(whole(rows ? RangeObject::View::Rows : RangeObject::View::Columns));
        const Value which = vm.scalar(args.first().value);
        if (which.type() == Vba::VType::String) { // Rows("2:4"), Columns("B:D")
            QString text = which.rawString();
            if (!text.contains(QLatin1Char(':'))) text = text + QLatin1Char(':') + text;
            const auto [sheet, range] = m_st->parseAddress(text, m_sheet);
            auto view = std::make_shared<RangeObject>(m_st, sheet, range);
            view->setView(rows ? RangeObject::View::Rows : RangeObject::View::Columns);
            return Value::object(view);
        }
        return whole(rows ? RangeObject::View::Rows : RangeObject::View::Columns)->defaultGet(vm, args);
    }
    if (name == QLatin1String("USEDRANGE")) {
        Calc::CellRange used;
        const auto take = [&used](quint64 key) {
            const Calc::CellAddr a{qint32(key & 0xffffffffu), qint32(key >> 32)};
            if (!used.isValid()) used = {a, a};
            used.topLeft.row = qMin(used.topLeft.row, a.row);
            used.topLeft.col = qMin(used.topLeft.col, a.col);
            used.bottomRight.row = qMax(used.bottomRight.row, a.row);
            used.bottomRight.col = qMax(used.bottomRight.col, a.col);
        };
        for (auto it = s.cells().constBegin(); it != s.cells().constEnd(); ++it) take(it.key());
        for (auto it = s.styleIds().constBegin(); it != s.styleIds().constEnd(); ++it) take(it.key());
        if (!used.isValid()) used = {{0, 0}, {0, 0}};
        return Value::object(m_st->range(m_sheet, used));
    }
    if (name == QLatin1String("ACTIVATE") || name == QLatin1String("SELECT")) {
        if (m_st->readOnly) raise(1004);
        if (s.isHidden()) raise(1004, QStringLiteral("Activate method of Worksheet class failed: the sheet is hidden"));
        m_st->sheetViews.insert(m_st->activeSheetPtr()->identity(), {m_st->selectionAreas, m_st->activeCell});
        m_st->activeSheet = index;
        const auto view = m_st->sheetViews.value(s.identity(), {{{s.cursor(), s.cursor()}}, s.cursor()});
        m_st->selectionAreas = view.areas;
        m_st->selection = view.areas.first();
        m_st->activeCell = view.active;
        m_st->noteViewChanged();
        return {};
    }
    if (name == QLatin1String("VISIBLE")) return Value::longValue(s.isHidden() ? 0 : -1);
    if (name == QLatin1String("DELETE")) {
        m_st->beforeStructureChange(nullptr);
        const auto identity = s.identity(); const bool wasActive = m_st->activeSheet == index;
        if (!Calc::removeSheet(*m_st->wb, index)) raise(1004, QStringLiteral("A workbook must contain at least one visible worksheet"));
        m_st->sheetViews.remove(identity);
        if (m_st->activeSheet >= m_st->wb->sheetCount() || m_st->activeSheet == index) m_st->activeSheet = qMax(0, qMin(index, m_st->wb->sheetCount() - 1));
        else if (m_st->activeSheet > index) --m_st->activeSheet;
        if (wasActive) {
            const auto *current = m_st->activeSheetPtr();
            const auto view = m_st->sheetViews.value(current->identity(), {{{current->cursor(), current->cursor()}}, current->cursor()});
            m_st->selectionAreas = view.areas; m_st->selection = view.areas.first(); m_st->activeCell = view.active;
        }
        m_st->noteViewChanged();
        return Value::boolean(true);
    }
    if (name == QLatin1String("MOVE")) {
        m_st->beforeStructureChange(nullptr);
        const ArgList a(args, {QStringLiteral("BEFORE"), QStringLiteral("AFTER")});
        if (!a.has(0) && !a.has(1)) raise(1004, QStringLiteral("Moving a sheet to a new workbook is not available in QindaCalc macros"));
        qint32 to = placement(*m_st, a, 0, 1, index);
        if (to > index) --to;
        const Calc::Sheet *active = m_st->activeSheetPtr();
        Calc::moveSheet(*m_st->wb, index, to);
        m_st->activeSheet = m_st->indexOf(active);
        return {};
    }
    if (name == QLatin1String("COPY")) {
        m_st->beforeStructureChange(nullptr);
        const ArgList a(args, {QStringLiteral("BEFORE"), QStringLiteral("AFTER")});
        if (!a.has(0) && !a.has(1)) raise(1004, QStringLiteral("Copying a sheet to a new workbook is not available in QindaCalc macros"));
        if (s.isChartSheet() || !s.tables().isEmpty() || !s.pivots().isEmpty())
            raise(1004, QStringLiteral("Sheets with tables, PivotTables or charts are copied from the window, not from a macro"));
        const qint32 at = placement(*m_st, a, 0, 1, index + 1);
        QString copyName = s.name() + QStringLiteral(" (2)");
        for (int n = 3; m_st->wb->sheetIndex(copyName) >= 0; ++n) copyName = s.name() + QStringLiteral(" (%1)").arg(n);
        const Calc::Sheet source = s; // a value copy: insertSheet may move the vector
        Calc::Sheet &copy = m_st->wb->insertSheet(at, copyName);
        copy.replaceContents(source.cells(), source.styleIds(), source.columnWidths(), source.rowHeights(), source.merges());
        copy.setCondFormats(source.condFormats());
        copy.setValidations(source.validations());
        copy.setComments(source.comments());
        copy.setHyperlinks(source.hyperlinks());
        copy.setOutline(source.outline());
        copy.setPageSetup(source.pageSetup());
        m_st->wb->reindexAll();
        m_st->activeSheet = at;
        m_st->noteViewChanged();
        return {};
    }
    if (name == QLatin1String("CALCULATE")) {
        m_st->wb->recalcAll();
        return {};
    }
    if (name == QLatin1String("PARENT")) return Value::object(m_st->workbookObject());
    if (name == QLatin1String("APPLICATION")) return Value::object(m_st->applicationObject());
    if (const auto protection = invokeSheetProtection(*m_st, m_sheet, vm, name, args)) return *protection;
    if (name == QLatin1String("AUTOFILTERMODE")) return Value::boolean(s.autoFilter().active);
    if (name == QLatin1String("SHOWALLDATA")) {
        Calc::AutoFilter filter = s.autoFilter();
        filter.allowed.clear();
        m_st->beforeChange(m_sheet, filter.range, false);
        s.setAutoFilter(filter);
        return {};
    }
    if (name == QLatin1String("PASTE")) {
        const ArgList a(args, {QStringLiteral("DESTINATION")});
        if (!a.has(0) && m_st->selectionAreas.size() > 1) raise(1004, QStringLiteral("Pasting into multiple selected areas is not implemented yet"));
        const auto dest = a.has(0) ? m_st->rangeArg(a.at(0), m_sheet) : qMakePair(m_sheet, m_st->selection);
        const auto systemClip = m_st->ui.clipboardRead ? m_st->ui.clipboardRead() : CalcTransfer::ClipBlock{};
        if(systemClip.cut && !m_st->clip.cut) {
            const auto cut=m_st->ui.clipboardCutSource ? m_st->ui.clipboardCutSource() : std::optional<SessionCut>{};
            if(!cut || cut->sheet<0 || cut->sheet>=m_st->wb->sheetCount())
                raise(1004,QStringLiteral("The cut source is not available in this workbook"));
            RangeObject source(m_st,&m_st->wb->sheetAt(cut->sheet),cut->range);
            QScopedValueRollback<QByteArray> capability(m_st->clipboardMoveToken,cut->token);
            source.invoke(vm,QStringLiteral("CUT"),{Vba::CallArg{{},Value::object(m_st->range(dest.first,dest.second)),false,nullptr}});
            if(m_st->ui.clipboardCutConsumed) m_st->ui.clipboardCutConsumed(cut->token);
            m_st->clip={}; return {};
        }
        if (!m_st->clip.cut) {
            const auto copied = m_st->ui.clipboardRead ? systemClip : m_st->clip.copy ? *m_st->clip.copy : CalcTransfer::ClipBlock{};
            if (copied.isEmpty()) raise(1004,QStringLiteral("Paste method of Worksheet class failed: nothing was copied"));
            RangeObject destination(m_st,dest.first,dest.second); destination.pasteBlock(copied,{}); return {};
        }
        if (m_st->clip.sheetIdentity.isNull()) raise(1004, QStringLiteral("Paste method of Worksheet class failed: nothing was cut"));
        const auto cut = Calc::resolveRangeLocation(m_st->clip.revision, m_st->wb->rangeRevision(),
                                                   {m_st->clip.sheetIdentity,{m_st->clip.range}});
        if (!cut || cut->areas.size() != 1) raise(1004, QStringLiteral("The cut cells no longer exist"));
        RangeObject source(m_st, m_st->sheetByIdentity(cut->sheet), cut->areas.first());
        source.invoke(vm, m_st->clip.cut ? QStringLiteral("CUT") : QStringLiteral("COPY"),
                      {Vba::CallArg{{}, Value::object(m_st->range(dest.first, dest.second)), false, nullptr}});
        if (m_st->clip.cut) m_st->clip = {};
        return {};
    }
    if (name == QLatin1String("EVALUATE")) return evaluateFormula(*m_st, vm.scalar(args.value(0).value).toString());
    noMember(name);
}

void SheetObject::assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    relocate();
    Calc::Sheet &s = m_st->sheet(m_sheet);
    const qint32 index = m_st->indexOf(m_sheet);
    if (name == QLatin1String("NAME")) {
        m_st->beforeStructureChange(nullptr);
        const QString text = vm.scalar(value).toString();
        if (text.compare(s.name(), Qt::CaseSensitive) == 0) return;
        if (!Calc::renameSheet(*m_st->wb, index, text)) {
            raise(1004, QStringLiteral("That name is already taken or is not a valid sheet name: %1").arg(text));
        }
        return;
    }
    if (name == QLatin1String("VISIBLE")) {
        m_st->beforeStructureChange(nullptr);
        const Value v = vm.scalar(value);
        const bool visible = v.type() == Vba::VType::Boolean ? v.toBool() : v.toLong() == -1;
        if (!visible) {
            int shown = 0;
            for (qint32 i = 0; i < m_st->wb->sheetCount(); ++i) shown += m_st->wb->sheetAt(i).isHidden() ? 0 : 1;
            if (shown <= 1 && !s.isHidden()) raise(1004, QStringLiteral("A workbook must contain at least one visible worksheet"));
        }
        s.setHidden(!visible);
        if (!visible && index == m_st->activeSheet) {
            for (qint32 i = 0; i < m_st->wb->sheetCount(); ++i) {
                if (!m_st->wb->sheetAt(i).isHidden()) {
                    m_st->activeSheet = i;
                    break;
                }
            }
        }
        m_st->noteViewChanged();
        return;
    }
    if (name == QLatin1String("AUTOFILTERMODE")) {
        if (vm.scalar(value).toBool()) raise(1004, QStringLiteral("AutoFilterMode can only be set to False; use Range.AutoFilter"));
        m_st->beforeChange(m_sheet, s.autoFilter().range, false);
        s.setAutoFilter(Calc::AutoFilter());
        return;
    }
    Object::assign(vm, name, args, value, isSet);
}

// ---- Sheets / Worksheets ----

SheetsObject::SheetsObject(std::shared_ptr<SessionState> st, bool worksheetsOnly)
    : m_st(std::move(st))
    , m_worksheetsOnly(worksheetsOnly)
{
}

bool SheetsObject::hasMember(const QString &name) const
{
    return name == QLatin1String("COUNT") || name == QLatin1String("ITEM") || name == QLatin1String("ADD");
}

QList<qint32> SheetsObject::members() const
{
    QList<qint32> out;
    for (qint32 i = 0; i < m_st->wb->sheetCount(); ++i) {
        if (!m_worksheetsOnly || !m_st->wb->sheetAt(i).isChartSheet()) out.append(i);
    }
    return out;
}

Value SheetsObject::invoke(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    if (name == QLatin1String("COUNT")) return Value::longValue(members().size());
    if (name == QLatin1String("ITEM")) return defaultGet(vm, args);
    if (name == QLatin1String("ADD")) {
        const ArgList a(args, {QStringLiteral("BEFORE"), QStringLiteral("AFTER"), QStringLiteral("COUNT"), QStringLiteral("TYPE")});
        m_st->beforeStructureChange(nullptr);
        const qint64 count = a.has(2) ? vm.scalar(a.at(2)).toLong() : 1;
        if (count < 1 || count > 255) raise(1004);
        if (a.has(3) && vm.scalar(a.at(3)).toLong() != -4167) raise(1004, QStringLiteral("Only worksheets can be added from a macro"));
        qint32 at = placement(*m_st, a, 0, 1, m_st->activeSheet);
        const Calc::Sheet *added = nullptr;
        for (qint64 i = 0; i < count; ++i) {
            added = &m_st->wb->insertSheet(at, freeSheetName(*m_st->wb, QStringLiteral("Sheet")));
            m_st->wb->rebuildSheetIndex();
        }
        m_st->wb->reindexAll();
        m_st->activeSheet = m_st->indexOf(added);
        m_st->selection = {{0, 0}, {0, 0}};
        m_st->selectionAreas = {m_st->selection};
        m_st->activeCell = {0, 0};
        m_st->noteViewChanged();
        Q_UNUSED(at);
        return Value::object(m_st->sheetObject(added));
    }
    noMember(name);
}

Value SheetsObject::defaultGet(Vba::Interpreter &vm, const Args &args)
{
    const ArgList a(args, {QStringLiteral("INDEX")});
    const Value key = vm.scalar(a.at(0));
    const QList<qint32> list = members();
    if (key.type() == Vba::VType::String) {
        const qint32 index = m_st->wb->sheetIndex(key.rawString());
        if (index < 0 || !list.contains(index)) raise(9);
        return Value::object(m_st->sheetObject(&m_st->wb->sheetAt(index)));
    }
    if (key.isArray()) raise(1004, QStringLiteral("Selecting several sheets at once is not available in QindaCalc macros"));
    const qint64 n = key.toLong();
    if (n < 1 || n > list.size()) raise(9);
    return Value::object(m_st->sheetObject(&m_st->wb->sheetAt(list.at(n - 1))));
}

QList<Value> SheetsObject::enumerate(Vba::Interpreter &vm)
{
    Q_UNUSED(vm);
    QList<Value> out;
    for (const qint32 i : members()) out.append(Value::object(m_st->sheetObject(&m_st->wb->sheetAt(i))));
    return out;
}

} // namespace QindaOffice::CalcVba
