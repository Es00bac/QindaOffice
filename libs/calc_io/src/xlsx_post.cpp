// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_order.h"
#include "chart_ex.h"
#include "xlsx_chart_fallback.h"
#include "xlsx_post.h"
#include "xlsx_theme_internal.h"
#include "xlsx_background.h"
#include "xlsx_vba.h"
#include "xlsx_threads.h"

#include "xlsx_post_book.h"
#include "xlsx_post_cells.h"
#include "xlsx_post_images.h"
#include "xlsx_drawing_ids.h"
#include "xlsx_shapes.h"
#include "xlsx_strings_write.h"
#include "xlsx_styles_write.h"
#include "xlsx_post_m78.h"
#include "xlsx_post_sheet.h"
#include "xlsx_carry.h"
#include "xlsx_write_charts.h"
#include "xlsx_write_pivot.h"
#include "xlsx_selectors.h"
#include "xlsx_write_xml.h"
#include "xlsx_xml.h"

#include <KArchiveDirectory>
#include <KArchiveFile>
#include <KZip>

#include <QBuffer>
#include <QDir>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include <algorithm>

#include <functional>

namespace QindaOffice::Calc::IO {

namespace {

// KZip writing truncates the archive, so the post-pass round-trips every
// entry it does not touch (the same full-copy shape as the read-side
// normalizer).
bool readAllEntries(KZip &zip, QHash<QString, QByteArray> *parts)
{
    std::function<void(const KArchiveDirectory *, const QString &)> walk =
        [&](const KArchiveDirectory *dir, const QString &prefix) {
            for (const QString &name : dir->entries()) {
                const KArchiveEntry *entry = dir->entry(name);
                const QString full = prefix.isEmpty() ? name : prefix + QLatin1Char('/') + name;
                if (entry->isDirectory()) {
                    walk(static_cast<const KArchiveDirectory *>(entry), full);
                } else {
                    parts->insert(full, static_cast<const KArchiveFile *>(entry)->data());
                }
            }
        };
    walk(zip.directory(), QString());
    return true;
}

QString relsPathFor(const QString &part)
{
    const int slash = part.lastIndexOf(QLatin1Char('/'));
    return part.left(slash) + QStringLiteral("/_rels") + part.mid(slash)
        + QStringLiteral(".rels");
}

// Inserts `fragment` before the first of the candidates (tag fragments like
// "<legacyDrawing" or "</worksheet>"). Returns false when none exists.
bool insertBeforeFirst(QByteArray *xml, const QStringList &candidates, const QByteArray &fragment)
{
    int earliest = -1;
    for (const QString &candidate : candidates) {
        const int found = xml->indexOf(candidate.toUtf8());
        if (found >= 0 && (earliest < 0 || found < earliest)) {
            earliest = found;
        }
    }
    if (earliest < 0) {
        return false;
    }
    xml->insert(earliest, fragment);
    return true;
}

// The largest id="N" attribute value in a drawing part (+1 for the next one).

} // namespace

bool applyPatchManifest(QByteArray *package, const PatchManifest &requested, QString *error)
{
    // The carry phase consumes primary chart-sheet IDs allocated here, before
    // shapes map their connector endpoints. All other manifest data is shared.
    PatchManifest manifest = requested;
    QHash<QString, QByteArray> parts;
    {
        QBuffer in(package);
        KZip zip(&in);
        if (!zip.open(QIODevice::ReadOnly)) {
            if (error != nullptr) {
                *error = QStringLiteral("post-pass cannot read the package QXlsx wrote");
            }
            return false;
        }
        readAllEntries(zip, &parts);
        zip.close();
    }

    for (const PatchManifest::SheetPatch &patch : manifest.sheets) {
        if (!parts.contains(patch.sheetPart)) {
            if (error != nullptr) {
                *error = QStringLiteral("post-pass: %1 missing from the package")
                             .arg(patch.sheetPart);
            }
            return false;
        }
        // Literal errors and typed formula results (D-069) first, while the
        // sheet is still exactly what QXlsx wrote.
        if (!retypeCells(&parts[patch.sheetPart], patch.cellTypes)) {
            if (error != nullptr) {
                *error = QStringLiteral("post-pass: a cell to retype is missing from %1").arg(patch.sheetPart);
            }
            return false;
        }
        openSheetData(&parts[patch.sheetPart]);
        if (patch.defaultColWidth > 0) {
            // M107 (D-124): Format ▸ Default Width.
            QByteArray &xml = parts[patch.sheetPart];
            if (const qsizetype at = xml.indexOf("<sheetFormatPr "); at >= 0) {
                xml.insert(at + 15, QByteArrayLiteral("defaultColWidth=\"") + QByteArray::number(patch.defaultColWidth, 'g', 10) + QByteArrayLiteral("\" "));
            }
        }
        if (!patch.autoFilterXml.isEmpty()) {
            // Schema order: autoFilter follows sheetData (the optional
            // sheetProtection/scenarios between them are things QXlsx never
            // writes), and </sheetData> is always there.
            if (!insertAfterTag(&parts[patch.sheetPart], QStringLiteral("sheetData"),
                                patch.autoFilterXml)) {
                if (error != nullptr) {
                    *error = QStringLiteral("post-pass: no </sheetData> in %1")
                                 .arg(patch.sheetPart);
                }
                return false;
            }
        }
        // M66 (D-075): cm on dynamic arrays, protection, outline, sheetPr,
        // hyperlinks — after the autoFilter, so sheetProtection lands
        // before it, the way the schema orders them.
        if (!applySheetFeatures(&parts, patch, error)) {
            return false;
        }
        // M78 (D-087): scenarios, conditional formats, validations, print
        // settings, the worksheet's x14 extensions, data-table formulas.
        if (!applyM78SheetPatch(&parts[patch.sheetPart], patch, error)) {
            return false;
        }
        // Frozen panes and the selection cell live inside <sheetView> —
        // QXlsx writes it self-closed, so expand it.
        if (patch.freezeRows != 0 || patch.freezeCols != 0 || !patch.activeCell.isEmpty() || patch.showFormulas
            || patch.tabSelected || !(patch.display == Sheet::Display{})) {
            QByteArray &xml = parts[patch.sheetPart];
            QByteArray view = QByteArrayLiteral("<sheetView showRuler=\"0\" workbookViewId=\"0\"/>");
            if (!xml.contains(view)) {
                if (error != nullptr) {
                    *error = QStringLiteral("post-pass: no stock <sheetView> in %1")
                                 .arg(patch.sheetPart);
                }
                return false;
            }
            QByteArray inner;
            if (patch.freezeRows != 0 || patch.freezeCols != 0) {
                // The pane's top-left cell is the first unfrozen one.
                const QString topLeft = addrText({patch.freezeRows, patch.freezeCols});
                inner = QByteArrayLiteral("<pane xSplit=\"") + QByteArray::number(patch.freezeCols)
                    + QByteArrayLiteral("\" ySplit=\"") + QByteArray::number(patch.freezeRows)
                    + QByteArrayLiteral("\" topLeftCell=\"") + topLeft.toUtf8()
                    + QByteArrayLiteral("\" activePane=\"bottomRight\" state=\"frozen\"/>");
                if (!patch.activeCell.isEmpty()) {
                    inner += QByteArrayLiteral("<selection pane=\"bottomRight\" activeCell=\"")
                        + patch.activeCell.toUtf8() + QByteArrayLiteral("\" sqref=\"")
                        + patch.activeCell.toUtf8() + QByteArrayLiteral("\"/>");
                }
            } else if (!patch.activeCell.isEmpty()) {
                inner = QByteArrayLiteral("<selection activeCell=\"") + patch.activeCell.toUtf8()
                    + QByteArrayLiteral("\" sqref=\"") + patch.activeCell.toUtf8()
                    + QByteArrayLiteral("\"/>");
            }
            xml.replace(view, QByteArrayLiteral("<sheetView")
                                  + (patch.tabSelected ? QByteArrayLiteral(" tabSelected=\"1\"") : QByteArray())
                                  + (patch.showFormulas ? QByteArrayLiteral(" showFormulas=\"1\"") : QByteArray())
                                  + (patch.display.gridLines ? QByteArray() : QByteArrayLiteral(" showGridLines=\"0\""))
                                  + (patch.display.headings ? QByteArray() : QByteArrayLiteral(" showRowColHeaders=\"0\""))
                                  + (patch.display.zeros ? QByteArray() : QByteArrayLiteral(" showZeros=\"0\""))
                                  + QByteArrayLiteral(" view=\"") + sheetViewModeName(patch.display.mode).toUtf8() + '"'
                                  + QByteArrayLiteral(" zoomScale=\"") + QByteArray::number(sheetViewZoom(patch.display.zoom)) + '"'
                                  + QByteArrayLiteral(" zoomScaleNormal=\"") + QByteArray::number(sheetViewZoom(patch.display.normalZoom)) + '"'
                                  + QByteArrayLiteral(" zoomScaleSheetLayoutView=\"") + QByteArray::number(sheetViewZoom(patch.display.pageBreakZoom)) + '"'
                                  + QByteArrayLiteral(" zoomScalePageLayoutView=\"") + QByteArray::number(sheetViewZoom(patch.display.pageLayoutZoom)) + '"'
                                  + (patch.display.ruler ? QByteArray() : QByteArrayLiteral(" showRuler=\"0\""))
                                  + (patch.display.whiteSpace ? QByteArray() : QByteArrayLiteral(" showWhiteSpace=\"0\""))
                                  + QByteArrayLiteral(" workbookViewId=\"0\">")
                                  + inner + QByteArrayLiteral("</sheetView>"));
        }
        if (!patch.commentsPart.isEmpty()) {
            parts.insert(patch.commentsPart, patch.commentsXml);
            const QString relsPath = relsPathFor(patch.sheetPart);
            QByteArray relsXml = parts.value(relsPath);
            // The target is relative to the worksheet part's directory
            // (xl/worksheets) — comments parts live one level up in xl/.
            QString target = patch.commentsPart;
            const int slash = patch.sheetPart.lastIndexOf(QLatin1Char('/'));
            const QString ownerDir = patch.sheetPart.left(slash);
            if (target.startsWith(ownerDir + QLatin1Char('/'))) {
                target = target.mid(ownerDir.size() + 1);
            } else if (ownerDir == QLatin1String("xl/worksheets")
                       && target.startsWith(QLatin1String("xl/"))) {
                target = QStringLiteral("../") + target.mid(3);
            }
            const QString id = appendRelationship(
                &relsXml,
                QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments"),
                target);
            if (id.isEmpty()) {
                if (error != nullptr) {
                    *error = QStringLiteral("post-pass: broken rels part %1").arg(relsPath);
                }
                return false;
            }
            parts.insert(relsPath, relsXml);
            appendContentTypeOverride(&parts[QStringLiteral("[Content_Types].xml")],
                                      QStringLiteral("/") + patch.commentsPart,
                                      QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml"));
            if (!addCommentsVml(&parts, patch, error)) {
                return false;
            }
        }
    }

    // M99 (D-115): the cell formats. QXlsx only numbered them (xf indices);
    // xl/styles.xml is written here from the model — borders per side,
    // gradients, theme colours, half-point sizes — together with the
    // dxf table the conditional formats name (M78, D-087) and the rich
    // strings (their phonetic fonts join the font table first).
    {
        StylesWriter styles(manifest.source.styles, manifest.namedStyles);
        for (const CellStyle &style : manifest.xfStyles) {
            styles.addXf(style);
        }
        if (!manifest.richStrings.isEmpty()
            && !applyRichStrings(&parts[QStringLiteral("xl/sharedStrings.xml")], manifest.richStrings, &styles)) {
            if (error != nullptr) {
                *error = QStringLiteral("post-pass: a rich string is missing from xl/sharedStrings.xml");
            }
            return false;
        }
        parts.insert(QStringLiteral("xl/styles.xml"), styles.xml(manifest.dxfsXml, manifest.tableStylesXml));
    }

    // Workbook-level parts: defined names, calcPr, properties, theme.
    if (!applyWorkbookPatches(&parts, manifest, error)) {
        return false;
    }

    // ---- charts ------------------------------------------------------------
    int chartPartCount = 0;
    int drawingPartCount = 0;
    int tablePartCount = 0;
    for (auto it = parts.constBegin(); it != parts.constEnd(); ++it) {
        if (it.key().startsWith(QLatin1String("xl/charts/chart"))) {
            ++chartPartCount;
        } else if (it.key().startsWith(QLatin1String("xl/drawings/drawing"))
                   && it.key().endsWith(QLatin1String(".xml"))) {
            ++drawingPartCount;
        } else if (it.key().startsWith(QLatin1String("xl/tables/table"))) {
            ++tablePartCount;
        }
    }
    QList<QPair<QString, QString>> tableSources; // written table part → the source part (carry stage)
    for (const PatchManifest::SheetPatch &patch : manifest.sheets) {
        if (!patch.tables.isEmpty()) {
            // One part per table (ids unique workbook-wide), sheet rels and
            // the <tableParts> element (last before </worksheet>).
            const QString relsPath = relsPathFor(patch.sheetPart);
            QByteArray relsXml = parts.value(relsPath);
            QStringList rids;
            for (const PatchManifest::TablePart &table : patch.tables) {
                const QString tablePart = QStringLiteral("xl/tables/table%1.xml").arg(++tablePartCount);
                parts.insert(tablePart, tablePartXml(table, tablePartCount));
                tableSources.append({tablePart, patch.tableSources.value(rids.size())});
                appendContentTypeOverride(
                    &parts[QStringLiteral("[Content_Types].xml")], QStringLiteral("/") + tablePart,
                    QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.table+xml"));
                const QString rid = appendRelationship(
                    &relsXml,
                    QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/table"),
                    QStringLiteral("../tables/")
                        + tablePart.mid(tablePart.lastIndexOf(QLatin1Char('/')) + 1));
                if (rid.isEmpty()) {
                    if (error != nullptr) {
                        *error = QStringLiteral("post-pass: broken rels part %1").arg(relsPath);
                    }
                    return false;
                }
                rids.append(rid);
            }
            parts.insert(relsPath, relsXml);
            QByteArray tablePartsXml = QByteArrayLiteral("<tableParts count=\"")
                + QByteArray::number(rids.size()) + QByteArrayLiteral("\">");
            for (const QString &rid : rids) {
                tablePartsXml += QByteArrayLiteral("<tablePart r:id=\"") + rid.toUtf8()
                    + QByteArrayLiteral("\"/>");
            }
            tablePartsXml += QByteArrayLiteral("</tableParts>");
            if (!insertBeforeAny(&parts[patch.sheetPart], {QStringLiteral("extLst"), QStringLiteral("/worksheet")},
                                 tablePartsXml)) {
                if (error != nullptr) {
                    *error = QStringLiteral("post-pass: no tableParts anchor in %1")
                                 .arg(patch.sheetPart);
                }
                return false;
            }
        }
    }

    QList<QPair<QString, QString>> chartSources; // newly generated chart -> original asset owner
    DrawingIds drawingIds(manifest);
    for (auto &sheet : manifest.sheets) if (sheet.chartSheetNew && !sheet.chartSheetPartXml.isEmpty()) {
        QString drawing;
        if (!ensureDrawingPart(&parts, sheet.sheetPart, &drawingPartCount, &drawing, error)) return false;
        sheet.chartSheetObjectId = drawingIds.take(sheet.sheetPart, parts.value(drawing),
            sheet.chartSheetAnchor.sourceSheet, sheet.chartSheetAnchor.sourceObject, drawingZOrder(sheet.chartSheetAnchor, DrawingObject::Kind::Chart));
    }
    for (const PatchManifest::ChartPatch &patch : manifest.charts) {
        if (!patch.generate) {
            // QXlsx wrote the chart but cannot say "stacked" (its grouping
            // serialization is commented out upstream).
            if (patch.stacked) {
                if (!parts.contains(patch.qxlsxChartPart)) {
                    if (error != nullptr) {
                        *error = QStringLiteral("post-pass: %1 missing").arg(patch.qxlsxChartPart);
                    }
                    return false;
                }
                QByteArray &xml = parts[patch.qxlsxChartPart];
                const QByteArray anchor = QByteArrayLiteral("<c:barDir val=\"col\"/>");
                if (!xml.contains(anchor)) {
                    if (error != nullptr) {
                        *error = QStringLiteral("post-pass: no barDir anchor in %1")
                                     .arg(patch.qxlsxChartPart);
                    }
                    return false;
                }
                xml.replace(anchor, anchor + QByteArrayLiteral("<c:grouping val=\"stacked\"/>"));
            }
            continue;
        }
        // A series-authored chart: a new chart part plus a graphicFrame
        // anchor merged into the sheet's drawing (created when absent).
        const QString chartPart = QStringLiteral("xl/charts/chart%1.xml").arg(++chartPartCount);
        parts.insert(chartPart, patch.partXml.isEmpty() ? chartPartXml(patch.spec) : patch.partXml);
        if (patch.spec.part && !patch.spec.part->sourcePart.isEmpty()) chartSources.append({chartPart, patch.spec.part->sourcePart});
        const auto chartTree = Ooxml::parseXml(parts.value(chartPart));
        const bool extended = chartTree && Chart::Ex::isChart(*chartTree);
        appendContentTypeOverride(
            &parts[QStringLiteral("[Content_Types].xml")], QStringLiteral("/") + chartPart,
            extended ? QStringLiteral("application/vnd.ms-office.chartex+xml") : QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));

        QString drawingPart;
        if (!ensureDrawingPart(&parts, patch.sheetPart, &drawingPartCount, &drawingPart, error)) {
            return false;
        }
        const QString drawingRelsPath = relsPathFor(drawingPart);
        QByteArray drawingRelsXml = parts.value(drawingRelsPath);
        const QString chartRid = appendRelationship(
            &drawingRelsXml,
            extended ? QStringLiteral("http://schemas.microsoft.com/office/2014/relationships/chartEx") : QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart"),
            // Relative to xl/drawings, chart parts live one level up.
            QStringLiteral("../charts/") + chartPart.mid(chartPart.lastIndexOf(QLatin1Char('/')) + 1));
        if (chartRid.isEmpty()) {
            if (error != nullptr) {
                *error = QStringLiteral("post-pass: broken rels part %1").arg(drawingRelsPath);
            }
            return false;
        }
        parts.insert(drawingRelsPath, drawingRelsXml);

        QByteArray &drawingXml = parts[drawingPart];
        const QByteArray frame = graphicFrameAnchorXml(chartRid, drawingIds.take(patch.sheetPart, drawingXml,
            patch.spec.sourceSheet, patch.spec.sourceObject, drawingZOrder(patch.spec, DrawingObject::Kind::Chart)), patch.spec, patch.frame, extended);
        if (!insertBeforeFirst(&drawingXml, {QStringLiteral("</xdr:wsDr>")}, frame)) {
            if (error != nullptr) {
                *error = QStringLiteral("post-pass: malformed drawing %1").arg(drawingPart);
            }
            return false;
        }
    }

    int mediaCount = 0;
    for (auto it = parts.constBegin(); it != parts.constEnd(); ++it) {
        if (it.key().startsWith(QLatin1String("xl/media/"))) {
            ++mediaCount;
        }
    }
    if (!applyImagePatches(&parts, manifest.images, drawingIds, &drawingPartCount, &mediaCount, error)) {
        return false;
    }

    for (const auto &sheet : manifest.sheets)
        if (!writeSheetBackground(&parts, sheet.sheetPart, sheet.background, error)) return false;
    if (!applySelectorDrawings(&parts, manifest, drawingIds, &drawingPartCount, error)) return false;
    if (!applyShapePatches(&parts, manifest.shapes, drawingIds, &drawingPartCount, &mediaCount, error)) return false;

    // M74 (D-083): PivotTables written from the model, before the carry
    // stage copies the source's untouched ones and merges their caches.
    if (!applyPivotParts(&parts, manifest, error)) {
        return false;
    }
    // M66 (D-075, D-068 rule 2): the parts the engine does not model, from
    // the package the workbook came from, wired to the parts written above.
    if (!applyCarry(&parts, manifest, tableSources, &drawingPartCount, error, chartSources)) {
        return false;
    }
    if (!applySelectorParts(&parts, manifest, error)) return false;
    if (!applyThemeResources(&parts, manifest, error)) return false;
    drawingIds.restoreOrder(&parts, manifest);
    if (!writeChartFallbacks(&parts, manifest.warnings, error)) return false;
    if (!applyThreadedComments(&parts, manifest, error)) return false;
    // M114 (D-131): a VBA project whose code changed, written from the model
    // (the carry stage left the source's behind).
    if (!applyVbaProject(&parts, manifest, error)) {
        return false;
    }

    // Deterministic part order: [Content_Types].xml first (the OPC
    // convention), the package relationships next, then by name.
    QStringList names = parts.keys();
    std::sort(names.begin(), names.end(), [](const QString &a, const QString &b) {
        const auto rank = [](const QString &name) {
            return name == QLatin1String("[Content_Types].xml") ? 0 : (name == QLatin1String("_rels/.rels") ? 1 : 2);
        };
        return rank(a) != rank(b) ? rank(a) < rank(b) : a < b;
    });
    QByteArray rewritten;
    {
        QBuffer outBuffer(&rewritten);
        KZip out(&outBuffer);
        if (!out.open(QIODevice::WriteOnly)) {
            if (error != nullptr) {
                *error = QStringLiteral("post-pass cannot build the package");
            }
            return false;
        }
        for (const QString &name : std::as_const(names)) {
            if (!out.writeFile(name, parts.value(name))) {
                if (error != nullptr) {
                    *error = QStringLiteral("post-pass failed writing %1").arg(name);
                }
                return false;
            }
        }
        if (!out.close()) {
            if (error != nullptr) {
                *error = QStringLiteral("post-pass failed finishing the package");
            }
            return false;
        }
    }
    *package = rewritten;
    return true;
}

} // namespace QindaOffice::Calc::IO
