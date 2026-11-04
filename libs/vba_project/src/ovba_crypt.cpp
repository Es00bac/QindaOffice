// SPDX-License-Identifier: GPL-3.0-or-later
// [MS-OVBA] 2.4.3 data encryption (ovba_crypt.h).

#include "ovba_crypt.h"

#include <cctype>

namespace QindaOffice::Vba {
namespace {

// The running state both directions share (2.4.3.2 / 2.4.3.3).
struct Chain {
    quint8 encrypted1 = 0;
    quint8 encrypted2 = 0;
    quint8 plain1 = 0;

    quint8 encrypt(quint8 plain)
    {
        const quint8 byte = quint8(plain ^ quint8(encrypted2 + plain1));
        encrypted2 = encrypted1;
        encrypted1 = byte;
        plain1 = plain;
        return byte;
    }
    quint8 decrypt(quint8 byte)
    {
        const quint8 plain = quint8(byte ^ quint8(encrypted2 + plain1));
        encrypted2 = encrypted1;
        encrypted1 = byte;
        plain1 = plain;
        return plain;
    }
};

} // namespace

std::optional<QByteArray> ovbaDecrypt(const QByteArray &hexText)
{
    QByteArray text = hexText.trimmed();
    if (text.startsWith('"') && text.endsWith('"') && text.size() >= 2) text = text.mid(1, text.size() - 2);
    if (text.size() % 2 != 0) return std::nullopt;
    for (const char c : std::as_const(text)) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) return std::nullopt;
    }
    const QByteArray bytes = QByteArray::fromHex(text);
    if (bytes.size() < 3) return std::nullopt;
    const quint8 seed = quint8(bytes.at(0));
    const quint8 versionEnc = quint8(bytes.at(1));
    const quint8 projKeyEnc = quint8(bytes.at(2));
    if (quint8(seed ^ versionEnc) != 2) return std::nullopt;
    Chain chain;
    chain.plain1 = quint8(seed ^ projKeyEnc);
    chain.encrypted1 = projKeyEnc;
    chain.encrypted2 = versionEnc;
    qsizetype at = 3;
    const int ignored = (seed & 6) / 2;
    if (bytes.size() < at + ignored + 4) return std::nullopt;
    for (int i = 0; i < ignored; ++i) static_cast<void>(chain.decrypt(quint8(bytes.at(at++))));
    quint32 length = 0;
    for (int i = 0; i < 4; ++i) length |= quint32(chain.decrypt(quint8(bytes.at(at++)))) << (8 * i);
    if (qsizetype(length) != bytes.size() - at) return std::nullopt;
    QByteArray data;
    data.reserve(qsizetype(length));
    while (at < bytes.size()) data.append(char(chain.decrypt(quint8(bytes.at(at++)))));
    return data;
}

QByteArray ovbaEncrypt(quint8 seed, const QByteArray &projectId, const QByteArray &data)
{
    quint8 projKey = 0;
    for (const char c : projectId) projKey = quint8(projKey + quint8(c));
    QByteArray out;
    const quint8 versionEnc = quint8(seed ^ 2);
    const quint8 projKeyEnc = quint8(seed ^ projKey);
    out.append(char(seed));
    out.append(char(versionEnc));
    out.append(char(projKeyEnc));
    Chain chain;
    chain.plain1 = projKey;
    chain.encrypted1 = projKeyEnc;
    chain.encrypted2 = versionEnc;
    const int ignored = (seed & 6) / 2;
    for (int i = 0; i < ignored; ++i) out.append(char(chain.encrypt(0)));
    const quint32 length = quint32(data.size());
    for (int i = 0; i < 4; ++i) out.append(char(chain.encrypt(quint8(length >> (8 * i)))));
    for (const char c : data) out.append(char(chain.encrypt(quint8(c))));
    return out.toHex().toUpper();
}

} // namespace QindaOffice::Vba
