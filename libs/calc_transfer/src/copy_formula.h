// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "parser.h"
namespace QindaOffice::CalcTransfer
{
// Copy translation: absolute references stay fixed; relative references move;
// references leaving the finite worksheet become #REF!. No evaluation.
[[nodiscard]] QindaOffice::Calc::NodePtr shiftCopiedAst(const QindaOffice::Calc::NodePtr &, qint32 dr, qint32 dc);
void shiftCopiedFormula(QString &, QindaOffice::Calc::NodePtr &, qint32 dr, qint32 dc);
} // namespace QindaOffice::CalcTransfer
