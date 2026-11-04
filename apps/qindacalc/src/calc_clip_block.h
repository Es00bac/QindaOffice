// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Desktop serialization and document identity around the shared transfer model.
#include "cell_clip.h"
namespace QindaOffice::Apps::QindaCalc {
class SpreadsheetDocument;
using CalcTransfer::ClipBlock;
using CalcTransfer::ClipCell;
using CalcTransfer::ClipArray;
using CalcTransfer::ClipShape;
using CalcTransfer::captureClip;
using CalcTransfer::clipThreads;
using CalcTransfer::clipCondFormats;
using CalcTransfer::clipValidations;
using CalcTransfer::subClip;
using CalcTransfer::clipToText;
using CalcTransfer::clipFromText;
using CalcTransfer::cellDisplayText;
[[nodiscard]] QString clipDocumentId(const SpreadsheetDocument *);
[[nodiscard]] ClipBlock captureClip(const SpreadsheetDocument &, const CalcEng::CellRange &, ClipShape = ClipShape::Cells);
[[nodiscard]] ClipBlock clipFromHtml(const QString &);
[[nodiscard]] QString clipToHtml(const ClipBlock &);
[[nodiscard]] QByteArray clipToJson(const ClipBlock &);
[[nodiscard]] ClipBlock clipFromJson(const QByteArray &);
} // namespace QindaOffice::Apps::QindaCalc
