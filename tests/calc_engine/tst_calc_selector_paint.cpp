// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_fixture.h"
#include "selector_author.h"
#include "selector_edit.h"
#include "selector_paint.h"
#include <QGuiApplication>
#include <QPainter>
#include <QImage>
#include <QDir>
using namespace PivotTest;
class CalcSelectorPaintTest : public QObject {
    Q_OBJECT
private slots:
    void calendarHitRegionsAndNativeStyle()
    {
        Workbook book; fillSales(book); const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](auto &p, const auto &cache) { pivotPlaceField(p, cache, 0, PivotArea::Rows); pivotPlaceField(p, cache, 3, PivotArea::Values); }));
        SelectorRequest request; request.pivot = ref; request.kind = SelectorKind::Timeline; request.fieldName = QStringLiteral("Date"); request.placement.sheet = 1;
        QString error; QVERIFY2(createSelectors(book, {request}, &error).size() == 1, qPrintable(error));
        auto view = book.selectorViews.first(); view.widthPx = 500; view.heightPx = 180; view.scrollPosition = QDate(2024, 2, 15);
        const auto timeline = selectorPresentation(book, view); QVERIFY2(timeline.problem.isEmpty(), qPrintable(timeline.problem));
        QList<SelectorHit> periods; for (const auto &hit : timeline.hits) if (hit.dates) periods.append(hit);
        QVERIFY(!periods.isEmpty()); QCOMPARE(periods.first().dates->first, QDate(2024, 2, 1)); QCOMPARE(periods.first().dates->last, QDate(2024, 2, 29));
        for (qsizetype i = 0; i < timeline.hits.size(); ++i) QCOMPARE(selectorHitAt(timeline, timeline.hits.at(i).rect.center()), qint32(i));
        request.kind = SelectorKind::Slicer; request.fieldName = QStringLiteral("Region"); QVERIFY(createSelectors(book, {request}, &error).size() == 1);
        view = book.selectorViews.last(); view.style = QStringLiteral("CustomSlicer");
        book.source.styles.extLst = QStringLiteral("<extLst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\"><ext uri=\"test\"><x14:dxfs count=\"1\"><dxf><fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFDA3670\"/></patternFill></fill></dxf></x14:dxfs><x14:slicerStyles defaultSlicerStyle=\"CustomSlicer\"><x14:slicerStyle name=\"CustomSlicer\"><x14:slicerStyleElements><x14:slicerStyleElement type=\"selectedItemWithData\" dxfId=\"0\"/></x14:slicerStyleElements></x14:slicerStyle></x14:slicerStyles></ext></extLst>");
        const auto slicer = selectorPresentation(book, view); QCOMPARE(slicer.styles.value(QStringLiteral("selectedItemWithData")).fill, QColor(QStringLiteral("#DA3670")));
        QVERIFY(selectorStyleNames(book, SelectorKind::Slicer).contains(QStringLiteral("CustomSlicer")));
    }
    void detachedPresentationPaintsAtBothWidths_data()
    {
        QTest::addColumn<int>("width"); QTest::newRow("wide") << 1280; QTest::newRow("narrow") << 520;
    }
    void detachedPresentationPaintsAtBothWidths()
    {
        QFETCH(int, width);
        Workbook book; fillSales(book); const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](auto &p, const auto &cache) { pivotPlaceField(p, cache, 0, PivotArea::Rows); pivotPlaceField(p, cache, 3, PivotArea::Values); }));
        SelectorRequest slicer; slicer.pivot = ref; slicer.fieldName = QStringLiteral("Region"); slicer.placement.sheet = 1;
        auto timeline = slicer; timeline.kind = SelectorKind::Timeline; timeline.fieldName = QStringLiteral("Date");
        QString error; QVERIFY2(createSelectors(book, {slicer, timeline}, &error).size() == 2, qPrintable(error));
        QVERIFY(setSelectorSelection(book, book.selectorCaches.first().id, {QStringLiteral("East")}, false, &error));
        QVERIFY(setTimelineSelection(book, book.selectorCaches.last().id, TimelineRange{QDate(2024, 1, 1), QDate(2024, 3, 31)}, &error));
        QImage image(width, 600, QImage::Format_ARGB32_Premultiplied); image.fill(Qt::white); QPainter painter(&image);
        auto first = book.selectorViews.first(); first.widthPx = 280; first.heightPx = 270; first.caption = QStringLiteral("Sales region");
        const auto firstLayout = selectorPresentation(book, first); QVERIFY(firstLayout.problem.isEmpty());
        paintSelector(painter, first, firstLayout, QRectF(24, 24, 280, 270));
        auto second = book.selectorViews.last(); second.widthPx = width - 48; second.heightPx = 190; second.caption = QStringLiteral("Order date"); second.scrollPosition = QDate(2024, 1, 1);
        const auto secondLayout = selectorPresentation(book, second); QVERIFY(secondLayout.problem.isEmpty());
        paintSelector(painter, second, secondLayout, QRectF(24, 330, width - 48, 190)); painter.end();
        QVERIFY(image.pixelColor(30, 30) != QColor(Qt::transparent));
        const auto dir = qEnvironmentVariable("QQO_GRAB_DIR");
        if (!dir.isEmpty()) { QVERIFY(QDir().mkpath(dir)); QVERIFY(image.save(QDir(dir).filePath(QStringLiteral("selectors_%1.png").arg(width)))); }
        // A presentation is detached: clearing the original document does not
        // invalidate layout/font/value storage used by queued print painting.
        book.selectorCaches.clear(); book.selectorViews.clear();
        QImage copy(280, 270, QImage::Format_ARGB32_Premultiplied); copy.fill(Qt::white); QPainter again(&copy);
        paintSelector(again, first, firstLayout, QRectF(0, 0, 280, 270)); again.end();
        QCOMPARE(copy.pixelColor(8, 8), image.pixelColor(32, 32));
    }
};
int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen"); QGuiApplication app(argc, argv); CalcSelectorPaintTest test; return QTest::qExec(&test, argc, argv);
}
#include "tst_calc_selector_paint.moc"
