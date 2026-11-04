// SPDX-License-Identifier: GPL-3.0-or-later
// Format Cells: applying what the user touched (calc_format_cells.h, M107,
// D-124) — formats, borders and merging, one undo step.

#include "calc_format_cells.h"

#include "calc_cell_styles.h"
#include "calc_format_internal.h"
#include "calc_host.h"
#include "number_format.h"

#include "sheet.h"

#include <QUndoStack>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace FormatCells;

namespace {

std::optional<GradientFill> gradientFrom(const QVariantMap &map, const QVector<Rgb> &palette)
{
    if (map.isEmpty()) {
        return std::nullopt;
    }
    GradientFill gradient;
    gradient.path = map.value(QStringLiteral("path")).toBool();
    gradient.degree = map.value(QStringLiteral("degree")).toDouble();
    gradient.left = map.value(QStringLiteral("left")).toDouble();
    gradient.right = map.value(QStringLiteral("right")).toDouble();
    gradient.top = map.value(QStringLiteral("top")).toDouble();
    gradient.bottom = map.value(QStringLiteral("bottom")).toDouble();
    for (const QVariant &entry : map.value(QStringLiteral("stops")).toList()) {
        const QVariantMap stop = entry.toMap();
        const std::optional<StyleColor> color = colorFrom(stop.value(QStringLiteral("color")), palette);
        gradient.stops.append(GradientStop{stop.value(QStringLiteral("position")).toDouble(), color.value_or(StyleColor(Rgb{255, 255, 255}))});
    }
    return gradient.stops.size() >= 2 ? std::optional<GradientFill>(gradient) : std::nullopt;
}

} // namespace

