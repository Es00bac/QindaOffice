// SPDX-License-Identifier: GPL-3.0-or-later
// The M107 commands as one unit (calc_format_cells.h, D-124): Format Cells, the cell styles, the
// table styles and the Format Painter — created, put in the menus and kept in step with the cursor
// here — and the Format menu's remaining commands: AutoFit Row Height, Default Width, Move or Copy
// Sheet and Tab Color. CalcFormatCells is a friend of CalcHost, so the host's state is read through
// `m_host`.

#include "calc_format_cells.h"

#include "calc_format_painter.h"
#include "calc_host.h"
#include "number_format.h"
#include "number_format_catalog.h"
#include "standard_actions.h"

#include "sheet.h"

#include <QFontMetricsF>
#include <QUndoStack>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

namespace {

// The most a row is made taller by one cell (Excel's limit is 409.5 pt).
constexpr qreal kMaxRowHeight = 546;
constexpr qreal kDefaultRow = 20;

} // namespace

void CalcFormatCells::createAll(Quick::ActionModel *model)
{
    createActions(model);
    m_cellStyles->createActions(model);
    m_tableStyles->createActions(model);
    m_painter->createActions(model);
    connect(model->add(QStringLiteral("calcAutoFitRowHeightAction"), tr("AutoFit Ro&w Height")), &ActionEntry::triggered, this, [this] {
        if (m_host->m_grid == nullptr || m_host->m_syncing) {
            return;
        }
        const CellRange range = m_host->selection();
        // One pass over the cells: the height each selected row needs.
        QHash<qint32, qreal> need;
        for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
            need.insert(row, kDefaultRow);
        }
        const Workbook &book = *m_host->m_document->workbook();
        const Sheet &current = m_host->sheet();
        for (auto it = current.cells().constBegin(); it != current.cells().constEnd(); ++it) {
            const CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (!need.contains(at.row) || isBlank(it.value().value)) {
                continue;
            }
            const CellStyle *style = book.style(current.styleIdAt(at));
            QFont font = m_host->m_grid->cellFont();
            if (style != nullptr) {
                if (!style->fontFamily.isEmpty()) {
                    font.setFamily(style->fontFamily);
                }
                if (style->fontSize > 0) {
                    font.setPointSizeF(style->fontSize);
                }
                font.setBold(style->bold);
                font.setItalic(style->italic);
            }
            const QFontMetricsF metrics(font);
            qreal height = metrics.height() + 6;
            if (style != nullptr && style->wrap) {
                const QString text = m_host->m_document->displayTextAt(at);
                height = metrics.boundingRect(QRectF(0, 0, qMax<qreal>(8, current.columnWidth(at.col) - 8), 100000), Qt::TextWordWrap, text).height() + 6;
            }
            need[at.row] = qMax(need.value(at.row), height);
        }
        for (auto it = need.constBegin(); it != need.constEnd(); ++it) {
            m_host->m_document->setRowHeights({it.key()}, qMin(kMaxRowHeight, it.value()));
        }
        m_host->refreshGrid();
    });
    connect(model->add(QStringLiteral("calcDefaultWidthAction"), tr("&Default Width…")), &ActionEntry::triggered, this,
            [this] { emit defaultWidthRequested(); });
    connect(model->add(QStringLiteral("calcSheetMoveCopyAction"), tr("&Move or Copy Sheet…")), &ActionEntry::triggered, this,
            [this] { emit moveCopyRequested(); });
    // Format ▸ Tab Color: Excel opens a palette; the flat Format list opens the colour dialog (M99's).
    connect(model->add(QStringLiteral("calcTabColorDialogAction"), tr("Tab &Color…"), {}, QStringLiteral("palette")), &ActionEntry::triggered, this,
            [this] { emit m_host->tabColorDialogRequested(); });
}

void CalcFormatCells::insertAllMenus(Quick::MenuTree *tree)
{
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    insertMenus(tree);
    m_cellStyles->insertMenus(tree);
    m_tableStyles->insertMenus(tree);
    tree->insertInto(QStringLiteral("calcFormatMenu"), QString::fromLatin1(ActionId::kCalcColumnWidth), a("calcAutoFitRowHeightAction"));
    tree->insertInto(QStringLiteral("calcFormatMenu"), QStringLiteral("calcCondFormatMenu"), a("calcDefaultWidthAction"));
    tree->insertInto(QStringLiteral("calcSheetMenu"), QString::fromLatin1(ActionId::kCalcSheetHide), a("calcSheetMoveCopyAction"));
    tree->insertInto(QStringLiteral("calcFormatMenu"), QStringLiteral("calcCondFormatMenu"), a("calcTabColorDialogAction"));
    // The painter sits beside Paste in Excel; here it is a Format command as well.
    tree->insertInto(QStringLiteral("calcFormatMenu"), QString::fromLatin1(ActionId::kFormatBold), a("calcFormatPainterAction"));
}

