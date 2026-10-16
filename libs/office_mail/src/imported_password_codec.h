// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>

namespace QindaOffice::Mail::ImportedPassword {

// A KWallet Password (entry type 1) arrives in one of two exact forms
// (D-067, amended by D-111): the UTF-8 text current KWallet's readEntry
// returns, or the QDataStream QString of the older KWallet backend. Accept
// one complete, bounded, non-empty string without NUL in either form; no
// permissive byte fallback or lossy conversion.
[[nodiscard]] bool decode(const QByteArray &serialized, QString &password);
[[nodiscard]] bool validKey(const QString &key);

} // namespace QindaOffice::Mail::ImportedPassword
