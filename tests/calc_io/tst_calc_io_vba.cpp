// SPDX-License-Identifier: GPL-3.0-or-later
// M114 (D-131): macro workbooks' VBA projects through calc_io. A project
// made by vba_project from module sources in a hand-built .xlsm reads
// into Workbook::vba (names, kinds, code); saved untouched it is the same
// bytes (and keeps its signature); edited, it is written again — one
// xl/vbaProject.bin, Excel's content type and relationship, no stale
// signature — and reads back with the edits; a new project in a workbook
// that had none gets the same; an .xlsx keeps none and says so; locked and
// unreadable projects are kept as they are. LibreOffice re-opens a written
// project and imports its modules (the independent check of the writer).

#include "xlsx_bridge.h"
#include "calc_io_schema.h"
#include "carry_fixtures.h"
#include "carry_inspect.h"
#include "support/soffice_env.h"

#include "cfb_reader.h"
#include "cfb_writer.h"
#include "ovba_crypt.h"
#include "vba_project.h"

#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

using namespace QindaOffice;
using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
using Ooxml::Package;

namespace {

const QString kWorkbook = QStringLiteral("xl/workbook.xml");

QByteArray projectBytes(bool withForm = false)
{
    Vba::Project project;
    project.modules = {
        {QStringLiteral("ThisWorkbook"), {}, Vba::ModuleKind::Document,
         QStringLiteral("Attribute VB_Name = \"ThisWorkbook\"\nAttribute VB_Base = \"0{00020819-0000-0000-C000-000000000046}\"\n"
                        "Private Sub Workbook_Open()\nEnd Sub\n"), {}, 0, false, false},
        {QStringLiteral("Sheet1"), {}, Vba::ModuleKind::Document,
         QStringLiteral("Attribute VB_Name = \"Sheet1\"\nAttribute VB_Base = \"0{00020820-0000-0000-C000-000000000046}\"\n"), {}, 0, false, false},
        {QStringLiteral("Module1"), {}, Vba::ModuleKind::Standard,
         QStringLiteral("Attribute VB_Name = \"Module1\"\nSub Hello()\n    Range(\"A1\").Value = \"Hi\"\nEnd Sub\n"), {}, 0, false, false},
        {QStringLiteral("Class1"), {}, Vba::ModuleKind::Class,
         QStringLiteral("VERSION 1.0 CLASS\nBEGIN\n  MultiUse = -1  'True\nEND\nAttribute VB_Name = \"Class1\"\nPublic Total As Long\n"), {}, 0, false, false}};
    Q_UNUSED(withForm);
    QByteArray bin;
    QString error;
    if (!Vba::writeProject(project, {}, &bin, &error)) qWarning() << error;
    return bin;
}

ExcelWorkbook macroWorkbook(const QByteArray &bin)
{
    ExcelWorkbook book = macroBook();
    book.parts[0].data = bin;
    return book;
}

QString fodsText(const QString &fods)
{
    QFile file(fods);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

} // namespace

class CalcIoVbaTest : public QObject {
    Q_OBJECT
private slots:
    void readsTheModules();
    void untouchedProjectIsTheSameBytes();
    void editedProjectIsWrittenAgain();
    void newProjectInAWorkbookWithoutOne();
    void xlsxKeepsNoProject();
    void lockedAndUnreadableProjects();
    void libreOfficeImportsTheWrittenProject();

private:
    QTemporaryDir m_dir;
    QString path(const QString &name) const { return m_dir.filePath(name); }
    bool open(const ExcelWorkbook &book, const QString &name, Workbook *wb, QStringList *warnings = nullptr)
    {
        QFile file(path(name));
        if (!file.open(QIODevice::WriteOnly)) return false;
        file.write(book.build());
        file.close();
        const QString schema = xlsxSchemaErrors(path(name));
        if (!schema.isEmpty()) {
            qWarning("fixture %s is not schema-valid: %s", qPrintable(name), qPrintable(schema));
            return false;
        }
        QString error;
        return IO::readXlsxFile(path(name), wb, &error, warnings);
    }
    std::shared_ptr<const Package> save(const Workbook &wb, const QString &name, QStringList *warnings = nullptr)
    {
        QString error;
        if (!IO::writeXlsxFile(wb, path(name), &error, warnings)) {
            qWarning("write failed: %s", qPrintable(error));
            return nullptr;
        }
        const QString schema = xlsxSchemaErrors(path(name));
        if (!schema.isEmpty()) {
            qWarning("saved package is not schema-valid: %s", qPrintable(schema));
            return nullptr;
        }
        keepForInspection(path(name));
        auto package = Package::load(path(name), &error);
        if (package) {
            const QStringList broken = brokenWiring(*package);
            if (!broken.isEmpty()) {
                qWarning("broken wiring: %s", qPrintable(broken.join(QLatin1String("; "))));
                return nullptr;
            }
        }
        return package;
    }
    QByteArray savedProject(const Package &package)
    {
        const QStringList projects = partsByType(package, kWorkbook, msRel("2006/relationships/vbaProject"));
        return projects.size() == 1 ? package.data(projects.first()) : QByteArray();
    }
};

void CalcIoVbaTest::readsTheModules()
{
    Workbook wb;
    QVERIFY(open(macroWorkbook(projectBytes()), QStringLiteral("read.xlsm"), &wb));
    QCOMPARE(wb.vba.state, WorkbookVba::State::Editable);
    QVERIFY(!wb.vba.edited);
    QCOMPARE(wb.vba.projectName, QStringLiteral("VBAProject"));
    QCOMPARE(wb.vba.modules.size(), 4);
    QCOMPARE(wb.vba.modules[0].kind, VbaModuleSource::Kind::Document);
    QCOMPARE(wb.vba.modules[2].kind, VbaModuleSource::Kind::Standard);
    QCOMPARE(wb.vba.modules[3].kind, VbaModuleSource::Kind::Class);
    QVERIFY(wb.vba.module(QStringLiteral("module1"))->code.contains(QLatin1String("Range(\"A1\").Value = \"Hi\"")));
    QCOMPARE(wb.source.codeName, QStringLiteral("ThisWorkbook"));
    QCOMPARE(wb.sheetAt(0).source().codeName, QStringLiteral("Sheet1"));
}

void CalcIoVbaTest::untouchedProjectIsTheSameBytes()
{
    const QByteArray bin = projectBytes();
    Workbook wb;
    QVERIFY(open(macroWorkbook(bin), QStringLiteral("same.xlsm"), &wb));
    wb.setCellInput(0, {4, 4}, QStringLiteral("edited cells, not code"));
    const auto package = save(wb, QStringLiteral("same-saved.xlsm"));
    QVERIFY(package);
    QCOMPARE(savedProject(*package), bin);
    const QStringList projects = partsByType(*package, kWorkbook, msRel("2006/relationships/vbaProject"));
    QCOMPARE(partsByType(*package, projects.first(), msRel("2006/relationships/vbaProjectSignature")).size(), 1);
}

void CalcIoVbaTest::editedProjectIsWrittenAgain()
{
    Workbook wb;
    QVERIFY(open(macroWorkbook(projectBytes()), QStringLiteral("edit.xlsm"), &wb));
    wb.vba.modules[2].code += QStringLiteral("Sub Added()\n    MsgBox \"new\"\nEnd Sub\n");
    wb.vba.modules.append({QStringLiteral("Module2"), VbaModuleSource::Kind::Standard, QStringLiteral("Attribute VB_Name = \"Module2\"\n")});
    wb.vba.edited = true;
    const auto package = save(wb, QStringLiteral("edit-saved.xlsm"));
    QVERIFY(package);
    QCOMPARE(package->contentType(kWorkbook), QStringLiteral("application/vnd.ms-excel.sheet.macroEnabled.main+xml"));
    const QStringList projects = partsByType(*package, kWorkbook, msRel("2006/relationships/vbaProject"));
    QCOMPARE(projects, QStringList{QStringLiteral("xl/vbaProject.bin")});
    QCOMPARE(package->contentType(projects.first()), QStringLiteral("application/vnd.ms-office.vbaProject"));
    // The edit invalidates the signature: it is not carried.
    for (const QString &part : package->partNames()) QVERIFY2(!part.contains(QLatin1String("Signature")), qPrintable(part));
    Vba::Project project;
    QString error;
    QVERIFY2(Vba::readProject(package->data(projects.first()), &project, &error), qPrintable(error));
    QCOMPARE(project.modules.size(), 5);
    QVERIFY(project.modules[2].code.contains(QLatin1String("Sub Added()")));
    QCOMPARE(project.modules[4].name, QStringLiteral("Module2"));
    // Opened again, the workbook holds the edited project, unedited.
    Workbook again;
    QStringList warnings;
    QVERIFY(IO::readXlsxFile(path(QStringLiteral("edit-saved.xlsm")), &again, &error, &warnings));
    QCOMPARE(again.vba.modules.size(), 5);
    QVERIFY(!again.vba.edited);
    QCOMPARE(again.vba.modules[2].code, wb.vba.modules[2].code);
}

void CalcIoVbaTest::newProjectInAWorkbookWithoutOne()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("Sheet1"));
    wb.setCellInput(0, {0, 0}, QStringLiteral("1"));
    wb.source.codeName = QStringLiteral("ThisWorkbook");
    SheetSource source = wb.sheetAt(0).source();
    source.codeName = QStringLiteral("Sheet1");
    wb.sheetAt(0).setSource(source);
    wb.vba.state = WorkbookVba::State::Editable;
    wb.vba.edited = true;
    wb.vba.modules = {{QStringLiteral("ThisWorkbook"), VbaModuleSource::Kind::Document, QStringLiteral("Attribute VB_Name = \"ThisWorkbook\"\n")},
                      {QStringLiteral("Sheet1"), VbaModuleSource::Kind::Document, QStringLiteral("Attribute VB_Name = \"Sheet1\"\n")},
                      {QStringLiteral("Module1"), VbaModuleSource::Kind::Standard,
                       QStringLiteral("Attribute VB_Name = \"Module1\"\nFunction Twice(x)\n    Twice = x * 2\nEnd Function\n")},
                      // A document module whose sheet is gone is not written.
                      {QStringLiteral("Sheet9"), VbaModuleSource::Kind::Document, QStringLiteral("Attribute VB_Name = \"Sheet9\"\n")}};
    const auto package = save(wb, QStringLiteral("new.xlsm"));
    QVERIFY(package);
    QCOMPARE(package->xml(kWorkbook)->child(sml(), u"workbookPr")->attr(u"codeName"), QStringLiteral("ThisWorkbook"));
    Vba::Project project;
    QString error;
    QVERIFY2(Vba::readProject(savedProject(*package), &project, &error), qPrintable(error));
    QCOMPARE(project.modules.size(), 3);
    QCOMPARE(project.modules[2].name, QStringLiteral("Module1"));
}

