// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_recovery.h"

#include "calc_recovery_m78.h"
#include "calc_recovery_formats.h"
#include "calc_style_json.h"

#include "calc_recovery_features.h"
#include "calc_recovery_filters.h"
#include "calc_recovery_links.h"
#include "calc_recovery_values.h"
#include "calc_recovery_formulas.h"
#include "calc_recovery_charts.h"
#include "calc_recovery_drawings.h"
#include "calc_recovery_pivots.h"
#include "calc_recovery_selectors.h"
#include "calc_recovery_rules.h"
#include "calc_recovery_views.h"
#include "calc_recovery_sparklines.h"

#include "eval.h"
#include "parser.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {

namespace {

// --- Cells ------------------------------------------------------------
QJsonObject cellToJson(quint64 key, const CalcEng::Cell &cell)
{
    QJsonObject out;
    out.insert(QStringLiteral("r"), int(key & 0xffffffffu));
    out.insert(QStringLiteral("c"), int(key >> 32));
    if (cell.hasFormula()) {
        // The formula TEXT is the source of truth; the AST and the volatile
        // flag are rebuilt by re-parsing, and every value is recomputed by
        // restoreSnapshot()'s recalc.
        out.insert(QStringLiteral("f"), cell.formula);
        if (cell.dynamicArray) {
            out.insert(QStringLiteral("da"), true); // spills (M66); its spill is recomputed
        }
        if (cell.arrayRange.isValid()) {
            // A legacy array formula's block (M69); its other cells are
            // recomputed like a spill's.
            out.insert(QStringLiteral("ar"), QJsonArray{cell.arrayRange.topLeft.row, cell.arrayRange.topLeft.col,
                                                       cell.arrayRange.bottomRight.row, cell.arrayRange.bottomRight.col});
        }
        return out;
    }
    const QJsonObject value = valueToJson(cell.value);
    for (auto it = value.constBegin(); it != value.constEnd(); ++it) {
        out.insert(it.key(), it.value());
    }
    if (cell.rich != nullptr) {
        out.insert(QStringLiteral("rich"), richToJson(*cell.rich));
    }
    return out;
}

CalcEng::Cell cellFromJson(const QJsonObject &object)
{
    CalcEng::Cell cell;
    if (object.contains(QStringLiteral("f"))) {
        cell.formula = object.value(QStringLiteral("f")).toString();
        CalcEng::ParseResult parsed = CalcEng::parseFormula(cell.formula);
        cell.ast = parsed.root;
        cell.isVolatile = CalcEng::containsVolatileCall(cell.ast);
        cell.dynamicArray = object.value(QStringLiteral("da")).toBool(false);
        const QJsonArray block = object.value(QStringLiteral("ar")).toArray();
        if (block.size() == 4) {
            cell.arrayRange = {{block.at(0).toInt(), block.at(1).toInt()}, {block.at(2).toInt(), block.at(3).toInt()}};
        }
        return cell;
    }
    cell.value = valueFromJson(object);
    if (object.contains(QStringLiteral("rich"))) {
        cell.rich = richFromJson(object.value(QStringLiteral("rich")).toObject()); // M99: runs, phonetic guides
    }
    return cell;
}

quint64 cellKey(const QJsonObject &object)
{
    const quint64 row = quint32(object.value(QStringLiteral("r")).toInt());
    const quint64 col = quint32(object.value(QStringLiteral("c")).toInt());
    return (col << 32) | row;
}

} // namespace

