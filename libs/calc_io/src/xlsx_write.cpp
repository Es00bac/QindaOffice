// SPDX-License-Identifier: GPL-3.0-or-later
// The xlsx write half of the QXlsx <-> calc_engine bridge (split out of the
// old xlsx_bridge.cpp in M33): values and formulas WITH their formats
// (formula cells carried the default format in v1; writeFormula takes the
// format and registers it), styles on empty cells via writeBlank, merges,
// geometry and charts; rules in xlsx_write_rules, names in xlsx_write_book.
//
// AGENT-NOTE (M61, D-069): the writer is honest. Text goes in as text —
// QXlsx's own write(QVariant) turns any string starting with '=' into a
// formula and anything URL-shaped into a blue hyperlink. Formulas are
// written in Excel's spelling (_xlfn. prefixes, ',' separators). A cell
// whose real type QXlsx cannot express — a literal error, a formula whose
// cached result is text, a boolean or an error — is patched to its true t=
// by the post-pass. And the whole package is built in memory and saved
// atomically, so a failed save never leaves a half-written file.

#include "xlsx_bridge.h"
#include "image_geometry.h"
#include <QBuffer>
#include <QImageReader>
#include <QFileInfo>

#include "xlsx_formula.h"
#include "xlsx_formulas.h"
#include "xlsx_manifest.h"
#include "xlsx_post.h"
#include "xlsx_print.h"
#include "xlsx_rules.h"
#include "xlsx_sparklines.h"
#include "xlsx_style.h"
#include "xlsx_strings_write.h"
#include "xlsx_table_styles.h"
#include "xlsx_text.h"
#include "xlsx_views.h"
#include "xlsx_write_book.h"
#include "xlsx_write_charts.h"
#include "xlsx_write_features.h"
#include "xlsx_write_rules.h"
#include "xlsx_whatif.h"
#include "xlsx_write_pivot.h"
#include "xlsx_selectors.h"
#include "xlsx_vba.h"
#include "xlsx_filter.h"
#include "xlsx_write_xml.h"

#include "chart_data.h"
#include "eval.h"
#include "number_format.h"

#include <QBuffer>
#include <QSaveFile>

#include <algorithm>
#include <functional>

#include <xlsxcellformula.h>
#include <xlsxchart.h>
#include <xlsxdocument.h>
#include <xlsxworkbook.h>
#include <xlsxworksheet.h>

