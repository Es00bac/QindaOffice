// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_style.h"
#include "theme_colors.h"

#include "xlsx_styles_read.h"

#include <QXmlStreamReader>

#include <xlsxcolor_p.h>

namespace QindaOffice::Calc::IO {

namespace {

// The legacy indexed palette (ECMA-376 §18.8.27's table, indexes 0-63).
const QRgb kIndexedColors[64] = {
    0xFF000000, 0xFFFFFFFF, 0xFFFF0000, 0xFF00FF00, 0xFF0000FF, 0xFFFFFF00, 0xFFFF00FF, 0xFF00FFFF,
    0xFF000000, 0xFFFFFFFF, 0xFFFF0000, 0xFF00FF00, 0xFF0000FF, 0xFFFFFF00, 0xFFFF00FF, 0xFF00FFFF,
    0xFF800000, 0xFF008000, 0xFF000080, 0xFF808000, 0xFF800080, 0xFF008080, 0xFFC0C0C0, 0xFF808080,
    0xFF9999FF, 0xFF993366, 0xFFFFFFCC, 0xFFCCFFFF, 0xFF660066, 0xFFFF8080, 0xFF0066CC, 0xFFCCCCFF,
    0xFF000080, 0xFFFF00FF, 0xFFFFFF00, 0xFF00FFFF, 0xFF800080, 0xFF800000, 0xFF008080, 0xFF0000FF,
    0xFF00CCFF, 0xFFCCFFFF, 0xFFCCFFCC, 0xFFFFFF99, 0xFF99CCFF, 0xFFFF99CC, 0xFFCC99FF, 0xFFFFCC99,
    0xFF3366FF, 0xFF33CCCC, 0xFF99CC00, 0xFFFFCC00, 0xFFFF9900, 0xFFFF6600, 0xFF666699, 0xFF969696,
    0xFF003366, 0xFF339966, 0xFF003300, 0xFF333300, 0xFF993300, 0xFF993366, 0xFF333399, 0xFF333333,
};

// ECMA-376 tint as a channel-wise approximation (lumMod/lumOff): negative
// tints darken towards black, positive tints lighten towards white. Matches
// LibreOffice's and openpyxl's reading within rounding.
int applyTint(int channel, double tint)
{
    if (tint < 0.0) {
        return qBound(0, qRound(channel * (1.0 + tint)), 255);
    }
    return qBound(0, qRound(channel * (1.0 - tint) + 255.0 * tint), 255);
}

} // namespace

std::optional<Rgb> defaultIndexedColor(int index)
{
    if (index < 0 || index >= 64) {
        return std::nullopt;
    }
    const QColor c = QColor::fromRgba(kIndexedColors[index]);
    return Rgb{quint8(c.red()), quint8(c.green()), quint8(c.blue())};
}

ThemePalette ThemePalette::officeDefault()
{
    // AGENT-CONTRACT: a missing theme uses the same palette as calc_engine
    // and QXlsx's authored Office theme. A separate 2013 fallback here made
    // retained theme-color identities change appearance on the first save.
    ThemePalette result;
    for (const auto &color : QindaOffice::Calc::themePalette({}))
        result.colors.append(qRgb(color.r, color.g, color.b));
    return result;
}

ThemePalette themePaletteFromXml(const QByteArray &themeXml)
{
    // File order inside a:clrScheme: dk1, lt1, dk2, lt2, accent1..6, hlink,
    // folHlink. Each holds srgbClr@val or sysClr@lastClr. Scope strictly to
    // clrScheme — fmtScheme later in the part carries colours of its own.
    QVector<QRgb> fileOrder;
    bool insideScheme = false;
    QXmlStreamReader reader(themeXml);
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::StartElement && reader.name() == QLatin1String("clrScheme")) {
            insideScheme = true;
            continue;
        }
        if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("clrScheme")) {
            insideScheme = false;
            continue;
        }
        if (!insideScheme || token != QXmlStreamReader::StartElement) {
            continue;
        }
        const QStringView name = reader.name();
        if (name == QLatin1String("srgbClr")) {
            fileOrder.append(QColor::fromString(QLatin1String("#")
                                                + reader.attributes().value(QLatin1String("val")).toString())
                                   .rgba());
        } else if (name == QLatin1String("sysClr")) {
            fileOrder.append(QColor::fromString(QLatin1String("#")
                                                + reader.attributes().value(QLatin1String("lastClr")).toString())
                                   .rgba());
        }
    }
    if (reader.hasError() || fileOrder.size() < 12) {
        return ThemePalette::officeDefault();
    }
    return {{fileOrder.at(1), fileOrder.at(0), fileOrder.at(3), fileOrder.at(2),
             fileOrder.at(4), fileOrder.at(5), fileOrder.at(6), fileOrder.at(7),
             fileOrder.at(8), fileOrder.at(9), fileOrder.at(10), fileOrder.at(11)}};
}

std::optional<Rgb> resolveXlsxColor(const QXlsx::XlsxColor &color, const ThemePalette &palette)
{
    if (color.isRgbColor()) {
        const QColor c = color.rgbColor();
        if (!c.isValid()) {
            return std::nullopt;
        }
        return Rgb{quint8(c.red()), quint8(c.green()), quint8(c.blue())};
    }
    if (color.isThemeColor()) {
        const QStringList theme = color.themeColor(); // [index, tint?]
        bool ok = false;
        const int index = theme.value(0).toInt(&ok);
        if (!ok || index < 0 || index >= palette.colors.size()) {
            return std::nullopt;
        }
        const QColor base = QColor::fromRgba(palette.slot(index));
        const double tint = theme.value(1).toDouble();
        return Rgb{quint8(applyTint(base.red(), tint)), quint8(applyTint(base.green(), tint)),
                   quint8(applyTint(base.blue(), tint))};
    }
    if (color.isIndexedColor()) {
        const int index = color.indexedColor();
        if (index < 0 || index >= 64) {
            return std::nullopt;
        }
        const QColor c = QColor::fromRgba(kIndexedColors[index]);
        return Rgb{quint8(c.red()), quint8(c.green()), quint8(c.blue())};
    }
    return std::nullopt;
}

} // namespace QindaOffice::Calc::IO
