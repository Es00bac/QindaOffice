// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "image_geometry.h"
#include "calc_io_schema.h"
#include "excel_package.h"
#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QtTest>
using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
namespace Ooxml = QindaOffice::Ooxml;

namespace {
QByteArray picture(QColor color = Qt::blue)
{
    QImage image(40, 20, QImage::Format_RGB32); image.fill(color);
    QByteArray bytes; QBuffer buffer(&bytes); buffer.open(QIODevice::WriteOnly); image.save(&buffer, "PNG"); return bytes;
}
QByteArray marker(const QByteArray &kind, int row, int col, int dx, int dy)
{
    return '<' + kind + "><s:col>" + QByteArray::number(col) + "</s:col><s:colOff>" + QByteArray::number(dx)
        + "</s:colOff><s:row>" + QByteArray::number(row) + "</s:row><s:rowOff>" + QByteArray::number(dy) + "</s:rowOff></" + kind + '>';
}
ExcelWorkbook fixture()
{
    ExcelWorkbook book;
    ExcelSheet sheet(QStringLiteral("Pictures"));
    sheet.afterData = "<drawing r:id=\"art\"/>";
    sheet.rels = {{QStringLiteral("art"), officeRel("drawing"), QStringLiteral("odd/art/objects.xml")}};
    book.sheets.append(sheet);
    QByteArray anchors;
    const QList<QByteArray> modes{"oneCellAnchor", "twoCellAnchor", "twoCellAnchor", "twoCellAnchor", "absoluteAnchor"};
    for (int i = 0; i < modes.size(); ++i) {
        anchors += '<' + QByteArray("s:") + modes[i];
        if (i == 2) anchors += " editAs=\"oneCell\"";
        if (i == 3) anchors += " editAs=\"absolute\"";
        anchors += '>';
        if (i == 4) anchors += "<s:pos x=\"1234567\" y=\"2345678\"/>";
        else anchors += marker("s:from", 3, 2, 9526, 19051);
        if (i >= 1 && i <= 3) anchors += marker("s:to", 9, 5, 28576, 38101);
        else anchors += "<s:ext cx=\"1905001\" cy=\"952501\"/>";
        anchors += "<s:pic><s:nvPicPr><s:cNvPr id=\"" + QByteArray::number(i + 1) + "\" name=\"Keep " + QByteArray::number(i) + "\" descr=\"Source description\"><d:hlinkClick z:id=\"link\"/></s:cNvPr>"
            "<s:cNvPicPr><d:picLocks noChangeAspect=\"1\" noCrop=\"1\"/></s:cNvPicPr></s:nvPicPr>"
            "<s:blipFill><d:blip z:embed=\"photo\"><d:extLst><d:ext uri=\"urn:picture-test\"><test:detail xmlns:test=\"urn:test\" value=\"kept\"/></d:ext></d:extLst></d:blip>"
            "<d:srcRect l=\"25000\" t=\"10000\" r=\"-10000\" b=\"0\"/><d:stretch><d:fillRect/></d:stretch></s:blipFill>"
            "<s:spPr><d:xfrm rot=\"5400000\" flipH=\"1\" flipV=\"true\"><d:off x=\"777\" y=\"888\"/><d:ext cx=\"1905001\" cy=\"952501\"/></d:xfrm>"
            "<d:prstGeom prst=\"rect\"><d:avLst/></d:prstGeom><d:ln w=\"12700\"><d:solidFill><d:srgbClr val=\"123456\"/></d:solidFill></d:ln>"
            "<d:effectLst><d:outerShdw blurRad=\"10000\" dist=\"20000\" dir=\"2700000\"><d:srgbClr val=\"000000\"/></d:outerShdw></d:effectLst></s:spPr></s:pic>"
            "<s:clientData fLocksWithSheet=\"0\" fPrintsWithSheet=\"0\"/></s:" + modes[i] + '>';
    }
    const QByteArray xml = "<s:wsDr xmlns:s=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:d=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:z=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">" + anchors + "</s:wsDr>";
    book.parts.append({QStringLiteral("odd/art/objects.xml"), xml, QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"),
        {{QStringLiteral("photo"), officeRel("image"), QStringLiteral("odd/assets/picture.png")},
         {QStringLiteral("link"), officeRel("hyperlink"), QStringLiteral("https://example.org/picture"), true}}});
    book.parts.append({QStringLiteral("odd/assets/picture.png"), picture(), QStringLiteral("image/png"), {}});
    return book;
}
}

