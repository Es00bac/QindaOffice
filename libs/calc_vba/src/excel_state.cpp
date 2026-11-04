// SPDX-License-Identifier: GPL-3.0-or-later
// The shared state's helpers (excel_state.h): sheets by identity, the
// change guard, Worksheet_Change, addresses, and the object factories.

#include "excel_objects.h"

#include "parser.h"
#include "cell_protection.h"
#include <QCryptographicHash>
#include <QDataStream>
#include <QIODevice>

namespace QindaOffice::CalcVba {
bool SessionState::userInterfaceOnly(const Calc::Sheet *s) const
{
    const auto &current = sheet(s);
    const auto it = interfaceOnly.constFind(current.identity());
    return it != interfaceOnly.cend() && sheetByIdentity(current.identity()) == s && *it == current.protection();
}
const Calc::Sheet *SessionState::sheetByIdentity(const QUuid &id) const
{
    const Calc::Sheet *found = nullptr;
    for (qint32 i = 0; i < wb->sheetCount(); ++i) if (!id.isNull() && wb->sheetAt(i).identity() == id) {
        if (found) raise(1004, QStringLiteral("The worksheet identity is ambiguous"));
        found = &wb->sheetAt(i);
    }
    if (!found) raise(424, QStringLiteral("The worksheet this object belonged to was deleted"));
    return found;
}
bool SessionState::macroProtected(const Calc::Sheet *s) const { return sheet(s).protection().isProtected() && !userInterfaceOnly(s); }
bool SessionState::macroContentsProtected(const Calc::Sheet *s) const { return sheet(s).protection().enabled && !userInterfaceOnly(s); }
void SessionState::beforeFormatChange(const Calc::Sheet *s, const Calc::CellRange &range, bool actionLocked)
{
    if (macroProtected(s) && actionLocked) raise(1004, QStringLiteral("The worksheet protection does not allow this formatting operation"));
    beforeChange(s, range, false);
}
QByteArray SessionState::editRangeGrantKey(const Calc::Sheet *s, const Calc::ProtectedRange &range) const
{
    QByteArray bytes;
    QDataStream stream(&bytes, QIODevice::WriteOnly);
    const auto &p = sheet(s).protection();
    stream << sheet(s).identity() << range.identity << Calc::protectedRangeAccessKey(range)
        << p.enabled << p.algorithmName << p.hashValue << p.saltValue << p.spinCount << p.legacyHash;
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}
void SessionState::invalidateEditRangeGrants(const Calc::Sheet *s)
{
    for (const auto &range : sheet(s).protectedRanges()) editRangeGrants.remove(editRangeGrantKey(s, range));
    if (ui.protectionChanging) ui.protectionChanging(indexOf(s));
}
void SessionState::pruneEditRangeGrants()
{
    interfaceOnly.removeIf([this](const auto &it) {
        for (qint32 i = 0; i < wb->sheetCount(); ++i) if (wb->sheetAt(i).identity() == it.key()) return wb->sheetAt(i).protection() != it.value();
        return true;
    });
    QSet<QByteArray> live;
    for (qint32 s = 0; s < wb->sheetCount(); ++s) if (wb->sheetAt(s).protection().enabled)
        for (const auto &range : wb->sheetAt(s).protectedRanges()) live.insert(editRangeGrantKey(&wb->sheetAt(s), range));
    editRangeGrants.intersect(live);
}

qint32 SessionState::indexOf(const Calc::Sheet *s) const
{
    for (qint32 i = 0; i < wb->sheetCount(); ++i) {
        if (&wb->sheetAt(i) == s) return i;
    }
    return -1;
}

Calc::Sheet &SessionState::sheet(const Calc::Sheet *s) const
{
    const qint32 index = indexOf(s);
    if (index < 0) raise(424, QStringLiteral("The sheet this object belonged to was deleted"));
    return wb->sheetAt(index);
}

const Calc::Sheet *SessionState::activeSheetPtr() const
{
    return &wb->sheetAt(qBound(qint32(0), activeSheet, wb->sheetCount() - 1));
}

void SessionState::beforeChange(const Calc::Sheet *s, const Calc::CellRange &range, bool cellsOnly, bool allowEditRanges)
{
    checkChange(s, range, cellsOnly, allowEditRanges);
    beginChange();
}
void SessionState::checkChange(const Calc::Sheet *s, const Calc::CellRange &range, bool cellsOnly, bool allowEditRanges)
{
    if (readOnly) raise(1004, QStringLiteral("A function used in a cell cannot change the workbook"));
    Calc::Sheet &target = sheet(s);
    if (target.isChartSheet()) raise(1004, QStringLiteral("A chart sheet has no cells"));
    if (macroContentsProtected(s) && cellsOnly) {
        const qint32 index = indexOf(s);
        auto exceptions = allowEditRanges ? Calc::passwordlessEditAreas(*wb, index) : QList<Calc::CellRange>{};
        if (allowEditRanges && !ui.authorizeCells && target.protectedRangesInitialized())
            for (const auto &r : target.protectedRanges()) if (r.referencesKnown && !r.name.isEmpty() && editRangeGrants.contains(editRangeGrantKey(s, r))) {
                int names = 0;
                for (const auto &other : target.protectedRanges()) if (other.name.compare(r.name, Qt::CaseInsensitive) == 0) ++names;
                if (names == 1) exceptions += r.areas;
            }
        const bool locked = allowEditRanges && ui.authorizeCells ? !ui.authorizeCells(index, range)
            : Calc::lockedCellInRange(*wb, index, range, exceptions).has_value();
        if (locked) {
            raise(1004, QStringLiteral("The cell or chart you're trying to change is on a protected sheet. "
                                       "To make a change, unprotect the sheet."));
        }
    }
}
void SessionState::beginChange()
{
    if (!changed) {
        changed = true;
        if (ui.aboutToChange) ui.aboutToChange();
    }
}

void SessionState::beforeStructureChange(const Calc::Sheet *s)
{
    if (readOnly) raise(1004, QStringLiteral("A function used in a cell cannot change the workbook"));
    if (s && macroProtected(s)) {
        raise(1004, QStringLiteral("The sheet is protected. To make a change, unprotect the sheet."));
    }
    if (!s && wb->protection.lockStructure) raise(1004, QStringLiteral("The workbook's structure is protected"));
    if (!changed) {
        changed = true;
        if (ui.aboutToChange) ui.aboutToChange();
    }
}

void SessionState::afterChange(const Calc::Sheet *s, const Calc::CellRange &range)
{
    afterAreaChange(s, {range});
}
void SessionState::afterAreaChange(const Calc::Sheet *s, const QList<Calc::CellRange> &areas)
{
    if (!enableEvents || readOnly || eventDepth >= 32) return;
    const QString module = moduleOf(s);
    Vba::RunResult result;
    ++eventDepth;
    struct Down {
        int &depth;
        ~Down() { --depth; }
    } down{eventDepth};
    const Value target = Value::object(multiRange(s, areas));
    if (!module.isEmpty()) {
        runHandler(module, QStringLiteral("Worksheet_Change"), {Vba::CallArg{{}, target, false, nullptr}}, &result);
        if (!result.ok && !result.stopped) raise(result.errorNumber, result.errorText);
    }
    if (!wb->source.codeName.isEmpty()) {
        runHandler(wb->source.codeName, QStringLiteral("Workbook_SheetChange"),
                   {Vba::CallArg{{}, Value::object(sheetObject(s)), false, nullptr}, Vba::CallArg{{}, target, false, nullptr}}, &result);
        if (!result.ok && !result.stopped) raise(result.errorNumber, result.errorText);
    }
}

void SessionState::noteViewChanged()
{
    if (screenUpdating && ui.viewChanged) ui.viewChanged();
}

bool SessionState::selectionChanged(const Calc::Sheet *s, const QList<Calc::CellRange> &areas, Vba::RunResult *result)
{
    if (!enableEvents || readOnly || eventDepth >= 32) return false;
    const auto module = moduleOf(s), bookModule = wb->source.codeName;
    const auto target = Value::object(multiRange(s, areas));
    const auto object = Value::object(sheetObject(s));
    ++eventDepth;
    struct Down { int &depth; ~Down() { --depth; } } down{eventDepth};
    Vba::RunResult local;
    auto *out = result ? result : &local;
    const bool ran = runHandler(module, QStringLiteral("Worksheet_SelectionChange"), {Vba::CallArg{{}, target, false, nullptr}}, out);
    if ((ran && !out->ok) || !enableEvents) return ran;
    return runHandler(bookModule, QStringLiteral("Workbook_SheetSelectionChange"),
        {Vba::CallArg{{}, object, false, nullptr}, Vba::CallArg{{}, target, false, nullptr}}, out) || ran;
}

QString SessionState::moduleOf(const Calc::Sheet *s) const
{
    const qint32 index = indexOf(s);
    return index < 0 ? QString() : wb->sheetAt(index).source().codeName;
}

bool SessionState::runHandler(const QString &module, const QString &procedure, const Args &args, Vba::RunResult *result)
{
    if (module.isEmpty() || !vm->hasProcedure(module, procedure)) return false;
    *result = vm->call(module, procedure, args);
    return true;
}

std::shared_ptr<Object> SessionState::range(const Calc::Sheet *s, const Calc::CellRange &r)
{
    return std::make_shared<RangeObject>(shared_from_this(), s, r);
}

std::shared_ptr<Object> SessionState::sheetObject(const Calc::Sheet *s)
{
    return std::make_shared<SheetObject>(shared_from_this(), s);
}

std::shared_ptr<Object> SessionState::workbookObject()
{
    return std::make_shared<WorkbookObject>(shared_from_this());
}

std::shared_ptr<Object> SessionState::applicationObject()
{
    return std::make_shared<ApplicationObject>(shared_from_this(), false);
}

std::shared_ptr<Object> SessionState::sheetsObject(bool worksheetsOnly)
{
    return std::make_shared<SheetsObject>(shared_from_this(), worksheetsOnly);
}

std::shared_ptr<Object> SessionState::namesObject()
{
    return std::make_shared<NamesObject>(shared_from_this());
}

QPair<const Calc::Sheet *, Calc::CellRange> SessionState::parseAddress(const QString &text, const Calc::Sheet *onSheet) const
{
    const auto [target, areas] = parseAreas(text, onSheet);
    if (areas.size() != 1) raise(1004, QStringLiteral("This operation requires a single rectangular range"));
    return {target, areas.first()};
}

QPair<const Calc::Sheet *, Calc::CellRange> SessionState::rangeArg(const Value &v, const Calc::Sheet *onSheet) const
{
    if (v.isObject()) {
        const auto *range = dynamic_cast<const RangeObject *>(v.objectRef().get());
        if (!range) raise(13);
        return {range->sheetPtr(), range->range()};
    }
    return parseAddress(v.toString(), onSheet);
}

} // namespace QindaOffice::CalcVba