void CalcIoVbaTest::xlsxKeepsNoProject()
{
    Workbook wb;
    QVERIFY(open(macroWorkbook(projectBytes()), QStringLiteral("drop.xlsm"), &wb));
    wb.vba.edited = true;
    QStringList warnings;
    const auto package = save(wb, QStringLiteral("drop.xlsx"), &warnings);
    QVERIFY(package);
    for (const QString &part : package->partNames()) QVERIFY2(!part.contains(QLatin1String("vbaProject")), qPrintable(part));
    QCOMPARE(warnings.filter(QLatin1String("Macro-Enabled")).size(), 1);
}

void CalcIoVbaTest::lockedAndUnreadableProjects()
{
    // Locked for viewing: CMG says fUserProtected.
    QByteArray bin = projectBytes();
    {
        Cfb::CfbReader reader;
        Cfb::CfbNode tree;
        QString error;
        QVERIFY(reader.open(bin, &error) && Cfb::readTree(reader, &tree, &error));
        Cfb::CfbNode *project = tree.child(QStringLiteral("PROJECT"));
        QString text = QString::fromLatin1(project->data);
        const QByteArray id = text.section(QLatin1String("ID=\""), 1).section(QLatin1Char('"'), 0, 0).toLatin1();
        const QString oldCmg = text.section(QLatin1String("CMG=\""), 1).section(QLatin1Char('"'), 0, 0);
        text.replace(oldCmg, QString::fromLatin1(Vba::ovbaEncrypt(0x22, id, QByteArray::fromHex("01000000"))));
        project->data = text.toLatin1();
        QVERIFY(Cfb::writeCompoundFile(tree, &bin, &error));
    }
    Workbook locked;
    QStringList warnings;
    QVERIFY(open(macroWorkbook(bin), QStringLiteral("locked.xlsm"), &locked, &warnings));
    QCOMPARE(locked.vba.state, WorkbookVba::State::ReadOnly);
    QVERIFY(locked.vba.note.contains(QLatin1String("locked")));
    // Opaque bytes: unreadable — said by the model (QindaCalc's message
    // bar shows the note), carried as they are.
    Workbook opaque;
    QVERIFY(open(macroBook(), QStringLiteral("opaque.xlsm"), &opaque, &warnings));
    QCOMPARE(opaque.vba.state, WorkbookVba::State::Unreadable);
    QVERIFY(opaque.vba.note.contains(QLatin1String("could not be read")));
    const auto package = save(opaque, QStringLiteral("opaque-saved.xlsm"));
    QVERIFY(package);
    QCOMPARE(savedProject(*package), QByteArrayLiteral("VBA-PROJECT-OPAQUE-BYTES\x01\x02"));
}