namespace FormatCells {

void applyFields(CellStyle *s, const QVariantMap &changes, const QVector<Rgb> &palette)
{
    const auto has = [&changes](const char *key) { return changes.contains(QString::fromLatin1(key)); };
    const bool fillTouched = has("fill") || has("pattern") || has("patternColor") || has("gradient");
    if (has("numberFormat")) {
        s->numberFormat = changes.value(QStringLiteral("numberFormat")).toString();
    }
    if (has("halign")) {
        s->alignment = qBound(0, changes.value(QStringLiteral("halign")).toInt(), kAlignDistributed);
    }
    if (has("valign")) {
        s->vAlign = qBound(0, changes.value(QStringLiteral("valign")).toInt(), kVAlignDistributed);
    }
    if (has("indent")) {
        s->indent = qBound(0, changes.value(QStringLiteral("indent")).toInt(), 250);
    }
    if (has("rotation")) {
        const int degrees = changes.value(QStringLiteral("rotation")).toInt();
        s->rotation = degrees == kRotationStacked ? kRotationStacked : qBound(0, degrees, 180);
    }
    if (has("wrap")) {
        s->wrap = changes.value(QStringLiteral("wrap")).toBool();
        if (s->wrap) {
            s->shrinkToFit = false; // Excel keeps the two apart
        }
    }
    if (has("shrink")) {
        s->shrinkToFit = changes.value(QStringLiteral("shrink")).toBool();
        if (s->shrinkToFit) {
            s->wrap = false;
        }
    }
    if (has("direction")) {
        s->readingOrder = qBound(0, changes.value(QStringLiteral("direction")).toInt(), 2);
    }
    if ((has("halign") || has("indent")) && s->indent > 0 && s->alignment != kAlignLeft && s->alignment != kAlignRight
        && s->alignment != kAlignDistributed) {
        s->indent = 0; // an indent belongs to Left, Right and Distributed
    }
    if (has("fontFamily")) {
        s->fontFamily = changes.value(QStringLiteral("fontFamily")).toString();
    }
    if (has("fontSize") && changes.value(QStringLiteral("fontSize")).toDouble() > 0) {
        // (0 is the selection's "no size of its own" in a dialog draft, never a size to write)
        s->fontSize = qBound(1.0, changes.value(QStringLiteral("fontSize")).toDouble(), 409.0);
    }
    if (has("bold")) {
        s->bold = changes.value(QStringLiteral("bold")).toBool();
    }
    if (has("italic")) {
        s->italic = changes.value(QStringLiteral("italic")).toBool();
    }
    if (has("underline")) {
        s->underline = Underline(Underline::Kind(qBound(0, changes.value(QStringLiteral("underline")).toInt(), 4)));
    }
    if (has("strike")) {
        s->strikeout = changes.value(QStringLiteral("strike")).toBool();
    }
    if (has("script")) {
        s->script = FontScript(qBound(0, changes.value(QStringLiteral("script")).toInt(), 2));
    }
    if (has("fontColor")) {
        s->fg = colorFrom(changes.value(QStringLiteral("fontColor")), palette);
        if (s->fg && s->fg->kind == StyleColor::Kind::Auto) {
            s->fg.reset(); // automatic is the absence of a colour
        }
    }
    if (fillTouched) {
        const bool patterned = !s->gradient && s->pattern != FillPattern::Solid && s->pattern != FillPattern::None;
        std::optional<StyleColor> fill = patterned ? s->patternBg : s->bg;
        std::optional<StyleColor> ink = patterned ? s->bg : std::nullopt;
        FillPattern pattern = s->pattern == FillPattern::None ? FillPattern::Solid : s->pattern;
        if (has("fill")) {
            fill = colorFrom(changes.value(QStringLiteral("fill")), palette);
        }
        if (has("patternColor")) {
            ink = colorFrom(changes.value(QStringLiteral("patternColor")), palette);
        }
        if (has("pattern")) {
            pattern = FillPattern(qBound(1, changes.value(QStringLiteral("pattern")).toInt(), kFillPatternCount - 1));
        }
        if (has("gradient") && !changes.value(QStringLiteral("gradient")).toMap().isEmpty()) {
            s->gradient = gradientFrom(changes.value(QStringLiteral("gradient")).toMap(), palette);
            s->bg.reset();
            s->patternBg.reset();
            s->pattern = FillPattern::Solid;
        } else {
            s->gradient.reset(); // a colour, a pattern or No Color replaces a gradient
            s->pattern = pattern;
            if (pattern == FillPattern::Solid) {
                s->bg = fill;
                s->patternBg.reset();
            } else {
                s->patternBg = fill;
                s->bg = ink;
            }
        }
    }
    if (has("locked")) {
        s->locked = changes.value(QStringLiteral("locked")).toBool();
    }
    if (has("hidden")) {
        s->hiddenFormula = changes.value(QStringLiteral("hidden")).toBool();
    }
}

} // namespace FormatCells

