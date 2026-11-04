// SPDX-License-Identifier: GPL-3.0-or-later
// The painter's shared helpers (chart_paint_internal.h; M105, D-122):
// the environment (text sizes, number formats), pens, brushes and shapes,
// text, series colours, axis scales and display units.

#include "chart_paint_internal.h"

#include <QFontMetricsF>
#include <QGuiApplication>
#include <QLinearGradient>
#include <QRadialGradient>

#include <algorithm>
#include <cmath>

namespace QindaOffice::Chart::Paint {

QString Env::format(double value, const QString &code) const
{
    if (o != nullptr && o->formatter) {
        return o->formatter(value, code);
    }
    return basicFormat(value, code);
}

QFont Env::font(const TextStyle &style, qreal defaultPoints, bool defaultBold) const
{
    qreal points = style.size;
    if (points <= 0) {
        points = m != nullptr && m->text.size > 0 ? m->text.size * defaultPoints / 10.0 : defaultPoints;
    }
    QFont f;
    const QString chosen = !style.family.isEmpty() ? style.family
        : (m != nullptr && !m->text.family.isEmpty() ? m->text.family : QString());
    if (!family.isEmpty()) {
        f.setFamily(family);
    } else if (!chosen.isEmpty()) {
        f.setFamily(chosen);
    }
    f.setPixelSize(qMax(1, int(std::lround(points * px))));
    const int bold = style.bold >= 0 ? style.bold : (m != nullptr && m->text.bold >= 0 ? m->text.bold : (defaultBold ? 1 : 0));
    f.setBold(bold == 1);
    const int italic = style.italic >= 0 ? style.italic : (m != nullptr && m->text.italic >= 0 ? m->text.italic : 0);
    f.setItalic(italic == 1);
    f.setUnderline(!style.underline.isEmpty() && style.underline != u"none");
    return f;
}

QColor Env::textColor(const TextStyle &style, const QColor &fallback) const
{
    if (style.color.isValid()) {
        return style.color;
    }
    if (m != nullptr && m->text.color.isValid()) {
        return m->text.color;
    }
    return fallback;
}

// ---- pens, brushes -------------------------------------------------------------------

QPen penOf(const Env &env, const Stroke &stroke, const QColor &autoColor, qreal autoWidthPoints)
{
    if (stroke.kind == Stroke::Kind::None) {
        return Qt::NoPen;
    }
    const QColor color = stroke.kind == Stroke::Kind::Solid && stroke.color.isValid() ? stroke.color : autoColor;
    if (!color.isValid()) {
        return Qt::NoPen;
    }
    const qreal width = env.pt(stroke.width >= 0 ? stroke.width : autoWidthPoints);
    QPen pen(color, qMax<qreal>(width, 0.5));
    pen.setStyle(stroke.dash);
    pen.setCapStyle(stroke.cap == Qt::FlatCap && stroke.dash == Qt::SolidLine ? Qt::RoundCap : stroke.cap);
    pen.setJoinStyle(stroke.join);
    return pen;
}

QBrush brushOf(const Env &env, const Fill &fill, const QColor &autoColor, const QRectF &box)
{
    Q_UNUSED(env)
    switch (fill.kind) {
    case Fill::Kind::None:
        return Qt::NoBrush;
    case Fill::Kind::Solid:
        return fill.color.isValid() ? QBrush(fill.color) : QBrush(autoColor);
    case Fill::Kind::Gradient: {
        if (fill.stops.isEmpty()) {
            return QBrush(autoColor);
        }
        if (fill.path) {
            QRadialGradient g(box.center(), qMax(box.width(), box.height()) / 2);
            for (const GradientStop &s : fill.stops) {
                g.setColorAt(qBound(0.0, s.position, 1.0), s.color);
            }
            return QBrush(g);
        }
        // a:lin ang is clockwise from the x axis; the gradient runs along it.
        const qreal radians = qDegreesToRadians(fill.angle);
        const QPointF centre = box.center();
        const QPointF half(std::cos(radians) * box.width() / 2, std::sin(radians) * box.height() / 2);
        QLinearGradient g(centre - half, centre + half);
        for (const GradientStop &s : fill.stops) {
            g.setColorAt(qBound(0.0, s.position, 1.0), s.color);
        }
        return QBrush(g);
    }
    case Fill::Kind::Pattern: {
        const QColor fg = fill.color.isValid() ? fill.color : autoColor;
        Qt::BrushStyle style = Qt::Dense4Pattern;
        if (fill.preset.contains(QLatin1String("Diag"))) {
            style = fill.preset.contains(QLatin1String("dn")) || fill.preset.contains(QLatin1String("Dn")) ? Qt::BDiagPattern : Qt::FDiagPattern;
        } else if (fill.preset.contains(QLatin1String("Horz"))) {
            style = Qt::HorPattern;
        } else if (fill.preset.contains(QLatin1String("Vert"))) {
            style = Qt::VerPattern;
        } else if (fill.preset.contains(QLatin1String("Cross")) || fill.preset.contains(QLatin1String("Grid"))) {
            style = Qt::CrossPattern;
        } else if (fill.preset.startsWith(QLatin1String("pct"))) {
            const int pct = fill.preset.mid(3).toInt();
            style = pct <= 10 ? Qt::Dense7Pattern : pct <= 25 ? Qt::Dense6Pattern : pct <= 50 ? Qt::Dense4Pattern : Qt::Dense2Pattern;
        }
        return QBrush(fg, style);
    }
    case Fill::Kind::Picture:
        return QBrush(autoColor); // a picture fill is drawn as the automatic colour (documented)
    case Fill::Kind::Auto:
        break;
    }
    return autoColor.isValid() ? QBrush(autoColor) : QBrush(Qt::NoBrush);
}

void drawShape(const Env &env, const QPainterPath &path, const ShapeFormat &shape, const QColor &autoFill,
               const QColor &autoLine, qreal autoLineWidthPoints)
{
    env.p->save();
    env.p->setBrush(brushOf(env, shape.fill, autoFill, path.boundingRect()));
    env.p->setPen(penOf(env, shape.line, autoLine, autoLineWidthPoints));
    env.p->drawPath(path);
    env.p->restore();
}

void drawShape(const Env &env, const QRectF &rect, const ShapeFormat &shape, const QColor &autoFill, const QColor &autoLine,
               qreal autoLineWidthPoints)
{
    QPainterPath path;
    path.addRect(rect);
    drawShape(env, path, shape, autoFill, autoLine, autoLineWidthPoints);
}

// ---- text ----------------------------------------------------------------------------

QSizeF textSize(const QString &text, const QFont &font)
{
    const QFontMetricsF metrics(font);
    qreal width = 0;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        width = qMax(width, metrics.horizontalAdvance(line));
    }
    return {width, metrics.lineSpacing() * lines.size()};
}

