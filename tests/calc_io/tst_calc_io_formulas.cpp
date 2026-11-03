// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121): the Formulas tab's file state, from Excel-shaped packages
// built by hand (ECMA-376 / [MS-XLSX]) and through a save:
//  - <calcPr>: calcMode, iterate, iterateCount, iterateDelta, fullPrecision,
//    calcOnSave read into the workbook, written back with the attributes the
//    model does not hold kept, and a circular workbook opened with iteration
//    on settles instead of showing the cycle error;
//  - <sheetView showFormulas>, <ignoredErrors> and <cellWatches> read, written
//    in the schema's places (the source's <ignoredErrors> is no longer carried
//    a second time) and read back equal;
//  - defined names' comment attribute, workbook- and sheet-scoped.
// Every saved package is validated against the ECMA-376 schemas.

#include "xlsx_bridge.h"

#include "calc_io_schema.h"
#include "carry_inspect.h"
#include "excel_inspect.h"
#include "excel_package.h"

#include "workbook.h"

#include <QFile>
#include <QTemporaryDir>

#include <QtTest>

using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
using QindaOffice::Ooxml::Package;

namespace {

QByteArray cell(const char *ref, const char *value)
{
    return QByteArrayLiteral("<c r=\"") + ref + QByteArrayLiteral("\"><v>") + value + QByteArrayLiteral("</v></c>");
}

QByteArray formula(const char *ref, const char *f, const char *value)
{
    return QByteArrayLiteral("<c r=\"") + ref + QByteArrayLiteral("\"><f>") + f + QByteArrayLiteral("</f><v>") + value
        + QByteArrayLiteral("</v></c>");
}

CellAddr at(const char *a1)
{
    const QString text = QString::fromLatin1(a1);
    return {text.mid(1).toInt() - 1, text.at(0).unicode() - 'A'};
}

double number(const Workbook &wb, const char *a1, qint32 sheet = 0)
{
    return toNumber(wb.cellValue(sheet, at(a1).row, at(a1).col)).value_or(-1e300);
}

} // namespace

class CalcIoFormulasTest : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString path(const QString &name) const { return m_dir.filePath(name); }

    bool open(const QByteArray &bytes, const QString &name, Workbook *wb)
    {
        QFile file(path(name));
        if (!file.open(QIODevice::WriteOnly)) {
            return false;
        }
        file.write(bytes);
        file.close();
        const QString schema = xlsxSchemaErrors(path(name));
        if (!schema.isEmpty()) {
            qWarning("package %s is not schema-valid: %s", qPrintable(name), qPrintable(schema));
            return false;
        }
        QString error;
        return IO::readXlsxFile(path(name), wb, &error);
    }

    std::shared_ptr<const Package> save(const Workbook &wb, const QString &name)
    {
        QString error;
        if (!IO::writeXlsxFile(wb, path(name), &error)) {
            qWarning("write failed: %s", qPrintable(error));
            return nullptr;
        }
        const QString schema = xlsxSchemaErrors(path(name));
        if (!schema.isEmpty()) {
            qWarning("saved package is not schema-valid: %s", qPrintable(schema));
            return nullptr;
        }
        keepForInspection(path(name));
        return Package::load(path(name), &error);
    }

    static QString calcPrAttribute(const Package &package, const char16_t *name)
    {
        const QindaOffice::Ooxml::XmlElementPtr root = package.xml(QStringLiteral("xl/workbook.xml"));
        const QindaOffice::Ooxml::XmlElement *calc = root ? root->child(sml(), u"calcPr") : nullptr;
        return calc != nullptr ? calc->attr(name) : QStringLiteral("<no calcPr>");
    }

