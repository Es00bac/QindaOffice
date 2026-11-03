// SPDX-License-Identifier: GPL-3.0-or-later
// The recovery payload's M104 parts (calc_recovery_formulas.h).

#include "calc_recovery_formulas.h"

#include "parser.h"

namespace QindaOffice::Apps::QindaCalc {

QJsonObject calcSettingsToJson(const CalcEng::CalcSettings &settings)
{
    QJsonObject out;
    out.insert(QStringLiteral("mode"), int(settings.mode));
    out.insert(QStringLiteral("calcOnSave"), settings.calcOnSave);
    out.insert(QStringLiteral("iterate"), settings.iterate);
    out.insert(QStringLiteral("iterateCount"), settings.iterateCount);
    out.insert(QStringLiteral("iterateDelta"), settings.iterateDelta);
    out.insert(QStringLiteral("fullPrecision"), settings.fullPrecision);
    QJsonArray kept;
    for (const auto &[name, value] : settings.kept) {
        kept.append(QJsonArray{name, value});
    }
    out.insert(QStringLiteral("kept"), kept);
    return out;
}

CalcEng::CalcSettings calcSettingsFromJson(const QJsonObject &object)
{
    CalcEng::CalcSettings settings;
    const int mode = object.value(QStringLiteral("mode")).toInt(0);
    settings.mode = mode == 2 ? CalcEng::CalcSettings::Mode::Manual
                              : (mode == 1 ? CalcEng::CalcSettings::Mode::AutomaticExceptTables : CalcEng::CalcSettings::Mode::Automatic);
    settings.calcOnSave = object.value(QStringLiteral("calcOnSave")).toBool(true);
    settings.iterate = object.value(QStringLiteral("iterate")).toBool(false);
    settings.iterateCount = object.value(QStringLiteral("iterateCount")).toInt(100);
    settings.iterateDelta = object.value(QStringLiteral("iterateDelta")).toDouble(0.001);
    settings.fullPrecision = object.value(QStringLiteral("fullPrecision")).toBool(true);
    for (const QJsonValue &entry : object.value(QStringLiteral("kept")).toArray()) {
        const QJsonArray pair = entry.toArray();
        if (pair.size() == 2) {
            settings.kept.append({pair.at(0).toString(), pair.at(1).toString()});
        }
    }
    return settings;
}

QJsonArray ignoredErrorsToJson(const QList<CalcEng::IgnoredError> &errors)
{
    QJsonArray out;
    for (const CalcEng::IgnoredError &entry : errors) {
        QJsonArray ranges;
        for (const CalcEng::CellRange &range : entry.ranges) {
            ranges.append(QJsonArray{range.topLeft.row, range.topLeft.col, range.bottomRight.row, range.bottomRight.col});
        }
        out.append(QJsonObject{{QStringLiteral("ranges"), ranges}, {QStringLiteral("rules"), int(entry.rules)}});
    }
    return out;
}

QList<CalcEng::IgnoredError> ignoredErrorsFromJson(const QJsonArray &array)
{
    QList<CalcEng::IgnoredError> out;
    for (const QJsonValue &value : array) {
        const QJsonObject object = value.toObject();
        CalcEng::IgnoredError entry;
        entry.rules = quint16(object.value(QStringLiteral("rules")).toInt());
        for (const QJsonValue &range : object.value(QStringLiteral("ranges")).toArray()) {
            const QJsonArray quad = range.toArray();
            if (quad.size() == 4) {
                entry.ranges.append(CalcEng::CellRange{{quad.at(0).toInt(), quad.at(1).toInt()}, {quad.at(2).toInt(), quad.at(3).toInt()}});
            }
        }
        if (!entry.ranges.isEmpty() && entry.rules != 0) {
            out.append(entry);
        }
    }
    return out;
}

QJsonArray watchesToJson(const QList<CalcEng::CellAddr> &watches)
{
    QJsonArray out;
    for (const CalcEng::CellAddr &addr : watches) {
        out.append(QJsonArray{addr.row, addr.col});
    }
    return out;
}

QList<CalcEng::CellAddr> watchesFromJson(const QJsonArray &array)
{
    QList<CalcEng::CellAddr> out;
    for (const QJsonValue &value : array) {
        const QJsonArray pair = value.toArray();
        if (pair.size() == 2) {
            out.append({pair.at(0).toInt(), pair.at(1).toInt()});
        }
    }
    return out;
}

void auditStateToJson(const bool showFormulas, const QList<CalcEng::IgnoredError> &ignored, const QList<CalcEng::CellAddr> &watches,
                      QJsonObject *sheet)
{
    if (showFormulas) {
        sheet->insert(QStringLiteral("showFormulas"), true);
    }
    sheet->insert(QStringLiteral("ignoredErrors"), ignoredErrorsToJson(ignored));
    sheet->insert(QStringLiteral("watches"), watchesToJson(watches));
}

void auditStateFromJson(const QJsonObject &sheet, bool *showFormulas, QList<CalcEng::IgnoredError> *ignored,
                        QList<CalcEng::CellAddr> *watches)
{
    *showFormulas = sheet.value(QStringLiteral("showFormulas")).toBool(false);
    *ignored = ignoredErrorsFromJson(sheet.value(QStringLiteral("ignoredErrors")).toArray());
    *watches = watchesFromJson(sheet.value(QStringLiteral("watches")).toArray());
}

QJsonObject plainNamesToJson(const QHash<QString, CalcEng::RangeRef> &names)
{
    QJsonObject out;
    for (auto it = names.constBegin(); it != names.constEnd(); ++it) {
        out.insert(it.key(), CalcEng::rangeRefText(it.value()));
    }
    return out;
}

QHash<QString, CalcEng::RangeRef> plainNamesFromJson(const QJsonObject &object)
{
    QHash<QString, CalcEng::RangeRef> out;
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        const CalcEng::ParseResult parsed = CalcEng::parseFormula(it.value().toString());
        if (parsed.root && parsed.root->kind == CalcEng::Node::Kind::Ref) {
            out.insert(it.key(), parsed.root->ref);
        }
    }
    return out;
}

} // namespace QindaOffice::Apps::QindaCalc