QString CalcFormatCells::apply(const QVariantMap &changes)
{
    SpreadsheetDocument *doc = m_host->m_document;
    const Workbook &book = *doc->workbook();
    const QVector<Rgb> palette = paletteOf(book);
    const CellRange range = m_host->selection();
    if (!m_styleMode && (!range.isValid() || changes.isEmpty())) {
        return {};
    }
    const auto has = [&changes](const char *key) { return changes.contains(QString::fromLatin1(key)); };
    if (has("numberFormat")) {
        const QString problem = NumberFormat(changes.value(QStringLiteral("numberFormat")).toString()).problem();
        if (!problem.isEmpty()) {
            return problem;
        }
    }

    // ---- the format fields ----
    const bool fillTouched = has("fill") || has("pattern") || has("patternColor") || has("gradient");
    const bool styleTouched = has("numberFormat") || has("halign") || has("valign") || has("indent") || has("rotation") || has("wrap")
        || has("shrink") || has("direction") || has("fontFamily") || has("fontSize") || has("bold") || has("italic") || has("underline")
        || has("strike") || has("script") || has("fontColor") || fillTouched || has("locked") || has("hidden");
    const StyleEditFn edit = [&](CellStyle *s, qint32, qint32) { applyFields(s, changes, palette); };

    // ---- the lines ----
    BorderPlan plan;
    bool bordersTouched = false;
    const QVariantMap borders = changes.value(QStringLiteral("borders")).toMap();
    const auto edgeOf = [&](const char *key, std::optional<BorderEdge> *target) {
        if (borders.contains(QString::fromLatin1(key))) {
            *target = edgeFrom(borders.value(QString::fromLatin1(key)).toMap(), palette);
            bordersTouched = true;
        }
    };
    edgeOf("left", &plan.left);
    edgeOf("right", &plan.right);
    edgeOf("top", &plan.top);
    edgeOf("bottom", &plan.bottom);
    edgeOf("insideV", &plan.insideVertical);
    edgeOf("insideH", &plan.insideHorizontal);
    edgeOf("diagUp", &plan.diagonalUp);
    edgeOf("diagDown", &plan.diagonalDown);

    // ---- merging ----
    const bool mergeTouched = has("merge");
    const bool merge = changes.value(QStringLiteral("merge")).toBool();

    // A cell style's own format (the style dialog's Format…): the fields and the lines go onto
    // that one format, which the dialog takes back; nothing is undoable here.
    if (m_styleMode) {
        applyFields(&m_styleFormat, changes, palette);
        const auto lay = [&](const std::optional<BorderEdge> &edge, BorderEdge *target) {
            if (edge.has_value()) {
                *target = *edge;
            }
        };
        lay(plan.left, &m_styleFormat.borders.left);
        lay(plan.right, &m_styleFormat.borders.right);
        lay(plan.top, &m_styleFormat.borders.top);
        lay(plan.bottom, &m_styleFormat.borders.bottom);
        for (const auto &[edge, up] : {std::pair{plan.diagonalUp, true}, std::pair{plan.diagonalDown, false}}) {
            if (edge.has_value()) {
                (up ? m_styleFormat.borders.diagonalUp : m_styleFormat.borders.diagonalDown) = edge->visible();
                if (edge->visible()) {
                    m_styleFormat.borders.diagonal = *edge;
                } else if (!m_styleFormat.borders.diagonalUp && !m_styleFormat.borders.diagonalDown) {
                    m_styleFormat.borders.diagonal = BorderEdge();
                }
            }
        }
        m_cellStyles->setDraftFormat(m_styleFormat);
        return {};
    }

    // The guards first, so a refusal leaves nothing half done.
    const SheetProtection &protection = book.sheetAt(doc->activeSheet()).protection();
    if (doc->refuseOnProtectedSheet(has("locked") || has("hidden"), tr("lock or unlock cells"))
        || (protection.enabled && protection.formatCells && doc->refuseLockedCells(range, false))
        || (mergeTouched && doc->refuseStructureChange())) {
        return {};
    }
    const int steps = (styleTouched ? 1 : 0) + (bordersTouched ? 1 : 0) + (mergeTouched ? 1 : 0);
    if (steps == 0) {
        return {};
    }
    const QString text = tr("Format cells");
    if (steps > 1) {
        doc->undoStack()->beginMacro(text);
    }
    if (styleTouched) {
        doc->editFormats(range, lineKind(), edit, text, has("locked") || has("hidden"));
    }
    if (bordersTouched) {
        doc->applyBorders(range, plan, text);
    }
    if (mergeTouched) {
        if (merge) {
            doc->mergeCells(range);
        } else {
            QList<CellAddr> anchors;
            for (const CellRange &existing : book.sheetAt(doc->activeSheet()).merges()) {
                if (range.contains(existing.topLeft) || range.contains(existing.bottomRight)) {
                    anchors.append(existing.topLeft);
                }
            }
            for (const CellAddr &anchor : std::as_const(anchors)) {
                doc->unmergeCells(anchor);
            }
        }
    }
    if (steps > 1) {
        doc->undoStack()->endMacro();
    }
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
    return {};
}

} // namespace QindaOffice::Apps::QindaCalc
