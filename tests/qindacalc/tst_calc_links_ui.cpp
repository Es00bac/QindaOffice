// SPDX-License-Identifier: GPL-3.0-or-later
// M103 (D-119) through the real QindaCalc window and document (the 3-D half
// is tst_calc_3d_ui).
//   * a workbook with links to other workbooks opens WITHOUT reading them and
//     shows Excel's notice bar (Update / Don't Update);
//   * Data ▸ Edit Links: Update Values from source files the test writes,
//     Change Source, Open Source, Break Link with undo, the status column,
//     a typed [Book3.xlsx]Sheet1!A1 making a link that is saved as a part;
//   * the Data tab's Queries & Connections group wide and squeezed.
// Grabs (QQO_GRAB_DIR): M103-*.png at 1280 and 520 px.

#include "calc_m78_support.h"
#include "calc_io/carry_inspect.h"
#include "calc_io/excel_package.h"
#include "support/quick_dump.h"
#include "xlsx_bridge.h"

#include "external_links.h"
#include "preferences.h"
#include "structure.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;

namespace {

QByteArray head()
{
    return QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n");
}

// What Excel had cached for Book2.xlsx when it saved main.xlsx: stale values.
QByteArray staleCache()
{
    return head()
        + "<externalLink xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
          "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
          "<externalBook r:id=\"rId1\"><sheetNames><sheetName val=\"Sheet1\"/></sheetNames><sheetDataSet>"
          "<sheetData sheetId=\"0\"><row r=\"1\"><cell r=\"A1\"><v>10</v></cell><cell r=\"B1\" t=\"str\"><v>stale</v></cell></row>"
          "<row r=\"2\"><cell r=\"A2\"><v>20</v></cell></row><row r=\"3\"><cell r=\"A3\"><v>30</v></cell></row></sheetData>"
          "</sheetDataSet></externalBook></externalLink>";
}

// main.xlsx: formulas on Sheet "Calc" over the cache of Book2.xlsx.
QByteArray mainPackage()
{
    ExcelWorkbook book;
    book.sheets = {ExcelSheet(
        QStringLiteral("Calc"),
        "<row r=\"1\"><c r=\"A1\"><f>[1]Sheet1!A1*2</f><v>20</v></c></row>"
        "<row r=\"2\"><c r=\"A2\"><f>SUM([1]Sheet1!A1:A3)</f><v>60</v></c></row>"
        "<row r=\"3\"><c r=\"A3\" t=\"str\"><f>[1]Sheet1!B1</f><v>stale</v></c></row>"
        "<row r=\"4\"><c r=\"A4\"><v>5</v></c></row>")};
    book.parts.append({QStringLiteral("xl/externalLinks/externalLink1.xml"), staleCache(), smlType("externalLink+xml"),
                       {{QStringLiteral("rId1"), officeRel("externalLinkPath"), QStringLiteral("Book2.xlsx"), true}}});
    book.workbookRels.append({QStringLiteral("rIdExt1"), officeRel("externalLink"), QStringLiteral("xl/externalLinks/externalLink1.xml")});
    book.afterSheets = QByteArrayLiteral("<externalReferences><externalReference r:id=\"rIdExt1\"/></externalReferences>");
    return book.build();
}

// A source workbook with Sheet1 A1:A3 and B1.
bool writeSource(const QString &path, double a1, double a2, double a3, const QString &b1)
{
    Workbook source;
    source.addSheet(QStringLiteral("Sheet1"));
    source.setCellValue(0, {0, 0}, a1);
    source.setCellValue(0, {1, 0}, a2);
    source.setCellValue(0, {2, 0}, a3);
    source.setCellValue(0, {0, 1}, b1);
    return IO::writeXlsxFile(source, path);
}

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(bytes);
    return true;
}

} // namespace

