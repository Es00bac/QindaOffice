// SPDX-License-Identifier: GPL-3.0-or-later
#include "custom_lists.h"

#include <QRegularExpression>

namespace QindaOffice::Calc {

QList<QStringList> CustomLists::builtinLists()
{
    return {
        {QStringLiteral("Sun"), QStringLiteral("Mon"), QStringLiteral("Tue"), QStringLiteral("Wed"),
         QStringLiteral("Thu"), QStringLiteral("Fri"), QStringLiteral("Sat")},
        {QStringLiteral("Sunday"), QStringLiteral("Monday"), QStringLiteral("Tuesday"),
         QStringLiteral("Wednesday"), QStringLiteral("Thursday"), QStringLiteral("Friday"),
         QStringLiteral("Saturday")},
        {QStringLiteral("Jan"), QStringLiteral("Feb"), QStringLiteral("Mar"), QStringLiteral("Apr"),
         QStringLiteral("May"), QStringLiteral("Jun"), QStringLiteral("Jul"), QStringLiteral("Aug"),
         QStringLiteral("Sep"), QStringLiteral("Oct"), QStringLiteral("Nov"), QStringLiteral("Dec")},
        {QStringLiteral("January"), QStringLiteral("February"), QStringLiteral("March"),
         QStringLiteral("April"), QStringLiteral("May"), QStringLiteral("June"), QStringLiteral("July"),
         QStringLiteral("August"), QStringLiteral("September"), QStringLiteral("October"),
         QStringLiteral("November"), QStringLiteral("December")},
    };
}

CustomLists::CustomLists()
    : m_lists(builtinLists())
    , m_builtinCount(m_lists.size())
{
}

CustomLists::CustomLists(QList<QStringList> user)
    : CustomLists()
{
    setUserLists(user);
}

QList<QStringList> CustomLists::userLists() const
{
    return m_lists.mid(m_builtinCount);
}

void CustomLists::setUserLists(const QList<QStringList> &lists)
{
    m_lists = builtinLists();
    m_builtinCount = m_lists.size();
    for (const QStringList &entries : lists) {
        if (entries.size() >= 2) {
            m_lists.append(entries);
        }
    }
}

CustomLists::Hit CustomLists::find(const QString &text) const
{
    const QString wanted = text.trimmed();
    if (wanted.isEmpty()) {
        return {};
    }
    for (qsizetype list = 0; list < m_lists.size(); ++list) {
        const QStringList &entries = m_lists.at(list);
        for (qsizetype i = 0; i < entries.size(); ++i) {
            if (entries.at(i).trimmed().compare(wanted, Qt::CaseInsensitive) == 0) {
                return {qint32(list), qint32(i)};
            }
        }
    }
    return {};
}

QStringList CustomLists::parseEntries(const QString &text)
{
    QStringList entries;
    const QStringList pieces = text.split(QRegularExpression(QStringLiteral("[,\\n\\r]+")), Qt::SkipEmptyParts);
    for (const QString &piece : pieces) {
        const QString entry = piece.trimmed();
        if (!entry.isEmpty()) {
            entries.append(entry);
        }
    }
    return entries;
}

bool CustomLists::canAdd(const QStringList &entries) const
{
    if (entries.size() < 2) {
        return false;
    }
    for (const QStringList &existing : m_lists) {
        if (existing.size() != entries.size()) {
            continue;
        }
        bool same = true;
        for (qsizetype i = 0; i < existing.size() && same; ++i) {
            same = existing.at(i).compare(entries.at(i), Qt::CaseInsensitive) == 0;
        }
        if (same) {
            return false;
        }
    }
    return true;
}

QString matchCase(const QString &entry, const QString &like)
{
    const QString letters = like.trimmed();
    bool anyLetter = false;
    bool allUpper = true;
    bool allLower = true;
    for (const QChar c : letters) {
        if (!c.isLetter()) {
            continue;
        }
        anyLetter = true;
        allUpper = allUpper && c.isUpper();
        allLower = allLower && c.isLower();
    }
    // One letter is both: "M" alone does not say "capitals".
    if (!anyLetter || (allUpper && allLower)) {
        return entry;
    }
    if (allUpper) {
        return entry.toUpper();
    }
    if (allLower) {
        return entry.toLower();
    }
    return entry;
}

} // namespace QindaOffice::Calc
