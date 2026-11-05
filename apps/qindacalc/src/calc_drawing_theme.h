// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_context.h"
#include "workbook.h"
namespace QindaOffice::Apps::QindaCalc {
Drawing::IO::ThemeContext drawingTheme(const Calc::WorkbookSource &);
class DrawingThemeCache {
public:
    const Drawing::IO::ThemeContext &get(const Calc::WorkbookSource &source)
    {
        if (!m_valid || m_xml != source.themeXml || m_package != source.carried || m_resources != source.themeResources) {
            m_xml = source.themeXml; m_package = source.carried; m_resources = source.themeResources;
            m_theme = drawingTheme(source); m_valid = true;
        }
        return m_theme;
    }
private:
    QByteArray m_xml, m_package, m_resources;
    Drawing::IO::ThemeContext m_theme;
    bool m_valid = false;
};
}