class CalcLinksUiTest : public QObject {
    Q_OBJECT
private slots:
    void aWorkbookWithoutLinksShowsNoNotice();
    void openingReadsNothingAndAsksFirst();
    void dontUpdateKeepsTheSavedValues();
    void editLinksUpdatesChangesOpensAndBreaks();
    void aLinkThatIsNoWorkbookIsListedAndLeftAlone();
    void aMissingSourceSaysSo();
    void aTypedReferenceMakesALinkThatIsSaved();
    void theDataTabHoldsEditLinks();
    void theLightThemeShowsTheSameBarAndDialog();
    void linksSurviveRecovery();

private:
    // Loads main.xlsx (and writes its sources) next to each other in `dir`.
    static bool loadMain(Scene &scene, const QTemporaryDir &dir)
    {
        if (!writeFile(dir.filePath(QStringLiteral("main.xlsx")), mainPackage())
            || !writeSource(dir.filePath(QStringLiteral("Book2.xlsx")), 100, 200, 300, QStringLiteral("fresh"))
            || !writeSource(dir.filePath(QStringLiteral("Other.xlsx")), 7, 8, 9, QStringLiteral("other"))) {
            return false;
        }
        if (!scene.host.loadPath(dir.filePath(QStringLiteral("main.xlsx")))) {
            return false;
        }
        return QTest::qWaitFor([&scene] { return !scene.host.isLoading(); }, 60000);
    }
    static Value calc(Scene &scene, int row, int col = 0)
    {
        return scene.doc->workbook()->cellValue(0, row, col);
    }
    static QQuickItem *noticeBar(Scene &scene) { return scene.item(QStringLiteral("linksNotice")); }
    static void click(Scene &scene, const char *name)
    {
        QQuickItem *button = scene.item(QString::fromLatin1(name));
        QVERIFY2(button != nullptr, name);
        QMetaObject::invokeMethod(button, "clicked");
        QTest::qWait(100);
    }
};

void CalcLinksUiTest::aWorkbookWithoutLinksShowsNoNotice()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QVERIFY(noticeBar(scene) != nullptr);
    QVERIFY(!noticeBar(scene)->isVisible());
    QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcEditLinks))->isEnabled());
}

void CalcLinksUiTest::openingReadsNothingAndAsksFirst()
{
    QTemporaryDir dir;
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QVERIFY(loadMain(scene, dir));
    // Book2.xlsx sits right there with different numbers, and none of them
    // is read: the cells show what the file carried.
    QCOMPARE(calc(scene, 0), Value(20.0));
    QCOMPARE(calc(scene, 1), Value(60.0));
    QCOMPARE(calc(scene, 2), Value(QStringLiteral("stale")));
    QVERIFY(scene.host.links()->updatePrompt());
    QTRY_VERIFY(noticeBar(scene)->isVisible());
    QCOMPARE(scene.doc->workbook()->externalLinks.size(), 1);
    QCOMPARE(scene.doc->workbook()->externalLinks.at(0).status, ExternalLink::Status::NotUpdated);
    QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcEditLinks))->isEnabled());
    // The formula bar shows the file's name, not its number.
    scene.grid->setCursorCell(0, 0);
    QCOMPARE(scene.host.formulaText(), QStringLiteral("=[Book2.xlsx]Sheet1!A1*2"));
    grab(scene, QStringLiteral("M103-notice-bar-1280"));
    // Update reads the sources: one undo step, the notice goes away.
    const int steps = scene.doc->undoStack()->count();
    click(scene, "linksNoticeUpdate");
    QCOMPARE(calc(scene, 0), Value(200.0));
    QCOMPARE(calc(scene, 1), Value(600.0));
    QCOMPARE(calc(scene, 2), Value(QStringLiteral("fresh")));
    QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
    QTRY_VERIFY(!noticeBar(scene)->isVisible());
    QCOMPARE(scene.doc->workbook()->externalLinks.at(0).status, ExternalLink::Status::Ok);
    scene.doc->undoStack()->undo();
    QCOMPARE(calc(scene, 0), Value(20.0));
    QCOMPARE(scene.doc->workbook()->externalLinks.at(0).status, ExternalLink::Status::NotUpdated);
}

