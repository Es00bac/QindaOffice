// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_view_tools.h"
#include "calc_host.h"
#include "preferences.h"
#include <QScopedValueRollback>
#include <cmath>
#include <QUndoStack>
namespace QindaOffice::Apps::QindaCalc {
using namespace Calc;
namespace {
int &modeZoom(Sheet::Display &display)
{
    return display.mode == SheetViewMode::PageLayout ? display.pageLayoutZoom
        : display.mode == SheetViewMode::PageBreakPreview ? display.pageBreakZoom : display.normalZoom;
}
void copyWindow(Sheet::Display &to, const Sheet::Display &from)
{
    to.mode = from.mode; to.zoom = from.zoom; to.normalZoom = from.normalZoom;
    to.pageBreakZoom = from.pageBreakZoom; to.pageLayoutZoom = from.pageLayoutZoom;
}
}
bool CalcViewTools::ruler() const { return m_host->sheet().display().ruler; }
bool CalcViewTools::horizontalScroll() const { return m_host->spreadsheetDocument()->workbook()->source.view.horizontalScroll; }
bool CalcViewTools::verticalScroll() const { return m_host->spreadsheetDocument()->workbook()->source.view.verticalScroll; }
bool CalcViewTools::sheetTabs() const { return m_host->spreadsheetDocument()->workbook()->source.view.sheetTabs; }
void CalcViewTools::syncWindowView(bool reset)
{
    if (m_syncingWindow) return;
    QScopedValueRollback guard(m_syncingWindow, true);
    if (reset) m_windows.clear();
    auto *grid = m_host->grid(); if (!grid) return;
    auto *doc = m_host->spreadsheetDocument();
    auto &sheet = doc->workbook()->sheetAt(doc->activeSheet());
    auto display = sheet.display();
    if (m_windows.contains(sheet.identity())) copyWindow(display, m_windows.value(sheet.identity()));
    else {
        // A default zoom is for a new blank document only. Applying another
        // preference must never reset a loaded worksheet's own view.
        if (m_windows.isEmpty() && doc->canonicalPath().isEmpty() && !doc->isDirty()
            && sheet.source().part.isEmpty() && sheet.cells().isEmpty()) {
            display.zoom = Quick::Preferences::instance().defaultZoomPercent(); modeZoom(display) = display.zoom;
        }
        m_windows.insert(sheet.identity(), display);
    }
    sheet.setDisplay(display);
    grid->setPageLayout(!sheet.isChartSheet() && display.mode == SheetViewMode::PageLayout);
    grid->setZoom(sheetViewZoom(display.zoom) / 100.0);
    if (display.mode == SheetViewMode::PageBreakPreview) {
        if (!grid->pageBreakPreview()) grid->setPageBreakView(SpreadsheetItem::PageBreakView{});
        m_host->refreshPageBreakView();
    } else if (grid->pageBreakPreview()) grid->setPageBreakView(std::nullopt);
    emit changed();
}
void CalcViewTools::gridZoomChanged()
{
    if (m_syncingWindow || !m_host->grid()) return;
    auto *doc = m_host->spreadsheetDocument(); auto &sheet = doc->workbook()->sheetAt(doc->activeSheet());
    auto display = sheet.display();
    const int zoom = sheetViewZoom(qRound(m_host->grid()->zoom() * 100));
    if (display.zoom == zoom) return;
    display.zoom = zoom; modeZoom(display) = zoom; sheet.setDisplay(display); m_windows.insert(sheet.identity(), display);
    doc->undoStack()->resetClean(); doc->setDirty(true); doc->notifyContentChanged();
}
void CalcViewTools::setMode(SheetViewMode mode)
{
    if (!m_host->grid() || m_host->sheet().isChartSheet() || !m_host->prepareDocumentOutput()) return;
    auto *doc = m_host->spreadsheetDocument(); auto &sheet = doc->workbook()->sheetAt(doc->activeSheet());
    auto display = sheet.display(); if (display.mode == mode) return;
    modeZoom(display) = display.zoom; display.mode = mode; display.zoom = sheetViewZoom(modeZoom(display));
    sheet.setDisplay(display); m_windows.insert(sheet.identity(), display);
    syncWindowView(); doc->undoStack()->resetClean(); doc->setDirty(true); doc->notifyContentChanged(); m_host->syncFromCursor();
}
void CalcViewTools::setPageMargin(const QString &edge, qreal inches)
{
    if (!std::isfinite(inches) || inches < 0 || !m_host->grid() || !m_host->grid()->pageLayout()) return;
    m_host->changePageSetup([&](Sheet::PageSetup &setup) {
        const auto paper = paperSizeMm(setup.paperSize) / 25.4;
        const qreal width = setup.orientation == 1 ? paper.height() : paper.width();
        const qreal height = setup.orientation == 1 ? paper.width() : paper.height();
        if (edge == QLatin1String("left")) setup.marginLeft = qBound(0.0, inches, qMax(0.0, width - setup.marginRight - 1));
        if (edge == QLatin1String("right")) setup.marginRight = qBound(0.0, inches, qMax(0.0, width - setup.marginLeft - 1));
        if (edge == QLatin1String("top")) setup.marginTop = qBound(0.0, inches, qMax(0.0, height - setup.marginBottom - 1));
        if (edge == QLatin1String("bottom")) setup.marginBottom = qBound(0.0, inches, qMax(0.0, height - setup.marginTop - 1));
    }, tr("Page Margins"));
}
}