void drawText(const Env &env, const QRectF &box, const QString &text, const QFont &font, const QColor &color, int flags,
              qreal rotation)
{
    env.p->save();
    env.p->setFont(font);
    env.p->setPen(color);
    if (rotation != 0) {
        env.p->translate(box.center());
        env.p->rotate(rotation);
        env.p->translate(-box.center());
    }
    env.p->drawText(box, flags, text);
    env.p->restore();
}

// ---- colours -------------------------------------------------------------------------

} // namespace QindaOffice::Chart::Paint

namespace QindaOffice::Chart {

QColor automaticSeriesColor(const Model &model, int index)
{
    static const QList<QColor> office{QColor(0x44, 0x72, 0xC4), QColor(0xED, 0x7D, 0x31), QColor(0xA5, 0xA5, 0xA5),
                                      QColor(0xFF, 0xC0, 0x00), QColor(0x5B, 0x9B, 0xD5), QColor(0x70, 0xAD, 0x47)};
    const QList<QColor> &palette = model.palette.size() >= 6 && model.palette.first().isValid() ? model.palette : office;
    QColor color = palette.at(index % palette.size());
    const int round = index / int(palette.size());
    if (round == 0) {
        return color;
    }
    // Excel's colourful palette repeats the accents darker, then lighter.
    float h = 0, s = 0, l = 0;
    color.getHslF(&h, &s, &l);
    static const float lumMod[] = {0.6f, 0.8f, 0.4f, 0.5f};
    static const float lumOff[] = {0.0f, 0.2f, 0.6f, 0.0f};
    const int variant = (round - 1) % 4;
    l = qBound(0.0f, l * lumMod[variant] + lumOff[variant], 1.0f);
    return QColor::fromHslF(h < 0 ? 0 : h, s, l);
}

QColor seriesColor(const Model &model, int index)
{
    if (index < 0 || index >= model.series.size()) {
        return automaticSeriesColor(model, qMax(0, index));
    }
    const Series &series = model.series.at(index);
    if (series.shape.fill.kind == Fill::Kind::Solid && series.shape.fill.color.isValid()) {
        return series.shape.fill.color;
    }
    if (series.shape.fill.kind == Fill::Kind::Gradient && !series.shape.fill.stops.isEmpty()) {
        return series.shape.fill.stops.first().color;
    }
    if (series.shape.line.kind == Stroke::Kind::Solid && series.shape.line.color.isValid()) {
        return series.shape.line.color;
    }
    return automaticSeriesColor(model, index);
}

} // namespace QindaOffice::Chart

