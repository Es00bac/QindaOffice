// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QList>
#include <QString>
namespace QindaOffice::Apps::QindaCalc {
struct ProofAddressSpan { qsizetype start = 0; qsizetype length = 0; };
// UTF-16 ranges of web/mail/file addresses. This recognizes addresses only;
// it never checks whether a target exists or reads it. Shared by spelling's
// optional address skipping and AutoCorrect's mandatory address preservation.
[[nodiscard]] QList<ProofAddressSpan> proofAddressSpans(const QString &text);
}
