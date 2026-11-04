// SPDX-License-Identifier: GPL-3.0-or-later
// VBA project code pages (vba_codepage.h).

#include "vba_codepage.h"

#include <QStringDecoder>
#include <QStringEncoder>

namespace QindaOffice::Vba {
namespace {

// Windows-1252's 0x80–0x9F; the five holes keep their C1 code point, as
// Windows' own conversion does.
constexpr char16_t kCp1252High[32] = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
};

QByteArray icuNameFor(quint16 codePage)
{
    switch (codePage) {
    case 932: return QByteArrayLiteral("Shift_JIS");
    case 936: return QByteArrayLiteral("GBK");
    case 949: return QByteArrayLiteral("windows-949");
    case 950: return QByteArrayLiteral("Big5");
    case 874: return QByteArrayLiteral("windows-874");
    case 10000: return QByteArrayLiteral("macintosh");
    default:
        if (codePage >= 1250 && codePage <= 1258) return QByteArrayLiteral("windows-") + QByteArray::number(codePage);
        return {};
    }
}

} // namespace

std::optional<CodePage> CodePage::forId(quint16 codePage)
{
    CodePage page;
    page.m_id = codePage;
    if (codePage == 1252 || codePage == 65001) return page;
    page.m_icuName = icuNameFor(codePage);
    if (page.m_icuName.isEmpty()) return std::nullopt;
    QStringDecoder decoder(page.m_icuName.constData());
    QStringEncoder encoder(page.m_icuName.constData());
    if (!decoder.isValid() || !encoder.isValid()) return std::nullopt;
    return page;
}

QString CodePage::decode(const QByteArray &bytes) const
{
    if (m_id == 65001) return QString::fromUtf8(bytes);
    if (m_icuName.isEmpty()) {
        QString text;
        text.reserve(bytes.size());
        for (const char c : bytes) {
            const auto b = quint8(c);
            text.append(QChar(b >= 0x80 && b < 0xA0 ? kCp1252High[b - 0x80] : char16_t(b)));
        }
        return text;
    }
    QStringDecoder decoder(m_icuName.constData());
    return decoder.decode(bytes);
}

QByteArray CodePage::encode(const QString &text, bool *lossless) const
{
    if (lossless) *lossless = true;
    if (m_id == 65001) return text.toUtf8();
    if (m_icuName.isEmpty()) {
        QByteArray bytes;
        bytes.reserve(text.size());
        for (const QChar c : text) {
            const char16_t u = c.unicode();
            if (u < 0x80 || (u >= 0xA0 && u <= 0xFF)) {
                bytes.append(char(u));
                continue;
            }
            int found = -1;
            for (int i = 0; i < 32; ++i) {
                if (kCp1252High[i] == u) found = i;
            }
            if (found >= 0) {
                bytes.append(char(0x80 + found));
            } else {
                bytes.append('?');
                if (lossless) *lossless = false;
            }
        }
        return bytes;
    }
    QStringEncoder encoder(m_icuName.constData(), QStringConverter::Flag::Stateless);
    QByteArray bytes = encoder.encode(text);
    if (encoder.hasError() && lossless) *lossless = false;
    return bytes;
}

} // namespace QindaOffice::Vba
