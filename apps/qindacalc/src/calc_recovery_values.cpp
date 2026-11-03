// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_recovery_values.h"

namespace QindaOffice::Apps::QindaCalc {

QJsonObject valueToJson(const CalcEng::Value &value)
{
    QJsonObject out;
    if (const auto *d = std::get_if<double>(&value)) {
        out.insert(QStringLiteral("n"), *d);
    } else if (const auto *t = std::get_if<QString>(&value)) {
        out.insert(QStringLiteral("t"), *t);
    } else if (const auto *b = std::get_if<bool>(&value)) {
        out.insert(QStringLiteral("b"), *b);
    } else if (const auto *e = std::get_if<CalcEng::Err>(&value)) {
        out.insert(QStringLiteral("e"), CalcEng::errText(*e));
    }
    return out; // monostate: {} (blank)
}

CalcEng::Value valueFromJson(const QJsonObject &object)
{
    if (object.contains(QStringLiteral("n"))) {
        return object.value(QStringLiteral("n")).toDouble();
    }
    if (object.contains(QStringLiteral("t"))) {
        return object.value(QStringLiteral("t")).toString();
    }
    if (object.contains(QStringLiteral("b"))) {
        return object.value(QStringLiteral("b")).toBool();
    }
    if (object.contains(QStringLiteral("e"))) {
        return CalcEng::errFromExport(object.value(QStringLiteral("e")).toString());
    }
    return CalcEng::Value{};
}

} // namespace QindaOffice::Apps::QindaCalc
