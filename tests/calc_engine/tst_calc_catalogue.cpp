// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121): the function catalogue Insert Function and the Function
// Library read (function_catalogue.h): every function the engine registers
// has a category and a description — and no line describes a function that
// is not registered — the categories are Excel's, the argument lists parse
// out of the signature lines (optional arguments, the group a "…" repeats,
// the names of the arguments a longer call adds), and the search ranks a
// name before a description.

#include "formula_completion.h"
#include "function_catalogue.h"
#include "functions/functions.h"

#include <QtTest>

using namespace QindaOffice::Calc;

class CalcCatalogueTest : public QObject {
    Q_OBJECT

    // What the registry holds that a person can type: the operators' helper
    // names (SINGLE is '@', ANCHORARRAY '#', _TRO_* the trim references) are
    // not functions; LAMBDA, LET and ISOMITTED are evaluated by the engine
    // itself, not registered.
    static QSet<QString> typedFunctions()
    {
        QSet<QString> names;
        for (auto it = functionRegistry().cbegin(); it != functionRegistry().cend(); ++it) {
            if (it.key() != QLatin1String("SINGLE") && it.key() != QLatin1String("ANCHORARRAY")
                && !it.key().startsWith(QLatin1Char('_'))) {
                names.insert(it.key());
            }
        }
        for (const QString &form : {QStringLiteral("LAMBDA"), QStringLiteral("LET"), QStringLiteral("ISOMITTED")}) {
            names.insert(form);
        }
        return names;
    }

private slots:
    void everyRegisteredFunctionHasAnEntryAndNoEntryLacksOne()
    {
        const QSet<QString> registered = typedFunctions();
        const QStringList catalogued = catalogueNames();
        QSet<QString> described(catalogued.cbegin(), catalogued.cend());
        QStringList missing;
        for (const QString &name : registered) {
            if (!described.contains(name)) {
                missing.append(name);
            }
        }
        std::sort(missing.begin(), missing.end());
        QVERIFY2(missing.isEmpty(), qPrintable(QStringLiteral("registered without a catalogue line: ") + missing.join(QLatin1Char(' '))));
        QStringList stray;
        for (const QString &name : catalogued) {
            if (!registered.contains(name)) {
                stray.append(name);
            }
        }
        QVERIFY2(stray.isEmpty(), qPrintable(QStringLiteral("catalogued but not registered: ") + stray.join(QLatin1Char(' '))));
        QCOMPARE(catalogued.size(), registered.size());
    }

    void everyEntryIsCompleteAndInAnExcelCategory()
    {
        const QStringList categories = functionCategories();
        QCOMPARE(categories.first(), QStringLiteral("Financial"));
        QVERIFY(categories.contains(QStringLiteral("Lookup & Reference")));
        QVERIFY(categories.contains(QStringLiteral("Compatibility")));
        for (const QString &name : catalogueNames()) {
            const auto info = functionInfo(name);
            QVERIFY2(info.has_value(), qPrintable(name));
            QVERIFY2(categories.contains(info->category), qPrintable(name + QStringLiteral(": ") + info->category));
            QVERIFY2(info->description.size() > 12 && info->description.endsWith(QLatin1Char('.')), qPrintable(name));
            QVERIFY2(info->signature.startsWith(name + QLatin1Char('(')), qPrintable(name + QStringLiteral(" / ") + info->signature));
            // The arguments the signature lists fit the arity the registry has.
            QVERIFY2(info->minArgs <= info->maxArgs, qPrintable(name));
        }
        int placed = 0;
        for (const QString &category : categories) {
            const QStringList in = functionsInCategory(category);
            QVERIFY2(!in.isEmpty(), qPrintable(category));
            placed += int(in.size());
        }
        QCOMPARE(placed, int(catalogueNames().size())); // each function is in exactly one category
    }

    void excelFilesThemWhereExcelDoes()
    {
        const auto categoryOf = [](const char *name) { return functionInfo(QString::fromLatin1(name))->category; };
        QCOMPARE(categoryOf("SUM"), QStringLiteral("Math & Trig"));
        QCOMPARE(categoryOf("AVERAGE"), QStringLiteral("Statistical"));
        QCOMPARE(categoryOf("PMT"), QStringLiteral("Financial"));
        QCOMPARE(categoryOf("VLOOKUP"), QStringLiteral("Lookup & Reference"));
        QCOMPARE(categoryOf("XLOOKUP"), QStringLiteral("Lookup & Reference"));
        QCOMPARE(categoryOf("TODAY"), QStringLiteral("Date & Time"));
        QCOMPARE(categoryOf("CONCAT"), QStringLiteral("Text"));
        QCOMPARE(categoryOf("IF"), QStringLiteral("Logical"));
        QCOMPARE(categoryOf("LAMBDA"), QStringLiteral("Logical"));
        QCOMPARE(categoryOf("MAP"), QStringLiteral("Logical"));
        QCOMPARE(categoryOf("ISNUMBER"), QStringLiteral("Information"));
        QCOMPARE(categoryOf("DSUM"), QStringLiteral("Database"));
        QCOMPARE(categoryOf("BIN2DEC"), QStringLiteral("Engineering"));
        QCOMPARE(categoryOf("STDEV"), QStringLiteral("Compatibility"));
        QCOMPARE(categoryOf("STDEV.S"), QStringLiteral("Statistical"));
        QCOMPARE(categoryOf("ENCODEURL"), QStringLiteral("Web"));
        QVERIFY(functionsInCategory(QStringLiteral("Compatibility")).contains(QStringLiteral("NORMSDIST")));
        QVERIFY(!functionsInCategory(QStringLiteral("Statistical")).contains(QStringLiteral("NORMSDIST")));
    }

