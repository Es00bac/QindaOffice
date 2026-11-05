// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_proof_addresses.h"
#include <QRegularExpression>
namespace QindaOffice::Apps::QindaCalc {
QList<ProofAddressSpan> proofAddressSpans(const QString &text)
{
    // Quoted paths may contain spaces. Unquoted paths stop at whitespace;
    // prose around an address remains available for proofing/correction.
    static const QRegularExpression pattern(QStringLiteral(
        R"re("(?:[A-Za-z]:[\\/]|\\\\|/|\.{1,2}[\\/])[^"\r\n]+"|"[^"\r\n]*[\\/][^"\r\n]+"|"[^"\r\n]*\.[\p{L}\p{N}]{1,32}"|(?:[A-Za-z][A-Za-z0-9+.-]*://|www\.|mailto:)[^\s<>"']+|[\p{L}\p{N}._%+\-]+@[\p{L}\p{N}.\-]+\.[\p{L}]{2,}|(?<![\p{L}\p{N}])(?:[A-Za-z]:[\\/]|\\\\|/|\.{1,2}[\\/])[^\s<>"']+|(?<![\p{L}\p{N}])[\p{L}\p{N}_.~-]+[\\/][^\s<>"']+|(?<![\p{L}\p{N}])[\p{L}\p{N}_~%+\-]+(?:\.[\p{L}\p{N}_~%+\-]+)+(?:[?#][^\s<>"']*)?)re"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    QList<ProofAddressSpan> out;
    auto matches = pattern.globalMatch(text);
    while (matches.hasNext()) {
        const auto match = matches.next();
        out.append({match.capturedStart(), match.capturedLength()});
    }
    return out;
}
}