namespace QindaOffice::Chart::Paint {

SeriesLook lookOf(const Env &env, int s)
{
    const Model &m = *env.m;
    const Series &series = m.series.at(s);
    SeriesLook look;
    const PlotKind kind = m.plots.value(series.plot).kind;
    const QColor automatic = automaticSeriesColor(m, s);
    const bool lineKind = kind == PlotKind::Line || kind == PlotKind::Scatter || kind == PlotKind::Stock
        || (kind == PlotKind::Radar && m.plots.value(series.plot).radarStyle != u"filled");
    if (lineKind) {
        look.fill = automatic;
        look.filled = false;
        look.stroked = series.shape.line.kind != Stroke::Kind::None;
        look.line = series.shape.line.kind == Stroke::Kind::Solid && series.shape.line.color.isValid() ? series.shape.line.color : automatic;
        look.lineWidth = series.shape.line.width >= 0 ? series.shape.line.width : 2.25;
        look.dash = series.shape.line.dash;
        if (series.shape.fill.kind == Fill::Kind::Solid && series.shape.fill.color.isValid() && series.shape.line.kind == Stroke::Kind::Auto) {
            look.line = series.shape.fill.color;
        }
        return look;
    }
    look.filled = series.shape.fill.kind != Fill::Kind::None;
    look.fill = series.shape.fill.kind == Fill::Kind::Solid && series.shape.fill.color.isValid() ? series.shape.fill.color
        : series.shape.fill.kind == Fill::Kind::Gradient && !series.shape.fill.stops.isEmpty()   ? series.shape.fill.stops.first().color
                                                                                                  : automatic;
    look.stroked = series.shape.line.kind == Stroke::Kind::Solid;
    look.line = series.shape.line.color.isValid() ? series.shape.line.color : look.fill;
    look.lineWidth = series.shape.line.width >= 0 ? series.shape.line.width : 0.75;
    look.dash = series.shape.line.dash;
    return look;
}

QColor pointColor(const Env &env, int s, int point)
{
    const Model &m = *env.m;
    const Series &series = m.series.at(s);
    if (const PointFormat *p = series.pointFormat(point)) {
        if (p->shape.fill.kind == Fill::Kind::Solid && p->shape.fill.color.isValid()) {
            return p->shape.fill.color;
        }
    }
    const Plot &plot = m.plots.value(series.plot);
    const bool plain = series.shape.fill.kind == Fill::Kind::Solid && series.shape.fill.color.isValid();
    if (plot.varyColors && !plain) {
        return automaticSeriesColor(m, point);
    }
    return seriesColor(m, s);
}

// ---- scales --------------------------------------------------------------------------

double Scale::fraction(double v) const
{
    double f;
    if (log) {
        const double lo = std::log(qMax(min, 1e-300));
        const double hi = std::log(qMax(max, 1e-300));
        f = hi > lo ? (std::log(qMax(v, 1e-300)) - lo) / (hi - lo) : 0.5;
    } else {
        f = max > min ? (v - min) / (max - min) : 0.5;
    }
    return reversed ? 1.0 - f : f;
}

QList<double> Scale::majorTicks() const
{
    QList<double> ticks;
    if (log) {
        for (double v = min; v <= max * (1 + 1e-9) && ticks.size() < 400; v *= base) {
            ticks.append(v);
        }
        return ticks;
    }
    if (major <= 0) {
        return ticks;
    }
    const double first = std::ceil(min / major - 1e-9) * major;
    for (int i = 0; i < 2000; ++i) {
        const double v = first + i * major;
        if (v > max + major * 1e-9) {
            break;
        }
        ticks.append(std::abs(v) < major * 1e-9 ? 0.0 : v);
    }
    return ticks;
}

QList<double> Scale::minorTicks() const
{
    QList<double> ticks;
    if (log) {
        for (double decade = min; decade < max * (1 + 1e-9) && ticks.size() < 2000; decade *= base) {
            for (int k = 2; k < int(base); ++k) {
                const double v = decade * k;
                if (v < max) {
                    ticks.append(v);
                }
            }
        }
        return ticks;
    }
    if (minor <= 0) {
        return ticks;
    }
    const double first = std::ceil(min / minor - 1e-9) * minor;
    for (int i = 0; i < 4000; ++i) {
        const double v = first + i * minor;
        if (v > max + minor * 1e-9) {
            break;
        }
        ticks.append(v);
    }
    return ticks;
}

namespace {

double niceStep(double raw)
{
    if (raw <= 0 || !std::isfinite(raw)) {
        return 1;
    }
    const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
    const double f = raw / magnitude;
    const double nice = f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10;
    return nice * magnitude;
}

} // namespace

Scale makeScale(double lo, double hi, const Axis &axis, qreal lengthPx, bool zeroBased)
{
    Scale s;
    s.reversed = axis.reversed;
    s.log = axis.logBase > 1;
    s.base = axis.logBase > 1 ? axis.logBase : 10;
    if (!std::isfinite(lo) || !std::isfinite(hi)) {
        lo = 0;
        hi = 1;
    }
    if (s.log) {
        lo = lo > 0 ? lo : 1;
        hi = hi > lo ? hi : lo * s.base;
        s.min = axis.min && *axis.min > 0 ? *axis.min : std::pow(s.base, std::floor(std::log(lo) / std::log(s.base) + 1e-9));
        s.max = axis.max && *axis.max > s.min ? *axis.max : std::pow(s.base, std::ceil(std::log(hi) / std::log(s.base) - 1e-9));
        if (s.max <= s.min) {
            s.max = s.min * s.base;
        }
        s.major = s.base;
        return s;
    }
    if (zeroBased) {
        lo = qMin(lo, 0.0);
        hi = qMax(hi, 0.0);
    }
    if (hi == lo) {
        hi = lo + (lo == 0 ? 1.0 : std::abs(lo) * 0.1);
    }
    // About one major interval every 28 px, between 4 and 12 of them.
    const double target = qBound(4.0, lengthPx / 28.0, 12.0);
    const bool fixedMajor = axis.majorUnit && *axis.majorUnit > 0;
    double major = fixedMajor ? *axis.majorUnit : niceStep((hi - lo) / target);
    // Excel's automatic bounds: the axis starts at zero when the data are
    // not all far from it (all values at least 0 and the spread above a
    // sixth of the maximum), and a data-only axis gets half a spread of
    // room; the top takes 5 % headroom, both on a multiple of the step.
    double min = lo;
    if (axis.min) {
        min = *axis.min;
    } else if (lo >= 0 && hi > 0) {
        min = (zeroBased || (hi - lo) / hi > 1.0 / 6.0) ? 0.0 : std::floor((lo - (hi - lo) / 2) / major) * major;
        min = qMax(min, 0.0);
    } else {
        min = std::floor((lo - 0.05 * (hi - lo)) / major) * major;
    }
    double max = hi;
    if (axis.max) {
        max = *axis.max;
    } else if (hi <= 0 && lo < 0 && (zeroBased || (hi - lo) / -lo > 1.0 / 6.0)) {
        max = 0;
    } else {
        max = std::ceil((hi + 0.05 * (hi - qMin(min, lo))) / major - 1e-9) * major;
    }
    if (max <= min) {
        max = min + major;
    }
    if (!fixedMajor) {
        // The step for the final range, the open bounds snapped onto it.
        major = niceStep((max - min) / target);
        if (!axis.min && min != 0) {
            min = std::floor(min / major) * major;
        }
        if (!axis.max && max != 0) {
            max = std::ceil(max / major - 1e-9) * major;
        }
        if (max <= min) {
            max = min + major;
        }
    }
    s.min = min;
    s.max = max;
    s.major = major;
    s.minor = axis.minorUnit && *axis.minorUnit > 0 ? *axis.minorUnit : major / 5.0;
    return s;
}

double displayUnitDivisor(const Axis &axis)
{
    if (axis.customUnit > 0) {
        return axis.customUnit;
    }
    static const QHash<QString, double> units{{QStringLiteral("hundreds"), 1e2},
                                              {QStringLiteral("thousands"), 1e3},
                                              {QStringLiteral("tenThousands"), 1e4},
                                              {QStringLiteral("hundredThousands"), 1e5},
                                              {QStringLiteral("millions"), 1e6},
                                              {QStringLiteral("tenMillions"), 1e7},
                                              {QStringLiteral("hundredMillions"), 1e8},
                                              {QStringLiteral("billions"), 1e9},
                                              {QStringLiteral("trillions"), 1e12}};
    return units.value(axis.displayUnit, 1.0);
}

QString displayUnitName(const Axis &axis)
{
    if (axis.displayUnit.isEmpty()) {
        return {};
    }
    static const QHash<QString, QString> names{{QStringLiteral("hundreds"), QStringLiteral("Hundreds")},
                                               {QStringLiteral("thousands"), QStringLiteral("Thousands")},
                                               {QStringLiteral("tenThousands"), QStringLiteral("10000s")},
                                               {QStringLiteral("hundredThousands"), QStringLiteral("100000s")},
                                               {QStringLiteral("millions"), QStringLiteral("Millions")},
                                               {QStringLiteral("tenMillions"), QStringLiteral("10000000s")},
                                               {QStringLiteral("hundredMillions"), QStringLiteral("100000000s")},
                                               {QStringLiteral("billions"), QStringLiteral("Billions")},
                                               {QStringLiteral("trillions"), QStringLiteral("Trillions")}};
    return names.value(axis.displayUnit);
}

QString axisLabel(const Env &env, const Axis &axis, double value, const QString &sourceFormat)
{
    QString code = QStringLiteral("General");
    if (axis.numFmt.present && !axis.numFmt.sourceLinked && !axis.numFmt.code.isEmpty()) {
        code = axis.numFmt.code;
    } else if (!sourceFormat.isEmpty()) {
        code = sourceFormat;
    }
    return env.format(value / displayUnitDivisor(axis), code);
}

} // namespace QindaOffice::Chart::Paint
