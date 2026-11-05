// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Batch schema validation for the office_chart gates (M105, D-122): many
// chart parts against dml-chart.xsd in one xmllint run (loading the schema
// dominates the cost of one). Skipped, with an empty result, when the schema
// directory or xmllint is missing.

#include "ooxml_xml.h"
#include "chart_ex.h"
#include "support/ooxml_schema.h"

#include <QDir>
#include <QMap>
#include <QProcess>
#include <QTemporaryDir>

namespace QindaOffice::Test {

// name → xml; returns name → error text for the parts that do not validate.
inline QMap<QString, QString> validateCharts(const QMap<QString, Ooxml::XmlElementPtr> &parts)
{
    QMap<QString, QString> failures;
    if (!schemaValidationAvailable() || parts.isEmpty()) {
        return failures;
    }
    QTemporaryDir dir;
    if (!dir.isValid()) {
        failures.insert(QStringLiteral("*"), QStringLiteral("no temporary directory"));
        return failures;
    }
    QStringList args{QStringLiteral("--noout"), QStringLiteral("--nonet"), QStringLiteral("--schema"),
                     QDir(ooxmlSchemaDir()).filePath(QStringLiteral("dml-chart.xsd"))};
    QMap<QString, QString> files; // file name → part name
    int n = 0;
    for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
        if (Chart::Ex::isChart(*it.value())) {
            if (QFileInfo::exists(ooxmlSchemaDir() + QStringLiteral("/chartEx.xsd"))) {
                auto copy = it.value()->clone();
                detail::preprocess(*copy, {});
                const QString error = validateXmlPart(Ooxml::serializeDocument(*copy), QStringLiteral("chartEx.xsd"));
                if (!error.isEmpty()) failures.insert(it.key(), error);
            }
            continue;
        }
        Ooxml::XmlElementPtr copy = it.value()->clone();
        detail::preprocess(*copy, {});
        const QString file = dir.filePath(QStringLiteral("c%1.xml").arg(n++));
        QFile out(file);
        if (out.open(QIODevice::WriteOnly)) {
            out.write(Ooxml::serializeDocument(*copy));
        }
        files.insert(file, it.key());
        args.append(file);
    }
    if (files.isEmpty()) return failures;
    QProcess lint;
    lint.start(QStringLiteral("xmllint"), args);
    lint.waitForFinished(300000);
    const QStringList lines = QString::fromUtf8(lint.readAllStandardError()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        for (auto it = files.cbegin(); it != files.cend(); ++it) {
            if (line.startsWith(it.key()) && !line.endsWith(QLatin1String("validates"))) {
                QString text = line;
                text.replace(it.key(), QStringLiteral("line"));
                if (!text.endsWith(QLatin1String("fails to validate"))) {
                    failures[it.value()] += text + QLatin1Char('\n');
                } else if (!failures.contains(it.value())) {
                    failures[it.value()] = QStringLiteral("fails to validate\n");
                }
            }
        }
    }
    return failures;
}

} // namespace QindaOffice::Test