void CalcLinksUiTest::dontUpdateKeepsTheSavedValues()
{
    QTemporaryDir dir;
    Scene scene(QSize(520, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QVERIFY(loadMain(scene, dir));
    QTRY_VERIFY(noticeBar(scene)->isVisible());
    grab(scene, QStringLiteral("M103-notice-bar-520"));
    const int steps = scene.doc->undoStack()->count();
    click(scene, "linksNoticeKeep");
    QTRY_VERIFY(!noticeBar(scene)->isVisible());
    QCOMPARE(calc(scene, 0), Value(20.0)); // nothing was read
    QCOMPARE(scene.doc->undoStack()->count(), steps);
    QCOMPARE(scene.doc->workbook()->externalLinks.at(0).status, ExternalLink::Status::NotUpdated);
}

void CalcLinksUiTest::editLinksUpdatesChangesOpensAndBreaks()
{
    QTemporaryDir dir;
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QVERIFY(loadMain(scene, dir));
    click(scene, "linksNoticeKeep");
    trigger(scene, ActionId::kCalcEditLinks);
    QVERIFY(dialogOpened(scene, "editLinksDialog"));
    // The list: the source, its type and its status.
    const auto rowText = [&scene](const char *property) {
        QQuickItem *row = scene.item(QStringLiteral("editLink_0"));
        return row != nullptr ? row->property(property).toString() : QString();
    };
    const auto field = [&scene](const char *name) {
        QQuickItem *item = scene.item(QString::fromLatin1(name));
        return item != nullptr ? item->property("value").toString() : QString();
    };
    QCOMPARE(rowText("text"), QStringLiteral("Book2.xlsx"));
    QVERIFY(rowText("secondaryText").contains(QStringLiteral("Not updated")));
    QCOMPARE(field("editLinkType"), QStringLiteral("Worksheet"));
    QCOMPARE(field("editLinkStatus"), QStringLiteral("Not updated"));
    grab(scene, QStringLiteral("M103-edit-links-1280"));

    // Update Values reads the source file: one undo step.
    int steps = scene.doc->undoStack()->count();
    click(scene, "editLinkUpdateValues");
    QCOMPARE(calc(scene, 0), Value(200.0));
    QCOMPARE(calc(scene, 1), Value(600.0));
    QCOMPARE(field("editLinkStatus"), QStringLiteral("OK"));
    QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
    QVERIFY(scene.item(QStringLiteral("editLinksNote"))->isVisible());
    grab(scene, QStringLiteral("M103-edit-links-updated-1280"));

    // Change Source: the file the dialog hands back becomes the source (kept
    // relative to this workbook) and is read. The dialog's own answer is the
    // invokable the file dialog calls.
    steps = scene.doc->undoStack()->count();
    QVERIFY(popup(scene, "changeSourceDialog") != nullptr);
    QCOMPARE(scene.host.links()->changeSource(0, QUrl::fromLocalFile(dir.filePath(QStringLiteral("Other.xlsx")))), QString());
    QCOMPARE(scene.doc->workbook()->externalLinks.at(0).target, QStringLiteral("Other.xlsx"));
    QCOMPARE(calc(scene, 0), Value(14.0));
    QCOMPARE(calc(scene, 2), Value(QStringLiteral("other")));
    QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
    QTRY_COMPARE(rowText("text"), QStringLiteral("Other.xlsx"));
    scene.doc->undoStack()->undo();
    QCOMPARE(scene.doc->workbook()->externalLinks.at(0).target, QStringLiteral("Book2.xlsx"));
    QCOMPARE(calc(scene, 0), Value(200.0));
    QTRY_COMPARE(rowText("text"), QStringLiteral("Book2.xlsx"));

    // Open Source asks the application to open the file in a window of its own.
    QSignalSpy opened(&scene.host, &QindaOffice::Quick::DocumentHost::openPathsRequested);
    QCOMPARE(scene.host.links()->openSource(0), QString());
    QCOMPARE(opened.count(), 1);
    QCOMPARE(opened.first().first().toStringList(),
             QStringList{QFileInfo(dir.filePath(QStringLiteral("Book2.xlsx"))).absoluteFilePath()});
    QVERIFY(QFile::remove(dir.filePath(QStringLiteral("Book2.xlsx"))));
    QVERIFY(scene.host.links()->openSource(0).contains(QStringLiteral("not found")));
    QCOMPARE(opened.count(), 1);

    // Break Link asks first; then the formulas are the values they showed
    // (the undone Change Source above is dropped from the redo side).
    steps = scene.doc->undoStack()->index();
    click(scene, "editLinkBreak");
    QVERIFY(dialogOpened(scene, "breakLinkDialog"));
    grab(scene, QStringLiteral("M103-break-link-1280"));
    QVERIFY(answer(scene, "breakLinkDialog", true));
    QVERIFY(scene.doc->workbook()->externalLinks.isEmpty());
    QCOMPARE(scene.doc->undoStack()->index(), steps + 1);
    const Sheet &calcSheet = scene.doc->workbook()->sheetAt(0);
    for (const qint32 row : {0, 1, 2}) {
        QVERIFY2(calcSheet.cellAt({row, 0}) != nullptr && !calcSheet.cellAt({row, 0})->hasFormula(), qPrintable(QString::number(row)));
    }
    QCOMPARE(calc(scene, 0), Value(200.0));
    QCOMPARE(calc(scene, 1), Value(600.0));
    QCOMPARE(calc(scene, 2), Value(QStringLiteral("fresh")));
    QCOMPARE(calc(scene, 3), Value(5.0)); // a plain cell is untouched
    QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcEditLinks))->isEnabled());
    QTRY_VERIFY(scene.item(QStringLiteral("editLink_0")) == nullptr);
    // Undo brings the link and the formulas back.
    scene.doc->undoStack()->undo();
    QCOMPARE(scene.doc->workbook()->externalLinks.size(), 1);
    QCOMPARE(scene.doc->workbook()->sheetAt(0).cellAt({0, 0})->formula, QStringLiteral("[1]Sheet1!A1*2")); // a new Sheet: undo rebuilt them
    QCOMPARE(calc(scene, 0), Value(200.0));
    QTRY_VERIFY(scene.item(QStringLiteral("editLink_0")) != nullptr);
    QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcEditLinks))->isEnabled());
}

