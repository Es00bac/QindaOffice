// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_shape_clipboard.h"
#include "drawing_order.h"
#include "calc_drawing_clipboard_history.h"
#include "calc_drawing_theme.h"
#include "calc_undo.h"
#include "spreadsheet_document.h"
#include "shape_package.h"
#include "drawing_geometry.h"
#include "drawing_doc.h"
#include "shape_paint.h"
#include <QBuffer>
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QPainter>
#include <QPointer>
#include <QScopeGuard>
#include <QUndoStack>
#include <cmath>
namespace QindaOffice::Apps::QindaCalc {
namespace {
constexpr auto nativeMime = "application/x-qindacalc-shape";
constexpr auto cutMime = "application/x-qindacalc-shape-cut";
struct Cut {
    QPointer<SpreadsheetDocument> document;
    Calc::ShapeSpec shape;
    QRectF frame;
    QUuid sheet;
    QByteArray token, package;
    QMetaObject::Connection changed, destroyed;
    bool applying = false;
};
Cut &pending() { static Cut state; return state; }
void forget()
{
    QObject::disconnect(pending().changed); QObject::disconnect(pending().destroyed); pending() = {};
}
bool ownsCut()
{
    const auto *mime = QGuiApplication::clipboard()->mimeData();
    return mime && !pending().token.isEmpty() && mime->data(QString::fromLatin1(cutMime)) == pending().token;
}
QString translated(const char *text) { return QCoreApplication::translate("CalcShapeClipboard", text); }
QRectF frameOf(const Calc::ShapeSpec &shape, const Calc::Sheet &sheet)
{ return Calc::drawingFrame(shape, sheet, {}, sheet.filteredOutRows()); }
QImage preview(const Calc::Workbook &book, const Calc::ShapeSpec &shape, const QRectF &frame)
{
    const auto theme = drawingTheme(book.source); const auto bounds = Calc::shapePaintBounds(shape, frame, &theme);
    if (bounds.isEmpty()) return {};
    const qreal scale = qMin(qreal(1), 4096.0 / qMax(bounds.width(), bounds.height()));
    QImage image(QSize(qMax(1, int(std::ceil(bounds.width() * scale))), qMax(1, int(std::ceil(bounds.height() * scale)))), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent); QPainter painter(&image); painter.scale(scale, scale); painter.translate(-bounds.topLeft());
    Calc::paintShape(painter, shape, frame, &theme); return image;
}
}
const char *shapeMimeType() { return nativeMime; }
bool clipboardHasShape(const QMimeData *mime) { return mime && mime->hasFormat(QString::fromLatin1(nativeMime)); }
void cancelPendingShapeCut()
{
    const bool owned = ownsCut(); forget(); if (!owned) return;
    const auto *old = QGuiApplication::clipboard()->mimeData(); auto *copy = new QMimeData;
    for (const auto &format : old->formats()) if (format != QLatin1String(cutMime)) copy->setData(format, old->data(format));
    if (old->hasImage()) copy->setImageData(old->imageData());
    QGuiApplication::clipboard()->setMimeData(copy);
}
bool copyShapeToClipboard(SpreadsheetDocument *document, const QUuid &id, bool cut, QString *error)
{
    const auto fail = [&](const char *text) { if (error) *error = translated(text); return false; };
    const int index = document ? document->shapeIndex(id) : -1;
    if (index < 0) return fail("Select a shape to copy.");
    const auto &shape = document->workbook()->shapes[index];
    if (shape.sheet < 0 || shape.sheet >= document->workbook()->sheetCount()) return fail("This shape has no worksheet.");
    const auto &sheet = document->workbook()->sheetAt(shape.sheet);
    if (cut && ((shape.locked && sheet.protection().objects) || Drawing::Doc(shape.part).hasLock(u"noMove")))
        return fail("This shape cannot be moved.");
    const auto package = Calc::IO::shapePackage(*document->workbook(), shape, error); if (package.isEmpty()) return false;
    const auto frame = frameOf(shape, sheet); const auto raster = preview(*document->workbook(), shape, frame);
    auto *mime = new QMimeData; mime->setData(QString::fromLatin1(nativeMime), package);
    mime->setText(Drawing::Doc(shape.part).plainText());
    if (!raster.isNull()) {
        mime->setImageData(raster); QByteArray png; QBuffer buffer(&png); buffer.open(QIODevice::WriteOnly); raster.save(&buffer, "PNG");
        mime->setData(QStringLiteral("image/png"), png);
    }
    forget();
    if (cut) {
        auto &state = pending(); state.document = document; state.shape = shape; state.frame = frame; state.sheet = sheet.identity();
        state.package = package; state.token = QUuid::createUuid().toByteArray(); mime->setData(QString::fromLatin1(cutMime), state.token);
        state.changed = QObject::connect(document, &SpreadsheetDocument::contentChanged, qApp, [] { if (!pending().applying) cancelPendingShapeCut(); });
        state.destroyed = QObject::connect(document, &QObject::destroyed, qApp, [] { cancelPendingShapeCut(); });
    }
    static const auto watch = QObject::connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, qApp, [] {
        if (!pending().token.isEmpty() && !ownsCut()) forget();
    });
    Q_UNUSED(watch);
    QGuiApplication::clipboard()->setMimeData(mime); if (error) error->clear(); return true;
}
QUuid pasteShapeFromClipboard(SpreadsheetDocument *document, Calc::CellAddr at, QString *error)
{
    const auto fail = [&](const char *text) { if (error) *error = translated(text); return QUuid{}; };
    const auto *mime = QGuiApplication::clipboard()->mimeData();
    if (!document || !clipboardHasShape(mime)) return fail("There is no native shape to paste.");
    auto *book = document->workbook(); const auto &sheet = book->sheetAt(document->activeSheet());
    if (sheet.isChartSheet()) return fail("Paste this shape onto a worksheet.");
    if (!at.isValid() || at.row >= Calc::Sheet::kMaxRows || at.col >= Calc::Sheet::kMaxCols) return fail("Choose a cell inside the worksheet.");
    const auto token = mime->data(QString::fromLatin1(cutMime)); QPointer<SpreadsheetDocument> source; int sourceIndex = -1;
    if (!token.isEmpty()) {
        if (!ownsCut() || !pending().document || mime->data(QString::fromLatin1(nativeMime)) != pending().package)
            return fail("The original cut shape is no longer available. Copy it again.");
        source = pending().document; sourceIndex = source->shapeIndex(pending().shape.id);
        if (sourceIndex < 0 || source->workbook()->shapes[sourceIndex] != pending().shape
            || pending().shape.sheet < 0 || pending().shape.sheet >= source->workbook()->sheetCount()
            || source->workbook()->sheetAt(pending().shape.sheet).identity() != pending().sheet
            || frameOf(pending().shape, source->workbook()->sheetAt(pending().shape.sheet)) != pending().frame)
            return fail("The cut shape changed. Copy it again.");
        if ((pending().shape.locked && source->workbook()->sheetAt(pending().shape.sheet).protection().objects)
            || Drawing::Doc(pending().shape.part).hasLock(u"noMove")) return fail("The cut shape is now protected.");
    }
    if (sheet.protection().objects && !(source == document && pending().shape.sheet == document->activeSheet() && !pending().shape.locked))
        return fail("Drawing objects are protected on this worksheet.");
    Calc::ShapeSpec shape; QSizeF size;
    if (source == document) { shape = pending().shape; size = pending().frame.size(); }
    else {
        const auto imported = Calc::IO::shapeFromPackage(mime->data(QString::fromLatin1(nativeMime)), error); if (!imported) return {};
        shape = *imported; size = {shape.widthPx, shape.heightPx};
    }
    shape.sheet = document->activeSheet();
    if (source != document || shape.sheet != pending().shape.sheet)
        shape.zOrder = Calc::nextDrawingZOrder(*book, shape.sheet);
    const auto filtered = sheet.filteredOutRows();
    const QPointF origin(Calc::imageAxisPosition(sheet, at.col, false), Calc::imageAxisPosition(sheet, at.row, true, filtered));
    if (!Calc::setDrawingFrame(shape, sheet, QRectF(origin, size), filtered, true)) return fail("The shape does not fit within the worksheet.");
    const auto before = takeSnapshot(*book, document->activeSheet());
    const auto sourceBefore = source && source != document ? std::optional(takeSnapshot(*source->workbook(), source->activeSheet())) : std::nullopt;
    const auto id = shape.id;
    if (source) pending().applying = true;
    const auto finished = qScopeGuard([token] { if (pending().token == token) pending().applying = false; });
    if (source == document) book->shapes[sourceIndex] = shape;
    else book->shapes.append(shape);
    if (source && source != document) {
        source->workbook()->shapes.removeAt(sourceIndex);
        recordDrawingMove(source, *sourceBefore, document, before, translated("Move shape"));
    } else {
        const auto after = takeSnapshot(*book, document->activeSheet());
        document->undoStack()->push(new WorkbookUndoCommand(document, before, after, translated(source ? "Move shape" : "Paste shape")));
    }
    if (!token.isEmpty() && pending().token == token && ownsCut()) { forget(); QGuiApplication::clipboard()->clear(); }
    if (error) error->clear();
    return id;
}
}
