// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The project code page of a VBA project (M114, D-131): [MS-OVBA] stores
// module sources, the PROJECT stream and most names as MBCS text in the
// code page PROJECTCODEPAGE names (1252 on a Western Windows). Windows-1252
// and UTF-8 are built in; other code pages go through Qt's converters
// (ICU), and a code page this build cannot convert both ways leaves the
// project read-only rather than writing it back wrongly.

#include <QByteArray>
#include <QString>

#include <optional>

namespace QindaOffice::Vba {

class CodePage {
public:
    // nullopt when this build cannot convert `codePage`.
    [[nodiscard]] static std::optional<CodePage> forId(quint16 codePage);

    [[nodiscard]] quint16 id() const { return m_id; }
    [[nodiscard]] QString decode(const QByteArray &bytes) const;
    // `*lossless` (when non-null) is false when a character has no byte form
    // in this code page (it is written as '?').
    [[nodiscard]] QByteArray encode(const QString &text, bool *lossless = nullptr) const;

private:
    quint16 m_id = 1252;
    QByteArray m_icuName; // empty for the built-in conversions
};

} // namespace QindaOffice::Vba
