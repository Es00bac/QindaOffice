// SPDX-License-Identifier: GPL-3.0-or-later
// The PROJECT stream of a VBA project ([MS-OVBA] 2.3.1), vba_dir.h.

#include "ovba_crypt.h"
#include "vba_dir.h"

#include <QSet>

namespace QindaOffice::Vba::Detail {
namespace {

const QStringList kModuleKeys = {QStringLiteral("Document"), QStringLiteral("Module"), QStringLiteral("Class"),
                                 QStringLiteral("BaseClass")};

// "Key=Value" → key and value; empty key for a section header or a blank.
QPair<QString, QString> split(const QString &line)
{
    const qsizetype eq = line.indexOf(QLatin1Char('='));
    if (eq <= 0 || line.startsWith(QLatin1Char('['))) return {};
    return {line.left(eq).trimmed(), line.mid(eq + 1)};
}

// A Document line names "Name/&H00000000": the module is the part before '/'.
QString moduleOf(const QString &key, const QString &value)
{
    if (key == QLatin1String("Document")) return value.section(QLatin1Char('/'), 0, 0).trimmed();
    return value.trimmed();
}

quint32 decryptedState(const QString &value, int bytes)
{
    const std::optional<QByteArray> data = ovbaDecrypt(value.toLatin1());
    if (!data || data->size() < bytes) return 0xFFFFFFFF;
    quint32 state = 0;
    for (int i = 0; i < bytes; ++i) state |= quint32(quint8(data->at(i))) << (8 * i);
    return state;
}

} // namespace

ProjectText parseProjectText(const QString &text)
{
    ProjectText project;
    project.lines = text.split(QStringLiteral("\r\n"));
    if (project.lines.size() == 1) project.lines = text.split(QLatin1Char('\n'));
    bool inProperties = true;
    for (const QString &line : std::as_const(project.lines)) {
        if (line.startsWith(QLatin1Char('['))) inProperties = false;
        if (!inProperties) continue;
        const auto [key, value] = split(line);
        if (kModuleKeys.contains(key)) {
            const QString name = moduleOf(key, value).toUpper();
            project.kinds.insert(name, key);
            project.moduleLines.insert(name, line);
        } else if (key == QLatin1String("ID")) {
            project.id = value.trimmed();
        } else if (key == QLatin1String("CMG")) {
            const quint32 state = decryptedState(value, 4);
            project.locked = project.locked || (state != 0xFFFFFFFF && (state & 0x1) != 0);
        } else if (key == QLatin1String("GC")) {
            project.locked = project.locked || decryptedState(value, 1) == 0x00;
        }
    }
    return project;
}

QString writeProjectText(const ProjectText &source, const QList<QPair<QString, QString>> &modules,
                         const QString &projectName, const QByteArray &projectIdMbcs)
{
    QStringList moduleLines;
    QSet<QString> kept;
    for (const auto &[name, kind] : modules) {
        const QString upper = name.toUpper();
        kept.insert(upper);
        if (source.moduleLines.contains(upper) && source.kinds.value(upper) == kind) {
            moduleLines.append(source.moduleLines.value(upper));
        } else if (kind == QLatin1String("Document")) {
            moduleLines.append(QStringLiteral("Document=%1/&H00000000").arg(name));
        } else {
            moduleLines.append(kind + QLatin1Char('=') + name);
        }
    }
    QStringList out;
    if (source.lines.isEmpty()) {
        // A new project, as Excel writes one: no protection, visible.
        const QByteArray id = projectIdMbcs;
        out.append(QStringLiteral("ID=\"%1\"").arg(QString::fromLatin1(id)));
        out.append(moduleLines);
        out.append(QStringLiteral("Name=\"%1\"").arg(projectName));
        out.append(QStringLiteral("HelpContextID=\"0\""));
        out.append(QStringLiteral("VersionCompatible32=\"393222000\""));
        out.append(QStringLiteral("CMG=\"%1\"").arg(QString::fromLatin1(ovbaEncrypt(0x1B, id, QByteArray(4, '\0')))));
        out.append(QStringLiteral("DPB=\"%1\"").arg(QString::fromLatin1(ovbaEncrypt(0x2D, id, QByteArray(1, '\0')))));
        out.append(QStringLiteral("GC=\"%1\"").arg(QString::fromLatin1(ovbaEncrypt(0x3F, id, QByteArray(1, '\xFF')))));
        out.append(QString());
        out.append(QStringLiteral("[Host Extender Info]"));
        out.append(QStringLiteral("&H00000001={3832D640-CF90-11CF-8E43-00A0C911005A};VBE;&H00000000"));
        out.append(QString());
        return out.join(QStringLiteral("\r\n"));
    }
    bool inProperties = true;
    bool inWorkspace = false;
    bool placed = false;
    for (const QString &line : source.lines) {
        if (line.startsWith(QLatin1Char('['))) {
            inProperties = false;
            inWorkspace = line.trimmed().compare(QLatin1String("[Workspace]"), Qt::CaseInsensitive) == 0;
        }
        const auto [key, value] = split(line);
        if (inProperties && kModuleKeys.contains(key)) continue; // rewritten below
        if (inWorkspace && !key.isEmpty() && !kept.contains(key.toUpper())) continue; // a removed module
        out.append(line);
        if (inProperties && !placed && key == QLatin1String("ID")) {
            out.append(moduleLines);
            placed = true;
        }
    }
    if (!placed) out = moduleLines + out;
    return out.join(QStringLiteral("\r\n"));
}

} // namespace QindaOffice::Vba::Detail
