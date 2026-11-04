// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The owner's custom lists (M106, D-123), kept per user like the suite's other
// preferences: $XDG_CONFIG_HOME/qindaoffice/<app>/custom-lists.json, written
// atomically on every change. AutoFill reads them (and a custom sort will);
// Edit Custom Lists (Settings menu) edits them. The built-in day and month
// lists are calc_engine's (custom_lists.h) and cannot be edited.

#include "custom_lists.h"

#include <QString>

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

class CalcCustomLists {
public:
    // The process-wide store, opened on first use.
    [[nodiscard]] static CalcCustomLists &instance();
    // A store over `path` (tests).
    explicit CalcCustomLists(const QString &path);

    // The built-ins and the owner's, ready for AutoFill.
    [[nodiscard]] const CalcEng::CustomLists &lists() const { return m_lists; }
    // Adds a list (false: fewer than two entries, or one of the lists already);
    // removes the owner's list at `index` (0 = the first of THEIR lists).
    bool add(const QStringList &entries);
    bool replace(qsizetype index, const QStringList &entries);
    bool remove(qsizetype index);
    // False when the file could not be written (the lists still apply this session).
    [[nodiscard]] bool lastSaveFailed() const { return m_saveFailed; }

private:
    void save();

    QString m_path;
    CalcEng::CustomLists m_lists;
    bool m_saveFailed = false;
};

} // namespace QindaOffice::Apps::QindaCalc
