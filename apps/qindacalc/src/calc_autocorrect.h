// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QLocale>
#include <QMap>
#include <QStringList>
namespace QindaOffice::Apps::QindaCalc {
struct AutoCorrectSettings {
    bool replaceText = true;
    bool twoInitialCapitals = false;
    bool sentenceCapitals = false;
    bool dayCapitals = false;
    bool accidentalCapsLock = false;
    QMap<QString, QString> replacements;
    QStringList capitalizationExceptions;
    QStringList sentenceExceptions;
};
// Cell-entry correction only. Formula syntax is preserved; only its double-
// quoted string literals are corrected. All replacements are whole tokens. No workbook mutation here;
// the caller commits the corrected input through its normal edit transaction.
QString autoCorrectInput(const QString &input, const AutoCorrectSettings &settings,
                         const QLocale &locale = QLocale());
}
