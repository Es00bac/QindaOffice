// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QString>
namespace QindaOffice::Apps::QindaCalc {
class SpreadsheetDocument;
struct WorkbookSnapshot;
// Both live mutations are already prepared/applied; capture and publish both
// histories before observers run. Each ordinary window retains its own Undo.
void recordDrawingMove(SpreadsheetDocument *source, const WorkbookSnapshot &sourceBefore,
                       SpreadsheetDocument *destination, const WorkbookSnapshot &destinationBefore,
                       const QString &label);
}
