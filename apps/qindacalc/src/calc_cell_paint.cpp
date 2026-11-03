// SPDX-License-Identifier: GPL-3.0-or-later
// Fills and borders (calc_cell_paint.h, M99, D-115).

#include "calc_cell_paint.h"

#include <QHash>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QtMath>

#include <array>
#include <vector>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

// Automatic ink: the document's text colour (the same the grid and the page
// use for text with no colour of its own).
const QColor kAutoInk(0x20, 0x20, 0x28);

bool systemColor(const StyleColor &color)
{
    return color.kind == StyleColor::Kind::Auto || (color.kind == StyleColor::Kind::Indexed && color.index >= 64);
}

// ---- patterns ---------------------------------------------------------------

// Excel's eighteen patterns as 8 x 8 bitmaps (bit 7 = leftmost pixel, set =
// the pattern colour), in ST_PatternType order from mediumGray.
struct PatternBits {
    std::array<quint8, 8> rows;
};

const PatternBits &bitsOf(FillPattern pattern)
{
    static const std::array<PatternBits, kFillPatternCount> table = {{
        {{0, 0, 0, 0, 0, 0, 0, 0}},                                 // none
        {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}},         // solid
        {{0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55}},         // mediumGray (50%)
        {{0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD}},         // darkGray (75%)
        {{0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22}},         // lightGray (25%)
        {{0xFF, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00}},         // darkHorizontal
        {{0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},         // darkVertical
        {{0xCC, 0x66, 0x33, 0x99, 0xCC, 0x66, 0x33, 0x99}},         // darkDown
        {{0x33, 0x66, 0xCC, 0x99, 0x33, 0x66, 0xCC, 0x99}},         // darkUp
        {{0x99, 0x66, 0x66, 0x99, 0x99, 0x66, 0x66, 0x99}},         // darkGrid (diagonal crosshatch)
        {{0xBB, 0x77, 0xEE, 0xDD, 0xBB, 0x77, 0xEE, 0xDD}},         // darkTrellis (thick diagonal crosshatch)
        {{0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00}},         // lightHorizontal
        {{0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA}},         // lightVertical
        {{0x88, 0x44, 0x22, 0x11, 0x88, 0x44, 0x22, 0x11}},         // lightDown
        {{0x11, 0x22, 0x44, 0x88, 0x11, 0x22, 0x44, 0x88}},         // lightUp
        {{0xFF, 0x88, 0x88, 0x88, 0xFF, 0x88, 0x88, 0x88}},         // lightGrid (thin horizontal crosshatch)
        {{0x82, 0x44, 0x28, 0x10, 0x28, 0x44, 0x82, 0x01}},         // lightTrellis (thin diagonal crosshatch)
        {{0x88, 0x00, 0x22, 0x00, 0x88, 0x00, 0x22, 0x00}},         // gray125 (12.5%)
        {{0x88, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00}},         // gray0625 (6.25%)
    }};
    return table.at(size_t(pattern));
}

// The pattern as a tile: the ink where its bits are set, transparent elsewhere.
const QImage &tileOf(FillPattern pattern, const QColor &ink)
{
    thread_local QHash<quint64, QImage> cache;
    const quint64 key = (quint64(pattern) << 32) | quint64(ink.rgba());
    auto found = cache.find(key);
    if (found == cache.end()) {
        QImage tile(8, 8, QImage::Format_ARGB32_Premultiplied);
        tile.fill(Qt::transparent);
        const PatternBits &bits = bitsOf(pattern);
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                if ((bits.rows.at(size_t(y)) >> (7 - x)) & 1) {
                    tile.setPixelColor(x, y, ink);
                }
            }
        }
        found = cache.insert(key, tile);
    }
    return found.value();
}

QColor lerp(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
}

QColor grey(const QColor &c)
{
    const int g = qGray(c.rgb());
    return QColor(g, g, g);
}

