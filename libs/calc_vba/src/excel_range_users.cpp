// SPDX-License-Identifier: GPL-3.0-or-later
#include "excel_protection.h"
#include "range_permissions.h"
namespace QindaOffice::CalcVba {
struct UserAccessIdentity { QString sid; bool deleted = false; };
namespace {
QString key(const EditRangeTarget &target, const QString &sid)
{ return QString::number(quintptr(&target.sheet())) + QLatin1Char(':') + target.identity.toString() + QLatin1Char(':') + sid; }
QList<Calc::RangePermission> entries(const EditRangeTarget &target)
{
    const auto list = Calc::rangePermissionList(target.definition().securityDescriptor);
    if (!list.problem.isEmpty()) raise(1004, list.problem);
    if (list.unrestricted) raise(1004, QStringLiteral("The Windows descriptor has a null DACL rather than an editable user list"));
    QSet<QString> seen;
    for (const auto &entry : list.entries) {
        if (seen.contains(entry.sid)) raise(1004, QStringLiteral("The Windows descriptor contains multiple rules for one principal"));
        seen.insert(entry.sid);
    }
    return list.entries;
}
QString resolveName(const EditRangeTarget &target, const QString &name)
{
    if (target.state->readOnly || target.sheet().protection().enabled) raise(1004, QStringLiteral("User permissions can only be changed on an unprotected worksheet outside a worksheet function"));
    if (const auto sid = Calc::rangePermissionSid(name); !sid.isEmpty()) return sid;
    const auto before = Calc::protectedRangeAccessKey(target.definition());
    if (!target.state->ui.resolveWindowsPrincipal) raise(1004, QStringLiteral("Windows account name resolution is unavailable; use a Windows SID"));
    const auto sid = Calc::rangePermissionSid(target.state->ui.resolveWindowsPrincipal(name));
    if (Calc::protectedRangeAccessKey(target.definition()) != before) raise(1004, QStringLiteral("The editable range changed while the Windows account was resolved"));
    if (sid.isEmpty()) raise(1004, QStringLiteral("The Windows user or group could not be resolved"));
    return sid;
}
std::shared_ptr<UserAccessIdentity> handle(const EditRangeTarget &target, const QString &sid)
{
    auto &weak = target.state->userAccessObjects[key(target, sid)];
    auto identity = weak.lock();
    if (!identity || identity->deleted) { identity = std::make_shared<UserAccessIdentity>(UserAccessIdentity{sid, false}); weak = identity; }
    return identity;
}
class UserAccessObject final : public Object {
public:
    UserAccessObject(EditRangeTarget target, const QString &sid) : m_target(std::move(target)), m_identity(handle(m_target, sid)) {}
    QString typeName() const override { return QStringLiteral("UserAccess"); }
    bool hasMember(const QString &n) const override { return n == QLatin1String("NAME") || n == QLatin1String("ALLOWEDIT") || n == QLatin1String("DELETE"); }
    Calc::RangePermission entry() const
    {
        if (!m_identity->deleted) for (const auto &p : entries(m_target)) if (p.sid == m_identity->sid) return p;
        raise(424, QStringLiteral("This user permission was deleted"));
    }
    Value invoke(Vba::Interpreter &, const QString &name, const Args &args) override
    {
        if (!hasMember(name)) noMember(name);
        ArgList a(args, {}); const auto p = entry();
        if (name == QLatin1String("NAME")) {
            QString display;
            if (m_target.state->ui.windowsPrincipalName) display = m_target.state->ui.windowsPrincipalName(p.sid);
            if (entry().sid != p.sid) raise(1004, QStringLiteral("The user permission changed while its name was resolved"));
            return Value::string(display.isEmpty() ? p.sid : display);
        }
        if (name == QLatin1String("ALLOWEDIT")) return Value::boolean(!p.deny);
        if (name == QLatin1String("DELETE")) {
            auto r = m_target.definition(); const auto why = Calc::setRangePermission(&r.securityDescriptor, p.sid, std::nullopt);
            if (!why.isEmpty()) raise(1004, why);
            m_target.replace(r); m_identity->deleted = true; m_target.state->userAccessObjects.remove(key(m_target, p.sid)); return {};
        }
        noMember(name);
    }
    void assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool) override
    {
        if (name != QLatin1String("NAME") && name != QLatin1String("ALLOWEDIT")) noMember(name);
        ArgList a(args, {}); const auto p = entry(); auto r = m_target.definition();
        if (name == QLatin1String("ALLOWEDIT")) {
            const auto why = Calc::setRangePermission(&r.securityDescriptor, p.sid, !vm.scalar(value).toBool());
            if (!why.isEmpty()) raise(1004, why);
            m_target.replace(r); return;
        }
        if (name == QLatin1String("NAME")) {
            const auto sid = resolveName(m_target, vm.scalar(value).toString());
            if (sid == p.sid) return;
            for (const auto &other : entries(m_target)) if (other.sid == sid) raise(1004, QStringLiteral("This user already has an entry in the permission list"));
            auto why = Calc::setRangePermission(&r.securityDescriptor, p.sid, std::nullopt);
            if (why.isEmpty()) why = Calc::setRangePermission(&r.securityDescriptor, sid, p.deny);
            if (!why.isEmpty()) raise(1004, why);
            m_target.replace(r);
            m_target.state->userAccessObjects.remove(key(m_target, p.sid)); m_identity->sid = sid;
            m_target.state->userAccessObjects[key(m_target, sid)] = m_identity; return;
        }
        noMember(name);
    }
private:
    EditRangeTarget m_target;
    std::shared_ptr<UserAccessIdentity> m_identity;
};
class UserAccessListObject final : public Object {
public:
    explicit UserAccessListObject(EditRangeTarget target) : m_target(std::move(target)) {}
    QString typeName() const override { return QStringLiteral("UserAccessList"); }
    bool hasMember(const QString &n) const override { return n == QLatin1String("COUNT") || n == QLatin1String("ITEM") || n == QLatin1String("ADD") || n == QLatin1String("DELETEALL"); }
    Value defaultGet(Vba::Interpreter &vm, const Args &args) override
    {
        const ArgList a(args, {QStringLiteral("INDEX")}); const auto which = vm.scalar(a.at(0)); const auto list = entries(m_target);
        if (which.type() == Vba::VType::String) {
            QString sid = Calc::rangePermissionSid(which.toString());
            if (sid.isEmpty() && m_target.state->ui.resolveWindowsPrincipal) sid = Calc::rangePermissionSid(m_target.state->ui.resolveWindowsPrincipal(which.toString()));
            for (const auto &p : entries(m_target)) if (p.sid == sid) return Value::object(std::make_shared<UserAccessObject>(m_target, sid));
        } else {
            const auto n = which.toLong(); if (n >= 1 && n <= list.size()) return Value::object(std::make_shared<UserAccessObject>(m_target, list.at(n - 1).sid));
        }
        raise(9, QStringLiteral("User permission not found"));
    }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override
    {
        if (name == QLatin1String("ITEM")) return defaultGet(vm, args);
        if (name == QLatin1String("COUNT")) { ArgList a(args, {}); return Value::longValue(entries(m_target).size()); }
        if (name == QLatin1String("ADD")) {
            const ArgList a(args, {QStringLiteral("NAME"), QStringLiteral("ALLOWEDIT")});
            const auto sid = resolveName(m_target, vm.scalar(a.at(0)).toString()); const bool deny = !vm.scalar(a.at(1)).toBool();
            for (const auto &p : entries(m_target)) if (p.sid == sid) raise(1004, QStringLiteral("This user already has an entry in the permission list"));
            auto r = m_target.definition(); const auto why = Calc::setRangePermission(&r.securityDescriptor, sid, deny);
            if (!why.isEmpty()) raise(1004, why);
            m_target.replace(r); return Value::object(std::make_shared<UserAccessObject>(m_target, sid));
        }
        if (name == QLatin1String("DELETEALL")) {
            ArgList a(args, {}); const auto list = entries(m_target); auto r = m_target.definition();
            for (const auto &p : list) { const auto why = Calc::setRangePermission(&r.securityDescriptor, p.sid, std::nullopt); if (!why.isEmpty()) raise(1004, why); }
            m_target.replace(r);
            for (const auto &p : list) { handle(m_target, p.sid)->deleted = true; m_target.state->userAccessObjects.remove(key(m_target, p.sid)); }
            return {};
        }
        noMember(name);
    }
    QList<Value> enumerate(Vba::Interpreter &) override
    { QList<Value> out; for (const auto &p : entries(m_target)) out.append(Value::object(std::make_shared<UserAccessObject>(m_target, p.sid))); return out; }
private:
    EditRangeTarget m_target;
};
} // namespace
std::shared_ptr<Object> userAccessListObject(const EditRangeTarget &target) { return std::make_shared<UserAccessListObject>(target); }
} // namespace QindaOffice::CalcVba
