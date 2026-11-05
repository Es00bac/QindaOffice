// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Proofing addresses text, not formatted display values. A session owns these
// detached descriptors and is invalidated by an unrelated document edit.
// Corrections preflight the entire batch, preserve formatting and stay text.
#include "workbook.h"
namespace QindaOffice::Apps::QindaCalc {
enum class ProofKind { Cell, Note, Thread, HeaderFooter, ChartParagraph, ChartLiteral, Shape, Draft };
struct ProofSpan { int start = 0; int length = 0; int removalStart = -1; };
struct ProofText {
    ProofKind kind = ProofKind::Cell;
    qint32 sheet = 0;
    QindaOffice::Calc::CellAddr cell;
    QString id; // a threaded message's stable identity
    int part = -1; // header/footer member or chart index
    QList<int> path; // chart XML child indexes, never pointers into a shared part
    QString text;
    QString label;
};
struct ProofReplacement { int start = 0; int length = 0; QString text; };
struct ProofChange { ProofText source; QList<ProofReplacement> replacements; };
[[nodiscard]] QList<ProofText> collectProofTexts(const QindaOffice::Calc::Workbook &book,
    const QList<qint32> &sheets, const QList<QindaOffice::Calc::CellRange> &areas, bool cellsOnly);
[[nodiscard]] QString proofVisibleText(const ProofText &text);
// Unicode words; fields/font/colour codes, URLs and email addresses are skipped.
[[nodiscard]] QList<ProofSpan> proofWords(const QString &text, bool headerFooter = false, bool ignoreAddresses = true);
[[nodiscard]] QList<ProofSpan> proofRepeatedWords(const QString &text, bool headerFooter = false, bool ignoreAddresses = true);
// Replacements use original UTF-16 positions and must be disjoint.
[[nodiscard]] QString replacedProofText(QString text, QList<ProofReplacement> replacements);
// Empty error on success. Caller owns rollback, undo and document notification.
using ProofEditPermission = std::function<bool(qint32, QindaOffice::Calc::CellAddr)>;
[[nodiscard]] QString applyProofChanges(QindaOffice::Calc::Workbook &book, const QList<ProofChange> &changes,
    const ProofEditPermission &permission = {});
} // namespace QindaOffice::Apps::QindaCalc