// The colour at `position` of the stops (sorted by position).
QColor colourAt(const QList<GradientStop> &stops, qreal position, bool colour)
{
    const auto shown = [colour](const StyleColor &c) { return colour ? toQColor(c) : grey(toQColor(c)); };
    if (stops.isEmpty()) {
        return Qt::white;
    }
    if (position <= stops.first().position) {
        return shown(stops.first().color);
    }
    for (qsizetype i = 1; i < stops.size(); ++i) {
        if (position <= stops.at(i).position) {
            const qreal span = stops.at(i).position - stops.at(i - 1).position;
            const qreal t = span > 0 ? (position - stops.at(i - 1).position) / span : 1.0;
            return lerp(shown(stops.at(i - 1).color), shown(stops.at(i).color), t);
        }
    }
    return shown(stops.last().color);
}

void paintGradient(QPainter &p, const QRectF &rect, const GradientFill &gradient, bool colour)
{
    QList<GradientStop> stops = gradient.stops;
    std::sort(stops.begin(), stops.end(), [](const GradientStop &a, const GradientStop &b) { return a.position < b.position; });
    if (!gradient.path) {
        // Excel's degree runs clockwise from left-to-right; the line spans
        // the rectangle's projection onto its direction, centred on it.
        const qreal angle = qDegreesToRadians(gradient.degree);
        const QPointF direction(qCos(angle), qSin(angle));
        const qreal length = qAbs(rect.width() * direction.x()) + qAbs(rect.height() * direction.y());
        const QPointF half = direction * (length / 2);
        QLinearGradient fill(rect.center() - half, rect.center() + half);
        for (const GradientStop &stop : std::as_const(stops)) {
            fill.setColorAt(qBound<qreal>(0, stop.position, 1), colour ? toQColor(stop.color) : grey(toQColor(stop.color)));
        }
        p.fillRect(rect, fill);
        return;
    }
    // A path gradient grows from the rectangle left … right x top … bottom
    // (fractions of the cell) out to the cell's edges: nested rectangles,
    // outermost first, each in the colour of its distance.
    const QRectF focus(rect.left() + gradient.left * rect.width(), rect.top() + gradient.top * rect.height(),
                       qMax<qreal>(0, (gradient.right - gradient.left) * rect.width()),
                       qMax<qreal>(0, (gradient.bottom - gradient.top) * rect.height()));
    constexpr int kSteps = 48;
    for (int step = 0; step <= kSteps; ++step) {
        const qreal t = qreal(step) / kSteps; // 0: the cell's edge, 1: the focus
        const QRectF at(rect.left() + (focus.left() - rect.left()) * t, rect.top() + (focus.top() - rect.top()) * t,
                        rect.width() + (focus.width() - rect.width()) * t,
                        rect.height() + (focus.height() - rect.height()) * t);
        p.fillRect(at, colourAt(stops, 1.0 - t, colour));
    }
}

// ---- lines ------------------------------------------------------------------

struct LineLook {
    int width = 1;            // in units
    std::vector<qreal> dash;  // on/off lengths in pen widths; empty: solid
    bool doubled = false;
};

LineLook lookOf(BorderStyle style)
{
    switch (style) {
    case BorderStyle::Thin:
        return {1, {}, false};
    case BorderStyle::Hair:
    case BorderStyle::Dotted:
        return {1, {1, 1}, false};
    case BorderStyle::Dashed:
        return {1, {3, 1}, false};
    case BorderStyle::DashDot:
        return {1, {3, 1, 1, 1}, false};
    case BorderStyle::DashDotDot:
        return {1, {3, 1, 1, 1, 1, 1}, false};
    case BorderStyle::Medium:
        return {2, {}, false};
    case BorderStyle::MediumDashed:
        return {2, {3, 1}, false};
    case BorderStyle::MediumDashDot:
    case BorderStyle::SlantDashDot:
        return {2, {3, 1, 1, 1}, false};
    case BorderStyle::MediumDashDotDot:
        return {2, {3, 1, 1, 1, 1, 1}, false};
    case BorderStyle::Thick:
        return {3, {}, false};
    case BorderStyle::Double:
        return {3, {}, true};
    case BorderStyle::None:
        break;
    }
    return {1, {}, false};
}

