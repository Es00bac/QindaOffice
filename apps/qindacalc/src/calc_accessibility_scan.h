// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "xlsx_inventory.h"
#include <QFont>
namespace QindaOffice::Apps::QindaCalc {
enum class AccessibilityRule { MissingAlt, SuspiciousAlt, UnknownAlt, TableHeaders, MergedCells, OverlappingTables, SheetName, BlankSheet, NegativeColor, TextContrast };
struct AccessibilityIssue {
    AccessibilityRule rule = AccessibilityRule::MissingAlt;
    QString id;
    bool error = false;
    int sheet = 0;
    QindaOffice::Calc::CellRange range;
    QString objectKey;
    int table = -1;
    QString details;
    double contrast = 0;
    double required = 4.5;
};
struct AccessibilityScan {
    struct Object { int sheet = 0; QindaOffice::Calc::IO::InventoryObject object; };
    QList<Object> objects;
    QList<AccessibilityIssue> issues;
    qint64 errors = 0, warnings = 0, checkedCells = 0;
    QStringList coverage;
    bool truncated = false;
    qint64 firstFinding = 0;
};
// Detached, read-only, GUI-thread snapshot. Evaluates built-in rule formulas
// over cached values; never fetches, recalculates cells or calls macro providers.
// Counts every finding and retains one bounded page starting at firstFinding.
[[nodiscard]] AccessibilityScan scanAccessibility(const QindaOffice::Calc::Workbook &book, const QFont &baseFont, int maxFindings = 2000, qint64 firstFinding = 0);
[[nodiscard]] QString accessibilityRuleLabel(AccessibilityRule rule);
struct CellContrast { bool shown = false; double ratio = 21; double required = 4.5; };
class TableLook;
[[nodiscard]] CellContrast accessibilityCellContrast(const QindaOffice::Calc::Workbook &book, int sheet,
    QindaOffice::Calc::CellAddr at, const QFont &baseFont, const TableLook &tables,
    const QVector<QindaOffice::Calc::Rgb> &pivotTheme, const QindaOffice::Calc::CondFormat &conditional);
} // namespace QindaOffice::Apps::QindaCalc
