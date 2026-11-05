// SPDX-License-Identifier: GPL-3.0-or-later
// office_chart gate (M105, D-122): every kind of the catalogue is generated
// the way Excel writes it, validates against dml-chart.xsd, reads back as the
// plot it was made as, and paints; QQO_GRAB_DIR receives a contact sheet of
// them all for review.

#include "chart_catalog.h"
#include "chart_new.h"
#include "chart_paint.h"
#include "chart_read.h"
#include "chart_samples.h"

#include "ooxml_xml.h"
#include "support/ooxml_schema.h"

#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QtTest>

using namespace QindaOffice;
using namespace QindaOffice::Chart;

class ChartKindsTest : public QObject {
    Q_OBJECT
private slots:
    void catalogueIsConsistent();
    void everyKindIsSchemaValidAndReadsBack();
    void everyKindPaints();
    void everyKindPreservesCallerClip();
};

namespace {

QImage render(const Model &model, QSize size, const PaintOptions &options = {})
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    QPainter painter(&image);
    PaintOptions o = options;
    o.pointScale = 96.0 / 72.0;
    paint(&painter, QRectF(QPointF(0, 0), QSizeF(size)), model, o);
    return image;
}

int distinctColours(const QImage &image)
{
    QSet<QRgb> colours;
    for (int y = 0; y < image.height(); y += 2) {
        for (int x = 0; x < image.width(); x += 2) {
            colours.insert(image.pixel(x, y));
        }
    }
    return int(colours.size());
}

} // namespace

void ChartKindsTest::everyKindPreservesCallerClip()
{
    const QRect clip(30, 40, 120, 90);
    for (const auto &kind : chartKinds()) {
        QImage image(QSize(480, 288), QImage::Format_RGB32);
        image.fill(Qt::magenta);
        QPainter painter(&image);
        painter.setClipRect(clip);
        // The ordinary all-kinds gate below builds the same sample model.
        const auto model = readModel(*newChartSpace(Test::ChartSamples::sample(kind.id)));
        PaintOptions options;
        options.surface = Qt::white;
        paint(&painter, QRectF(0, 0, 480, 288), model, options);
        painter.end();
        int changed = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (clip.contains(x, y)) {
                    changed += image.pixel(x, y) != qRgb(255, 0, 255) ? 1 : 0;
                } else {
                    QVERIFY2(image.pixel(x, y) == qRgb(255, 0, 255), qPrintable(kind.id));
                }
            }
        }
        QVERIFY2(changed > 0, qPrintable(kind.id));
    }
}

void ChartKindsTest::catalogueIsConsistent()
{
    QSet<QString> ids;
    for (const ChartKind &kind : chartKinds()) {
        QVERIFY2(!ids.contains(kind.id), qPrintable(kind.id));
        ids.insert(kind.id);
        QVERIFY2(!kind.element.isEmpty() && !kind.label.isEmpty(), qPrintable(kind.id));
        QVERIFY(chartFamilies().contains(kind.family));
    }
    QVERIFY(chartKinds().size() >= 50);
    QVERIFY(kindById(QStringLiteral("column.clustered")) != nullptr);
    QVERIFY(kindById(QStringLiteral("nope")) == nullptr);
}

void ChartKindsTest::everyKindIsSchemaValidAndReadsBack()
{
    for (const ChartKind &kind : chartKinds()) {
        const NewChart spec = Test::ChartSamples::sample(kind.id);
        const Ooxml::XmlElementPtr part = newChartSpace(spec);
        QVERIFY2(part, qPrintable(kind.id));
        const QByteArray xml = Ooxml::serializeDocument(*part);
        if (Test::schemaValidationAvailable() && (!kind.extended || QFileInfo::exists(Test::ooxmlSchemaDir() + QStringLiteral("/chartEx.xsd")))) {
            const QString error = Test::validateXmlPart(xml, kind.extended ? QStringLiteral("chartEx.xsd") : QStringLiteral("dml-chart.xsd"));
            QVERIFY2(error.isEmpty(), qPrintable(kind.id + ": " + error));
        }
        const Model model = readModel(*part);
        QVERIFY2(!model.isEmpty(), qPrintable(kind.id));
        QVERIFY2(model.series.size() == spec.series.size(), qPrintable(kind.id));
        // The plot of the kind (stock volume variants add a column plot).
        const QString plotElement = kind.volume ? QStringLiteral("stockChart") : kind.element;
        bool found = false;
        for (const Plot &plot : model.plots) {
            found = found || plot.element == plotElement;
        }
        QVERIFY2(found, qPrintable(kind.id));
        const QString back = kindIdOf(model, kind.volume ? 1 : 0);
        QVERIFY2(!back.isEmpty(), qPrintable(kind.id));
        const ChartKind *backKind = kindById(back);
        QVERIFY2(backKind != nullptr && backKind->element == plotElement, qPrintable(kind.id + " -> " + back));
        QCOMPARE(model.series.first().values, spec.series.first().values);
        QCOMPARE(model.series.first().name, spec.series.first().name);
    }
}

void ChartKindsTest::everyKindPaints()
{
    const QSize cell(480, 288);
    const int columns = 4;
    const int count = int(chartKinds().size());
    const int rows = (count + columns - 1) / columns;
    QImage sheet(cell.width() * columns, cell.height() * rows, QImage::Format_ARGB32_Premultiplied);
    sheet.fill(QColor(0xf0, 0xf0, 0xf0));
    QPainter sheetPainter(&sheet);
    int index = 0;
    for (const ChartKind &kind : chartKinds()) {
        const Model model = readModel(*newChartSpace(Test::ChartSamples::sample(kind.id)));
        const QImage image = render(model, cell);
        QVERIFY2(distinctColours(image) > 4, qPrintable(kind.id));
        sheetPainter.drawImage((index % columns) * cell.width(), (index / columns) * cell.height(), image);
        ++index;
    }
    sheetPainter.end();
    const QString dir = qEnvironmentVariable("QQO_GRAB_DIR");
    if (!dir.isEmpty()) {
        QDir().mkpath(dir);
        QVERIFY(sheet.save(dir + QStringLiteral("/chart_kinds.png")));
    }
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    ChartKindsTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_chart_kinds.moc"
