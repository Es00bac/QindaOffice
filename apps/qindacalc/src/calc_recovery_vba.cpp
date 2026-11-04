// SPDX-License-Identifier: GPL-3.0-or-later
// The VBA project in the recovery payload (calc_recovery_vba.h).

#include "calc_recovery_vba.h"

#include <QJsonArray>

namespace QindaOffice::Apps::QindaCalc {

using Module = QindaOffice::Calc::VbaModuleSource;

QJsonObject vbaToJson(const QindaOffice::Calc::WorkbookVba &vba)
{
    if (!vba.present()) return {};
    QJsonArray modules;
    for (const Module &m : vba.modules) {
        modules.append(QJsonObject{{QStringLiteral("name"), m.name}, {QStringLiteral("kind"), int(m.kind)}, {QStringLiteral("code"), m.code}});
    }
    return QJsonObject{{QStringLiteral("state"), int(vba.state)},
                       {QStringLiteral("note"), vba.note},
                       {QStringLiteral("edited"), vba.edited},
                       {QStringLiteral("project"), vba.projectName},
                       {QStringLiteral("codePage"), int(vba.codePage)},
                       {QStringLiteral("modules"), modules}};
}

QindaOffice::Calc::WorkbookVba vbaFromJson(const QJsonObject &object)
{
    QindaOffice::Calc::WorkbookVba vba;
    if (object.isEmpty()) return vba;
    const int state = object.value(QStringLiteral("state")).toInt(0);
    vba.state = state >= 0 && state <= 3 ? QindaOffice::Calc::WorkbookVba::State(state) : QindaOffice::Calc::WorkbookVba::State::None;
    vba.note = object.value(QStringLiteral("note")).toString();
    vba.edited = object.value(QStringLiteral("edited")).toBool();
    vba.projectName = object.value(QStringLiteral("project")).toString(QStringLiteral("VBAProject"));
    vba.codePage = quint16(object.value(QStringLiteral("codePage")).toInt(1252));
    for (const QJsonValue &value : object.value(QStringLiteral("modules")).toArray()) {
        const QJsonObject m = value.toObject();
        const int kind = m.value(QStringLiteral("kind")).toInt(0);
        vba.modules.append({m.value(QStringLiteral("name")).toString(),
                            kind >= 0 && kind <= 3 ? Module::Kind(kind) : Module::Kind::Standard,
                            m.value(QStringLiteral("code")).toString()});
    }
    return vba;
}

QJsonObject withVba(QJsonObject source, const QindaOffice::Calc::WorkbookVba &vba)
{
    if (vba.present()) source.insert(QStringLiteral("vba"), vbaToJson(vba));
    return source;
}

QJsonObject vbaFromSource(const QJsonObject &source, QindaOffice::Calc::WorkbookVba *vba)
{
    *vba = vbaFromJson(source.value(QStringLiteral("vba")).toObject());
    return source;
}

} // namespace QindaOffice::Apps::QindaCalc