// One edge: the line `coordinate` (y for a horizontal edge, x for a vertical
// one) from `from` to `to` along it. A line of w units covers the w pixels
// from coordinate - (w-1)/2, so a thin line is the pixel the grid line is;
// it runs w/2 units past each end so the lines of a corner meet. `inside`
// (the leading edge of a pane, where the header or the other pane covers
// the grid line's own pixel) starts the line one unit within the cell so
// every pixel of it shows.
void drawLine(QPainter &p, bool horizontal, qreal coordinate, qreal from, qreal to, const BorderEdge &edge,
              const QColor &color, qreal unit, bool inside)
{
    const LineLook look = lookOf(edge.style);
    const qreal width = look.width * unit;
    const qreal start = inside ? coordinate + unit : coordinate - ((look.width - 1) / 2) * unit;
    from -= (look.width / 2) * unit;
    to += (look.width / 2) * unit;
    const auto rectOf = [&](qreal offset, qreal thickness) {
        return horizontal ? QRectF(from, start + offset, to - from, thickness) : QRectF(start + offset, from, thickness, to - from);
    };
    if (look.doubled) {
        p.fillRect(rectOf(0, unit), color);
        p.fillRect(rectOf(2 * unit, unit), color);
        return;
    }
    if (look.dash.empty()) {
        p.fillRect(rectOf(0, width), color);
        return;
    }
    QPen pen(color, width);
    pen.setCapStyle(Qt::FlatCap);
    pen.setDashPattern(QList<qreal>(look.dash.begin(), look.dash.end()));
    p.save();
    p.setPen(pen);
    const qreal middle = start + width / 2;
    if (horizontal) {
        p.drawLine(QPointF(from, middle), QPointF(to, middle));
    } else {
        p.drawLine(QPointF(middle, from), QPointF(middle, to));
    }
    p.restore();
}

QColor edgeColor(const BorderEdge &edge, bool colour)
{
    if (!colour || !edge.color.has_value() || systemColor(*edge.color)) {
        return kAutoInk;
    }
    return toQColor(*edge.color);
}

} // namespace

QColor toQColor(const StyleColor &color)
{
    return QColor(color.r, color.g, color.b);
}

QColor toQColor(const Rgb &color)
{
    return QColor(color.r, color.g, color.b);
}

void paintCellFill(QPainter &p, const QRectF &rect, const CellStyle &style, qreal unit, bool colour)
{
    if (style.gradient.has_value()) {
        paintGradient(p, rect, *style.gradient, colour);
        return;
    }
    if (style.pattern == FillPattern::Solid || style.pattern == FillPattern::None) {
        if (colour && style.bg.has_value() && !systemColor(*style.bg)) {
            p.fillRect(rect, toQColor(*style.bg));
        }
        return;
    }
    // A pattern: the pattern colour over the paper under it (automatic
    // colours are black ink on white paper).
    QColor ink = style.bg.has_value() && !systemColor(*style.bg) ? toQColor(*style.bg) : QColor(Qt::black);
    QColor paper = style.patternBg.has_value() && !systemColor(*style.patternBg) ? toQColor(*style.patternBg) : QColor(Qt::white);
    if (!colour) {
        ink = grey(ink);
        paper = grey(paper);
    }
    p.fillRect(rect, paper);
    QBrush brush(tileOf(style.pattern, ink));
    brush.setTransform(QTransform::fromScale(unit, unit));
    p.save();
    p.setBrushOrigin(rect.topLeft());
    p.setClipRect(rect, Qt::IntersectClip);
    p.fillRect(rect, brush);
    p.restore();
}

const BorderEdge *winningEdge(const BorderEdge &own, const BorderEdge *other, bool ownIsLater, bool *ownWins)
{
    const bool mine = own.visible();
    const bool theirs = other != nullptr && other->visible();
    *ownWins = false;
    if (!mine && !theirs) {
        return nullptr;
    }
    if (mine && !theirs) {
        *ownWins = true;
        return &own;
    }
    if (!mine) {
        return other;
    }
    const double a = borderWeight(own.style);
    const double b = borderWeight(other->style);
    *ownWins = a > b || (a == b && ownIsLater);
    return *ownWins ? &own : other;
}

