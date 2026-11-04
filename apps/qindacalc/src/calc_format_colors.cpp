// SPDX-License-Identifier: GPL-3.0-or-later
// Colours and lines across the QML boundary (calc_format_internal.h, M107, D-124).

#include "calc_format_internal.h"

#include "theme_colors.h"
#include "workbook.h"

#include <QColor>

namespace QindaOffice::Apps::QindaCalc::FormatCells {

QVector<CalcEng::Rgb> paletteOf(const CalcEng::Workbook &book)
{
    return CalcEng::themePalette(book.source.themeXml);
}

QString hexOf(const CalcEng::Rgb &c)
{
    return QStringLiteral("#%1%2%3").arg(c.r, 2, 16, QLatin1Char('0')).arg(c.g, 2, 16, QLatin1Char('0')).arg(c.b, 2, 16, QLatin1Char('0'));
}

QVariantMap colorMap(const std::optional<CalcEng::StyleColor> &color)
{
    if (!color.has_value()) {
        return {};
    }
    QString kind = QStringLiteral("rgb");
    switch (color->kind) {
    case CalcEng::StyleColor::Kind::Theme: kind = QStringLiteral("theme"); break;
    case CalcEng::StyleColor::Kind::Indexed: kind = QStringLiteral("indexed"); break;
    case CalcEng::StyleColor::Kind::Auto: kind = QStringLiteral("auto"); break;
    case CalcEng::StyleColor::Kind::Rgb: break;
    }
    return QVariantMap{{QStringLiteral("kind"), kind},
                       {QStringLiteral("color"), hexOf(*color)},
                       {QStringLiteral("slot"), color->kind == CalcEng::StyleColor::Kind::Theme ? int(color->index) : -1},
                       {QStringLiteral("tint"), color->tint},
                       {QStringLiteral("index"), color->kind == CalcEng::StyleColor::Kind::Indexed ? int(color->index) : -1}};
}

std::optional<CalcEng::StyleColor> colorFrom(const QVariant &value, const QVector<CalcEng::Rgb> &palette)
{
    const QVariantMap map = value.toMap();
    if (map.isEmpty()) {
        return std::nullopt;
    }
    const QString kind = map.value(QStringLiteral("kind")).toString();
    const QString hex = map.value(QStringLiteral("color")).toString();
    const QColor parsed(hex);
    const CalcEng::Rgb rgb = parsed.isValid() ? CalcEng::Rgb{quint8(parsed.red()), quint8(parsed.green()), quint8(parsed.blue())}
                                              : CalcEng::Rgb{0, 0, 0};
    if (kind == QLatin1String("theme")) {
        const int slot = map.value(QStringLiteral("slot")).toInt();
        const double tint = map.value(QStringLiteral("tint")).toDouble();
        return CalcEng::StyleColor::theme(slot, tint, CalcEng::themeColor(palette, slot, tint, rgb));
    }
    if (kind == QLatin1String("auto")) {
        return CalcEng::StyleColor::automatic(rgb);
    }
    if (kind == QLatin1String("indexed")) {
        return CalcEng::StyleColor::indexed(map.value(QStringLiteral("index")).toInt(), rgb);
    }
    return CalcEng::StyleColor(rgb);
}

QVariantMap edgeMap(const CalcEng::BorderEdge &edge)
{
    return QVariantMap{{QStringLiteral("style"), int(edge.style)}, {QStringLiteral("color"), colorMap(edge.color)}};
}

CalcEng::BorderEdge edgeFrom(const QVariantMap &map, const QVector<CalcEng::Rgb> &palette)
{
    CalcEng::BorderEdge edge;
    edge.style = CalcEng::BorderStyle(qBound(0, map.value(QStringLiteral("style")).toInt(), CalcEng::kBorderStyleCount - 1));
    edge.color = colorFrom(map.value(QStringLiteral("color")), palette);
    if (edge.color && edge.color->kind == CalcEng::StyleColor::Kind::Auto) {
        edge.color.reset(); // the border's automatic colour is the absence of one
    }
    return edge;
}

} // namespace QindaOffice::Apps::QindaCalc::FormatCells
