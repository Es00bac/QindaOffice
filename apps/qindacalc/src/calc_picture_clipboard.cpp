// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_picture_clipboard.h"
#include "calc_clipboard.h"
#include "calc_undo.h"
#include "spreadsheet_document.h"
#include "picture_package.h"
#include "image_geometry.h"
#include "image_paint.h"
#include <QBuffer>
#include <QClipboard>
#include <QGuiApplication>
#include <QImageReader>
#include <QMimeData>
#include <QPainter>
#include <QPointer>
#include <QScopeGuard>
#include <QSignalBlocker>
#include <QUndoStack>
#include <cmath>

namespace QindaOffice::Apps::QindaCalc {
namespace {
constexpr auto nativeMime = "application/x-qindacalc-picture";
constexpr auto cutMime = "application/x-qindacalc-picture-cut";
struct Cut {
    QPointer<SpreadsheetDocument> doc;
    Calc::ImageSpec image;
    QRectF frame;
    QUuid sheet;
    QByteArray token, package;
    QMetaObject::Connection changed, destroyed;
    bool applying = false;
};
Cut &pending() { static Cut cut; return cut; }
void forget()
{
    QObject::disconnect(pending().changed); QObject::disconnect(pending().destroyed);
    pending() = {};
}
bool ownsCut()
{
    const auto *mime = QGuiApplication::clipboard()->mimeData();
    return mime && !pending().token.isEmpty()
        && mime->data(QString::fromLatin1(cutMime)) == pending().token;
}
QRectF frameOf(const Calc::ImageSpec &image, const Calc::Sheet &sheet)
{
    QBuffer buffer; if (image.bytes) buffer.setData(*image.bytes); buffer.open(QIODevice::ReadOnly);
    return Calc::imageFrame(image, sheet, QImageReader(&buffer).size(), sheet.filteredOutRows());
}
QString translated(const char *text) { return QCoreApplication::translate("CalcPictureClipboard", text); }

QImage preview(const Calc::ImageSpec &image, const QRectF &frame)
{
    const QImage original = QImage::fromData(*image.bytes); if (original.isNull()) return {};
    const auto bounds = Calc::imagePaintBounds(image, frame);
    if (bounds.isEmpty()) return {};
    // A clipboard preview is bounded; native media and geometry remain exact.
    const qreal scale = qMin(qreal(1), 4096.0 / qMax(bounds.width(), bounds.height()));
    QImage result(QSize(qMax(1, int(std::ceil(bounds.width() * scale))), qMax(1, int(std::ceil(bounds.height() * scale)))), QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter painter(&result); painter.scale(scale, scale); painter.translate(-bounds.topLeft());
    Calc::paintImage(painter, image, frame, original); return result;
}

// Capture BOTH histories before observers run. Otherwise an observer of the
// first window could alter the second workbook and become part of its move.
// Each document retains its own Undo history, as all ordinary office windows do.
void recordMove(SpreadsheetDocument *source, const WorkbookSnapshot &sourceBefore,
                SpreadsheetDocument *destination, const WorkbookSnapshot &destinationBefore)
{
    const auto sourceAfter = takeSnapshot(*source->workbook(), source->activeSheet());
    const auto destinationAfter = takeSnapshot(*destination->workbook(), destination->activeSheet());
    const bool sourceDirty = source->isDirty(), destinationDirty = destination->isDirty();
    {
        const QSignalBlocker a(source), b(destination), c(source->undoStack()), d(destination->undoStack());
        source->undoStack()->push(new WorkbookUndoCommand(source, sourceBefore, sourceAfter, translated("Move picture")));
        destination->undoStack()->push(new WorkbookUndoCommand(destination, destinationBefore, destinationAfter, translated("Move picture")));
        source->setDirty(!source->undoStack()->isClean()); destination->setDirty(!destination->undoStack()->isClean());
    }
    const auto notify = [](QPointer<SpreadsheetDocument> doc, bool wasDirty) {
        if (!doc) return;
        QPointer<QUndoStack> stack(doc->undoStack());
        emit stack->indexChanged(stack->index());
        if (stack) emit stack->canUndoChanged(stack->canUndo());
        if (stack) emit stack->canRedoChanged(stack->canRedo());
        if (stack) emit stack->undoTextChanged(stack->undoText());
        if (stack) emit stack->redoTextChanged(stack->redoText());
        if (stack) emit stack->cleanChanged(stack->isClean());
        if (doc && doc->isDirty() != wasDirty) emit doc->dirtyChanged(doc->isDirty());
        if (doc) emit doc->contentChanged();
        if (doc) emit doc->structureChanged();
    };
    const QPointer<SpreadsheetDocument> target(destination);
    notify(source, sourceDirty); notify(target, destinationDirty);
}
}

const char *pictureMimeType() { return nativeMime; }
bool clipboardHasPicture(const QMimeData *mime)
{
    if (!mime) return false;
    if (mime->hasFormat(QString::fromLatin1(nativeMime))) return true;
    if (mime->hasFormat(QString::fromLatin1(richCellsMimeType()))) return false;
    bool image = mime->hasImage();
    for (const auto &format : mime->formats()) image = image || format.startsWith(u"image/");
    if (!image) return false;
    // Excel/LibreOffice can publish an image preview beside their HTML cells.
    // Prefer that editable table; an ordinary <img> fragment still pastes an image.
    return !mime->hasHtml() || clipFromHtml(mime->html()).isEmpty();
}

void cancelPendingPictureCut()
{
    const bool owned = ownsCut();
    forget();
    if (!owned) return;
    const auto *old = QGuiApplication::clipboard()->mimeData();
    auto *copy = new QMimeData;
    for (const auto &format : old->formats()) if (format != QLatin1String(cutMime)) copy->setData(format, old->data(format));
    if (old->hasImage()) copy->setImageData(old->imageData());
    QGuiApplication::clipboard()->setMimeData(copy);
}

bool copyPictureToClipboard(SpreadsheetDocument *doc, const QUuid &id, bool cut, QString *error)
{
    const auto fail = [&](const char *why) { if (error) *error = translated(why); return false; };
    if (!doc || doc->pictureIndex(id) < 0) return fail("This picture is no longer in the workbook.");
    const auto image = doc->workbook()->images.at(doc->pictureIndex(id));
    if (image.sheet < 0 || image.sheet >= doc->workbook()->sheetCount()) return fail("This picture has no worksheet.");
    const auto &sheet = doc->workbook()->sheetAt(image.sheet);
    if (cut && image.locked && sheet.protection().objects) return fail("This picture is locked on a protected worksheet.");
    const auto package = Calc::IO::picturePackage(*doc->workbook(), image, error);
    if (package.isEmpty()) return false;
    const auto raster = preview(image, frameOf(image, sheet));
    auto *mime = new QMimeData; mime->setData(QString::fromLatin1(nativeMime), package);
    if (!raster.isNull()) {
        mime->setImageData(raster);
        QByteArray png; QBuffer buffer(&png); buffer.open(QIODevice::WriteOnly); raster.save(&buffer, "PNG");
        mime->setData(QStringLiteral("image/png"), png);
    }
    forget();
    if (cut) {
        auto &state = pending(); state.doc = doc; state.image = image; state.sheet = sheet.identity();
        state.package = package; state.frame = frameOf(image, sheet);
        state.token = QUuid::createUuid().toByteArray(); mime->setData(QString::fromLatin1(cutMime), state.token);
        state.changed = QObject::connect(doc, &SpreadsheetDocument::contentChanged, qApp, [] { if (!pending().applying) cancelPendingPictureCut(); });
        state.destroyed = QObject::connect(doc, &QObject::destroyed, qApp, [] { cancelPendingPictureCut(); });
    }
    static const auto watch = QObject::connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, qApp, [] {
        if (!pending().token.isEmpty() && !ownsCut()) forget();
    });
    Q_UNUSED(watch);
    QGuiApplication::clipboard()->setMimeData(mime);
    if (error) error->clear();
    return true;
}

QUuid pastePictureFromClipboard(SpreadsheetDocument *doc, Calc::CellAddr at, QString *error)
{
    const auto fail = [&](const char *why) { if (error) *error = translated(why); return QUuid(); };
    const auto *mime = QGuiApplication::clipboard()->mimeData();
    if (!doc || !clipboardHasPicture(mime)) return fail("There is no picture to paste.");
    auto *book = doc->workbook(); const auto &sheet = book->sheetAt(doc->activeSheet());
    if (sheet.isChartSheet()) return fail("Paste this picture onto a worksheet.");
    if (!at.isValid() || at.row >= Calc::Sheet::kMaxRows || at.col >= Calc::Sheet::kMaxCols) return fail("Choose a cell inside the worksheet.");
    const QByteArray token = mime->data(QString::fromLatin1(cutMime));
    QPointer<SpreadsheetDocument> source;
    int sourceIndex = -1;
    if (!token.isEmpty()) {
        if (!ownsCut() || !pending().doc || mime->data(QString::fromLatin1(nativeMime)) != pending().package)
            return fail("The original cut picture is no longer available. Copy it again.");
        source = pending().doc; sourceIndex = source->pictureIndex(pending().image.id);
        if (sourceIndex < 0 || source->workbook()->images.at(sourceIndex) != pending().image
            || pending().image.sheet < 0 || pending().image.sheet >= source->workbook()->sheetCount()
            || source->workbook()->sheetAt(pending().image.sheet).identity() != pending().sheet
            || frameOf(pending().image, source->workbook()->sheetAt(pending().image.sheet)) != pending().frame)
            return fail("The cut picture changed. Copy it again.");
        if (pending().image.locked && source->workbook()->sheetAt(pending().image.sheet).protection().objects)
            return fail("The cut picture is now protected.");
    }
    if (sheet.protection().objects && !(source == doc && pending().image.sheet == doc->activeSheet() && !pending().image.locked))
        return fail("Drawing objects are protected on this worksheet.");
    Calc::ImageSpec image; auto sourceState = book->source;
    QSizeF size;
    if (source == doc) {
        image = pending().image; size = frameOf(image, book->sheetAt(image.sheet)).size();
    } else if (mime->hasFormat(QString::fromLatin1(nativeMime))) {
        auto prepared = Calc::IO::preparePictureImport(mime->data(QString::fromLatin1(nativeMime)), book->source, error);
        if (!prepared) return {};
        image = prepared->image; sourceState = std::move(prepared->source); size = {image.widthPx, image.heightPx};
    } else {
        QImage raster; QByteArray encoded, format;
        for (const auto &type : mime->formats()) {
            if (!type.startsWith(u"image/")) continue;
            const auto data = mime->data(type); QBuffer buffer; buffer.setData(data); buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer); raster = reader.read();
            if (!raster.isNull()) { encoded = data; format = reader.format(); break; }
        }
        if (raster.isNull() && mime->hasImage()) raster = qvariant_cast<QImage>(mime->imageData());
        if (raster.isNull()) return fail("This clipboard image cannot be decoded.");
        if (encoded.isEmpty()) { QBuffer buffer(&encoded); buffer.open(QIODevice::WriteOnly); raster.save(&buffer, "PNG"); format = "png"; }
        image.bytes = QSharedPointer<const QByteArray>::create(encoded); image.format = QString::fromLatin1(format);
        size = raster.size(); image.info.name = translated("Picture"); image.info.initialized = true;
    }
    if (source != doc) image.id = QUuid::createUuid();
    image.sheet = doc->activeSheet();
    const auto filtered = sheet.filteredOutRows();
    const QPointF origin(Calc::imageAxisPosition(sheet, at.col, false), Calc::imageAxisPosition(sheet, at.row, true, filtered));
    if (!Calc::setImageFrame(image, sheet, QRectF(origin, size), filtered)) return fail("The picture does not fit within the worksheet.");
    const auto before = takeSnapshot(*book, doc->activeSheet());
    const auto sourceBefore = source && source != doc ? std::optional(takeSnapshot(*source->workbook(), source->activeSheet())) : std::nullopt;
    const QUuid result = image.id;
    if (source) pending().applying = true;
    const auto finished = qScopeGuard([token] { if (pending().token == token) pending().applying = false; });
    if (source == doc) book->images[sourceIndex] = image;
    else { book->source = std::move(sourceState); book->images.append(image); }
    if (source && source != doc) {
        source->workbook()->images.removeAt(sourceIndex);
        recordMove(source, *sourceBefore, doc, before);
    } else {
        const auto after = takeSnapshot(*book, doc->activeSheet());
        doc->undoStack()->push(new WorkbookUndoCommand(doc, before, after, translated(source ? "Move picture" : "Paste picture")));
    }
    if (!token.isEmpty() && pending().token == token && ownsCut()) { forget(); QGuiApplication::clipboard()->clear(); }
    if (error) error->clear();
    return result;
}
} // namespace QindaOffice::Apps::QindaCalc
