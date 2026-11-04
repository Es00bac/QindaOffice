// SPDX-License-Identifier: GPL-3.0-or-later
#include "range_permissions.h"
#include <QCoreApplication>
#include <QHash>
#include <QStringList>
#include <limits>
namespace QindaOffice::Calc {
namespace {
QString problem() { return QCoreApplication::translate("RangePermissions", "This Windows permission list contains advanced rules. Its original descriptor is retained; use the range password or Windows to manage it."); }
struct Ace { bool deny = false, inheritOnly = false, simple = false; quint32 mask = 0; QString sid; };
struct Descriptor {
    QList<Ace> aces;
    QString prefix, suffix, flags;
    bool valid = true, nullDacl = true, hasDacl = false, unsupportedAccess = false;
};
bool rights(const QString &text, quint32 *mask)
{
    *mask = 0;
    if (text.startsWith(QLatin1String("0x"), Qt::CaseInsensitive)) {
        for (const QChar c : text.mid(2)) if (!(c >= QLatin1Char('0') && c <= QLatin1Char('9')) && !(c.toLower() >= QLatin1Char('a') && c.toLower() <= QLatin1Char('f'))) return false;
        bool ok = false; const auto n = text.mid(2).toULongLong(&ok, 16);
        if (!ok || text.size() <= 2 || n > std::numeric_limits<quint32>::max()) return false;
        *mask = quint32(n); return !(*mask & 0xf0000000U);
    }
    static const QHash<QString, quint32> bits{
        {QStringLiteral("CC"), 1}, {QStringLiteral("DC"), 2}, {QStringLiteral("LC"), 4}, {QStringLiteral("SW"), 8},
        {QStringLiteral("RP"), 0x10}, {QStringLiteral("WP"), 0x20}, {QStringLiteral("DT"), 0x40}, {QStringLiteral("LO"), 0x80},
        {QStringLiteral("CR"), 0x100}, {QStringLiteral("SD"), 0x10000}, {QStringLiteral("RC"), 0x20000},
        {QStringLiteral("WD"), 0x40000}, {QStringLiteral("WO"), 0x80000}, {QStringLiteral("GA"), 0x10000000},
        {QStringLiteral("GR"), 0x80000000}, {QStringLiteral("GW"), 0x40000000}, {QStringLiteral("GX"), 0x20000000}};
    if (text.size() % 2) return false;
    for (qsizetype i = 0; i < text.size(); i += 2) {
        const auto it = bits.constFind(text.mid(i, 2)); if (it == bits.cend()) return false;
        *mask |= *it;
    }
    // Generic rights require an object-specific mapping. Do not guess that
    // directory/file/registry generic-write means an editable spreadsheet.
    return !(*mask & 0xf0000000U);
}
Descriptor parse(const QString &sddl)
{
    Descriptor out;
    if (sddl.isEmpty()) return out;
    if (sddl.size() > 1024 * 1024) { out.valid = false; return out; }
    QSet<QChar> seen;
    qsizetype p = 0;
    while (p < sddl.size()) {
        const qsizetype start = p;
        if (p + 2 > sddl.size() || !QStringLiteral("OGDS").contains(sddl.at(p)) || sddl.at(p + 1) != QLatin1Char(':') || seen.contains(sddl.at(p))) {
            out.valid = false; return out;
        }
        const QChar kind = sddl.at(p); seen.insert(kind); p += 2;
        const qsizetype contentStart = p;
        int depth = 0; bool quoted = false;
        while (p < sddl.size()) {
            const QChar c = sddl.at(p);
            if (c == QLatin1Char('"')) quoted = !quoted;
            if (!quoted) {
                if (c == QLatin1Char('(')) ++depth;
                else if (c == QLatin1Char(')') && --depth < 0) { out.valid = false; return out; }
                if (!depth && p + 1 < sddl.size() && sddl.at(p + 1) == QLatin1Char(':') && QStringLiteral("OGDS").contains(c)) break;
            }
            ++p;
        }
        if (depth || quoted) { out.valid = false; return out; }
        const auto text = sddl.mid(contentStart, p - contentStart);
        if ((kind == QLatin1Char('O') || kind == QLatin1Char('G')) && !text.isEmpty() && rangePermissionSid(text).isEmpty()) {
            out.valid = false; return out;
        }
        // A SACL may contain mandatory integrity or resource attributes, not
        // just audit entries. Do not discard an additional access restriction.
        if (kind == QLatin1Char('S') && !text.isEmpty()) out.unsupportedAccess = true;
        if (kind != QLatin1Char('D')) continue;
        out.hasDacl = true; out.nullDacl = false;
        out.prefix = sddl.left(start); out.suffix = sddl.mid(p);
        qsizetype a = text.indexOf(QLatin1Char('(')); if (a < 0) a = text.size();
        out.flags = text.left(a);
        QString flags = out.flags;
        if (flags.count(QLatin1String("NO_ACCESS_CONTROL")) > 1) { out.valid = false; return out; }
        if (flags.contains(QLatin1String("NO_ACCESS_CONTROL"))) {
            flags.remove(QStringLiteral("NO_ACCESS_CONTROL")); out.nullDacl = true;
        }
        QSet<QString> knownFlags;
        for (qsizetype f = 0; f < flags.size();) {
            const auto flag = flags.at(f) == QLatin1Char('P') ? QStringLiteral("P") : flags.mid(f, 2);
            if (knownFlags.contains(flag)) { out.valid = false; return out; }
            knownFlags.insert(flag);
            if (flag == QLatin1String("P")) ++f;
            else if (flag == QLatin1String("AI") || flag == QLatin1String("AR")) f += 2;
            else { out.valid = false; return out; }
        }
        while (a < text.size()) {
            const qsizetype end = text.indexOf(QLatin1Char(')'), a);
            if (text.at(a) != QLatin1Char('(') || end < 0 || out.nullDacl) { out.valid = false; return out; }
            const auto fields = text.mid(a + 1, end - a - 1).split(QLatin1Char(';'));
            if (fields.size() != 6 || !fields.at(3).isEmpty() || !fields.at(4).isEmpty()) { out.valid = false; return out; }
            Ace ace;
            const auto type = fields.first();
            if (type != QLatin1String("A") && type != QLatin1String("D") && type != QLatin1String("OA") && type != QLatin1String("OD")) { out.valid = false; return out; }
            ace.deny = type.endsWith(QLatin1Char('D'));
            const auto aceFlags = fields.at(1);
            if (aceFlags.size() % 2) { out.valid = false; return out; }
            for (qsizetype f = 0; f < aceFlags.size(); f += 2) {
                const auto flag = aceFlags.mid(f, 2);
                if (flag == QLatin1String("IO")) ace.inheritOnly = true;
                else if (flag != QLatin1String("CI") && flag != QLatin1String("OI") && flag != QLatin1String("NP") && flag != QLatin1String("ID")) { out.valid = false; return out; }
            }
            ace.sid = rangePermissionSid(fields.last());
            if (ace.sid.isEmpty() || !rights(fields.at(2), &ace.mask)) { out.valid = false; return out; }
            ace.simple = aceFlags.isEmpty() && (type == QLatin1String("A") || type == QLatin1String("D")) && ace.mask == 1;
            out.aces.append(ace); a = end + 1;
        }
    }
    return out;
}
bool check(const Descriptor &d, const QSet<QString> &enabled, const QSet<QString> &denyOnly)
{
    if (d.nullDacl) return true;
    for (const auto &ace : d.aces) {
        if (ace.inheritOnly || !(ace.mask & 1U)) continue;
        if (!enabled.contains(ace.sid) && !(ace.deny && denyOnly.contains(ace.sid))) continue;
        return !ace.deny; // a single requested bit: the first applicable ACE decides
    }
    return false;
}
} // namespace
QString rangePermissionSid(const QString &input)
{
    // Domain-relative aliases (DA, DU, ...) need the actual domain SID and
    // cannot be guessed from the active user or an owner field.
    static const QHash<QString, QString> aliases{
        {QStringLiteral("WD"), QStringLiteral("S-1-1-0")}, {QStringLiteral("AU"), QStringLiteral("S-1-5-11")},
        {QStringLiteral("AN"), QStringLiteral("S-1-5-7")}, {QStringLiteral("SY"), QStringLiteral("S-1-5-18")},
        {QStringLiteral("LS"), QStringLiteral("S-1-5-19")}, {QStringLiteral("NS"), QStringLiteral("S-1-5-20")},
        {QStringLiteral("BA"), QStringLiteral("S-1-5-32-544")}, {QStringLiteral("BU"), QStringLiteral("S-1-5-32-545")},
        {QStringLiteral("BG"), QStringLiteral("S-1-5-32-546")}, {QStringLiteral("PU"), QStringLiteral("S-1-5-32-547")},
        {QStringLiteral("IU"), QStringLiteral("S-1-5-4")}, {QStringLiteral("SU"), QStringLiteral("S-1-5-6")},
        {QStringLiteral("NU"), QStringLiteral("S-1-5-2")}, {QStringLiteral("AC"), QStringLiteral("S-1-15-2-1")}};
    if (aliases.contains(input)) return aliases.value(input);
    const auto parts = input.split(QLatin1Char('-'));
    if (parts.size() < 4 || parts.size() > 18 || parts.at(0) != QLatin1String("S") || parts.at(1) != QLatin1String("1")) return {};
    QString out = QStringLiteral("S-1");
    for (qsizetype i = 2; i < parts.size(); ++i) {
        const auto &part = parts.at(i);
        if (part.isEmpty()) return {};
        for (const QChar c : part) if (c < QLatin1Char('0') || c > QLatin1Char('9')) return {};
        bool ok = false; const auto n = part.toULongLong(&ok);
        if (!ok || n > (i == 2 ? 0xffffffffffffULL : 0xffffffffULL)) return {};
        out += QLatin1Char('-') + QString::number(n);
    }
    return out;
}
RangePermissionResult rangePermissionAccess(const QString &sddl, const RangeIdentity &identity)
{
    if (sddl.isEmpty()) return RangePermissionResult::NoDescriptor;
    const auto d = parse(sddl);
    if (!d.valid || d.unsupportedAccess) return RangePermissionResult::Unsupported;
    if (identity.enabled.isEmpty() || !check(d, identity.enabled, identity.denyOnly)) return RangePermissionResult::Denied;
    for (const auto &restricting : identity.restricted) if (!check(d, restricting, {})) return RangePermissionResult::Denied;
    return RangePermissionResult::Allowed;
}
RangePermissionList rangePermissionList(const QString &sddl)
{
    RangePermissionList out;
    const auto d = parse(sddl);
    if (!d.valid) { out.problem = problem(); return out; }
    out.unrestricted = !sddl.isEmpty() && d.nullDacl;
    for (const auto &ace : d.aces) {
        if (!ace.simple) { out.problem = problem(); return out; }
        out.entries.append({ace.sid, ace.deny});
    }
    return out;
}
QString setRangePermission(QString *sddl, const QString &input, std::optional<bool> deny)
{
    const auto sid = rangePermissionSid(input);
    if (sid.isEmpty()) return QCoreApplication::translate("RangePermissions", "Enter a Windows SID such as S-1-5-21-… or resolve an account name.");
    const auto d = parse(*sddl);
    auto list = rangePermissionList(*sddl);
    if (!list.problem.isEmpty()) return list.problem;
    if (list.unrestricted) return QCoreApplication::translate("RangePermissions", "This descriptor allows every identity through a null DACL. Replace it explicitly before adding individual permissions.");
    list.entries.removeIf([&](const RangePermission &p) { return p.sid == sid; });
    if (deny) {
        if (*deny) list.entries.prepend({sid, true});
        else list.entries.append({sid, false});
    }
    QString acl = QStringLiteral("D:") + d.flags;
    for (const auto &p : list.entries)
        acl += QStringLiteral("(%1;;CC;;;%2)").arg(p.deny ? QStringLiteral("D") : QStringLiteral("A"), p.sid);
    *sddl = d.hasDacl ? d.prefix + acl + d.suffix : *sddl + acl;
    return {};
}
} // namespace QindaOffice::Calc
