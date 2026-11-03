// SPDX-License-Identifier: GPL-3.0-or-later
// The Formulas tab's file state (xlsx_formulas.h, M104, D-121).

#include "xlsx_formulas.h"

#include "xlsx_rules_internal.h"

#include <QXmlStreamReader>

namespace QindaOffice::Calc::IO {

namespace {

bool flag(const QXmlStreamAttributes &attributes, const char *name, bool fallback)
{
    const QStringView text = attributes.value(QLatin1String(name));
    if (text.isEmpty()) {
        return fallback;
    }
    return text == QLatin1String("1") || text == QLatin1String("true");
}

// The attributes <calcPr> has that the model holds; the rest are kept.
bool modelled(const QString &name)
{
    static const QStringList held{QStringLiteral("calcMode"),   QStringLiteral("calcOnSave"), QStringLiteral("iterate"),
                                  QStringLiteral("iterateCount"), QStringLiteral("iterateDelta"),
                                  QStringLiteral("fullPrecision"), QStringLiteral("fullCalcOnLoad")};
    return held.contains(name);
}

} // namespace

void readCalcSettings(const QByteArray &workbookXml, Workbook *wb)
{
    QXmlStreamReader reader(workbookXml);
    while (!reader.atEnd()) {
        if (reader.readNext() != QXmlStreamReader::StartElement || reader.name() != QLatin1String("calcPr")) {
            continue;
        }
        const QXmlStreamAttributes attributes = reader.attributes();
        CalcSettings settings;
        const QStringView mode = attributes.value(QLatin1String("calcMode"));
        if (mode == QLatin1String("manual")) {
            settings.mode = CalcSettings::Mode::Manual;
        } else if (mode == QLatin1String("autoNoTable")) {
            settings.mode = CalcSettings::Mode::AutomaticExceptTables;
        }
        settings.calcOnSave = flag(attributes, "calcOnSave", true);
        settings.iterate = flag(attributes, "iterate", false);
        bool ok = false;
        const int count = attributes.value(QLatin1String("iterateCount")).toInt(&ok);
        settings.iterateCount = ok ? count : 100;
        const double delta = attributes.value(QLatin1String("iterateDelta")).toDouble(&ok);
        settings.iterateDelta = ok ? delta : 0.001;
        settings.fullPrecision = flag(attributes, "fullPrecision", true);
        for (const QXmlStreamAttribute &attribute : attributes) {
            if (!modelled(attribute.name().toString())) {
                settings.kept.append({attribute.name().toString(), attribute.value().toString()});
            }
        }
        wb->setCalcSettings(settings);
        return;
    }
}

void readSheetAuditState(const QByteArray &sheetXml, Sheet *sheet)
{
    QXmlStreamReader reader(sheetXml);
    bool firstView = true;
    QList<IgnoredError> ignored;
    QList<CellAddr> watches;
    while (!reader.atEnd()) {
        if (reader.readNext() != QXmlStreamReader::StartElement) {
            continue;
        }
        const QStringView name = reader.name();
        const QXmlStreamAttributes attributes = reader.attributes();
        if (name == QLatin1String("sheetView") && firstView) {
            firstView = false;
            sheet->setShowFormulas(flag(attributes, "showFormulas", false));
        } else if (name == QLatin1String("customSheetView")) {
            reader.skipCurrentElement(); // a Custom View's own view (M82), not the sheet's
        } else if (name == QLatin1String("ignoredError")) {
            IgnoredError entry;
            entry.ranges = Rules::parseSqref(attributes.value(QLatin1String("sqref")).toString());
            for (int rule = 0; rule < kErrorRuleCount; ++rule) {
                if (flag(attributes, errorRuleAttribute(ErrorRule(rule)), false)) {
                    entry.rules |= quint16(1u << rule);
                }
            }
            if (!entry.ranges.isEmpty() && entry.rules != 0) {
                ignored.append(entry);
            }
        } else if (name == QLatin1String("cellWatch")) {
            const QString ref = attributes.value(QLatin1String("r")).toString();
            const QList<CellRange> cells = Rules::parseSqref(ref);
            if (cells.size() == 1 && cells.first().topLeft == cells.first().bottomRight) {
                watches.append(cells.first().topLeft);
            }
        }
    }
    sheet->setIgnoredErrors(ignored);
    sheet->setWatches(watches);
}

QByteArray calcPrXml(const CalcSettings &settings)
{
    QString xml = QStringLiteral("<calcPr");
    bool hasId = false;
    for (const auto &[name, value] : settings.kept) {
        hasId = hasId || name == QLatin1String("calcId");
        xml += QStringLiteral(" %1=\"%2\"").arg(name, Rules::attrEscaped(value));
    }
    if (!hasId) {
        xml += QStringLiteral(" calcId=\"191029\"");
    }
    if (settings.mode == CalcSettings::Mode::Manual) {
        xml += QStringLiteral(" calcMode=\"manual\"");
    } else if (settings.mode == CalcSettings::Mode::AutomaticExceptTables) {
        xml += QStringLiteral(" calcMode=\"autoNoTable\"");
    }
    if (!settings.fullPrecision) {
        xml += QStringLiteral(" fullPrecision=\"0\"");
    }
    if (!settings.calcOnSave) {
        xml += QStringLiteral(" calcOnSave=\"0\"");
    }
    if (settings.iterate) {
        xml += QStringLiteral(" iterate=\"1\"");
    }
    if (settings.iterateCount != 100) {
        xml += QStringLiteral(" iterateCount=\"%1\"").arg(settings.iterateCount);
    }
    if (settings.iterateDelta != 0.001) {
        xml += QStringLiteral(" iterateDelta=\"%1\"").arg(Rules::numberText(settings.iterateDelta));
    }
    xml += QStringLiteral(" fullCalcOnLoad=\"1\"/>"); // the cached values are the engine's
    return xml.toUtf8();
}

QByteArray ignoredErrorsXml(const Sheet &sheet)
{
    if (sheet.ignoredErrors().isEmpty()) {
        return {};
    }
    QString xml = QStringLiteral("<ignoredErrors>");
    for (const IgnoredError &entry : sheet.ignoredErrors()) {
        if (entry.ranges.isEmpty() || entry.rules == 0) {
            continue;
        }
        xml += QStringLiteral("<ignoredError sqref=\"%1\"").arg(Rules::sqrefText(entry.ranges));
        for (int rule = 0; rule < kErrorRuleCount; ++rule) {
            if ((entry.rules & (1u << rule)) != 0) {
                xml += QStringLiteral(" %1=\"1\"").arg(QLatin1String(errorRuleAttribute(ErrorRule(rule))));
            }
        }
        xml += QStringLiteral("/>");
    }
    xml += QStringLiteral("</ignoredErrors>");
    return xml == QLatin1String("<ignoredErrors></ignoredErrors>") ? QByteArray() : xml.toUtf8();
}

QByteArray cellWatchesXml(const Sheet &sheet)
{
    if (sheet.watches().isEmpty()) {
        return {};
    }
    QString xml = QStringLiteral("<cellWatches>");
    for (const CellAddr &addr : sheet.watches()) {
        xml += QStringLiteral("<cellWatch r=\"%1\"/>").arg(addrText(addr));
    }
    xml += QStringLiteral("</cellWatches>");
    return xml.toUtf8();
}

} // namespace QindaOffice::Calc::IO
