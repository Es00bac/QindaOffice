// SPDX-License-Identifier: GPL-3.0-or-later
// A module's stored text and the editor's view of it (vba_source.h).

#include "vba_source.h"

#include <QHash>
#include <QRegularExpression>

namespace QindaOffice::Vba {
namespace {

const QRegularExpression &procAttribute()
{
    static const QRegularExpression re(QStringLiteral("^\\s*Attribute\\s+([A-Za-z_][A-Za-z0-9_]*)\\.VB_"),
                                       QRegularExpression::CaseInsensitiveOption);
    return re;
}

const QRegularExpression &declaration()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*(?:(?:Public|Private|Friend)\\s+)?(?:Static\\s+)?(?:Sub|Function|Property\\s+(?:Get|Let|Set))\\s+"
                       "([A-Za-z_][A-Za-z0-9_]*)"),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

const QRegularExpression &procedureEnd()
{
    static const QRegularExpression re(QStringLiteral("^\\s*End\\s+(?:Sub|Function|Property)\\b"), QRegularExpression::CaseInsensitiveOption);
    return re;
}

QStringList lines(const QString &text)
{
    QString t = text;
    t.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    QStringList out = t.split(QLatin1Char('\n'));
    if (!out.isEmpty() && out.last().isEmpty()) out.removeLast();
    return out;
}

// How many lines at the top are the hidden header.
int headerLength(const QStringList &all)
{
    int i = 0;
    if (i < all.size() && all.at(i).trimmed().startsWith(QLatin1String("VERSION "), Qt::CaseInsensitive)) {
        while (i < all.size() && !all.at(i).trimmed().startsWith(QLatin1String("Attribute "), Qt::CaseInsensitive)) ++i;
    }
    while (i < all.size() && all.at(i).trimmed().startsWith(QLatin1String("Attribute VB_"), Qt::CaseInsensitive)) ++i;
    return i;
}

QString join(const QStringList &all)
{
    return all.isEmpty() ? QString() : all.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

QString quoted(const QString &text)
{
    QString t = text;
    t.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + t + QLatin1Char('"');
}

} // namespace

QString visibleCode(const QString &stored)
{
    const QStringList all = lines(stored);
    QStringList out;
    for (int i = headerLength(all); i < all.size(); ++i) {
        if (!procAttribute().match(all.at(i)).hasMatch()) out.append(all.at(i));
    }
    // The editor starts on the first line of code, as VBE does.
    while (!out.isEmpty() && out.first().trimmed().isEmpty()) out.removeFirst();
    return join(out);
}

QString mergeVisibleCode(const QString &stored, const QString &visible)
{
    const QStringList all = lines(stored);
    const int header = headerLength(all);
    QHash<QString, QStringList> attributes; // upper-case procedure → its lines
    for (int i = header; i < all.size(); ++i) {
        const QRegularExpressionMatch m = procAttribute().match(all.at(i));
        if (m.hasMatch()) attributes[m.captured(1).toUpper()].append(all.at(i));
    }
    QStringList out = all.mid(0, header);
    for (const QString &line : lines(visible)) {
        out.append(line);
        const QRegularExpressionMatch m = declaration().match(line);
        if (m.hasMatch()) out += attributes.take(m.captured(1).toUpper());
    }
    return join(out);
}

QString newModuleCode(NewModuleKind kind, const QString &name)
{
    const QString vbName = QStringLiteral("Attribute VB_Name = %1\n").arg(quoted(name));
    switch (kind) {
    case NewModuleKind::Standard:
        return vbName;
    case NewModuleKind::Class:
        return QStringLiteral("VERSION 1.0 CLASS\nBEGIN\n  MultiUse = -1  'True\nEND\n") + vbName
            + QStringLiteral("Attribute VB_GlobalNameSpace = False\nAttribute VB_Creatable = False\n"
                             "Attribute VB_PredeclaredId = False\nAttribute VB_Exposed = False\n");
    case NewModuleKind::Workbook:
    case NewModuleKind::Worksheet:
        return vbName
            + QStringLiteral("Attribute VB_Base = \"0{%1}\"\nAttribute VB_GlobalNameSpace = False\nAttribute VB_Creatable = False\n"
                             "Attribute VB_PredeclaredId = True\nAttribute VB_Exposed = True\nAttribute VB_TemplateDerived = False\n"
                             "Attribute VB_Customizable = True\n")
                  .arg(kind == NewModuleKind::Workbook ? QStringLiteral("00020819-0000-0000-C000-000000000046")
                                                       : QStringLiteral("00020820-0000-0000-C000-000000000046"));
    }
    return vbName;
}

MacroOptions macroOptions(const QString &stored, const QString &procedure)
{
    MacroOptions options;
    static const QRegularExpression attr(QStringLiteral("^\\s*Attribute\\s+([A-Za-z_][A-Za-z0-9_]*)\\.(VB_Description|VB_ProcData\\.VB_Invoke_Func)\\s*=\\s*\"(.*)\"\\s*$"),
                                         QRegularExpression::CaseInsensitiveOption);
    for (const QString &line : lines(stored)) {
        const QRegularExpressionMatch m = attr.match(line);
        if (!m.hasMatch() || m.captured(1).compare(procedure, Qt::CaseInsensitive) != 0) continue;
        QString value = m.captured(3);
        value.replace(QStringLiteral("\"\""), QStringLiteral("\""));
        if (m.captured(2).compare(QLatin1String("VB_Description"), Qt::CaseInsensitive) == 0) {
            options.description = value;
        } else if (!value.isEmpty() && value.at(0).isLetter()) {
            options.shortcut = value.at(0);
        }
    }
    return options;
}

QString withMacroOptions(const QString &stored, const QString &procedure, const MacroOptions &options)
{
    QStringList all = lines(stored);
    const auto range = procedureLines(stored, procedure);
    if (!range) return stored;
    // Drop the procedure's old option lines, then add the new ones after
    // its declaration (Excel writes the description first).
    const QString prefix = QStringLiteral("Attribute %1.").arg(procedure);
    int declarationLine = -1;
    for (int i = range->first; i <= range->second && i < all.size(); ++i) {
        if (declaration().match(all.at(i)).hasMatch()) {
            declarationLine = i;
            break;
        }
    }
    if (declarationLine < 0) return stored;
    for (int i = range->second; i > declarationLine; --i) {
        const QString t = all.at(i).trimmed();
        if (t.startsWith(prefix + QLatin1String("VB_Description"), Qt::CaseInsensitive)
            || t.startsWith(prefix + QLatin1String("VB_ProcData.VB_Invoke_Func"), Qt::CaseInsensitive)) {
            all.removeAt(i);
        }
    }
    QStringList added;
    if (!options.description.isEmpty()) added.append(prefix + QStringLiteral("VB_Description = ") + quoted(options.description));
    if (!options.shortcut.isNull())
        added.append(prefix + QStringLiteral("VB_ProcData.VB_Invoke_Func = ") + quoted(QString(options.shortcut) + QStringLiteral("\\n14")));
    for (int k = 0; k < added.size(); ++k) all.insert(declarationLine + 1 + k, added.at(k));
    return join(all);
}

std::optional<QPair<int, int>> procedureLines(const QString &stored, const QString &procedure)
{
    const QStringList all = lines(stored);
    for (int i = 0; i < all.size(); ++i) {
        const QRegularExpressionMatch m = declaration().match(all.at(i));
        if (!m.hasMatch() || m.captured(1).compare(procedure, Qt::CaseInsensitive) != 0) continue;
        for (int j = i + 1; j < all.size(); ++j) {
            if (procedureEnd().match(all.at(j)).hasMatch()) return QPair<int, int>(i, j);
        }
        return QPair<int, int>(i, int(all.size()) - 1);
    }
    return std::nullopt;
}

QString withoutProcedure(const QString &stored, const QString &procedure)
{
    QStringList all = lines(stored);
    const auto range = procedureLines(stored, procedure);
    if (!range) return stored;
    int last = range->second;
    // The blank line after it goes too.
    if (last + 1 < all.size() && all.at(last + 1).trimmed().isEmpty()) ++last;
    for (int i = last; i >= range->first; --i) all.removeAt(i);
    return join(all);
}

QString withProcedure(const QString &stored, const QString &text)
{
    QStringList all = lines(stored);
    if (!all.isEmpty() && !all.last().trimmed().isEmpty() && all.size() > headerLength(all)) all.append(QString());
    all += lines(text);
    return join(all);
}

} // namespace QindaOffice::Vba
