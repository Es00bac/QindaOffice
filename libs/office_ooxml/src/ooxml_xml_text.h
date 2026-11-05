// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QStringView>

namespace QindaOffice::Ooxml {
// XML 1.0 characters, checked before a document command enters Undo history.
// Reject unpaired UTF-16 surrogates rather than silently replacing user text.
inline bool isXmlText(QStringView text)
{
    for (qsizetype i = 0; i < text.size(); ++i) {
        const auto c = text.at(i);
        if ((c.unicode() < 0x20 && c != QLatin1Char('\t') && c != QLatin1Char('\n') && c != QLatin1Char('\r'))
            || c.unicode() == 0xfffe || c.unicode() == 0xffff || c.isLowSurrogate()) return false;
        if (c.isHighSurrogate() && (++i >= text.size() || !text.at(i).isLowSurrogate())) return false;
    }
    return true;
}
}
