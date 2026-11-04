// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Excel's custom lists (M106, D-123): the day and month names AutoFill
// continues ("Mon", "Tue", ... "Jan", "Feb", ...) and the owner's own lists
// (Options ▸ Advanced ▸ Edit Custom Lists). A text in a list is continued
// through it, wrapping at the end; the same lists order a custom sort later.
//
// AGENT-CONTRACT: the engine knows no storage. The four built-in lists are
// compiled in and never change; the owner's lists are handed in by the
// application, which keeps them per user (calc_custom_lists.h). Lists keep
// the order and spelling the owner typed; a lookup is case-insensitive.

#include <QList>
#include <QString>
#include <QStringList>

namespace QindaOffice::Calc {

class CustomLists {
public:
    // Excel's built-in lists, in its order: Sun..Sat, Sunday..Saturday,
    // Jan..Dec, January..December.
    CustomLists();
    explicit CustomLists(QList<QStringList> user);

    [[nodiscard]] static QList<QStringList> builtinLists();
    [[nodiscard]] qsizetype builtinCount() const { return m_builtinCount; }
    // The owner's lists (the entries after the built-ins).
    [[nodiscard]] QList<QStringList> userLists() const;
    void setUserLists(const QList<QStringList> &lists);
    // Built-ins first, then the owner's.
    [[nodiscard]] const QList<QStringList> &all() const { return m_lists; }

    // Where a text lives: the list and the entry in it, or {-1, -1}.
    // Comparison ignores case and surrounding blanks; the first list holding
    // the text wins (the built-ins, then the owner's in order).
    struct Hit {
        qint32 list = -1;
        qint32 index = -1;
        [[nodiscard]] bool valid() const { return list >= 0; }
    };
    [[nodiscard]] Hit find(const QString &text) const;

    // A list typed in Excel's box: entries separated by commas or new lines,
    // blanks trimmed, empty entries dropped.
    [[nodiscard]] static QStringList parseEntries(const QString &text);
    // True when `entries` can be added as an owner's list: at least two
    // entries and not equal (ignoring case) to a list already there.
    [[nodiscard]] bool canAdd(const QStringList &entries) const;

private:
    QList<QStringList> m_lists;
    qsizetype m_builtinCount = 0;
};

// `text` in the capitalisation of `like`: all capitals stay capitals ("JAN"
// to "FEB"), all lower case stays lower case, anything else takes the
// entry's own spelling. This is how AutoFill keeps "MON" a run of capitals.
[[nodiscard]] QString matchCase(const QString &entry, const QString &like);

} // namespace QindaOffice::Calc