void CalcLinksUiTest::aLinkThatIsNoWorkbookIsListedAndLeftAlone()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    ExternalLink dde;
    dde.kind = ExternalLink::Kind::Dde;
    scene.doc->workbook()->externalLinks.append(dde);
    scene.host.links()->documentOpened(); // what opening a file with a link does
    const QVariantList rows = scene.host.links()->sources();
    QCOMPARE(rows.size(), 1);
    const QVariantMap row = rows.first().toMap();
    QCOMPARE(row.value(QStringLiteral("type")).toString(), QStringLiteral("DDE"));
    QCOMPARE(row.value(QStringLiteral("status")).toString(), QStringLiteral("Not supported"));
    QCOMPARE(row.value(QStringLiteral("kind")).toString(), QStringLiteral("unsupported"));
    QCOMPARE(row.value(QStringLiteral("updatable")).toBool(), false);
    // Nothing reads it, changes it or breaks it.
    const int steps = scene.doc->undoStack()->count();
    QVERIFY(scene.host.links()->breakLink(0).contains(QStringLiteral("cannot")));
    QVERIFY(scene.host.links()->openSource(0).contains(QStringLiteral("no workbook")));
    QVERIFY(scene.host.links()->changeSource(0, QUrl::fromLocalFile(QStringLiteral("/tmp/x.xlsx"))).contains(QStringLiteral("cannot")));
    QCOMPARE(scene.doc->undoStack()->count(), steps);
    QCOMPARE(scene.doc->workbook()->externalLinks.size(), 1);
    trigger(scene, ActionId::kCalcEditLinks);
    QVERIFY(dialogOpened(scene, "editLinksDialog"));
    QQuickItem *update = scene.item(QStringLiteral("editLinkUpdateValues"));
    QVERIFY(update != nullptr);
    QVERIFY(!update->property("available").toBool());
}

void CalcLinksUiTest::aMissingSourceSaysSo()
{
    QTemporaryDir dir;
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QVERIFY(loadMain(scene, dir));
    QVERIFY(QFile::remove(dir.filePath(QStringLiteral("Book2.xlsx"))));
    const int steps = scene.doc->undoStack()->count();
    const QString problem = scene.host.links()->updateValues({0});
    QVERIFY2(problem.contains(QStringLiteral("not found")), qPrintable(problem));
    QCOMPARE(scene.doc->workbook()->externalLinks.at(0).status, ExternalLink::Status::SourceNotFound);
    QCOMPARE(calc(scene, 0), Value(20.0)); // the saved values stay
    QCOMPARE(scene.doc->undoStack()->count(), steps);
    QCOMPARE(scene.host.links()->sources().first().toMap().value(QStringLiteral("status")).toString(), QStringLiteral("Source not found"));
    trigger(scene, ActionId::kCalcEditLinks);
    QVERIFY(dialogOpened(scene, "editLinksDialog"));
    grab(scene, QStringLiteral("M103-edit-links-missing-1280"));
}