QByteArray snapshotToJson(const WorkbookSnapshot &snapshot)
{
    QJsonObject root;
    root.insert(QStringLiteral("version"), kRecoveryVersion);
    root.insert(QStringLiteral("activeSheet"), snapshot.activeSheet);

    QJsonArray styles;
    for (const CalcEng::CellStyle &style : snapshot.styles) {
        styles.append(styleToJson(style));
    }
    root.insert(QStringLiteral("styles"), styles);
    root.insert(QStringLiteral("formats"), formatsToJson(snapshot.formats)); // M107 (D-124)

    root.insert(QStringLiteral("names"), plainNamesToJson(snapshot.names));
    root.insert(QStringLiteral("definedNames"), definedNamesToJson(snapshot.definedNames));
    root.insert(QStringLiteral("source"), withVba(sourceToJson(snapshot.source), snapshot.vba)); // + M114's project
    root.insert(QStringLiteral("protection"), workbookProtectionToJson(snapshot.protection));
    root.insert(QStringLiteral("pivotCaches"), pivotCachesToJson(snapshot.pivotCaches)); // M74
    root.insert(QStringLiteral("selectorCaches"), selectorCachesToJson(snapshot.selectorCaches));
    root.insert(QStringLiteral("selectorViews"), selectorViewsToJson(snapshot.selectorViews));
    root.insert(QStringLiteral("customViews"), customViewSpecsToJson(snapshot.customViews)); // M82
    root.insert(QStringLiteral("externalLinks"), externalLinksToJson(snapshot.externalLinks)); // M103
    root.insert(QStringLiteral("calc"), calcSettingsToJson(snapshot.calc));                  // M104
    root.insert(QStringLiteral("textQueries"), textQueriesToJson(snapshot.textQueries)); // M108

    QJsonArray charts;
    for (const CalcEng::ChartSpec &chart : snapshot.charts) {
        charts.append(chartToJson(chart));
    }
    root.insert(QStringLiteral("charts"), charts);
    QJsonArray images;
    for (const CalcEng::ImageSpec &image : snapshot.images) {
        if (image.isValid()) {
            images.append(imageToJson(image));
        }
    }
    root.insert(QStringLiteral("images"), images);
    QJsonArray shapes;
    for (const auto &shape : snapshot.shapes) if (shape.isValid()) shapes.append(shapeToJson(shape));
    root.insert(QStringLiteral("shapes"), shapes);

    QJsonArray sheets;
    for (const SheetSnapshot &sheet : snapshot.sheets) {
        QJsonObject out;
        out.insert(QStringLiteral("name"), sheet.name);
        out.insert(QStringLiteral("identity"), sheet.identity.toString(QUuid::WithoutBraces));
        QJsonArray cells;
        for (auto it = sheet.cells.constBegin(); it != sheet.cells.constEnd(); ++it) {
            if (!it.value().isSpilled()) { // a spill is the anchor's to recompute
                cells.append(cellToJson(it.key(), it.value()));
            }
        }
        out.insert(QStringLiteral("cells"), cells);
        // Style ids live in their own sparse map: restyleRange() styles EMPTY
        // cells too, and those have no entry in cells().
        QJsonArray styleIds;
        for (auto it = sheet.styleIds.constBegin(); it != sheet.styleIds.constEnd(); ++it) {
            styleIds.append(QJsonArray{int(it.key() & 0xffffffffu), int(it.key() >> 32),
                                       it.value()});
        }
        out.insert(QStringLiteral("styleIds"), styleIds);
        sheetFormatsToJson(sheet.rowStyleIds, sheet.colStyleIds, sheet.defaultColWidth, &out); // M107
        QJsonArray cols;
        for (auto it = sheet.colWidths.constBegin(); it != sheet.colWidths.constEnd(); ++it) {
            cols.append(QJsonArray{it.key(), it.value()});
        }
        out.insert(QStringLiteral("cols"), cols);
        QJsonArray rows;
        for (auto it = sheet.rowHeights.constBegin(); it != sheet.rowHeights.constEnd(); ++it) {
            rows.append(QJsonArray{it.key(), it.value()});
        }
        out.insert(QStringLiteral("rows"), rows);
        QJsonArray merges;
        for (const CalcEng::CellRange &merge : sheet.merges) {
            merges.append(QJsonArray{merge.topLeft.row, merge.topLeft.col,
                                     merge.bottomRight.row, merge.bottomRight.col});
        }
        out.insert(QStringLiteral("merges"), merges);
        out.insert(QStringLiteral("condFormats"), condFormatsToJson(sheet.condFormats));
        out.insert(QStringLiteral("validations"), validationsToJson(sheet.validations));
        out.insert(QStringLiteral("filter"), autoFilterToJson(sheet.filter));
        out.insert(QStringLiteral("comments"), commentsToJson(sheet.comments));
        out.insert(QStringLiteral("threads"), CalcEng::commentThreadsToJson(sheet.threads));
        out.insert(QStringLiteral("tables"), tablesToJson(sheet.tables));
        // View & print state (M37): round-trips to xlsx, rides recovery.
        if (sheet.freezeRows != 0 || sheet.freezeCols != 0) {
            out.insert(QStringLiteral("freeze"), QJsonArray{sheet.freezeRows, sheet.freezeCols});
        }
        if (sheet.tabSelected) {
            out.insert(QStringLiteral("tabSelected"), true); // M106: grouped sheets
        }
        if (sheet.hidden) {
            out.insert(QStringLiteral("hidden"), true);
        }
        if (sheet.tabColor.has_value()) {
            out.insert(QStringLiteral("tabColor"), colorToJson(*sheet.tabColor)); // M99
        }
        if (sheet.chartSheet) {
            out.insert(QStringLiteral("chartSheet"), true); // M69: a chart sheet
        }
        out.insert(QStringLiteral("background"), QJsonObject{{QStringLiteral("data"), QString::fromLatin1(sheet.background.data.toBase64())},
            {QStringLiteral("type"), sheet.background.mediaType}, {QStringLiteral("extension"), sheet.background.extension},
            {QStringLiteral("initialized"), sheet.background.initialized}});
        out.insert(QStringLiteral("display"), QJsonObject{{QStringLiteral("gridLines"), sheet.display.gridLines},
            {QStringLiteral("headings"), sheet.display.headings}, {QStringLiteral("zeros"), sheet.display.zeros},
            {QStringLiteral("mode"), CalcEng::sheetViewModeName(sheet.display.mode)}, {QStringLiteral("zoom"), sheet.display.zoom},
            {QStringLiteral("normalZoom"), sheet.display.normalZoom}, {QStringLiteral("pageBreakZoom"), sheet.display.pageBreakZoom},
            {QStringLiteral("pageLayoutZoom"), sheet.display.pageLayoutZoom}, {QStringLiteral("ruler"), sheet.display.ruler},
            {QStringLiteral("whiteSpace"), sheet.display.whiteSpace}});
        if (sheet.cursor != CalcEng::CellAddr{0, 0}) {
            out.insert(QStringLiteral("cursor"), QJsonArray{sheet.cursor.row, sheet.cursor.col});
        }
        const auto optionalRange = [](const std::optional<CalcEng::CellRange> &range) {
            return range.has_value()
                ? QJsonArray{range->topLeft.row, range->topLeft.col,
                             range->bottomRight.row, range->bottomRight.col}
                : QJsonArray{};
        };
        if (sheet.printArea.has_value()) {
            out.insert(QStringLiteral("printArea"), optionalRange(sheet.printArea));
        }
        if (sheet.printTitleRows.has_value()) {
            out.insert(QStringLiteral("printTitleRows"), optionalRange(sheet.printTitleRows));
        }
        if (sheet.printTitleCols.has_value()) {
            out.insert(QStringLiteral("printTitleCols"), optionalRange(sheet.printTitleCols));
        }
        // M78 (D-087): all of Page Setup (M37's payload was an array of three).
        if (!(sheet.pageSetup == CalcEng::Sheet::PageSetup{})) {
            out.insert(QStringLiteral("pageSetup"), pageSetupToJson(sheet.pageSetup));
        }
        // M66 (D-075): links, outline, protection, the source tie.
        out.insert(QStringLiteral("hyperlinks"), hyperlinksToJson(sheet.hyperlinks));
        out.insert(QStringLiteral("outline"), outlineToJson(sheet.outline));
        out.insert(QStringLiteral("protection"), protectionToJson(sheet.protection));
        out.insert(QStringLiteral("protectedRanges"), CalcEng::protectedRangesToJson(sheet.protectedRanges));
        out.insert(QStringLiteral("protectedRangesInitialized"), sheet.protectedRangesInitialized);
        out.insert(QStringLiteral("sheetSource"), sheetSourceToJson(sheet.source));
        out.insert(QStringLiteral("pivots"), pivotsToJson(sheet.pivots)); // M74
        // M78 (D-087): scenarios, data tables, the rules kept as written.
        out.insert(QStringLiteral("scenarios"), scenariosToJson(sheet.scenarios));
        out.insert(QStringLiteral("dataTables"), dataTablesToJson(sheet.dataTables));
        out.insert(QStringLiteral("keptRules"), keptRulesToJson(sheet.keptRules));
        out.insert(QStringLiteral("customViews"), sheetCustomViewsToJson(sheet.customViews)); // M82
        out.insert(QStringLiteral("sparklines"), sparklineGroupsToJson(sheet.sparklines));    // M90
        auditStateToJson(sheet.showFormulas, sheet.ignoredErrors, sheet.watches, &out); // M104
        sheets.append(out);
    }
    root.insert(QStringLiteral("sheets"), sheets);

    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

bool snapshotFromJson(const QByteArray &json, WorkbookSnapshot *out, QString *error)
{
    const auto fail = [error](const QString &message) {
        if (error != nullptr) {
            *error = message;
        }
        return false;
    };
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return fail(parseError.error != QJsonParseError::NoError
                        ? parseError.errorString()
                        : QStringLiteral("recovery payload is not a JSON object"));
    }
    const QJsonObject root = document.object();
    const int version = root.value(QStringLiteral("version")).toInt(0);
    if (version != kRecoveryVersion) {
        return fail(QStringLiteral("unsupported recovery format (version %1)").arg(version));
    }
    const QJsonArray sheetArray = root.value(QStringLiteral("sheets")).toArray();
    if (sheetArray.isEmpty()) {
        return fail(QStringLiteral("recovery payload has no sheets"));
    }

    WorkbookSnapshot snapshot;
    snapshot.activeSheet = root.value(QStringLiteral("activeSheet")).toInt(0);
    for (const QJsonValue &value : root.value(QStringLiteral("styles")).toArray()) {
        snapshot.styles.append(styleFromJson(value.toObject()));
    }
    snapshot.formats = formatsFromJson(root.value(QStringLiteral("formats")).toObject()); // absent before M107
    snapshot.names = plainNamesFromJson(root.value(QStringLiteral("names")).toObject());
    // Absent in payloads written before M61; an old one simply has none.
    snapshot.definedNames = definedNamesFromJson(root.value(QStringLiteral("definedNames")).toArray());
    snapshot.source = sourceFromJson(vbaFromSource(root.value(QStringLiteral("source")).toObject(), &snapshot.vba));
    snapshot.protection = workbookProtectionFromJson(root.value(QStringLiteral("protection")).toObject());
    snapshot.pivotCaches = pivotCachesFromJson(root.value(QStringLiteral("pivotCaches")).toArray()); // M74
    const auto selectorCaches = selectorCachesFromJson(root.value(QStringLiteral("selectorCaches")).toArray());
    const auto selectorViews = selectorViewsFromJson(root.value(QStringLiteral("selectorViews")).toArray());
    if (!selectorCaches || !selectorViews) return fail(QStringLiteral("recovery payload contains invalid selector state"));
    snapshot.selectorCaches = *selectorCaches;
    snapshot.selectorViews = *selectorViews;
    snapshot.customViews = customViewSpecsFromJson(root.value(QStringLiteral("customViews")).toArray()); // M82
    snapshot.externalLinks = externalLinksFromJson(root.value(QStringLiteral("externalLinks")).toArray()); // M103
    snapshot.calc = calcSettingsFromJson(root.value(QStringLiteral("calc")).toObject());                // M104
    snapshot.textQueries = textQueriesFromJson(root.value(QStringLiteral("textQueries")).toArray());     // M108
    for (const QJsonValue &value : root.value(QStringLiteral("charts")).toArray()) {
        snapshot.charts.append(chartFromJson(value.toObject()));
    }
    // Absent in payloads written before M39; an old one simply has none.
    for (const QJsonValue &value : root.value(QStringLiteral("images")).toArray()) {
        const CalcEng::ImageSpec image = imageFromJson(value.toObject());
        if (image.isValid()) {
            snapshot.images.append(image);
        }
    }
    QSet<QUuid> drawingIdentities;
    for (const auto &image : snapshot.images) drawingIdentities.insert(image.id);
    for (const auto &entry : root.value(QStringLiteral("shapes")).toArray()) {
        const auto shape = shapeFromJson(entry.toObject());
        if (!shape || shape->sheet < 0 || shape->sheet >= sheetArray.size() || drawingIdentities.contains(shape->id))
            return fail(QStringLiteral("recovery payload contains an invalid drawing"));
        snapshot.shapes.append(*shape); drawingIdentities.insert(shape->id);
    }
    QSet<QUuid> sheetIdentities;
    for (const QJsonValue &value : sheetArray) {
        const QJsonObject object = value.toObject();
        SheetSnapshot sheet;
        const QUuid identity(object.value(QStringLiteral("identity")).toString());
        if (!identity.isNull()) sheet.identity = identity;
        if (sheetIdentities.contains(sheet.identity)) return fail(QStringLiteral("recovery payload has duplicate sheet identities"));
        sheetIdentities.insert(sheet.identity);
        sheet.name = object.value(QStringLiteral("name")).toString();
        if (sheet.name.isEmpty()) {
            return fail(QStringLiteral("recovery payload has an unnamed sheet"));
        }
        for (const QJsonValue &cell : object.value(QStringLiteral("cells")).toArray()) {
            const QJsonObject cellObject = cell.toObject();
            sheet.cells.insert(cellKey(cellObject), cellFromJson(cellObject));
        }
        for (const QJsonValue &entry : object.value(QStringLiteral("styleIds")).toArray()) {
            const QJsonArray triple = entry.toArray();
            if (triple.size() != 3) {
                continue;
            }
            const quint64 key = (quint64(quint32(triple.at(1).toInt())) << 32)
                | quint64(quint32(triple.at(0).toInt()));
            sheet.styleIds.insert(key, triple.at(2).toInt());
        }
        sheetFormatsFromJson(object, &sheet.rowStyleIds, &sheet.colStyleIds, &sheet.defaultColWidth); // M107
        for (const QJsonValue &entry : object.value(QStringLiteral("cols")).toArray()) {
            const QJsonArray pair = entry.toArray();
            if (pair.size() == 2) {
                sheet.colWidths.insert(pair.at(0).toInt(), pair.at(1).toDouble());
            }
        }
        for (const QJsonValue &entry : object.value(QStringLiteral("rows")).toArray()) {
            const QJsonArray pair = entry.toArray();
            if (pair.size() == 2) {
                sheet.rowHeights.insert(pair.at(0).toInt(), pair.at(1).toDouble());
            }
        }
        for (const QJsonValue &entry : object.value(QStringLiteral("merges")).toArray()) {
            const QJsonArray quad = entry.toArray();
            if (quad.size() == 4) {
                sheet.merges.append(CalcEng::CellRange{
                    {quad.at(0).toInt(), quad.at(1).toInt()},
                    {quad.at(2).toInt(), quad.at(3).toInt()}});
            }
        }
        sheet.condFormats =
            condFormatsFromJson(object.value(QStringLiteral("condFormats")).toObject());
        sheet.validations =
            validationsFromJson(object.value(QStringLiteral("validations")).toObject());
        sheet.filter = autoFilterFromJson(object.value(QStringLiteral("filter")).toObject());
        sheet.comments = commentsFromJson(object.value(QStringLiteral("comments")).toArray());
        sheet.threads = CalcEng::commentThreadsFromJson(object.value(QStringLiteral("threads")).toObject());
        sheet.tables = tablesFromJson(object.value(QStringLiteral("tables")).toArray());
        const QJsonArray freeze = object.value(QStringLiteral("freeze")).toArray();
        if (freeze.size() == 2) {
            sheet.freezeRows = freeze.at(0).toInt();
            sheet.freezeCols = freeze.at(1).toInt();
        }
        sheet.hidden = object.value(QStringLiteral("hidden")).toBool(false);
        sheet.tabSelected = object.value(QStringLiteral("tabSelected")).toBool(false);
        sheet.tabColor = colorFromJson(object.value(QStringLiteral("tabColor"))); // absent before M99
        sheet.chartSheet = object.value(QStringLiteral("chartSheet")).toBool(false);
        const QJsonObject background = object.value(QStringLiteral("background")).toObject();
        sheet.background = {QByteArray::fromBase64(background.value(QStringLiteral("data")).toString().toLatin1()),
            background.value(QStringLiteral("type")).toString(), background.value(QStringLiteral("extension")).toString(),
            background.value(QStringLiteral("initialized")).toBool(false)}; // absent in old journals: carry still owns it
        const QJsonObject display = object.value(QStringLiteral("display")).toObject();
        sheet.display = {display.value(QStringLiteral("gridLines")).toBool(true),
                         display.value(QStringLiteral("headings")).toBool(true),
                         display.value(QStringLiteral("zeros")).toBool(true)};
        sheet.display.mode = CalcEng::sheetViewModeFromName(display.value(QStringLiteral("mode")).toString());
        sheet.display.zoom = CalcEng::sheetViewZoom(display.value(QStringLiteral("zoom")).toInt(100));
        sheet.display.normalZoom = CalcEng::sheetViewZoom(display.value(QStringLiteral("normalZoom")).toInt(100));
        sheet.display.pageBreakZoom = CalcEng::sheetViewZoom(display.value(QStringLiteral("pageBreakZoom")).toInt(100));
        sheet.display.pageLayoutZoom = CalcEng::sheetViewZoom(display.value(QStringLiteral("pageLayoutZoom")).toInt(100));
        sheet.display.ruler = display.value(QStringLiteral("ruler")).toBool(true);
        sheet.display.whiteSpace = display.value(QStringLiteral("whiteSpace")).toBool(true);
        const QJsonArray cursor = object.value(QStringLiteral("cursor")).toArray();
        if (cursor.size() == 2) {
            sheet.cursor = {cursor.at(0).toInt(), cursor.at(1).toInt()};
        }
        const auto optionalRange = [](const QJsonValue &value) -> std::optional<CalcEng::CellRange> {
            const QJsonArray quad = value.toArray();
            if (quad.size() != 4) {
                return std::nullopt;
            }
            return CalcEng::CellRange{{quad.at(0).toInt(), quad.at(1).toInt()},
                                      {quad.at(2).toInt(), quad.at(3).toInt()}};
        };
        sheet.printArea = optionalRange(object.value(QStringLiteral("printArea")));
        sheet.printTitleRows = optionalRange(object.value(QStringLiteral("printTitleRows")));
        sheet.printTitleCols = optionalRange(object.value(QStringLiteral("printTitleCols")));
        sheet.pageSetup = pageSetupFromJson(object.value(QStringLiteral("pageSetup")));
        // Absent before M66: no links, no outline, unprotected, no source.
        sheet.hyperlinks = hyperlinksFromJson(object.value(QStringLiteral("hyperlinks")).toArray());
        sheet.outline = outlineFromJson(object.value(QStringLiteral("outline")).toObject());
        sheet.protection = protectionFromJson(object.value(QStringLiteral("protection")).toObject());
        sheet.protectedRanges = CalcEng::protectedRangesFromJson(object.value(QStringLiteral("protectedRanges")).toArray());
        sheet.protectedRangesInitialized = object.contains(QStringLiteral("protectedRanges")) && object.value(QStringLiteral("protectedRangesInitialized")).toBool(true);
        sheet.source = sheetSourceFromJson(object.value(QStringLiteral("sheetSource")).toObject());
        sheet.pivots = pivotsFromJson(object.value(QStringLiteral("pivots")).toArray()); // absent before M74
        // Absent before M78: none.
        sheet.scenarios = scenariosFromJson(object.value(QStringLiteral("scenarios")).toObject());
        sheet.dataTables = dataTablesFromJson(object.value(QStringLiteral("dataTables")).toArray());
        sheet.keptRules = keptRulesFromJson(object.value(QStringLiteral("keptRules")).toArray());
        sheet.customViews = sheetCustomViewsFromJson(object.value(QStringLiteral("customViews")).toArray()); // M82
        sheet.sparklines = sparklineGroupsFromJson(object.value(QStringLiteral("sparklines")).toArray());    // M90
        auditStateFromJson(object, &sheet.showFormulas, &sheet.ignoredErrors, &sheet.watches);               // M104
        snapshot.sheets.append(sheet);
    }
    QSet<QUuid> pivotIdentities;
    for (const auto &sheet : snapshot.sheets) for (const auto &pivot : sheet.pivots) {
        if (pivot.id.isNull() || pivotIdentities.contains(pivot.id)) return fail(QStringLiteral("recovery payload has duplicate PivotTable identities"));
        pivotIdentities.insert(pivot.id);
    }
    QSet<QUuid> selectorIdentities;
    for (const auto &cache : snapshot.selectorCaches) {
        selectorIdentities.insert(cache.id);
        if (cache.modelled) for (const auto &id : cache.pivotIds)
            if (!pivotIdentities.contains(id)) return fail(QStringLiteral("recovery selector refers to a missing PivotTable"));
    }
    for (const auto &chart : snapshot.charts) drawingIdentities.insert(chart.id);
    QSet<QString> selectorNames;
    for (const auto &view : snapshot.selectorViews) {
        if (!selectorIdentities.contains(view.cache) || drawingIdentities.contains(view.id) || view.sheet < 0
            || view.sheet >= snapshot.sheets.size() || selectorNames.contains(view.name.toCaseFolded()))
            return fail(QStringLiteral("recovery payload contains an invalid selector view"));
        drawingIdentities.insert(view.id);
        selectorNames.insert(view.name.toCaseFolded());
    }
    snapshot.activeSheet = qBound(0, snapshot.activeSheet, snapshot.sheets.size() - 1);
    *out = std::move(snapshot);
    return true;
}

} // namespace QindaOffice::Apps::QindaCalc
