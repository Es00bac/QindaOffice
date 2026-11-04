// SPDX-License-Identifier: GPL-3.0-or-later
// CalcEditing's Find and Replace (calc_editing.h, M106, D-123): the dialog's
// answers over calc_engine's find.h — Find Next / Previous and F3, Find All
// with its result list (Book, Sheet, Name, Cell, Value, Formula), Replace and
// Replace All (one undo step, with the count), Find / Replace Format.

#include "calc_editing.h"

#include "calc_host.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item.h"

#include "goto_special.h"
#include "sheet.h"

#include <QColor>
#include <QCoreApplication>
#include <QFileInfo>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

std::optional<Rgb> rgbOf(const QVariant &value)
{
    const QColor color(value.toString());
    if (!color.isValid()) {
        return std::nullopt;
    }
    return Rgb{quint8(color.red()), quint8(color.green()), quint8(color.blue())};
}

QString hexOf(const Rgb &c)
{
    return QColor(c.r, c.g, c.b).name();
}

FormatFilter filterFrom(const QVariantMap &m)
{
    FormatFilter f;
    if (m.contains(QStringLiteral("numberFormat")) && !m.value(QStringLiteral("numberFormat")).toString().isEmpty()) {
        f.numberFormat = m.value(QStringLiteral("numberFormat")).toString();
    }
    const auto flag = [&m](const char *key) -> std::optional<bool> {
        const QString k = QString::fromLatin1(key);
        return m.contains(k) && m.value(k).isValid() ? std::optional<bool>(m.value(k).toBool()) : std::nullopt;
    };
    f.bold = flag("bold");
    f.italic = flag("italic");
    f.underline = flag("underline");
    f.strikeout = flag("strikeout");
    f.wrap = flag("wrap");
    if (m.contains(QStringLiteral("fontColor"))) {
        f.fontColor = rgbOf(m.value(QStringLiteral("fontColor")));
    }
    if (m.contains(QStringLiteral("fillColor"))) {
        f.fillColor = rgbOf(m.value(QStringLiteral("fillColor")));
    }
    if (m.contains(QStringLiteral("alignment")) && m.value(QStringLiteral("alignment")).toInt() >= 0) {
        f.alignment = m.value(QStringLiteral("alignment")).toInt();
    }
    return f;
}

FindOptions optionsFrom(const QVariantMap &m)
{
    FindOptions o;
    o.what = m.value(QStringLiteral("what")).toString();
    o.matchCase = m.value(QStringLiteral("matchCase")).toBool();
    o.entireCell = m.value(QStringLiteral("entireCell")).toBool();
    o.lookIn = FindOptions::LookIn(qBound(0, m.value(QStringLiteral("lookIn")).toInt(), 2));
    o.byRows = m.value(QStringLiteral("byRows"), true).toBool();
    o.wholeWorkbook = m.value(QStringLiteral("workbook")).toBool();
    o.format = filterFrom(m.value(QStringLiteral("format")).toMap());
    return o;
}

StylePatch patchFrom(const QVariantMap &m)
{
    StylePatch p;
    if (m.contains(QStringLiteral("bold")) && m.value(QStringLiteral("bold")).isValid()) {
        p.bold = m.value(QStringLiteral("bold")).toBool();
    }
    if (m.contains(QStringLiteral("italic")) && m.value(QStringLiteral("italic")).isValid()) {
        p.italic = m.value(QStringLiteral("italic")).toBool();
    }
    if (m.contains(QStringLiteral("underline")) && m.value(QStringLiteral("underline")).isValid()) {
        p.underline = m.value(QStringLiteral("underline")).toBool();
    }
    if (m.contains(QStringLiteral("strikeout")) && m.value(QStringLiteral("strikeout")).isValid()) {
        p.strikeout = m.value(QStringLiteral("strikeout")).toBool();
    }
    if (m.contains(QStringLiteral("wrap")) && m.value(QStringLiteral("wrap")).isValid()) {
        p.wrap = m.value(QStringLiteral("wrap")).toBool();
    }
    if (!m.value(QStringLiteral("numberFormat")).toString().isEmpty()) {
        p.numberFormat = m.value(QStringLiteral("numberFormat")).toString();
    }
    if (const auto fg = rgbOf(m.value(QStringLiteral("fontColor")))) {
        p.fg = std::optional<Rgb>(*fg);
    }
    if (const auto bg = rgbOf(m.value(QStringLiteral("fillColor")))) {
        p.bg = std::optional<Rgb>(*bg);
    }
    if (m.contains(QStringLiteral("alignment")) && m.value(QStringLiteral("alignment")).toInt() >= 0) {
        p.alignment = m.value(QStringLiteral("alignment")).toInt();
    }
    return p;
}