class CalcIoPicturesTest : public QObject {
    Q_OBJECT
private slots:
    void worksheetDimensionsRemainSparseAndStable()
    {
        Workbook book; auto &sheet = book.addSheet(QStringLiteral("Dimensions"));
        book.setCellInput(0, {0, 0}, QStringLiteral("One cell"));
        sheet.setColumnWidth(Sheet::kMaxCols - 1, 250);
        const qreal normal = sheet.standardColumnWidth();
        QTemporaryDir dir; const QString path = dir.filePath(QStringLiteral("dimensions.xlsx")); QString error;
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        QCOMPARE(back.sheetAt(0).standardColumnWidth(), normal);
        QCOMPARE(back.sheetAt(0).columnWidth(8000), normal);
        QVERIFY(qAbs(back.sheetAt(0).columnWidth(Sheet::kMaxCols - 1) - 250) < 0.001);
        QCOMPARE(back.sheetAt(0).sizedColumns(), QList<qint32>{Sheet::kMaxCols - 1});
    }

    void importedGeometryAndRelationshipsSurvive()
    {
        QTemporaryDir dir; const QString input = dir.filePath(QStringLiteral("input.xlsx"));
        QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(fixture().build()); file.close();
        QQO_VERIFY_XLSX_SCHEMA(input);
        Workbook book; QString error;
        QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
        QCOMPARE(book.images.size(), 5);
        QCOMPARE(book.images[0].offsetX, 9526 / 9525.0); QCOMPARE(book.images[0].offsetY, 19051 / 9525.0);
        QVERIFY(qAbs(book.images[0].widthPx - 1905001 / 9525.0) < 1e-9);
        QCOMPARE(book.images[0].rotation, 90.0); QVERIFY(book.images[0].flipH); QVERIFY(book.images[0].flipV);
        QCOMPARE(book.images[0].cropLeft, 0.25); QCOMPARE(book.images[0].cropTop, 0.1); QCOMPARE(book.images[0].cropRight, -0.1);
        QVERIFY(!book.images[0].locked); QVERIFY(!book.images[0].printable); QVERIFY(book.images[0].lockAspect);
        QCOMPARE(book.images[1].placement, ImageSpec::Placement::MoveAndSize);
        QCOMPARE(book.images[2].placement, ImageSpec::Placement::Move);
        QCOMPARE(book.images[3].placement, ImageSpec::Placement::Free);
        QCOMPARE(book.images[4].placement, ImageSpec::Placement::Free);
        QCOMPARE(book.images[4].absoluteX, 1234567 / 9525.0);
        QList<QRectF> frames; for (const auto &image : book.images) frames.append(imageFrame(image, book.sheetAt(0)));
        for (int pass = 0; pass < 2; ++pass) {
            const QString path = dir.filePath(QStringLiteral("save-%1.xlsx").arg(pass));
            QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
            const auto package = Ooxml::Package::load(path, &error); QVERIFY(package);
            const QByteArray drawing = package->data(QStringLiteral("xl/drawings/drawing1.xml"));
            QCOMPARE(drawing.count("outerShdw"), 10); // opening and closing tags
            QCOMPARE(drawing.count("value=\"kept\""), 5); QCOMPARE(drawing.count("noCrop=\"1\""), 5);
            const auto tree = Ooxml::parseXml(drawing); QVERIFY(tree);
            const QString r = QString::fromUtf16(Ooxml::Ns::R), a = QString::fromUtf16(Ooxml::Ns::A);
            for (const auto *anchor : tree->elements()) {
                const auto *link = anchor->descendant(a, u"hlinkClick"); QVERIFY(link);
                const auto rel = package->relationship(QStringLiteral("xl/drawings/drawing1.xml"), link->attribute(r, u"id"));
                QVERIFY(rel); QVERIFY(rel->external); QCOMPARE(rel->target, QStringLiteral("https://example.org/picture"));
                const auto *xfrm = anchor->descendant(a, u"xfrm"); QVERIFY(xfrm);
                QCOMPARE(xfrm->child(a, u"off")->attr(u"x"), QStringLiteral("777")); // untouched transform retained
            }
            Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error)); QCOMPARE(back.images.size(), 5);
            for (int i = 0; i < 5; ++i) {
                QVERIFY(qAbs(imageFrame(back.images[i], back.sheetAt(0)).x() - frames[i].x()) < 1.0 / 9525);
                QVERIFY(qAbs(imageFrame(back.images[i], back.sheetAt(0)).width() - frames[i].width()) < 1.0 / 9525);
                QCOMPARE(*back.images[i].bytes, picture());
            }
            book = std::move(back);
        }
    }

    void placementSurvivesChangedColumnGeometry()
    {
        QTemporaryDir dir; const QString input = dir.filePath(QStringLiteral("input.xlsx"));
        QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(fixture().build()); file.close();
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
        QList<QRectF> before;
        for (const auto &image : book.images) before.append(imageFrame(image, book.sheetAt(0)));
        auto &sheet = book.sheetAt(0);
        sheet.setColumnWidth(0, sheet.columnWidth(0) + 10);
        sheet.setColumnWidth(3, sheet.columnWidth(3) + 30);
        const QString path = dir.filePath(QStringLiteral("resized.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        QCOMPARE(back.images.size(), 5);
        for (int i = 0; i < 5; ++i) {
            const auto frame = imageFrame(back.images[i], back.sheetAt(0));
            const qreal shift = i <= 2 ? 10 : 0;
            const qreal grow = i == 1 ? 30 : 0;
            QVERIFY(qAbs(frame.x() - before[i].x() - shift) < 0.001);
            QVERIFY(qAbs(frame.width() - before[i].width() - grow) < 0.001);
        }
    }

    void movedDeletedAndNewPicturesKeepIndependentMediaAndOrder()
    {
        QTemporaryDir dir; const QString input = dir.filePath(QStringLiteral("input.xlsx"));
        QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(fixture().build()); file.close();
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
        book.addSheet(QStringLiteral("Target"));
        book.images.removeAt(0);
        book.images[0].sheet = 1;
        QVERIFY(setImageFrame(book.images[0], book.sheetAt(1), QRectF(55.25, 40.5, 100.25, 80.75)));
        book.images[0].bytes = QSharedPointer<const QByteArray>::create(picture(Qt::green));
        book.images[0].info.description = QStringLiteral("Edited alt text"); book.images[0].info.edited = true;
        ImageSpec fresh; fresh.bytes = QSharedPointer<const QByteArray>::create(picture(Qt::red));
        fresh.widthPx = 60; fresh.heightPx = 30; fresh.sheet = 1; fresh.info.name = QStringLiteral("New on top"); book.images.append(fresh);
        const QString path = dir.filePath(QStringLiteral("out.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error)); QCOMPARE(back.images.size(), 5);
        QList<ImageSpec> target;
        for (const auto &image : back.images) {
            if (image.sheet == 1) target.append(image);
            else QCOMPARE(*image.bytes, picture());
        }
        QCOMPARE(target.size(), 2); QCOMPARE(*target[0].bytes, picture(Qt::green)); QCOMPARE(*target[1].bytes, picture(Qt::red));
        QCOMPARE(target[0].info.description, QStringLiteral("Edited alt text"));
        QCOMPARE(target[1].info.name, QStringLiteral("New on top"));
        const QRectF frame = imageFrame(target[0], back.sheetAt(1));
        QVERIFY(qAbs(frame.x() - 55.25) <= 1.0 / 9525);
        QVERIFY(qAbs(frame.y() - 40.5) <= 1.0 / 9525);
        QVERIFY(qAbs(frame.width() - 100.25) <= 2.0 / 9525);
        QVERIFY(qAbs(frame.height() - 80.75) <= 2.0 / 9525);
        const auto package = Ooxml::Package::load(path, &error); QVERIFY(package);
        QString drawingPart;
        for (const auto &rel : package->relationships(QStringLiteral("xl/worksheets/sheet2.xml")))
            if (rel.type.endsWith(u"/drawing")) drawingPart = package->targetPart(QStringLiteral("xl/worksheets/sheet2.xml"), rel);
        QVERIFY(!drawingPart.isEmpty());
        const QByteArray drawing = package->data(drawingPart);
        QVERIFY(drawing.contains("outerShdw")); QVERIFY(drawing.contains("value=\"kept\""));
        QVERIFY(!drawing.contains("x=\"777\""));
    }
};
QTEST_GUILESS_MAIN(CalcIoPicturesTest)
#include "tst_calc_io_pictures.moc"
