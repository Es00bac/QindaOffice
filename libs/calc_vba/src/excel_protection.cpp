// SPDX-License-Identifier: GPL-3.0-or-later
#include "excel_protection.h"
#include "excel_objects.h"
#include <QHash>
namespace QindaOffice::CalcVba {
EditRangeTarget::EditRangeTarget(std::shared_ptr<SessionState> st, const Calc::Sheet *s, const QUuid &id)
    : state(std::move(st)), originalSheet(s), codeName(state->sheet(s).source().codeName), identity(id) {}
Calc::Sheet &EditRangeTarget::sheet() const
{
    int s = state->indexOf(originalSheet);
    if (s >= 0 && (codeName.isEmpty() || state->wb->sheetAt(s).source().codeName == codeName)) return state->wb->sheetAt(s);
    if (!codeName.isEmpty()) for (qint32 i = 0; i < state->wb->sheetCount(); ++i)
        if (state->wb->sheetAt(i).source().codeName.compare(codeName, Qt::CaseInsensitive) == 0) return state->wb->sheetAt(i);
    raise(424, QStringLiteral("The worksheet this protection object belonged to was deleted"));
}
int EditRangeTarget::index() const
{
    const auto &s = sheet();
    if (!s.protectedRangesInitialized()) raise(1004, QStringLiteral("The sheet's editable-range definitions are unavailable"));
    int found = -1;
    for (int i = 0; i < s.protectedRanges().size(); ++i) if (s.protectedRanges().at(i).identity == identity) {
        if (found >= 0 || identity.isNull()) raise(1004, QStringLiteral("The editable range's identity is ambiguous"));
        found = i;
    }
    if (found < 0) raise(424, QStringLiteral("This editable range was deleted"));
    return found;
}
Calc::ProtectedRange EditRangeTarget::definition() const { return sheet().protectedRanges().at(index()); }
void EditRangeTarget::beforeChange() const
{
    if (sheet().isChartSheet()) raise(1004, QStringLiteral("A chart sheet has no editable cell ranges"));
    if (!sheet().protectedRangesInitialized()) raise(1004, QStringLiteral("The sheet's editable-range definitions are unavailable"));
    state->beforeStructureChange(&sheet());
    state->invalidateEditRangeGrants(&sheet());
}
void EditRangeTarget::replace(const Calc::ProtectedRange &value) const
{
    const int i = index(); beforeChange();
    auto ranges = sheet().protectedRanges(); ranges[i] = value; sheet().setProtectedRanges(std::move(ranges));
}
void EditRangeTarget::remove() const
{
    const int i = index(); beforeChange();
    auto ranges = sheet().protectedRanges(); ranges.removeAt(i); sheet().setProtectedRanges(std::move(ranges));
}
namespace {
void validateTitle(const Calc::Sheet &sheet, const QString &title, const QUuid &except = {})
{
    if (const auto why = Calc::protectedRangeNameProblem(title); !why.isEmpty()) raise(1004, why);
    for (const auto &r : sheet.protectedRanges()) if (r.identity != except && r.name.compare(title, Qt::CaseInsensitive) == 0)
        raise(1004, QStringLiteral("An editable range with this title already exists"));
}
class EditRangeObject final : public Object {
public:
    explicit EditRangeObject(EditRangeTarget target) : m_target(std::move(target)) {}
    QString typeName() const override { return QStringLiteral("AllowEditRange"); }
    bool hasMember(const QString &n) const override
    { return n == QLatin1String("TITLE") || n == QLatin1String("RANGE") || n == QLatin1String("USERS") || n == QLatin1String("DELETE") || n == QLatin1String("CHANGEPASSWORD") || n == QLatin1String("UNPROTECT"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override
    {
        const auto range = m_target.definition();
        if (name == QLatin1String("TITLE")) { ArgList a(args, {}); return Value::string(range.name); }
        if (name == QLatin1String("RANGE")) {
            ArgList a(args, {});
            if (!range.referencesKnown || range.areas.isEmpty()) raise(1004, QStringLiteral("The editable range's cell references cannot be read"));
            if (range.areas.size() != 1) raise(1004, QStringLiteral("Multi-area VBA Range objects are not implemented yet; the complete editable-range definition is retained"));
            return Value::object(m_target.state->range(&m_target.sheet(), range.areas.first()));
        }
        if (name == QLatin1String("USERS")) {
            auto users = userAccessListObject(m_target); return args.isEmpty() ? Value::object(users) : users->defaultGet(vm, args);
        }
        if (name == QLatin1String("DELETE")) { ArgList a(args, {}); m_target.remove(); return {}; }
        if (name == QLatin1String("CHANGEPASSWORD")) {
            const ArgList a(args, {QStringLiteral("PASSWORD")});
            auto updated = range;
            if (!Calc::setProtectedRangePassword(&updated, vm.scalar(a.at(0)).toString())) raise(1004, QStringLiteral("The range password must contain at most 255 characters"));
            m_target.replace(updated); return {};
        }
        if (name == QLatin1String("UNPROTECT")) {
            const ArgList a(args, {QStringLiteral("PASSWORD")});
            if (m_target.state->readOnly) raise(1004, QStringLiteral("A worksheet function cannot unlock editable ranges"));
            if (!m_target.sheet().protection().enabled) return {};
            if (!range.referencesKnown || range.name.isEmpty()) raise(1004, QStringLiteral("This range's title or references are ambiguous"));
            int names = 0; for (const auto &r : m_target.sheet().protectedRanges()) if (r.name.compare(range.name, Qt::CaseInsensitive) == 0) ++names;
            if (names != 1) raise(1004, QStringLiteral("This range's title is ambiguous"));
            const std::optional<QString> password = a.has(0) ? std::optional<QString>(vm.scalar(a.at(0)).toString()) : std::nullopt;
            auto &st = *m_target.state;
            if (st.ui.unlockEditRange) {
                if (!st.ui.unlockEditRange(st.indexOf(&m_target.sheet()), Calc::protectedRangeAccessKey(range), password)) raise(1004, QStringLiteral("The editable range was not unlocked"));
            } else if (st.ui.authorizeCells) raise(1004, QStringLiteral("The document host does not provide explicit range unlocking"));
            else {
                if (!password && st.editRangeGrants.contains(st.editRangeGrantKey(&m_target.sheet(), range))) return {};
                QString supplied = password.value_or(QString());
                if (!password && range.hasPassword()) {
                    if (!st.ui.inputBox) raise(1004, QStringLiteral("The editable range requires a password"));
                    const auto answer = st.ui.inputBox(QStringLiteral("Password for %1").arg(range.name), QStringLiteral("Unlock Editable Range"), {});
                    if (!answer) raise(1004, QStringLiteral("Unlocking the editable range was cancelled"));
                    supplied = *answer;
                }
                if (Calc::protectedRangeAccessKey(m_target.definition()) != Calc::protectedRangeAccessKey(range)) raise(1004, QStringLiteral("The editable range changed while its password was requested"));
                if (!Calc::protectedRangePasswordMatches(range, supplied)) raise(1004, QStringLiteral("The range password is incorrect or unsupported"));
                st.editRangeGrants.insert(st.editRangeGrantKey(&m_target.sheet(), range));
            }
            return {};
        }
        noMember(name);
    }
    void assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool) override
    {
        if (name != QLatin1String("TITLE")) noMember(name);
        ArgList a(args, {}); auto range = m_target.definition(); range.name = vm.scalar(value).toString();
        validateTitle(m_target.sheet(), range.name, range.identity); m_target.replace(range);
    }
private:
    EditRangeTarget m_target;
};
class EditRangesObject final : public Object {
public:
    explicit EditRangesObject(EditRangeTarget target) : m_target(std::move(target)) {}
    QString typeName() const override { return QStringLiteral("AllowEditRanges"); }
    bool hasMember(const QString &n) const override { return n == QLatin1String("COUNT") || n == QLatin1String("ITEM") || n == QLatin1String("ADD"); }
    QList<Calc::ProtectedRange> definitions() const
    {
        if (!m_target.sheet().protectedRangesInitialized()) raise(1004, QStringLiteral("The sheet's editable-range definitions are unavailable"));
        return m_target.sheet().protectedRanges();
    }
    Value defaultGet(Vba::Interpreter &vm, const Args &args) override
    {
        const ArgList a(args, {QStringLiteral("INDEX")}); const auto key = vm.scalar(a.at(0)); const auto ranges = definitions();
        int index = -1;
        if (key.type() == Vba::VType::String) {
            for (int i = 0; i < ranges.size(); ++i) if (ranges.at(i).name.compare(key.toString(), Qt::CaseInsensitive) == 0) {
                if (index >= 0) raise(1004, QStringLiteral("The editable range's title is ambiguous"));
                index = i;
            }
        } else { const auto n = key.toLong(); if (n >= 1 && n <= ranges.size()) index = int(n - 1); }
        if (index < 0) raise(9, QStringLiteral("Editable range not found"));
        return Value::object(editRangeObject({m_target.state, &m_target.sheet(), ranges.at(index).identity}));
    }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override
    {
        if (name == QLatin1String("COUNT")) { ArgList a(args, {}); return Value::longValue(definitions().size()); }
        if (name == QLatin1String("ITEM")) return defaultGet(vm, args);
        if (name == QLatin1String("ADD")) {
            const ArgList a(args, {QStringLiteral("TITLE"), QStringLiteral("RANGE"), QStringLiteral("PASSWORD")});
            Calc::ProtectedRange range; range.name = vm.scalar(a.at(0)).toString();
            definitions(); validateTitle(m_target.sheet(), range.name);
            const auto object = a.at(1).toObject(); const auto *cells = dynamic_cast<const RangeObject *>(object.get());
            if (!cells || cells->sheetPtr() != &m_target.sheet()) raise(1004, QStringLiteral("An editable range must use a Range on this worksheet"));
            range.areas = {cells->range()};
            if (!Calc::setProtectedRangePassword(&range, a.has(2) ? vm.scalar(a.at(2)).toString() : QString())) raise(1004, QStringLiteral("The range password is too long or invalid"));
            m_target.beforeChange(); auto ranges = definitions(); ranges.append(range); m_target.sheet().setProtectedRanges(ranges);
            return Value::object(editRangeObject({m_target.state, &m_target.sheet(), range.identity}));
        }
        noMember(name);
    }
    QList<Value> enumerate(Vba::Interpreter &) override
    {
        QList<Value> out; for (const auto &r : definitions()) out.append(Value::object(editRangeObject({m_target.state, &m_target.sheet(), r.identity}))); return out;
    }
private:
    EditRangeTarget m_target;
};
class ProtectionObject final : public Object {
public:
    ProtectionObject(std::shared_ptr<SessionState> st, const Calc::Sheet *s) : m_target(std::move(st), s) {}
    QString typeName() const override { return QStringLiteral("Protection"); }
    static const QHash<QString, bool Calc::SheetProtection::*> &flags()
    {
        static const QHash<QString, bool Calc::SheetProtection::*> f{
            {QStringLiteral("ALLOWFORMATTINGCELLS"), &Calc::SheetProtection::formatCells}, {QStringLiteral("ALLOWFORMATTINGCOLUMNS"), &Calc::SheetProtection::formatColumns},
            {QStringLiteral("ALLOWFORMATTINGROWS"), &Calc::SheetProtection::formatRows}, {QStringLiteral("ALLOWINSERTINGCOLUMNS"), &Calc::SheetProtection::insertColumns},
            {QStringLiteral("ALLOWINSERTINGROWS"), &Calc::SheetProtection::insertRows}, {QStringLiteral("ALLOWINSERTINGHYPERLINKS"), &Calc::SheetProtection::insertHyperlinks},
            {QStringLiteral("ALLOWDELETINGCOLUMNS"), &Calc::SheetProtection::deleteColumns}, {QStringLiteral("ALLOWDELETINGROWS"), &Calc::SheetProtection::deleteRows},
            {QStringLiteral("ALLOWSORTING"), &Calc::SheetProtection::sort}, {QStringLiteral("ALLOWFILTERING"), &Calc::SheetProtection::autoFilter},
            {QStringLiteral("ALLOWUSINGPIVOTTABLES"), &Calc::SheetProtection::pivotTables}};
        return f;
    }
    bool hasMember(const QString &n) const override { return n == QLatin1String("ALLOWEDITRANGES") || flags().contains(n); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override
    {
        if (name == QLatin1String("ALLOWEDITRANGES")) {
            auto ranges = std::make_shared<EditRangesObject>(m_target); return args.isEmpty() ? Value::object(ranges) : ranges->defaultGet(vm, args);
        }
        if (const auto it = flags().constFind(name); it != flags().cend()) { ArgList a(args, {}); return Value::boolean(!(m_target.sheet().protection().*(*it))); }
        noMember(name);
    }
private:
    EditRangeTarget m_target;
};
} // namespace
std::shared_ptr<Object> protectionObject(std::shared_ptr<SessionState> st, const Calc::Sheet *s) { return std::make_shared<ProtectionObject>(std::move(st), s); }
std::shared_ptr<Object> editRangeObject(const EditRangeTarget &target) { return std::make_shared<EditRangeObject>(target); }
} // namespace QindaOffice::CalcVba
