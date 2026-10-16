// SPDX-License-Identifier: GPL-3.0-or-later
#include "imported_password_codec.h"

#include <QDataStream>
#include <QIODevice>
#include <QRegularExpression>
#include <QStringDecoder>

namespace QindaOffice::Mail::ImportedPassword {
namespace {

constexpr qsizetype MaximumBytes = 1024 * 1024;

// Reject NUL and unpaired surrogates instead of silently replacing them.
bool wellFormed(const QString &text)
{
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text.at(i).isNull()) return false;
        if (text.at(i).isHighSurrogate()) {
            if (++i == text.size() || !text.at(i).isLowSurrogate()) return false;
        } else if (text.at(i).isLowSurrogate()) {
            return false;
        }
    }
    return true;
}

// The older KWallet backend: Entry::setValue(QString)/password() use the
// default QDataStream QString codec. Its ordinary bounded UTF-16 framing is
// identical to Qt_6_0; extended size encodings introduced later are outside
// the one-MiB contract. Inspect the length before extraction: a corrupt
// length must not cause an unbounded allocation.
bool decodeDataStream(const QByteArray &serialized, QString &password)
{
    if (serialized.size() < 4) return false;
    QDataStream stream(serialized);
    stream.setVersion(QDataStream::Qt_6_0);
    stream.setByteOrder(QDataStream::BigEndian);
    quint32 byteLength = 0;
    stream >> byteLength;
    if (byteLength == 0 || byteLength != quint32(serialized.size() - 4) || (byteLength % 2) != 0) return false;
    stream.device()->seek(0);
    QString decoded;
    stream >> decoded;
    if (stream.status() != QDataStream::Ok || !stream.atEnd() || decoded.isNull() || !wellFormed(decoded)) return false;
    password = std::move(decoded);
    return true;
}

// Current KWallet: writePassword stores value.toUtf8() and readEntry returns
// readString(…).toUtf8() for a Password entry. Strict and exact: invalid or
// truncated sequences, overlong forms and encoded surrogates are errors, a
// leading BOM is kept as a character, and the text must re-encode to the
// very same bytes.
bool decodeUtf8(const QByteArray &serialized, QString &password)
{
    QStringDecoder utf8(QStringDecoder::Utf8,
                        QStringDecoder::Flag::Stateless | QStringDecoder::Flag::ConvertInitialBom);
    QString decoded = utf8.decode(serialized);
    if (utf8.hasError() || decoded.isEmpty() || !wellFormed(decoded) || decoded.toUtf8() != serialized) return false;
    password = std::move(decoded);
    return true;
}

} // namespace

bool decode(const QByteArray &serialized, QString &password)
{
    password.clear();
    if (serialized.isEmpty() || serialized.size() > MaximumBytes) return false;
    // AGENT-CONTRACT: the desktop's KWallet importer (container-wm
    // src/services/keyring/import/legacy_kwallet.cpp) preserves the exact
    // bytes of KWallet's readEntry (D-067). KWallet 6 hands back UTF-8 for a
    // Password; the older backend's bytes were a QDataStream QString (D-111).
    // A QDataStream length that fits MaximumBytes begins with a zero byte and
    // UTF-8 without NUL never does, so the first byte selects the form and no
    // record can be read both ways.
    return serialized.front() == '\0' ? decodeDataStream(serialized, password)
                                      : decodeUtf8(serialized, password);
}

bool validKey(const QString &key)
{
    static const QRegularExpression pattern(QStringLiteral(
        "^[A-Za-z0-9._-]{1,128}/(?:imap|smtp|pop3|caldav|ews|ics|oauth-refresh-google|oauth-refresh-microsoft)$"));
    return pattern.match(key).hasMatch();
}

} // namespace QindaOffice::Mail::ImportedPassword
