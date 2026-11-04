// SPDX-License-Identifier: GPL-3.0-or-later
#include "protected_range.h"
#include "protection.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDataStream>
#include <QIODevice>
#include <QRegularExpression>

namespace QindaOffice::Calc {
bool ProtectedRange::hasPassword() const
{
    if (!algorithmName.isEmpty() || !hashValue.isEmpty() || !saltValue.isEmpty() || spinCount != 0) return true;
    if (legacyHash.isEmpty()) return false;
    bool ok = false;
    const auto legacy = legacyHash.toUInt(&ok, 16);
    return !ok || legacy != 0;
}
bool ProtectedRange::contains(CellAddr cell) const
{
    if (!referencesKnown || !cell.isValid()) return false;
    for (const auto &area : areas) if (area.contains(cell)) return true;
    return false;
}
QString protectedRangeNameProblem(const QString &name)
{
    const auto tr = [](const char *text) { return QCoreApplication::translate("ProtectedRange", text); };
    if (name.isEmpty() || name.size() > 255) return tr("Enter a range title between 1 and 255 characters.");
    static const QRegularExpression valid(QStringLiteral("^[\\p{L}_\\\\][\\p{L}\\p{M}\\p{N}\\p{Zs}_\\\\?.]*$"));
    if (!valid.match(name).hasMatch()) return tr("Begin the title with a letter, underscore or backslash. Use letters, numbers, spaces, underscores, backslashes, periods or question marks.");
    return {};
}
bool protectedRangePasswordMatches(const ProtectedRange &range, const QString &password)
{
    if (!range.hasPassword()) return true;
    if (range.hashValue.isEmpty()) {
        if (!range.algorithmName.isEmpty() || !range.saltValue.isEmpty() || range.spinCount != 0) return false;
        bool ok = false;
        const auto verifier = range.legacyHash.toUInt(&ok, 16);
        return ok && verifier <= 0xffff && passwordMatches(password, {}, {}, {}, 0, range.legacyHash);
    }
    // MS-XLSX CT_ProtectedRange bounds the spin count; malformed strong
    // verifiers must never fall through to an absent/zero legacy password.
    if (range.algorithmName.isEmpty() || range.saltValue.isEmpty() || !range.legacyHash.isEmpty()
        || range.spinCount < 0 || range.spinCount > 10000000) return false;
    const auto salt = QByteArray::fromBase64Encoding(range.saltValue.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
    const auto hash = QByteArray::fromBase64Encoding(range.hashValue.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
    if (!salt || !hash || salt.decoded.size() > 65536 || hash.decoded.isEmpty()) return false;
    QString normalized = password;
    if (normalized.startsWith(QChar(0xfeff))) normalized.remove(0, 1);
    const auto matches = [&](const QString &candidate) {
        return passwordMatches(candidate, range.algorithmName, range.hashValue, range.saltValue, range.spinCount, {});
    };
    if (matches(normalized)) return true;
    // MS-XLSX also permits an ISO hash of the older XOR verifier interpreted
    // as one Unicode character. Both candidates are required for verification.
    const auto verifier = legacyPasswordHash(password).toUShort(nullptr, 16);
    return matches(QString(QChar(verifier)));
}
bool setProtectedRangePassword(ProtectedRange *range, const QString &password)
{
    if (password.size() > 255) return false;
    SheetProtection protection;
    QString normalized = password;
    if (normalized.startsWith(QChar(0xfeff))) normalized.remove(0, 1);
    if (normalized.isEmpty() && !password.isEmpty()) return false;
    setPassword(&protection, normalized);
    range->algorithmName = protection.algorithmName;
    range->hashValue = protection.hashValue;
    range->saltValue = protection.saltValue;
    range->spinCount = protection.spinCount;
    range->legacyHash.clear();
    return true;
}
QByteArray protectedRangeAccessKey(const ProtectedRange &range)
{
    QByteArray bytes;
    QDataStream stream(&bytes, QIODevice::WriteOnly);
    stream << range.identity << range.name << range.algorithmName << range.hashValue << range.saltValue << range.spinCount
        << range.legacyHash << range.securityDescriptor << range.sourceXml << range.unreadReference << range.referencesKnown;
    for (const auto &area : range.areas) stream << area.topLeft.row << area.topLeft.col << area.bottomRight.row << area.bottomRight.col;
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}
QList<ProtectedRange> mapProtectedRanges(const QList<ProtectedRange> &ranges,
    const std::function<QList<CellRange>(const CellRange &)> &map)
{
    QList<ProtectedRange> out;
    for (auto range : ranges) {
        if (!range.referencesKnown) { out.append(std::move(range)); continue; }
        QList<CellRange> areas;
        for (const auto &area : range.areas) for (const auto &mapped : map(area)) if (mapped.isValid()) areas.append(mapped);
        if (!areas.isEmpty()) { range.areas = std::move(areas); out.append(std::move(range)); }
    }
    return out;
}
} // namespace QindaOffice::Calc