void paintCellBorders(QPainter &p, const QRectF &rect, qint32 row, qint32 col, const StyleAt &styleAt,
                      const SameBlock &sameBlock, qreal unit, bool colour, int forceSides)
{
    const CellStyle *self = styleAt(row, col);
    const auto neighbour = [&](qint32 r, qint32 c) -> const CellStyle * {
        return r < 0 || c < 0 || (sameBlock && sameBlock(row, col, r, c)) ? nullptr : styleAt(r, c);
    };
    const auto blocked = [&](qint32 r, qint32 c) { return sameBlock && sameBlock(row, col, r, c); };
    const BorderEdge none;
    struct Side {
        qint32 dr;
        qint32 dc;
        bool horizontal;
        bool later; // the neighbour is before this cell (this cell is the later one)
    };
    const Side sides[] = {{-1, 0, true, true}, {0, -1, false, true}, {1, 0, true, false}, {0, 1, false, false}};
    int sideBit = 0;
    for (const Side &side : sides) {
        const bool forced = (forceSides & (1 << sideBit++)) != 0;
        const qint32 r = row + side.dr;
        const qint32 c = col + side.dc;
        if (blocked(r, c)) {
            continue;
        }
        const CellStyle *other = neighbour(r, c);
        const BorderEdge &own = self == nullptr ? none
            : side.dr < 0                       ? self->borders.top
            : side.dc < 0                       ? self->borders.left
            : side.dr > 0                       ? self->borders.bottom
                                                : self->borders.right;
        const BorderEdge *facing = other == nullptr ? nullptr
            : side.dr < 0                           ? &other->borders.bottom
            : side.dc < 0                           ? &other->borders.right
            : side.dr > 0                           ? &other->borders.top
                                                    : &other->borders.left;
        bool ownWins = false;
        const BorderEdge *line = winningEdge(own, facing, side.later, &ownWins);
        // A shared edge is drawn once, from the side of the cell that wins
        // it: ties go to the later cell, so a leading edge (top, left) wins
        // ties here and a trailing one (bottom, right) does not.
        if (line == nullptr || (!ownWins && !forced)) {
            continue;
        }
        // AGENT-GUARD: a forced LEADING edge (top, left) is drawn inside the
        // cell. On the sheet the pixel of the grid line there belongs to the
        // row or column header, which paints over it: a border on column A or
        // row 1 would not show at all (a thick one only by a third). A forced
        // trailing edge stays on the grid line: the pane's clip ends there,
        // and the pane beyond it draws the shared edge from its own side.
        const bool inside = forced && side.later;
        if (side.horizontal) {
            const qreal y = side.dr < 0 ? rect.top() : rect.bottom();
            drawLine(p, true, y, rect.left(), rect.right() + unit, *line, edgeColor(*line, colour), unit, inside);
        } else {
            const qreal x = side.dc < 0 ? rect.left() : rect.right();
            drawLine(p, false, x, rect.top(), rect.bottom() + unit, *line, edgeColor(*line, colour), unit, inside);
        }
    }
}

void paintCellDiagonals(QPainter &p, const QRectF &rect, const CellStyle &style, qreal unit, bool colour)
{
    const CellBorders &b = style.borders;
    if (!b.diagonal.visible() || (!b.diagonalUp && !b.diagonalDown)) {
        return;
    }
    const LineLook look = lookOf(b.diagonal.style);
    QPen pen(edgeColor(b.diagonal, colour), look.width * unit);
    pen.setCapStyle(Qt::FlatCap);
    if (!look.dash.empty()) {
        pen.setDashPattern(QList<qreal>(look.dash.begin(), look.dash.end()));
    }
    p.save();
    p.setClipRect(rect, Qt::IntersectClip);
    p.setPen(pen);
    p.setRenderHint(QPainter::Antialiasing, true);
    if (b.diagonalDown) {
        p.drawLine(rect.topLeft(), rect.bottomRight());
    }
    if (b.diagonalUp) {
        p.drawLine(rect.bottomLeft(), rect.topRight());
    }
    p.restore();
}

} // namespace QindaOffice::Apps::QindaCalc