void CalcLinksUiTest::aTypedReferenceMakesALinkThatIsSaved()
{
    QTemporaryDir dir;
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QVERIFY(writeSource(dir.filePath(QStringLiteral("Book3.xlsx")), 1, 2, 3, QStringLiteral("three")));
    type(scene, 0, 0, QStringLiteral("=[Book3.xlsx]Sheet1!A2*10"));
    QCOMPARE(scene.doc->workbook()->externalLinks.size(), 1);
    QCOMPARE(calc(scene, 0), Value(Err::Ref)); // no values yet: Excel's #REF!
    QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcEditLinks))->isEnabled());
    const QString path = dir.filePath(QStringLiteral("new.xlsx"));
    QString error;
    QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
    QCOMPARE(scene.host.links()->updateValues({0}), QString());
    QCOMPARE(calc(scene, 0), Value(20.0));
    QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
    const auto package = QindaOffice::Ooxml::Package::load(path);
    QVERIFY(package != nullptr);
    int parts = 0;
    for (const QString &name : package->partNames()) {
        parts += name.startsWith(QLatin1String("xl/externalLinks/externalLink")) && name.endsWith(QLatin1String(".xml"));
    }
    QCOMPARE(parts, 1);
    QVERIFY(package->data(QStringLiteral("xl/externalLinks/externalLink1.xml")).contains("<sheetName val=\"Sheet1\"/>"));
    QVERIFY(brokenWiring(*package).isEmpty());
    // Reading the saved file back: the link, its cache, no notice bar read of the file.
    Scene again(QSize(1280, 800));
    QVERIFY2(again.ready(), qPrintable(again.error));
    QVERIFY(again.host.loadPath(path));
    QVERIFY(QTest::qWaitFor([&again] { return !again.host.isLoading(); }, 60000));
    QCOMPARE(again.doc->workbook()->externalLinks.size(), 1);
    QCOMPARE(again.doc->workbook()->cellValue(0, 0, 0), Value(20.0));
}

void CalcLinksUiTest::theDataTabHoldsEditLinks()
{
    QTemporaryDir dir;
    for (const int width : {1280, 520}) {
        Scene scene(QSize(width, 700));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QVERIFY(loadMain(scene, dir));
        QQuickItem *ribbon = scene.item(QStringLiteral("officeRibbon"));
        QVERIFY(ribbon != nullptr);
        QVariant ok;
        QMetaObject::invokeMethod(ribbon, "activateTab", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, QStringLiteral("data")));
        QVERIFY(ok.toBool());
        QTest::qWait(250);
        QQuickItem *button = findItem(ribbon, QStringLiteral("ribbonAction_") + QString::fromLatin1(ActionId::kCalcEditLinks));
        QVERIFY2(button != nullptr && button->isVisible(), "Edit Links on the Data tab");
        grab(scene, QStringLiteral("M103-ribbon-data-%1").arg(width));
    }
}

void CalcLinksUiTest::theLightThemeShowsTheSameBarAndDialog()
{
    // The notice bar and the dialog are toolkit controls on theme roles: they
    // must read on the light preset as well (for the eye; nothing to assert
    // beyond what the dark gates already do).
    using QindaOffice::Quick::Preferences;
    Preferences::instance().setThemePreset(QStringLiteral("sloom-light"));
    {
        QTemporaryDir dir;
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QVERIFY(loadMain(scene, dir));
        QTRY_VERIFY(noticeBar(scene)->isVisible());
        grab(scene, QStringLiteral("M103-notice-bar-light-1280"));
        click(scene, "linksNoticeUpdate");
        trigger(scene, ActionId::kCalcEditLinks);
        QVERIFY(dialogOpened(scene, "editLinksDialog"));
        QCOMPARE(scene.item(QStringLiteral("editLinkStatus"))->property("value").toString(), QStringLiteral("OK"));
        grab(scene, QStringLiteral("M103-edit-links-light-1280"));
    }
    Preferences::instance().setThemePreset(QStringLiteral("sloom-dark"));
}

void CalcLinksUiTest::linksSurviveRecovery()
{
    QTemporaryDir dir;
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QVERIFY(loadMain(scene, dir));
    QCOMPARE(scene.host.links()->updateValues({0}), QString());
    SpreadsheetDocument recovered;
    QString error;
    QVERIFY2(recovered.loadRecovery(scene.doc->recoverySnapshot(), &error), qPrintable(error));
    QCOMPARE(recovered.workbook()->externalLinks, scene.doc->workbook()->externalLinks);
    QCOMPARE(recovered.workbook()->cellValue(0, 0, 0), Value(200.0));
    QCOMPARE(recovered.workbook()->externalLinks.at(0).status, ExternalLink::Status::Ok);
    QVERIFY(recovered.workbook()->externalLinks.at(0).modified);
    // The recovered workbook saves the refreshed cache.
    const QString path = dir.filePath(QStringLiteral("recovered.xlsx"));
    QVERIFY2(recovered.save(path, &error), qPrintable(error));
    const auto package = QindaOffice::Ooxml::Package::load(path);
    QVERIFY(package != nullptr);
    QVERIFY(package->data(QStringLiteral("xl/externalLinks/externalLink1.xml")).contains("<v>100</v>"));
}

CALC_TEST_MAIN(CalcLinksUiTest)
#include "tst_calc_links_ui.moc"