    void argumentsComeFromTheSignature()
    {
        const FunctionInfo sum = *functionInfo(QStringLiteral("sum"));
        QCOMPARE(sum.name, QStringLiteral("SUM"));
        QCOMPARE(sum.signature, QStringLiteral("SUM(number1, [number2], …)"));
        QCOMPARE(sum.arguments.size(), 2);
        QVERIFY(!sum.arguments.at(0).optional);
        QVERIFY(sum.arguments.at(1).optional);
        QVERIFY(sum.arguments.at(1).repeating);
        QCOMPARE(sum.repeatFrom, 1);
        QCOMPARE(sum.repeatSize, 1);
        QCOMPARE(sum.minArgs, 1);
        QVERIFY(sum.maxArgs >= 255);
        // A call with more arguments than the signature lists counts the group up.
        QCOMPARE(sum.argumentName(0), QStringLiteral("number1"));
        QCOMPARE(sum.argumentName(1), QStringLiteral("number2"));
        QCOMPARE(sum.argumentName(2), QStringLiteral("number3"));
        QCOMPARE(sum.argumentName(9), QStringLiteral("number10"));
        QVERIFY(sum.isOptional(5));

        const FunctionInfo iff = *functionInfo(QStringLiteral("IF"));
        QCOMPARE(iff.arguments.size(), 3);
        QCOMPARE(iff.arguments.at(0).name, QStringLiteral("logical_test"));
        QVERIFY(!iff.arguments.at(0).optional);
        QVERIFY(iff.arguments.at(1).optional); // Excel's help brackets value_if_true too
        QVERIFY(iff.arguments.at(2).optional);
        QCOMPARE(iff.repeatFrom, -1);

        // A repeating pair: criteria_range2, criteria2, then 3, 3, 4, 4, …
        const FunctionInfo sumifs = *functionInfo(QStringLiteral("SUMIFS"));
        QCOMPARE(sumifs.repeatSize, 2);
        QCOMPARE(sumifs.argumentName(3), QStringLiteral("criteria_range2"));
        QCOMPARE(sumifs.argumentName(4), QStringLiteral("criteria2"));
        QCOMPARE(sumifs.argumentName(5), QStringLiteral("criteria_range3"));
        QCOMPARE(sumifs.argumentName(6), QStringLiteral("criteria3"));

        // LAMBDA and LET are the evaluator's, with arities of their own.
        const FunctionInfo let = *functionInfo(QStringLiteral("LET"));
        QCOMPARE(let.minArgs, 3);
        QVERIFY(let.repeatFrom > 0);
        QCOMPARE(functionInfo(QStringLiteral("LAMBDA"))->minArgs, 1);
        QVERIFY(!functionInfo(QStringLiteral("NOSUCHFUNCTION")).has_value());

        QCOMPARE(parseSignatureArguments(QStringLiteral("NOW()")).size(), 0);
        int from = -2;
        int size = -2;
        const QList<FunctionArgument> parsed = parseSignatureArguments(QStringLiteral("F(a, [b, c], …)"), &from, &size);
        QCOMPARE(parsed.size(), 3);
        QCOMPARE(from, 1);
        QCOMPARE(size, 2);
    }

    void searchRanksNamesBeforeDescriptions()
    {
        const QStringList hits = searchFunctions(QStringLiteral("sum"));
        QVERIFY(hits.size() > 5);
        QCOMPARE(hits.first(), QStringLiteral("SUM"));
        QVERIFY(hits.indexOf(QStringLiteral("SUMIF")) < hits.indexOf(QStringLiteral("AVERAGE")) || !hits.contains(QStringLiteral("AVERAGE")));
        // A word of the description finds the function; two words must both match.
        const QStringList byDescription = searchFunctions(QStringLiteral("internal rate of return"));
        QVERIFY(byDescription.contains(QStringLiteral("IRR")));
        QVERIFY(byDescription.contains(QStringLiteral("MIRR")));
        QVERIFY(!byDescription.contains(QStringLiteral("SUM")));
        QVERIFY(searchFunctions(QStringLiteral("zzzzqqq")).isEmpty());
        QVERIFY(searchFunctions(QString()).isEmpty());
        QCOMPARE(searchFunctions(QStringLiteral("sum"), 3).size(), 3);
    }
};

QTEST_APPLESS_MAIN(CalcCatalogueTest)
#include "tst_calc_catalogue.moc"
