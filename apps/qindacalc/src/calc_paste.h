// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Application aliases for the shared capture/Paste Special engine.
#include "calc_clip_block.h"
#include "cell_paste.h"
namespace QindaOffice::Apps::QindaCalc {
using CalcTransfer::PasteWhat;
using CalcTransfer::PasteOperation;
using CalcTransfer::PasteOptions;
using CalcTransfer::PasteParts;
using CalcTransfer::PasteOutcome;
using CalcTransfer::PasteChoice;
using CalcTransfer::partsOf;
using CalcTransfer::pasteArea;
using CalcTransfer::pasteClipInto;
using CalcTransfer::preparePasteThreads;
using CalcTransfer::pasteChoices;
} // namespace QindaOffice::Apps::QindaCalc