private slots:
    void calcPrIsReadFromAnExcelPackage()
    {
        ExcelWorkbook book;
        book.sheets = {ExcelSheet(QStringLiteral("Sheet1"), QByteArrayLiteral("<row r=\"1\">") + cell("A1", "1") + formula("B1", "A1*2", "2")
                                                                 + QByteArrayLiteral("</row>"))};
        book.calcPrAttributes = QByteArrayLiteral(" calcMode=\"manual\" iterate=\"1\" iterateCount=\"50\" iterateDelta=\"0.01\""
                                                   " fullPrecision=\"0\" calcOnSave=\"0\" concurrentCalc=\"0\"");
        Workbook wb;
        QVERIFY(open(book.build(), QStringLiteral("manual.xlsx"), &wb));
        const CalcSettings settings = wb.calcSettings();
        QCOMPARE(settings.mode, CalcSettings::Mode::Manual);
        QVERIFY(settings.iterate);
        QCOMPARE(settings.iterateCount, 50);
        QCOMPARE(settings.iterateDelta, 0.01);
        QVERIFY(!settings.fullPrecision);
        QVERIFY(!settings.calcOnSave);
        QVERIFY(settings.kept.contains({QStringLiteral("concurrentCalc"), QStringLiteral("0")}));
        QVERIFY(settings.kept.contains({QStringLiteral("calcId"), QStringLiteral("191029")}));

        ExcelWorkbook plain;
        plain.sheets = book.sheets;
        Workbook defaults;
        QVERIFY(open(plain.build(), QStringLiteral("default.xlsx"), &defaults));
        QCOMPARE(defaults.calcSettings().mode, CalcSettings::Mode::Automatic);
        QVERIFY(!defaults.calcSettings().iterate);
        QCOMPARE(defaults.calcSettings().iterateCount, 100);
        QCOMPARE(defaults.calcSettings().iterateDelta, 0.001);
        QVERIFY(defaults.calcSettings().fullPrecision);
        QVERIFY(defaults.calcSettings().calcOnSave);

        ExcelWorkbook other;
        other.sheets = book.sheets;
        other.calcPrAttributes = QByteArrayLiteral(" calcMode=\"autoNoTable\"");
        Workbook noTables;
        QVERIFY(open(other.build(), QStringLiteral("notables.xlsx"), &noTables));
        QCOMPARE(noTables.calcSettings().mode, CalcSettings::Mode::AutomaticExceptTables);
    }

    void calcPrIsWrittenBackAndReadEqual()
    {
        ExcelWorkbook book;
        book.sheets = {ExcelSheet(QStringLiteral("Sheet1"), QByteArrayLiteral("<row r=\"1\">") + cell("A1", "1") + formula("B1", "A1*2", "2")
                                                                 + QByteArrayLiteral("</row>"))};
        book.calcPrAttributes = QByteArrayLiteral(" calcMode=\"manual\" iterate=\"1\" iterateCount=\"50\" iterateDelta=\"0.01\""
                                                   " fullPrecision=\"0\" calcOnSave=\"0\" concurrentCalc=\"0\"");
        Workbook wb;
        QVERIFY(open(book.build(), QStringLiteral("manual.xlsx"), &wb));
        const auto saved = save(wb, QStringLiteral("saved-manual.xlsx"));
        QVERIFY(saved != nullptr);
        QCOMPARE(calcPrAttribute(*saved, u"calcMode"), QStringLiteral("manual"));
        QCOMPARE(calcPrAttribute(*saved, u"iterate"), QStringLiteral("1"));
        QCOMPARE(calcPrAttribute(*saved, u"iterateCount"), QStringLiteral("50"));
        QCOMPARE(calcPrAttribute(*saved, u"iterateDelta"), QStringLiteral("0.01"));
        QCOMPARE(calcPrAttribute(*saved, u"fullPrecision"), QStringLiteral("0"));
        QCOMPARE(calcPrAttribute(*saved, u"calcOnSave"), QStringLiteral("0"));
        QCOMPARE(calcPrAttribute(*saved, u"concurrentCalc"), QStringLiteral("0")); // kept as read
        QCOMPARE(calcPrAttribute(*saved, u"fullCalcOnLoad"), QStringLiteral("1"));
        Workbook again;
        QString error;
        QVERIFY2(IO::readXlsxFile(path(QStringLiteral("saved-manual.xlsx")), &again, &error), qPrintable(error));
        QCOMPARE(again.calcSettings(), wb.calcSettings());
        // A workbook at the defaults writes none of the optional attributes.
        Workbook fresh;
        fresh.addSheet(QStringLiteral("Sheet1"));
        const auto plain = save(fresh, QStringLiteral("saved-default.xlsx"));
        QVERIFY(plain != nullptr);
        for (const char16_t *name : {u"calcMode", u"iterate", u"iterateCount", u"iterateDelta", u"fullPrecision", u"calcOnSave"}) {
            QVERIFY2(calcPrAttribute(*plain, name).isEmpty(), qPrintable(QString::fromUtf16(name)));
        }
        QCOMPARE(calcPrAttribute(*plain, u"fullCalcOnLoad"), QStringLiteral("1"));
    }

    void aCircularWorkbookOpensSettledWhenIterationIsOn()
    {
        // Excel saved B1 = A1 * 0.5 and A1 = B1 + 1 with iteration on; the cached values are one step apart.
        const QByteArray rows = QByteArrayLiteral("<row r=\"1\">") + formula("A1", "B1+1", "1.99") + formula("B1", "A1*0.5", "0.995")
            + QByteArrayLiteral("</row>");
        ExcelWorkbook on;
        on.sheets = {ExcelSheet(QStringLiteral("Sheet1"), rows)};
        on.calcPrAttributes = QByteArrayLiteral(" iterate=\"1\" iterateDelta=\"0.0001\"");
        Workbook wb;
        QVERIFY(open(on.build(), QStringLiteral("iterate.xlsx"), &wb));
        QVERIFY2(qAbs(number(wb, "A1") - 2.0) < 0.001, qPrintable(QString::number(number(wb, "A1"), 'f', 6)));
        QVERIFY2(qAbs(number(wb, "B1") - 1.0) < 0.001, qPrintable(QString::number(number(wb, "B1"), 'f', 6)));
        QCOMPARE(wb.circularReferences().size(), 1);
        // The same cells with iteration off are the cycle error, not a settled value.
        ExcelWorkbook off;
        off.sheets = on.sheets;
        Workbook plain;
        QVERIFY(open(off.build(), QStringLiteral("no-iterate.xlsx"), &plain));
        QCOMPARE(plain.cellValue(0, 0, 0), Value(Err::Circular));
    }

    void showFormulasIgnoredErrorsAndWatchesRoundTrip()
    {
        ExcelWorkbook book;
        ExcelSheet sheet(QStringLiteral("Sheet1"),
                         QByteArrayLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>123</t></is></c>") + formula("B1", "1/0", "0")
                             + QByteArrayLiteral("</row>"));
        sheet.beforeData = QByteArrayLiteral("<sheetViews><sheetView showFormulas=\"1\" workbookViewId=\"0\"/></sheetViews>");
        sheet.afterData = QByteArrayLiteral(
            "<cellWatches><cellWatch r=\"B2\"/><cellWatch r=\"D4\"/></cellWatches>"
            "<ignoredErrors><ignoredError sqref=\"A1:A3 C5\" numberStoredAsText=\"1\" evalError=\"1\"/>"
            "<ignoredError sqref=\"B7\" formula=\"1\" formulaRange=\"1\" unlockedFormula=\"1\" emptyCellReference=\"1\""
            " listDataValidation=\"1\" twoDigitTextYear=\"1\" calculatedColumn=\"1\"/></ignoredErrors>");
        book.sheets = {sheet, ExcelSheet(QStringLiteral("Second"), QByteArray())};
        Workbook wb;
        QVERIFY(open(book.build(), QStringLiteral("audit.xlsx"), &wb));
        const Sheet &read = wb.sheetAt(0);
        QVERIFY(read.showFormulas());
        QVERIFY(!wb.sheetAt(1).showFormulas());
        QCOMPARE(read.watches(), (QList<CellAddr>{at("B2"), at("D4")}));
        QCOMPARE(read.ignoredErrors().size(), 2);
        QCOMPARE(read.ignoredErrors().at(0).ranges, (QList<CellRange>{{at("A1"), at("A3")}, {at("C5"), at("C5")}}));
        QCOMPARE(read.ignoredErrors().at(0).rules,
                 quint16((1u << int(ErrorRule::NumberAsText)) | (1u << int(ErrorRule::EvalError))));
        // formula, formulaRange, unlockedFormula, emptyCellReference, listDataValidation, twoDigitTextYear, calculatedColumn:
        // every rule but evalError and numberStoredAsText.
        QCOMPARE(read.ignoredErrors().at(1).rules,
                 quint16(((1u << kErrorRuleCount) - 1) & ~((1u << int(ErrorRule::EvalError)) | (1u << int(ErrorRule::NumberAsText)))));
        QVERIFY(read.isErrorIgnored(at("A2"), ErrorRule::NumberAsText));
        QVERIFY(!read.isErrorIgnored(at("A2"), ErrorRule::TwoDigitYear));
        QVERIFY(read.isErrorIgnored(at("B7"), ErrorRule::TableDataInvalid));

        const auto saved = save(wb, QStringLiteral("saved-audit.xlsx"));
        QVERIFY(saved != nullptr);
        const QindaOffice::Ooxml::XmlElementPtr root = saved->xml(QStringLiteral("xl/worksheets/sheet1.xml"));
        QVERIFY(root != nullptr);
        const auto *views = root->child(sml(), u"sheetViews");
        QVERIFY(views != nullptr);
        QCOMPARE(views->child(sml(), u"sheetView")->attr(u"showFormulas"), QStringLiteral("1"));
        const auto *watches = root->child(sml(), u"cellWatches");
        QVERIFY(watches != nullptr);
        QCOMPARE(watches->elements(sml(), u"cellWatch").size(), 2);
        const auto *ignored = root->child(sml(), u"ignoredErrors"); // exactly one: the source's is not carried a second time
        QVERIFY(ignored != nullptr);
        QCOMPARE(root->elements(sml(), u"ignoredErrors").size(), 1);
        QCOMPARE(ignored->elements(sml(), u"ignoredError").size(), 2);
        QCOMPARE(ignored->elements(sml(), u"ignoredError").first()->attr(u"sqref"), QStringLiteral("A1:A3 C5"));
        QCOMPARE(ignored->elements(sml(), u"ignoredError").first()->attr(u"numberStoredAsText"), QStringLiteral("1"));
        QCOMPARE(ignored->elements(sml(), u"ignoredError").first()->attr(u"formula"), QString());
        // The other sheet has none of it.
        const QindaOffice::Ooxml::XmlElementPtr second = saved->xml(QStringLiteral("xl/worksheets/sheet2.xml"));
        QVERIFY(second->child(sml(), u"ignoredErrors") == nullptr);
        QVERIFY(second->child(sml(), u"cellWatches") == nullptr);

        Workbook again;
        QString error;
        QVERIFY2(IO::readXlsxFile(path(QStringLiteral("saved-audit.xlsx")), &again, &error), qPrintable(error));
        QCOMPARE(again.sheetAt(0).showFormulas(), read.showFormulas());
        QCOMPARE(again.sheetAt(0).watches(), read.watches());
        QCOMPARE(again.sheetAt(0).ignoredErrors(), read.ignoredErrors());
        QVERIFY(!again.sheetAt(1).showFormulas());
        // Shown formulas alone (no pane, no selection) still make the view.
        Workbook fresh;
        fresh.addSheet(QStringLiteral("Sheet1"));
        fresh.sheetAt(0).setShowFormulas(true);
        const auto plain = save(fresh, QStringLiteral("saved-show.xlsx"));
        QVERIFY(plain != nullptr);
        QCOMPARE(plain->xml(QStringLiteral("xl/worksheets/sheet1.xml"))->child(sml(), u"sheetViews")->child(sml(), u"sheetView")->attr(u"showFormulas"),
                 QStringLiteral("1"));
    }

    void definedNameCommentsRoundTrip()
    {
        ExcelWorkbook book;
        book.sheets = {ExcelSheet(QStringLiteral("Sheet1"), QByteArrayLiteral("<row r=\"1\">") + cell("A1", "0.2") + QByteArrayLiteral("</row>")),
                       ExcelSheet(QStringLiteral("Second"), QByteArray())};
        book.definedNames = QByteArrayLiteral(
            "<definedName name=\"Rate\" comment=\"Annual rate &amp; fees\">Sheet1!$A$1</definedName>"
            "<definedName name=\"Local\" localSheetId=\"1\" comment=\"Scoped to Second\">Second!$B$2</definedName>"
            "<definedName name=\"Plain\">Sheet1!$A$1</definedName>");
        Workbook wb;
        QVERIFY(open(book.build(), QStringLiteral("names.xlsx"), &wb));
        QString rateComment;
        QString localComment;
        for (const DefinedName &name : wb.definedNames()) {
            if (name.name == QLatin1String("Rate")) {
                rateComment = name.comment;
            } else if (name.name == QLatin1String("Local")) {
                localComment = name.comment;
                QCOMPARE(name.sheet, 1);
            }
        }
        QCOMPARE(rateComment, QStringLiteral("Annual rate & fees"));
        QCOMPARE(localComment, QStringLiteral("Scoped to Second"));
        QVERIFY(wb.namedRange(QStringLiteral("PLAIN")).has_value());
        const auto saved = save(wb, QStringLiteral("saved-names.xlsx"));
        QVERIFY(saved != nullptr);
        QHash<QString, SavedName> byName;
        for (const SavedName &name : savedDefinedNames(*saved)) {
            byName.insert(name.name, name);
        }
        QCOMPARE(byName.value(QStringLiteral("Rate")).comment, QStringLiteral("Annual rate & fees"));
        QCOMPARE(byName.value(QStringLiteral("Local")).comment, QStringLiteral("Scoped to Second"));
        QCOMPARE(byName.value(QStringLiteral("Local")).localSheetId, QStringLiteral("1"));
        QVERIFY(byName.value(QStringLiteral("Plain")).comment.isEmpty());
        Workbook again;
        QString error;
        QVERIFY2(IO::readXlsxFile(path(QStringLiteral("saved-names.xlsx")), &again, &error), qPrintable(error));
        QCOMPARE(again.definedNames().size(), wb.definedNames().size());
        for (qsizetype i = 0; i < again.definedNames().size(); ++i) {
            const DefinedName &a = again.definedNames().at(i);
            const DefinedName &b = wb.definedNames().at(i);
            QCOMPARE(a.name, b.name);
            QCOMPARE(a.sheet, b.sheet);
            QCOMPARE(a.formula, b.formula);
            QCOMPARE(a.hidden, b.hidden);
            QCOMPARE(a.comment, b.comment);
        }
        // A name made after the fact — with a comment — is written the same way.
        Workbook made;
        made.addSheet(QStringLiteral("Sheet1"));
        made.setDefinedNames({DefinedName{QStringLiteral("Cost"), -1, QStringLiteral("Sheet1!$A$1:$A$3"), nullptr, false,
                                          QStringLiteral("unit cost")}});
        const auto written = save(made, QStringLiteral("made-names.xlsx"));
        QVERIFY(written != nullptr);
        QCOMPARE(savedDefinedNames(*written).first().comment, QStringLiteral("unit cost"));
    }
};

QTEST_APPLESS_MAIN(CalcIoFormulasTest)
#include "tst_calc_io_formulas.moc"
