// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "xlsx_selectors.h"
#include "xlsx_text.h"
#include "ooxml_namespaces.h"
namespace QindaOffice::Calc::IO::SelectorXml {
inline const QString S = QString::fromUtf16(Ooxml::Ns::S);
inline const QString R = QString::fromUtf16(Ooxml::Ns::R);
inline const QString MC = QStringLiteral("http://schemas.openxmlformats.org/markup-compatibility/2006");
inline const QString X14 = QStringLiteral("http://schemas.microsoft.com/office/spreadsheetml/2009/9/main");
inline const QString X15 = QStringLiteral("http://schemas.microsoft.com/office/spreadsheetml/2010/11/main");
inline const QString XR10 = QStringLiteral("http://schemas.microsoft.com/office/spreadsheetml/2016/revision10");
inline const QString XDR = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
inline const QString A = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/main");
inline const QString SLE = QStringLiteral("http://schemas.microsoft.com/office/drawing/2010/slicer");
inline const QString TSLE = QStringLiteral("http://schemas.microsoft.com/office/drawing/2012/timeslicer");
inline bool flag(const Ooxml::XmlElement &e, QStringView name, bool fallback)
{
    if (!e.hasAttribute({}, name)) return fallback;
    const auto v = e.attr(name); return v == u"1" || v.compare(u"true", Qt::CaseInsensitive) == 0;
}
inline qint32 fieldNamed(const PivotCache &cache, const QString &name)
{
    for (qsizetype f = 0; f < cache.fields.size(); ++f)
        if (cache.fields.at(f).name.compare(name, Qt::CaseInsensitive) == 0) return qint32(f);
    return -1;
}
inline void attr(Ooxml::XmlElement &e, const QString &name, const QString &value) { e.setAttribute({}, name, value); }
inline void attr(Ooxml::XmlElement &e, const QString &name, qint64 value) { attr(e, name, QString::number(value)); }
inline QDate date(const QString &value) { return QDate::fromString(value.left(10), Qt::ISODate); }
inline QString isoDate(const QDate &value) { return value.toString(Qt::ISODate) + QStringLiteral("T00:00:00"); }
void inheritCompatibility(const Ooxml::XmlElement &parent, Ooxml::XmlElement &child);
// Replaces this extension child only; adjacent unknown extension data survives.
void extension(Ooxml::XmlElement &owner, const QString &listNamespace, const QString &uri,
               Ooxml::XmlElementPtr element);
QByteArray cacheFingerprint(const Workbook &, const SelectorCache &);
QByteArray viewFingerprint(const SelectorView &);
Ooxml::XmlElementPtr viewDefinition(const SelectorView &, const SelectorCache &, Ooxml::XmlElementPtr original = {});
}
