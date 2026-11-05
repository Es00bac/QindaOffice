// SPDX-License-Identifier: GPL-3.0-or-later
#include "qindacalc/src/calc_autocorrect.h"
#include "qindacalc/src/calc_proof_addresses.h"
#include "qindacalc/src/calc_proof_text.h"
#include <QtTest>
using namespace QindaOffice::Apps::QindaCalc;
class CalcAutoCorrectTest : public QObject {
    Q_OBJECT
private slots:
    void replacementsRespectWordsCaseAndAddresses()
    {
        AutoCorrectSettings settings; settings.replacements = {{QStringLiteral("teh"), QStringLiteral("the")},
            {QStringLiteral("(c)"), QString::fromUtf8("©")}, {QStringLiteral("in to"), QStringLiteral("into")}};
        QCOMPARE(autoCorrectInput(QStringLiteral("teh Teh TEH tehran in to (c)"), settings), QString::fromUtf8("the The THE tehran into ©"));
        const auto input = QStringLiteral("teh https://teh.invalid/teh.txt teh@example.test C:\\teh\\file.txt /tmp/teh.txt ./teh.txt \\\\teh\\share\\file.txt teh");
        const auto output = QStringLiteral("the https://teh.invalid/teh.txt teh@example.test C:\\teh\\file.txt /tmp/teh.txt ./teh.txt \\\\teh\\share\\file.txt the");
        QCOMPARE(autoCorrectInput(input, settings), output);
        const auto arbitrary = QStringLiteral("teh.cpp relative/teh.cpp?title=teh \"my folder/teh.custom\" teh");
        QCOMPARE(autoCorrectInput(arbitrary, settings), QStringLiteral("teh.cpp relative/teh.cpp?title=teh \"my folder/teh.custom\" the"));
    }
    void formulaSyntaxAndQuotedIdentifiersStayExact()
    {
        AutoCorrectSettings settings; settings.replacements = {{QStringLiteral("teh"), QStringLiteral("the")}};
        QCOMPARE(autoCorrectInput(QStringLiteral("=IF(teh=1,\"teh\",'teh sheet'!A1)"), settings),
                 QStringLiteral("=IF(teh=1,\"the\",'teh sheet'!A1)"));
        QCOMPARE(autoCorrectInput(QStringLiteral("='teh\"sheet'!A1&\"teh \"\"word\"\"\""), settings),
                 QStringLiteral("='teh\"sheet'!A1&\"the \"\"word\"\"\""));
        QCOMPARE(autoCorrectInput(QStringLiteral("'=teh"), settings), QStringLiteral("'=the"));
        QCOMPARE(autoCorrectInput(QStringLiteral("=A1&\"teh"), settings), QStringLiteral("=A1&\"teh"));
    }
    void capitalizationAndExceptions()
    {
        AutoCorrectSettings settings; settings.replaceText = false; settings.twoInitialCapitals = true;
        settings.sentenceCapitals = true; settings.dayCapitals = true; settings.accidentalCapsLock = true;
        settings.capitalizationExceptions = {QStringLiteral("IDs")}; settings.sentenceExceptions = {QStringLiteral("appt.")};
        QCOMPARE(autoCorrectInput(QStringLiteral("TWo IDs. monday tHIS appt. next"), settings, QLocale(QLocale::English, QLocale::UnitedStates)),
                 QStringLiteral("Two IDs. Monday This appt. next"));
        QCOMPARE(autoCorrectInput(QStringLiteral("visit /tmp/TWo.txt and https://monday.invalid/TWo"), settings),
                 QStringLiteral("Visit /tmp/TWo.txt and https://monday.invalid/TWo"));
    }
    void addressesAndRepeatedWordsKeepUtf16Positions()
    {
        const QString text = QString::fromUtf8("café café café. Good good /tmp/café.txt \"C:/my folder/teh.xlsx\" teh");
        const auto repeated = proofRepeatedWords(text);
        QCOMPARE(repeated.size(), 3);
        QList<ProofReplacement> edits;
        for (const auto &span : repeated) edits.append({span.removalStart, span.start + span.length - span.removalStart, {}});
        QCOMPARE(replacedProofText(text, edits), QString::fromUtf8("café. Good /tmp/café.txt \"C:/my folder/teh.xlsx\" teh"));
        QVERIFY(proofRepeatedWords(QStringLiteral("&Lword &P word"), true).isEmpty());
        const auto words = proofWords(text);
        QVERIFY(words.size() < proofWords(text, false, false).size());
    }
    void disabledAndBounded()
    {
        AutoCorrectSettings settings; settings.replaceText = false;
        settings.replacements = {{QStringLiteral("teh"), QStringLiteral("the")}};
        QCOMPARE(autoCorrectInput(QStringLiteral("teh"), settings), QStringLiteral("teh"));
        settings.replaceText = true; settings.replacements = {{QStringLiteral("x"), QString(32768, QLatin1Char('x'))}};
        QCOMPARE(autoCorrectInput(QStringLiteral("x"), settings), QStringLiteral("x"));
    }
};
QTEST_GUILESS_MAIN(CalcAutoCorrectTest)
#include "tst_calc_autocorrect.moc"