QString notFound()
{
    return QCoreApplication::translate("CalcEditing", "We couldn't find what you were looking for. Click Options for more ways to search.");
}

} // namespace

QVariantMap CalcEditing::findState() const
{
    return m_findOptions;
}

bool CalcEditing::findNextWith(const QVariantMap &options, bool forward)
{
    m_findOptions = options;
    SpreadsheetDocument *doc = m_host->m_document;
    SpreadsheetItem *grid = m_host->grid();
    if (grid == nullptr) {
        return false;
    }
    const FindHit from{doc->activeSheet(), grid->cursorCell()};
    const std::optional<FindHit> hit = findNext(*doc->workbook(), from, optionsFrom(options), forward);
    if (!hit.has_value()) {
        m_host->showStatusMessage(notFound(), 8000);
        return false;
    }
    showHit(hit->sheet, hit->addr.row, hit->addr.col);
    return true;
}

bool CalcEditing::findAgain(bool forward)
{
    if (m_findOptions.isEmpty()) {
        return false;
    }
    return findNextWith(m_findOptions, forward);
}

void CalcEditing::showHit(int sheet, int row, int col)
{
    SpreadsheetDocument *doc = m_host->m_document;
    if (sheet != doc->activeSheet()) {
        const int view = m_host->viewSheetIndex(sheet);
        if (view < 0) {
            return;
        }
        m_host->setActiveSheet(view);
    }
    if (SpreadsheetItem *grid = m_host->grid()) {
        grid->setCursorCell(row, col);
    }
}

void CalcEditing::selectHits(const QVariantList &hits)
{
    SpreadsheetDocument *doc = m_host->m_document;
    QList<CellAddr> cells;
    int sheet = -1;
    for (const QVariant &hit : hits) {
        const QVariantMap m = hit.toMap();
        if (sheet < 0) {
            sheet = m.value(QStringLiteral("sheet")).toInt();
        }
        if (m.value(QStringLiteral("sheet")).toInt() == sheet) {
            cells.append({m.value(QStringLiteral("row")).toInt(), m.value(QStringLiteral("col")).toInt()});
        }
    }
    if (cells.isEmpty()) {
        return;
    }
    if (sheet != doc->activeSheet()) {
        const int view = m_host->viewSheetIndex(sheet);
        if (view < 0) {
            return;
        }
        m_host->setActiveSheet(view);
    }
    if (SpreadsheetItem *grid = m_host->grid()) {
        const QList<CellRange> areas = rectanglesOf(cells);
        grid->setSelectionAreas(areas.mid(0, kMaxSelectionAreas));
    }
    m_host->refreshGrid();
}

QVariantList CalcEditing::findAllWith(const QVariantMap &options)
{
    m_findOptions = options;
    SpreadsheetDocument *doc = m_host->m_document;
    const Workbook &book = *doc->workbook();
    const QString bookName = QFileInfo(doc->canonicalPath()).fileName().isEmpty() ? tr("Untitled") : QFileInfo(doc->canonicalPath()).fileName();
    QVariantList out;
    for (const FindHit &hit : findAll(book, doc->activeSheet(), optionsFrom(options), 5000)) {
        QString name;
        for (const auto &[n, target] : book.namedRanges().asKeyValueRange()) {
            if (target.range.contains(hit.addr)
                && (target.sheet.isEmpty() || unquotedSheetName(target.sheet).compare(book.sheetName(hit.sheet), Qt::CaseInsensitive) == 0)) {
                name = n;
                break;
            }
        }
        const Cell *cell = book.sheetAt(hit.sheet).cellAt(hit.addr);
        QVariantMap row;
        row.insert(QStringLiteral("book"), bookName);
        row.insert(QStringLiteral("sheet"), hit.sheet);
        row.insert(QStringLiteral("sheetName"), book.sheetName(hit.sheet));
        row.insert(QStringLiteral("name"), name);
        row.insert(QStringLiteral("cell"), addrText(hit.addr, true, true));
        row.insert(QStringLiteral("row"), hit.addr.row);
        row.insert(QStringLiteral("col"), hit.addr.col);
        row.insert(QStringLiteral("value"), doc->displayTextAt(hit.sheet, hit.addr));
        row.insert(QStringLiteral("formula"), cell != nullptr && cell->hasFormula() ? QStringLiteral("=") + cell->formula : QString());
        out.append(row);
    }
    if (out.isEmpty()) {
        m_host->showStatusMessage(notFound(), 8000);
    }
    return out;
}