void CalcIoVbaTest::libreOfficeImportsTheWrittenProject()
{
    QProcess probe;
    startSoffice(probe, {QStringLiteral("--headless"), QStringLiteral("--version")});
    if (!probe.waitForFinished(15000) || probe.exitCode() != 0) QSKIP("LibreOffice unavailable in this environment");
    Workbook wb;
    QVERIFY(open(macroWorkbook(projectBytes()), QStringLiteral("lo.xlsm"), &wb));
    wb.vba.modules[2].code += QStringLiteral("Sub WrittenHere()\n    Range(\"B2\").Value = 42\nEnd Sub\n");
    wb.vba.edited = true;
    QVERIFY(save(wb, QStringLiteral("lo-saved.xlsm")));
    QProcess soffice;
    startSoffice(soffice, {QStringLiteral("--headless"), QStringLiteral("--norestore"), QStringLiteral("--nologo"),
                           QStringLiteral("-env:UserInstallation=file://%1/profile").arg(m_dir.path()),
                           QStringLiteral("--convert-to"), QStringLiteral("fods"), QStringLiteral("--outdir"), path(QStringLiteral("ods")),
                           path(QStringLiteral("lo-saved.xlsm"))});
    QVERIFY(soffice.waitForFinished(180000));
    const QString fods = fodsText(path(QStringLiteral("ods/lo-saved.fods")));
    if (fods.isEmpty()) QSKIP("LibreOffice cannot convert in this environment");
    keepForInspection(path(QStringLiteral("ods/lo-saved.fods")));
    // LibreOffice decompressed our dir stream and module streams: the
    // modules and their code are in its Basic library.
    QVERIFY2(fods.contains(QLatin1String("Module1")), "no Module1 in the converted file");
    QVERIFY2(fods.contains(QLatin1String("Sub WrittenHere()")), "the edited code is missing");
    QVERIFY(fods.contains(QLatin1String("Range(&quot;B2&quot;).Value = 42")) || fods.contains(QLatin1String("Range(\"B2\").Value = 42")));
}

QTEST_GUILESS_MAIN(CalcIoVbaTest)
#include "tst_calc_io_vba.moc"