namespace QindaOffice::Calc::IO {

namespace {

// QXlsx measures column widths in character units and row heights in points.
qreal pxToCharWidth(qreal px)
{
    return qMax(1.0, (px - 5.0) / 7.0);
}

qreal pxToPt(qreal px)
{
    return px * 72.0 / 96.0;
}

// The type and value Excel caches for a cell QXlsx can only write as a
// number: text, a boolean, an error. nullopt when the number QXlsx wrote is
// right (numbers and blanks; the circular marker, which Excel shows as 0).
std::optional<PatchManifest::CellType> realType(const Value &value)
{
    if (const auto *text = std::get_if<QString>(&value)) {
        return PatchManifest::CellType{QByteArrayLiteral("str"), encodeXString(*text)};
    }
    if (const auto *flag = std::get_if<bool>(&value)) {
        return PatchManifest::CellType{QByteArrayLiteral("b"), *flag ? QStringLiteral("1") : QStringLiteral("0")};
    }
    if (const auto *err = std::get_if<Err>(&value)) {
        if (const QString spelled = errorForFile(*err); !spelled.isEmpty()) {
            return PatchManifest::CellType{QByteArrayLiteral("e"), spelled};
        }
    }
    return std::nullopt;
}

using FormatFor = std::function<QXlsx::Format(qint32)>;

// M107 (D-124): the "style id" of a cell explicitly in the default format.
constexpr qint32 kExplicitDefaultFormat = -1;

// The texts of cells with runs or phonetic guides, collected as the cells are
// written (M99, D-115; xlsx_strings_write.h).
using RichSink = QList<RichString>;

// The table holding a cell (the qualifier its structured references take
// in the file), or empty.
QString tableName(const Workbook &wb, qint32 sheet, const CellAddr &addr)
{
    const TableSpec *table = wb.tableAt(sheet, addr);
    return table != nullptr ? table->name : QString();
}

// Every cell of one sheet. `headerText` overrides table header cells (see
// tableForFile); `patch` collects the cells the post-pass must retype.
void writeSheetCells(QXlsx::Worksheet *worksheet, const Workbook &wb, qint32 sheetIndex, const FormatFor &formatFor,
                     const QHash<quint64, QString> &headerText, PatchManifest::SheetPatch *patch, RichSink *rich)
{
    const Sheet &sheet = wb.sheetAt(sheetIndex);
    // M107 (D-124): a cell the file lists has its own xf — what its row or column
    // says unless it has none, and the default format when it was set back to it
    // inside a formatted row or column (QXlsx would give an unformatted cell the
    // row's or column's, so that case is a format of its own).
    const auto styleAt = [&sheet](const CellAddr &addr) {
        const qint32 id = sheet.styleIdAt(addr);
        return id == 0 && sheet.hasDefaultFormats() && (sheet.rowStyleId(addr.row) >= 0 || sheet.columnStyleId(addr.col) >= 0)
            ? kExplicitDefaultFormat
            : id;
    };
    for (auto it = sheet.cells().constBegin(); it != sheet.cells().constEnd(); ++it) {
        const quint64 key = it.key();
        const CellAddr addr{qint32(key & 0xffffffffu), qint32(key >> 32)};
        const Cell &cell = it.value();
        const QXlsx::Format format = formatFor(styleAt(addr));
        const int row = addr.row + 1;
        const int col = addr.col + 1;
        if (const auto header = headerText.constFind(key); header != headerText.constEnd()) {
            worksheet->writeString(row, col, encodeXString(header.value()), format);
            continue;
        }
        // AGENT-NOTE: the engine's evaluated value is written as the
        // cached result: consumers that do not recalculate on load
        // (LibreOffice's default for xlsx) still show correct data.
        if (cell.hasFormula()) {
            const double cached = isNumber(cell.value) ? std::get<double>(cell.value) : 0.0;
            // Excel's spelling: structured references qualified with the
            // table the cell is in, '@' as _xlfn.SINGLE (M69, D-078).
            const QString text = formulaForFile(cell.formula, tableName(wb, sheetIndex, addr));
            // A dynamic-array anchor (M66, D-075): <f t="array" ref="spill">
            // here, cm="1" from the post-pass; its spilled cells are plain
            // values below. A blocked spill names the anchor alone. A legacy
            // array formula (M69) is <f t="array"> over its block, no cm.
            const auto spill = cell.dynamicArray ? wb.spillAt(sheetIndex, addr) : std::nullopt;
            const std::optional<CellRange> block = spill.has_value()
                ? std::optional<CellRange>(spill->blocked ? CellRange{addr, addr} : spill->extent)
                : (cell.arrayRange.isValid() ? std::optional<CellRange>(cell.arrayRange) : std::nullopt);
            if (block.has_value()) {
                const CellRange &ref = *block;
                worksheet->writeFormula(row, col,
                                        QXlsx::CellFormula(text,
                                                           QXlsx::CellRange(ref.topLeft.row + 1, ref.topLeft.col + 1,
                                                                            ref.bottomRight.row + 1, ref.bottomRight.col + 1),
                                                           QXlsx::CellFormula::ArrayType),
                                        format, cached);
                if (patch != nullptr && spill.has_value()) {
                    patch->arrayRefs.insert(addrText(addr), rangeText(ref));
                }
            } else {
                worksheet->writeFormula(row, col, QXlsx::CellFormula(text), format, cached);
            }
            if (const auto type = realType(cell.value); type.has_value() && patch != nullptr) {
                patch->cellTypes.insert(addrText(addr), *type);
            }
        } else if (const auto *number = std::get_if<double>(&cell.value)) {
            worksheet->writeNumeric(row, col, *number, format);
        } else if (const auto *text = std::get_if<QString>(&cell.value)) {
            if (cell.rich != nullptr && rich != nullptr) {
                // Runs and phonetic guides: a placeholder QXlsx can write, swapped for the real <si> later.
                rich->append({*text, cell.rich});
                worksheet->writeString(row, col, richMarker(int(rich->size()) - 1), format);
            } else {
                worksheet->writeString(row, col, encodeXString(*text), format);
            }
        } else if (const auto *flag = std::get_if<bool>(&cell.value)) {
            worksheet->writeBool(row, col, *flag, format);
        } else if (isErr(cell.value)) {
            // QXlsx has no API for an error cell: a number now, t="e" later.
            worksheet->writeNumeric(row, col, 0.0, format);
            if (const auto type = realType(cell.value); type.has_value() && patch != nullptr) {
                patch->cellTypes.insert(addrText(addr), *type);
            }
        } else if (!format.isEmpty()) {
            // AGENT-GUARD: a BLANK cell that still carries a style. The
            // reader makes a Cell for every <c> element in the file,
            // painted-but-empty ones included, so these have a Cell and no
            // value — the styled-empty loop below skips them precisely
            // BECAUSE a Cell exists. Without this branch the author's empty
            // painted cells (2,114 of them in the sample workbook) disappear
            // on save, which is exactly the silent loss D-012 forbids.
            worksheet->writeBlank(row, col, format);
        }
    }
    // Table header cells the model leaves blank still need their names.
    for (auto it = headerText.constBegin(); it != headerText.constEnd(); ++it) {
        const CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
        if (sheet.cellAt(addr) == nullptr) {
            worksheet->writeString(addr.row + 1, addr.col + 1, encodeXString(it.value()),
                                   formatFor(styleAt(addr)));
        }
    }
    // Styles live on EMPTY cells too (a painted fill, a border on a
    // blank): writeBlank carries the format with no content.
    for (auto it = sheet.styleIds().constBegin(); it != sheet.styleIds().constEnd(); ++it) {
        const CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
        if (sheet.cellAt(addr) != nullptr || headerText.contains(it.key())) {
            continue;
        }
        const qint32 id = styleAt(addr);
        if (id == 0) {
            continue; // the default format on a cell nothing formats alone
        }
        worksheet->writeBlank(addr.row + 1, addr.col + 1, formatFor(id));
    }
}

// The post-pass work one sheet needs; `tables` are already file-ready.
void fillSheetPatch(const Sheet &sheet, qint32 index, const QList<PatchManifest::TablePart> &tables, int *nextVmlBlock,
                    PatchManifest::SheetPatch *patch, DxfTable *dxfs)
{
    // M108 (D-125): the criteria (colour filters name dxfs of this save) and the sort state.
    patch->autoFilterXml = autoFilterXml(sheet.autoFilter(), dxfs);
    patch->threads = sheet.threadedComments();
    if (!sheet.comments().isEmpty()) {
        patch->commentsPart = QStringLiteral("xl/comments%1.xml").arg(index + 1);
        patch->commentsXml = commentsPartXml(sheet.comments());
        QList<quint64> keys = sheet.comments().keys();
        std::sort(keys.begin(), keys.end());
        for (const quint64 key : std::as_const(keys)) {
            patch->commentCells.append({qint32(key & 0xffffffffu), qint32(key >> 32)});
        }
        // Each VML drawing owns blocks of 1024 shape ids, numbered across
        // the workbook; a sheet with more notes takes more blocks.
        patch->vmlNumber = *nextVmlBlock;
        *nextVmlBlock += int(keys.size() / 1024) + 1;
    }
    patch->tables = tables;
    patch->display = sheet.display();
    patch->background = sheet.background();
    patch->freezeRows = sheet.freezeRows();
    patch->freezeCols = sheet.freezeCols();
    if (sheet.cursor().isValid() && sheet.cursor() != CellAddr{0, 0}) {
        patch->activeCell = addrText(sheet.cursor());
    }
    fillPrintPatch(sheet, patch); // M78 (D-087): every print setting
}

} // namespace

// Builds the QXlsx model and, when `manifest` is non-null, the post-pass
// patch list for everything QXlsx cannot write (or writes wrongly).
std::unique_ptr<QXlsx::Document> buildXlsx(const Workbook &wb, PatchManifest *manifest, QString *error)
{
    Q_UNUSED(error);
    auto doc = std::make_unique<QXlsx::Document>();
    // QXlsx guesses on write: off, even though the honest cell writer below
    // never routes text through the guessing write(QVariant).
    doc->workbook()->setStringsToHyperlinksEnabled(false);
    doc->workbook()->setStringsToNumbersEnabled(false);
    doc->workbook()->setHtmlToRichStringEnabled(false);
    // The engine style table -> QXlsx formats, built once. AGENT-NOTE (M99,
    // D-115): QXlsx only NUMBERS the cell formats here — it gives each distinct
    // Format an xf index and writes it as the cell's s. The Format carries
    // nothing but a discriminator (the style id as a font size, so equal-
    // looking styles never collapse into one xf); xl/styles.xml itself is
    // written by the post-pass from the model (xlsx_styles_write.h), the
    // xf order read back below from the indices QXlsx assigned.
    QHash<qint32, QXlsx::Format> formats;
    const FormatFor formatFor = [&wb, &formats](qint32 styleId) -> QXlsx::Format {
        if (styleId == 0 || (styleId != kExplicitDefaultFormat && wb.style(styleId) == nullptr)) {
            return {};
        }
        if (!formats.contains(styleId)) {
            QXlsx::Format format;
            format.setFontSize(styleId == kExplicitDefaultFormat ? 1000000 : styleId);
            formats.insert(styleId, format);
        }
        return formats.value(styleId);
    };
    RichSink richStrings;
    HiddenLists lists{hiddenListsSheetName(wb), {}};
    // M78 (D-087): the dxfs of the whole save — the source's first.
    DxfTable dxfs(wb.source.dxfs, wb.source.themeXml.isEmpty() ? ThemePalette::officeDefault()
                                                               : themePaletteFromXml(wb.source.themeXml));
    int nextVmlBlock = 1;
    for (qint32 s = 0; s < wb.sheetCount(); ++s) {
        const Sheet &sheet = wb.sheetAt(s);
        if (s == 0 && !doc->sheetNames().isEmpty()) {
            doc->renameSheet(doc->sheetNames().first(), sheet.name());
        } else {
            doc->addSheet(sheet.name());
        }
        doc->selectSheet(sheet.name());
        auto *worksheet = static_cast<QXlsx::Worksheet *>(doc->sheet(sheet.name()));
        if (sheet.isHidden()) {
            worksheet->setSheetState(QXlsx::AbstractSheet::SS_Hidden);
        }
        QHash<quint64, QString> headerText;
        QList<PatchManifest::TablePart> tables;
        for (const TableSpec &table : sheet.tables()) {
            PatchManifest::TablePart part = tablePartForFile(wb, s, table, &headerText);
            part.autoFilterXml = tableAutoFilterXml(part.spec, manifest != nullptr ? &dxfs : nullptr); // M108
            tables.append(part);
        }
        // QXlsx's sheet part naming is deterministic (document order); the
        // post-pass asserts it before touching anything.
        PatchManifest::SheetPatch patch;
        patch.sheetPart = QStringLiteral("xl/worksheets/sheet%1.xml").arg(s + 1);
        patch.chartSheet = sheet.isChartSheet();
        // AGENT-GUARD: merges before cells. QXlsx's mergeCells() blanks every
        // cell under a merge but its top-left one; Excel files can hold
        // values there (hidden, still seen by formulas), and writing the
        // cells afterwards keeps them (found by tst_calc_io_corpus).
        for (const CellRange &merge : sheet.merges()) {
            doc->mergeCells(QXlsx::CellRange(merge.topLeft.row + 1, merge.topLeft.col + 1,
                                             merge.bottomRight.row + 1, merge.bottomRight.col + 1));
        }
        writeSheetCells(worksheet, wb, s, formatFor, headerText, &patch, manifest != nullptr ? &richStrings : nullptr);
        // A run of equal widths is one call: QXlsx splits its column records
        // on every call, so a width per column out to XFD took it minutes
        // (M69, found by tst_calc_io_corpus).
        QList<qint32> sized = sheet.sizedColumns();
        std::sort(sized.begin(), sized.end());
        for (qsizetype i = 0; i < sized.size();) {
            const qreal width = sheet.columnWidth(sized.at(i));
            qsizetype last = i;
            while (last + 1 < sized.size() && sized.at(last + 1) == sized.at(last) + 1
                   && sheet.columnWidth(sized.at(last + 1)) == width) {
                ++last;
            }
            worksheet->setColumnWidth(sized.at(i) + 1, sized.at(last) + 1, pxToCharWidth(width));
            i = last + 1;
        }
        for (const qint32 row : sheet.sizedRows()) {
            worksheet->setRowHeight(row + 1, row + 1, pxToPt(sheet.rowHeight(row)));
        }
        // M107 (D-124): the default formats of whole columns (runs of one format
        // are one <col>) and rows.
        QList<qint32> styledColumns = sheet.columnStyleIds().keys();
        std::sort(styledColumns.begin(), styledColumns.end());
        for (qsizetype i = 0; i < styledColumns.size();) {
            const qint32 id = sheet.columnStyleId(styledColumns.at(i));
            qsizetype last = i;
            while (last + 1 < styledColumns.size() && styledColumns.at(last + 1) == styledColumns.at(last) + 1
                   && sheet.columnStyleId(styledColumns.at(last + 1)) == id) {
                ++last;
            }
            worksheet->setColumnFormat(styledColumns.at(i) + 1, styledColumns.at(last) + 1,
                                       formatFor(id == 0 ? kExplicitDefaultFormat : id));
            i = last + 1;
        }
        for (const qint32 row : sheet.rowStyleIds().keys()) {
            const auto id = sheet.rowStyleId(row);
            worksheet->setRowFormat(row + 1, row + 1, formatFor(id == 0 ? kExplicitDefaultFormat : id));
        }
        // The engine's implicit default is also geometry. Leaving it to
        // QXlsx's different default moves drawings and changes pagination.
        patch.defaultColWidth = pxToCharWidth(sheet.standardColumnWidth());
        if (manifest == nullptr) {
            // No post-pass: QXlsx's own model is all there is.
            writeValidations(worksheet, wb, sheet, &lists);
            writeCondFormats(worksheet, sheet);
        } else {
            // M78 (D-087): every rule kind in Excel's markup, kept rules
            // byte for byte (xlsx_rules.h).
            fillRulesPatch(wb, sheet, &dxfs, &lists, &patch, manifest->warnings);
        }
        fillSheetPatch(sheet, s, tables, &nextVmlBlock, &patch, manifest != nullptr ? &dxfs : nullptr);
        patch.tabSelected = sheet.isTabSelected(); // grouped sheets (M106, D-123)
        patch.customViewsXml = customSheetViewsXml(wb, s); // M82 (D-091)
        fillSheetFeatures(wb, sheet, &patch); // links, outline, protection, source (M66)
        fillWhatIfPatch(wb, s, &patch);       // scenarios and data tables (M78)
        fillSparklinePatch(wb, s, &patch);    // sparklines, after the x14 rules (M90)
        // M104 (D-121): Show Formulas, ignored errors and the Watch Window's cells.
        patch.showFormulas = sheet.showFormulas();
        patch.ignoredErrorsXml = ignoredErrorsXml(sheet);
        patch.cellWatchesXml = cellWatchesXml(sheet);
        if (manifest != nullptr) {
            // Every sheet: the carry stage and the features need each one.
            manifest->dynamicArrays = manifest->dynamicArrays || !patch.arrayRefs.isEmpty();
            manifest->sheets.append(patch);
        }
    }
    // Lists too long for Excel's inline form live on a hidden sheet AFTER
    // the user's sheets, so no sheet index — print names, scopes, the
    // active tab, the post-pass's part names — moves.
    if (!lists.columns.isEmpty()) {
        doc->addSheet(lists.sheetName);
        doc->selectSheet(lists.sheetName);
        auto *listSheet = static_cast<QXlsx::Worksheet *>(doc->sheet(lists.sheetName));
        listSheet->setSheetState(QXlsx::AbstractSheet::SS_Hidden);
        for (qsizetype col = 0; col < lists.columns.size(); ++col) {
            const QStringList &items = lists.columns.at(col);
            for (qsizetype row = 0; row < items.size(); ++row) {
                listSheet->writeString(int(row) + 1, int(col) + 1, encodeXString(items.at(row)));
            }
        }
    }
    writeCharts(doc.get(), wb, manifest);
    if (manifest != nullptr) {
        // The xf order QXlsx settled on (xf 0 is Normal's; ours start at 1).
        qint32 xfCount = 0;
        for (auto it = formats.constBegin(); it != formats.constEnd(); ++it) {
            xfCount = qMax(xfCount, qint32(it.value().xfIndex()));
        }
        manifest->xfStyles.resize(xfCount);
        for (auto it = formats.constBegin(); it != formats.constEnd(); ++it) {
            if (it.value().xfIndexValid() && it.value().xfIndex() > 0) {
                manifest->xfStyles[it.value().xfIndex() - 1] = it.key() == kExplicitDefaultFormat ? CellStyle{} : *wb.style(it.key());
            }
        }
        manifest->richStrings = richStrings;
        // Floating images (M39). QXlsx's insertImage re-encodes every image
        // as PNG and sizes it from the QImage's DPI, which loses the
        // author's format and extent, so pictures always travel in the
        // manifest.
        for (const ImageSpec &image : wb.images) {
            if (image.sheet < 0 || image.sheet >= wb.sheetCount() || !image.isValid()) {
                continue;
            }
            PatchManifest::ImagePatch patch;
            patch.spec = image;
            QSize natural;
            if ((image.widthPx <= 0 || image.heightPx <= 0) && image.placement != ImageSpec::Placement::MoveAndSize) {
                QBuffer buffer; buffer.setData(*image.bytes); buffer.open(QIODevice::ReadOnly);
                natural = QImageReader(&buffer).size();
            }
            patch.frame = imageFrame(image, wb.sheetAt(image.sheet), natural);
            if (patch.spec.placement == ImageSpec::Placement::MoveAndSize && (image.endRow < 0 || image.endCol < 0))
                setImageFrame(patch.spec, wb.sheetAt(image.sheet), patch.frame);
            patch.sheetPart = QStringLiteral("xl/worksheets/sheet%1.xml").arg(image.sheet + 1);
            manifest->images.append(patch);
        }
        for (const auto &shape : wb.shapes) {
            if (shape.sheet < 0 || shape.sheet >= wb.sheetCount() || !shape.isValid()) continue;
            PatchManifest::ShapePatch patch;
            patch.spec = shape;
            patch.frame = drawingFrame(shape, wb.sheetAt(shape.sheet));
            if (shape.placement == DrawingAnchor::Placement::MoveAndSize && (shape.endRow < 0 || shape.endCol < 0))
                setDrawingFrame(patch.spec, wb.sheetAt(shape.sheet), patch.frame, {}, true);
            patch.sheetPart = QStringLiteral("xl/worksheets/sheet%1.xml").arg(shape.sheet + 1);
            manifest->shapes.append(patch);
        }
        manifest->definedNames = definedNamesForFile(wb);
        manifest->definedNames += customViewNames(wb); // M82 (D-091): the views' names
        manifest->customWorkbookViewsXml = customWorkbookViewsXml(wb);
        // M107 (D-124): the cell styles, and the table styles over the dxfs the
        // rules have taken (so theirs keep their ids).
        manifest->namedStyles = wb.formats.namedStyles;
        manifest->tableStylesXml = tableStylesXml(
            wb.formats.tableStyles, wb.source.dxfs, ColorContext::forPackage(wb.source.themeXml, wb.source.styles.colors.toUtf8()), &dxfs);
        manifest->dxfsXml = dxfs.xml(); // M78 (D-087)
        planSelectorParts(wb, manifest);
        planPivotParts(wb, manifest); // M74 (D-083)
        manifest->source = wb.source;
        // M114 (D-131): a project whose code changed is written again; an
        // macro-free workbook/template keeps none, and says so once.
        if (!vbaProjectForSave(wb, manifest->macroEnabled, &manifest->vbaProject, error)) {
            return nullptr;
        }
        if (!manifest->macroEnabled && wb.vba.present() && manifest->warnings != nullptr) {
            manifest->warnings->append(QObject::tr("The workbook's macros (its VBA project) cannot be kept in a macro-free Excel file; "
                                                   "save an Excel Macro-Enabled Workbook (.xlsm) or Template (.xltm) to keep them."));
        }
        manifest->protection = wb.protection;
        manifest->externalLinks = wb.externalLinks; // M103 (D-119)
        manifest->calc = wb.calcSettings(); // M104 (D-121)
        manifest->textQueries = wb.textQueries;     // M108 (D-125)
    } else {
        // No post-pass: the workbook range names go through QXlsx itself.
        const QHash<QString, RangeRef> &names = wb.namedRanges();
        for (auto it = names.constBegin(); it != names.constEnd(); ++it) {
            static_cast<void>(doc->workbook()->defineName(it.key(), rangeRefText(it.value())));
        }
    }
    // The write loop selected every sheet in turn; restore the engine's
    // active tab unconditionally, or the file opens on the LAST sheet.
    doc->workbook()->setActiveSheet(wb.activeTab());
    return doc;
}

bool writeXlsxFile(const Workbook &wb, const QString &path, QString *error, QStringList *warnings)
{
    for (int s = 0; s < wb.sheetCount(); ++s) if (!wb.sheetAt(s).protectedRangesInitialized()) {
        if (error) *error = QStringLiteral("Cannot save: edit-range definitions on “%1” have not been recovered.").arg(wb.sheetName(s));
        return false;
    }
    PatchManifest manifest;
    manifest.outputFileName = QFileInfo(path).fileName();
    manifest.macroEnabled = path.endsWith(QLatin1String(".xlsm"), Qt::CaseInsensitive)
        || path.endsWith(QLatin1String(".xltm"), Qt::CaseInsensitive);
    manifest.templateWorkbook = path.endsWith(QLatin1String(".xltx"), Qt::CaseInsensitive)
        || path.endsWith(QLatin1String(".xltm"), Qt::CaseInsensitive);
    QStringList notes;
    manifest.warnings = &notes;
    std::unique_ptr<QXlsx::Document> doc = buildXlsx(wb, &manifest, error);
    if (doc == nullptr) {
        return false;
    }
    QBuffer raw;
    raw.open(QIODevice::WriteOnly);
    if (!doc->saveAs(&raw)) {
        if (error != nullptr) {
            *error = QStringLiteral("cannot build the package for %1").arg(path);
        }
        return false;
    }
    QByteArray package = raw.data();
    // The post-pass always runs: at the least it replaces QXlsx's document
    // properties ("Qt Xlsx Library", "Microsoft Excel").
    if (!applyPatchManifest(&package, manifest, error)) {
        return false;
    }
    if (warnings != nullptr) {
        *warnings = notes;
    }
    // AGENT-GUARD: one atomic write of the finished bytes. The old save
    // wrote QXlsx's package to `path` and rewrote it in place, so a failing
    // post-pass left the user's file half-done.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(package) != package.size() || !file.commit()) {
        if (error != nullptr) {
            *error = QStringLiteral("cannot write %1: %2").arg(path, file.errorString());
        }
        return false;
    }
    return true;
}

} // namespace QindaOffice::Calc::IO
