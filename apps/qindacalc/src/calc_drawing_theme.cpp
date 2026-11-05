// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_drawing_theme.h"
#include "xlsx_theme.h"
namespace QindaOffice::Apps::QindaCalc {
Drawing::IO::ThemeContext drawingTheme(const Calc::WorkbookSource &source)
{
    const auto resources = Calc::IO::workbookThemeResources(source);
    QByteArray xml = source.themeXml;
    if (xml.isEmpty() && resources.package) xml = resources.package->data(resources.themePart);
    if (xml.isEmpty()) xml = Calc::IO::defaultThemeXml();
    const auto tree = Ooxml::parseXml(xml);
    auto theme = Drawing::IO::parseThemeContext(tree.get());
    theme.package = resources.package; theme.part = resources.themePart; return theme;
}
}