void CalcFormatCells::sync(Quick::ActionModel *model)
{
    m_host->m_syncing = true;
    m_tableStyles->sync(model);
    m_host->m_syncing = false;
    emit numberFormatLabelChanged();
}

void CalcFormatCells::attachGrid(SpreadsheetItem *grid)
{
    m_painter->attachGrid(grid); // the Format Painter paints where a selection ends
}

QString CalcFormatCells::numberFormatLabel() const
{
    const CellStyle *style = m_host->m_document->workbook()->style(m_host->sheet().styleIdAt(m_host->cursor()));
    return categoryName(choiceFor(style != nullptr ? style->numberFormat : QStringLiteral("General")).category);
}

CalcEng::LineKind CalcFormatCells::lineKind() const
{
    if (m_host->m_grid == nullptr) {
        return LineKind::Cells;
    }
    switch (m_host->m_grid->selectionKind()) {
    case SpreadsheetItem::RowSelection: return LineKind::Rows;
    case SpreadsheetItem::ColumnSelection: return LineKind::Columns;
    default: return LineKind::Cells;
    }
}

QVariantMap CalcFormatCells::moveCopyState() const
{
    return QVariantMap{{QStringLiteral("sheets"), m_host->sheetNames()},
                       {QStringLiteral("active"), m_host->activeSheet()},
                       {QStringLiteral("name"), m_host->sheetNames().value(m_host->activeSheet())}};
}

QString CalcFormatCells::moveOrCopySheet(int beforeIndex, bool copy, const QString &name)
{
    SpreadsheetDocument *doc = m_host->m_document;
    const Workbook *book = doc->workbook();
    const qint32 from = doc->activeSheet();
    const int tabs = int(m_host->sheetNames().size());
    // The sheet the result goes before, in engine numbering (the sheet count: at the end).
    const qint32 before = beforeIndex >= tabs ? book->sheetCount() : m_host->engineSheetIndex(beforeIndex);
    if (before < 0) {
        return tr("Choose the sheet to place it before.");
    }
    if (doc->refuseStructureChange()) {
        return {};
    }
    if (!copy) {
        const qint32 final = before > from ? before - 1 : before;
        if (final != from) {
            doc->moveSheet(from, final);
            doc->setActiveSheet(final);
        }
        emit m_host->sheetsChanged();
        m_host->refreshGrid();
        return {};
    }
    QString copyName = name.trimmed();
    if (copyName.isEmpty()) {
        const QString base = book->sheetName(from);
        for (int n = 2;; ++n) {
            copyName = tr("%1 (%2)").arg(base).arg(n);
            if (book->sheetIndex(copyName) < 0) {
                break;
            }
        }
    }
    if (copyName.size() > 31 || copyName.contains(QRegularExpression(QStringLiteral("[\\\\/?*\\[\\]:]")))) {
        return tr("A sheet name has at most 31 characters and none of \\ / ? * [ ] :");
    }
    if (book->sheetIndex(copyName) >= 0) {
        return tr("A sheet called “%1” already exists.").arg(copyName);
    }
    QUndoStack *stack = doc->undoStack();
    stack->beginMacro(tr("Copy sheet"));
    doc->duplicateSheet(from, copyName);
    const qint32 copied = book->sheetIndex(copyName);
    if (copied >= 0) {
        // Before the chosen sheet, which the copy's insertion may have shifted.
        const qint32 target = before > from ? before + 1 : before;
        const qint32 final = target > copied ? target - 1 : target;
        if (final != copied && final >= 0 && final < book->sheetCount()) {
            doc->moveSheet(copied, final);
        }
        doc->setActiveSheet(book->sheetIndex(copyName));
    }
    stack->endMacro();
    emit m_host->sheetsChanged();
    m_host->refreshGrid();
    return {};
}

double CalcFormatCells::defaultWidthCharacters() const
{
    const Sheet &current = m_host->sheet();
    const qreal px = current.defaultColumnWidth() > 0 ? current.defaultColumnWidth() : current.columnWidth(1'000'000 % Sheet::kMaxCols);
    return qRound((px - 5.0) / 7.0 * 100.0) / 100.0;
}

QString CalcFormatCells::applyDefaultWidth(double characters)
{
    if (characters < 0 || characters > 255) {
        return tr("Type a width between 0 and 255 characters.");
    }
    SpreadsheetDocument *doc = m_host->m_document;
    const auto before = doc->snapshotNow();
    doc->workbook()->sheetAt(doc->activeSheet()).setDefaultColumnWidth(qMax(8.0, characters * 7.0 + 5.0));
    doc->commitSnapshotStep(*before, tr("Default width"));
    m_host->refreshGrid();
    return {};
}

} // namespace QindaOffice::Apps::QindaCalc