QString CalcEditing::replaceNext(const QVariantMap &options, const QString &with)
{
    m_findOptions = options;
    SpreadsheetDocument *doc = m_host->m_document;
    SpreadsheetItem *grid = m_host->grid();
    if (grid == nullptr) {
        return {};
    }
    const FindOptions o = optionsFrom(options);
    const FindHit here{doc->activeSheet(), grid->cursorCell()};
    // The match under the cursor is replaced; then the next one is found (Excel's Replace).
    if (!o.what.isEmpty()) {
        const Cell *cell = doc->workbook()->sheetAt(here.sheet).cellAt(here.addr);
        if (cell != nullptr && !cell->isSpilled()) {
            if (const std::optional<QString> input = replacedInput(*doc->workbook(), here, o, with)) {
                doc->applyInput(here.addr, *input);
                m_host->refreshGrid();
            }
        }
    }
    return findNextWith(options, true) ? QString() : notFound();
}

int CalcEditing::replaceAllWith(const QVariantMap &options, const QString &with)
{
    m_findOptions = options;
    SpreadsheetDocument *doc = m_host->m_document;
    const FindOptions o = optionsFrom(options);
    const StylePatch patch = patchFrom(options.value(QStringLiteral("replaceFormat")).toMap());
    const QList<ReplaceEdit> edits = replaceEdits(*doc->workbook(), doc->activeSheet(), o, with);
    // A replacement format goes over the cells found (their text, or only their format).
    QList<FindHit> restyle;
    if (options.contains(QStringLiteral("replaceFormat")) && !options.value(QStringLiteral("replaceFormat")).toMap().isEmpty()) {
        restyle = findAll(*doc->workbook(), doc->activeSheet(), o);
    }
    const int count = doc->applyReplacements(edits, restyle, patch, tr("Replace All"));
    m_host->refreshGrid();
    if (count > 0) {
        m_host->showStatusMessage(tr("All done. We made %n replacement(s).", nullptr, count), 8000);
    } else {
        m_host->showStatusMessage(notFound(), 8000);
    }
    return count;
}

QVariantMap CalcEditing::formatOfCursor() const
{
    SpreadsheetDocument *doc = m_host->m_document;
    SpreadsheetItem *grid = m_host->grid();
    QVariantMap out;
    if (grid == nullptr) {
        return out;
    }
    const Sheet &sheet = doc->workbook()->sheetAt(doc->activeSheet());
    const CellStyle *style = doc->workbook()->style(sheet.styleIdAt(grid->cursorCell()));
    if (style == nullptr) {
        return out;
    }
    const FormatFilter f = FormatFilter::fromStyle(*style);
    if (f.numberFormat) {
        out.insert(QStringLiteral("numberFormat"), *f.numberFormat);
    }
    if (f.bold) {
        out.insert(QStringLiteral("bold"), *f.bold);
    }
    if (f.italic) {
        out.insert(QStringLiteral("italic"), *f.italic);
    }
    if (f.underline) {
        out.insert(QStringLiteral("underline"), *f.underline);
    }
    if (f.strikeout) {
        out.insert(QStringLiteral("strikeout"), *f.strikeout);
    }
    if (f.fontColor) {
        out.insert(QStringLiteral("fontColor"), hexOf(*f.fontColor));
    }
    if (f.fillColor) {
        out.insert(QStringLiteral("fillColor"), hexOf(*f.fillColor));
    }
    if (f.alignment) {
        out.insert(QStringLiteral("alignment"), *f.alignment);
    }
    if (f.wrap) {
        out.insert(QStringLiteral("wrap"), *f.wrap);
    }
    return out;
}

} // namespace QindaOffice::Apps::QindaCalc
