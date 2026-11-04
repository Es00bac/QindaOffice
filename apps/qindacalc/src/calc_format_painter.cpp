// SPDX-License-Identifier: GPL-3.0-or-later
// Format Painter (calc_format_painter.h, M107, D-124).

#include "calc_format_painter.h"

#include "calc_host.h"
#include "calc_editing.h"
#include "standard_actions.h"

#include "sheet.h"

#include <QGuiApplication>
#include <QStyleHints>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;

CalcFormatPainter::CalcFormatPainter(CalcHost *host)
    : QObject(host)
    , m_host(host)
{
    m_lastClick.invalidate();
}

void CalcFormatPainter::createActions(Quick::ActionModel *model)
{
    ActionEntry *entry = model->add(QStringLiteral("calcFormatPainterAction"), tr("Format &Painter"), {}, QStringLiteral("paintbrush"));
    entry->setCheckable(true);
    connect(entry, &ActionEntry::triggered, this, [this] {
        if (m_host->m_syncing) {
            return;
        }
        const bool doubled = m_lastClick.isValid() && m_lastClick.elapsed() < QGuiApplication::styleHints()->mouseDoubleClickInterval();
        m_lastClick.restart();
        if (armed() && doubled && !m_locked) {
            m_locked = true; // the second click of a double click keeps the brush
            m_host->actions()->setChecked(QStringLiteral("calcFormatPainterAction"), true);
        } else if (armed()) {
            putDown();
        } else {
            pickUp(false);
        }
    });
}

void CalcFormatPainter::attachGrid(SpreadsheetItem *grid)
{
    // The brush is put down by Esc, and it paints where a selection ends.
    connect(grid, &SpreadsheetItem::escapePressed, this, &CalcFormatPainter::putDown);
    connect(grid, &SpreadsheetItem::selectionReleased, this, [this](const CellRange &) {
        if (armed()) {
            paintAreas(m_host->m_editing->areas(), m_host->formatCells()->lineKind());
        }
    });
}

bool CalcFormatPainter::pickUp(bool lock)
{
    auto *doc = m_host->m_document;
    if (m_host->m_editing->areas().size() != 1) {
        putDown(); // ActionEntry toggles before invoking us; a refusal cannot leave it checked.
        emit doc->editRefused(tr("Choose one source area for Format Painter."));
        return false;
    }
    QString error;
    auto source = QindaOffice::CalcTransfer::captureFormatBrush(*doc->workbook(), doc->activeSheet(),
        m_host->selection(), m_host->formatCells()->lineKind(), &error);
    if (!source) {
        putDown();
        emit doc->editRefused(error);
        return false;
    }
    m_source = std::move(source);
    m_locked = lock;
    m_lastClick.restart();
    m_host->actions()->setChecked(QStringLiteral("calcFormatPainterAction"), true);
    if (m_host->m_grid != nullptr) {
        m_host->m_grid->setCursor(Qt::CrossCursor);
    }
    return true;
}

void CalcFormatPainter::putDown()
{
    m_source.reset();
    m_locked = false;
    m_host->m_syncing = true;
    m_host->actions()->setChecked(QStringLiteral("calcFormatPainterAction"), false);
    m_host->m_syncing = false;
    if (m_host->m_grid != nullptr) {
        m_host->m_grid->unsetCursor();
    }
}

bool CalcFormatPainter::paint(const CellRange &selection, LineKind kind)
{
    return paintAreas({selection}, kind);
}

bool CalcFormatPainter::paintAreas(const QList<CellRange> &areas, LineKind kind)
{
    if (!m_source) return false;
    // Detached source values survive source edits and Undo while a locked
    // brush is held. The document checks the complete target group first.
    const auto source = *m_source;
    if (!m_host->m_document->paintFormats(source, areas, kind)) {
        putDown();
        return false;
    }
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
    if (!m_locked) putDown();
    return true;
}

} // namespace QindaOffice::Apps::QindaCalc
