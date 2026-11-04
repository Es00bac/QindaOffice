// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Macro security (M114, D-131): the owner's trusted documents — at most 32
// workbooks whose macros run when they open, newest first — and whether a
// workbook with disabled macros says so with the notice bar. Stored in
// QindaCalc's own settings ($XDG_CONFIG_HOME/qindaoffice/QindaCalc/
// macro-security.json, atomic JSON like the suite's preferences); never
// shared with another app or written into a workbook.
//
// AGENT-GUARD: nothing here enables macros by itself. A workbook's macros
// run only when its canonical path is trusted WITH the code that was
// trusted, or the owner pressed Enable Content for it in this session
// (CalcMacros keeps that consent). Each entry pairs the path with a
// SHA-256 fingerprint of the project's modules (fingerprint()): a file
// replaced at a trusted path, or whose code was changed elsewhere, is
// asked about again. Saving code written here refreshes the fingerprint.

#include "vba_store.h"

#include <QHash>
#include <QString>
#include <QStringList>

namespace QindaOffice::Apps::QindaCalc {

class CalcMacroSecurity {
public:
    static constexpr int kMaxTrusted = 32;

    // Reads the settings at `path` (empty: the app's own file).
    explicit CalcMacroSecurity(const QString &path = {});

    [[nodiscard]] QStringList trusted() const { return m_trusted; }
    // The path is on the list and its code is the code that was trusted.
    [[nodiscard]] bool isTrusted(const QString &documentPath, const QString &fingerprint) const;
    [[nodiscard]] bool isTrustedPath(const QString &documentPath) const;
    // Adds (or moves to the front) a document with its code's
    // fingerprint; the oldest past 32 goes.
    void trust(const QString &documentPath, const QString &fingerprint);
    void remove(const QString &documentPath);
    void clear();
    // Disable with notification (true, Excel's default) or without.
    [[nodiscard]] bool notify() const { return m_notify; }
    void setNotify(bool notify);

    [[nodiscard]] static QString canonical(const QString &documentPath);
    // SHA-256 (hex) over the modules' names, kinds and code.
    [[nodiscard]] static QString fingerprint(const QindaOffice::Calc::WorkbookVba &vba);

private:
    void save() const;
    QString m_path;
    QStringList m_trusted;               // canonical paths, newest first
    QHash<QString, QString> m_fingerprint; // path → the trusted code's fingerprint
    bool m_notify = true;
};

} // namespace QindaOffice::Apps::QindaCalc
