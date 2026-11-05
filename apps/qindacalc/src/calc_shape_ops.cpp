// SPDX-License-Identifier: GPL-3.0-or-later
#include "spreadsheet_document.h"
#include "calc_undo.h"
#include "calc_drawing_theme.h"
#include "drawing_doc.h"
#include "drawing_geometry.h"
#include "drawing_text_paint.h"
#include "ooxml_namespaces.h"
#include "ooxml_units.h"
#include "ooxml_xml_text.h"
#include "drawing_order.h"
#include <cmath>
namespace QindaOffice::Apps::QindaCalc {
namespace {
bool nativeLock(const CalcEng::ShapeSpec &shape, const char16_t *name)
{
    return Drawing::Doc(shape.part).hasLock(name);
}
QRectF textFittedFrame(const CalcEng::ShapeSpec &shape, const Drawing::Doc &doc,
                     const Drawing::IO::ThemeContext &theme, QRectF frame)
{
    const auto look = doc.read(&theme);
    if (look.body.autoFit != Drawing::AutoFit::Shape || nativeLock(shape, u"noResize")) return frame;
    const QRectF points(0, 0, frame.width() * .75, frame.height() * .75);
    const auto content = look.customGeometry.isEmpty() ? Ooxml::Geometry::textRect(look.geometry, points, look.adjustments)
                                                     : Ooxml::Geometry::customTextRect(look.customGeometry, points);
    if (content.height() <= 0) return frame;
    const qreal wanted = Drawing::Render::textHeight(look.text, content.width(), look.body) * frame.height() / content.height();
    if (std::isfinite(wanted) && wanted > frame.height()) frame.setHeight(wanted);
    return frame;
}
}
int SpreadsheetDocument::shapeIndex(const QUuid &id) const
{
    if (id.isNull()) return -1;
    for (int i = 0; i < m_workbook.shapes.size(); ++i) if (m_workbook.shapes[i].id == id) return i;
    return -1;
}
QUuid SpreadsheetDocument::insertShape(const QString &geometry, bool textBox, int row, int col, QString *error)
{
    const auto fail = [&](const QString &why) { if (error) *error = why; emit editRefused(why); return QUuid{}; };
    const auto &sheet = m_workbook.sheetAt(m_activeSheet);
    if (sheet.isChartSheet()) return fail(tr("Insert shapes on a worksheet."));
    if (row < 0 || col < 0 || row >= CalcEng::Sheet::kMaxRows || col >= CalcEng::Sheet::kMaxCols)
        return fail(tr("Choose a cell inside the worksheet."));
    if (sheet.protection().objects) return fail(tr("Unprotect this worksheet's objects before inserting a shape."));
    auto native = Drawing::Doc::create(geometry, textBox);
    if (!native.isValid()) return fail(tr("This shape geometry is not supported."));
    CalcEng::ShapeSpec shape; shape.sheet = m_activeSheet; shape.part = native.part();
    shape.anchorRow = row; shape.anchorCol = col; shape.widthPx = 200; shape.heightPx = textBox ? 60 : 120;
    if (native.part()->tree->name == u"cxnSp") shape.heightPx = 0;
    shape.info.initialized = true; shape.info.name = textBox ? tr("Text Box") : tr("Shape");
    const auto frame = CalcEng::drawingFrame(shape, sheet, {}, sheet.filteredOutRows());
    if (!CalcEng::setDrawingFrame(shape, sheet, frame, sheet.filteredOutRows(), true))
        return fail(tr("The shape must fit within the worksheet."));
    const auto before = takeSnapshot(m_workbook, m_activeSheet); const auto id = shape.id;
    shape.zOrder = CalcEng::nextDrawingZOrder(m_workbook, shape.sheet);
    m_workbook.shapes.append(shape); pushUndo(before, textBox ? tr("Insert text box") : tr("Insert shape")); setDirty(true);
    if (error) error->clear();
    return id;
}
bool SpreadsheetDocument::updateShape(const QUuid &id, const QVariantMap &changes, QString *error)
{
    const auto fail = [&](const QString &why) { if (error) *error = why; emit editRefused(why); return false; };
    const int index = shapeIndex(id);
    if (index < 0) return fail(tr("This shape is no longer in the workbook."));
    const auto &shown = m_workbook.shapes[index];
    if (!shown.isValid() || shown.sheet < 0 || shown.sheet >= m_workbook.sheetCount()) return fail(tr("This shape has no editable drawing."));
    const auto &sheet = m_workbook.sheetAt(shown.sheet);
    if (sheet.isChartSheet()) return fail(tr("Edit shapes on a worksheet."));
    if (shown.locked && sheet.protection().objects) return fail(tr("This shape is locked on a protected worksheet."));
    auto next = shown; const auto filtered = sheet.filteredOutRows();
    auto frame = CalcEng::drawingFrame(next, sheet, {}, filtered); const auto original = frame;
    bool geometry = false, width = false, height = false, info = false;
    QVariantMap native;
    const QSet<QString> numeric{QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("width"), QStringLiteral("height"), QStringLiteral("rotation"), QStringLiteral("placement")};
    for (auto i = changes.cbegin(); i != changes.cend(); ++i) {
        const auto &key = i.key();
        if ((key == u"name" || key == u"title" || key == u"description") && !Ooxml::isXmlText(i->toString()))
            return fail(tr("The shape description contains characters that an XLSX file cannot store."));
        if (key == u"name") { next.info.name = i->toString(); info = true; }
        else if (key == u"title") { next.info.title = i->toString(); info = true; }
        else if (key == u"description") { next.info.description = i->toString(); info = true; }
        else if (key == u"decorative") { next.info.decorative = i->toBool(); info = true; }
        else if (key == u"locked") next.locked = i->toBool();
        else if (key == u"printable") next.printable = i->toBool();
        else if (key == u"hidden") next.hidden = i->toBool();
        else if (key == u"lockAspect") next.lockAspect = i->toBool();
        else if (key == u"flipH") next.flipH = i->toBool();
        else if (key == u"flipV") next.flipV = i->toBool();
        else if (numeric.contains(key)) {
            bool ok = false; const qreal value = i->toDouble(&ok);
            if (!ok || !std::isfinite(value)) return fail(tr("Enter a finite number for %1.").arg(key));
            if (key == u"x") { frame.moveLeft(value); geometry = true; }
            else if (key == u"y") { frame.moveTop(value); geometry = true; }
            else if (key == u"width") { frame.setWidth(value); geometry = width = true; }
            else if (key == u"height") { frame.setHeight(value); geometry = height = true; }
            else if (key == u"rotation") next.rotation = std::fmod(value, 360.0);
            else if (value >= 0 && value <= 2 && value == int(value)) { next.placement = CalcEng::DrawingAnchor::Placement(int(value)); geometry = true; }
            else return fail(tr("Choose a valid shape placement."));
        } else native.insert(key, i.value());
    }
    if (next.lockAspect && original.width() > 0 && original.height() > 0) {
        if (width && !height) frame.setHeight(frame.width() * original.height() / original.width());
        if (height && !width) frame.setWidth(frame.height() * original.width() / original.height());
    }
    if (nativeLock(shown, u"noMove") && frame.topLeft() != original.topLeft()) return fail(tr("This shape's position is locked."));
    if (nativeLock(shown, u"noResize") && frame.size() != original.size()) return fail(tr("This shape's size is locked."));
    if (nativeLock(shown, u"noRot") && next.rotation != shown.rotation) return fail(tr("This shape's rotation is locked."));
    if (nativeLock(shown, u"noChangeShapeType") && native.contains(QStringLiteral("geometry"))) return fail(tr("This shape's geometry is locked."));
    if (nativeLock(shown, u"noTextEdit")) {
        for (auto i = native.cbegin(); i != native.cend(); ++i)
            if (i.key() == u"text" || i.key().startsWith(u"font") || i.key().startsWith(u"margin") || i.key() == u"bold"
                || i.key() == u"italic" || i.key() == u"strikeout" || i.key() == u"underline" || i.key() == u"alignment" || i.key() == u"wrap"
                || i.key() == u"verticalAlignment" || i.key() == u"autoFit") return fail(tr("This shape's text is locked."));
    }
    const auto theme = drawingTheme(m_workbook.source);
    Drawing::Doc doc(next.part); QString why;
    if (!doc.apply(native, &theme, &why)) return fail(why);
    next.part = doc.part();
    const auto look = doc.read(&theme);
    geometry = geometry || native.contains(QStringLiteral("geometry"));
    if (!native.isEmpty()) {
        const auto fitted = textFittedFrame(shown, doc, theme, frame);
        geometry = geometry || fitted != frame; frame = fitted;
    }
    if (geometry && !CalcEng::setDrawingFrame(next, sheet, frame, filtered, Ooxml::Geometry::isOpenPreset(look.geometry)))
        return fail(tr("The shape needs a valid size and must fit within the worksheet."));
    if (info && next.info != shown.info) { next.info.initialized = true; next.info.edited = true; }
    if (next == shown) { if (error) error->clear(); return false; }
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    m_workbook.shapes[index] = next; pushUndo(before, tr("Format shape")); setDirty(true);
    if (error) error->clear();
    return true;
}
bool SpreadsheetDocument::replaceShapePart(const CalcEng::ShapeSpec &before, std::shared_ptr<const Drawing::Part> part, QString *error)
{
    const auto fail = [&](const QString &why) { if (error) *error = why; emit editRefused(why); return false; };
    const int index = shapeIndex(before.id);
    if (index < 0 || m_workbook.shapes[index] != before) return fail(tr("This shape changed while it was being edited."));
    if (!Drawing::Doc(part).isValid() || part->tree->ns != before.part->tree->ns || part->tree->name != before.part->tree->name)
        return fail(tr("The edited drawing is invalid."));
    const auto &sheet = m_workbook.sheetAt(before.sheet);
    if (sheet.isChartSheet() || (before.locked && sheet.protection().objects)) return fail(tr("This shape is locked on a protected worksheet."));
    const auto body = [](const Drawing::Part &value) {
        const auto *text = value.tree->child(value.tree->ns, u"txBody"); return text ? Ooxml::serializeFragment(*text) : QString();
    };
    if (nativeLock(before, u"noTextEdit") && body(*part) != body(*before.part)) return fail(tr("This shape's text is locked."));
    const auto oldLook = Drawing::Doc(before.part).read(), newLook = Drawing::Doc(part).read();
    if (nativeLock(before, u"noChangeShapeType") && (oldLook.geometry != newLook.geometry || oldLook.customGeometry != newLook.customGeometry))
        return fail(tr("This shape's geometry is locked."));
    if (part == before.part) { if (error) error->clear(); return false; }
    auto next = before; next.part = std::move(part);
    const auto filtered = sheet.filteredOutRows(); const auto frame = CalcEng::drawingFrame(before, sheet, {}, filtered);
    const auto fitted = textFittedFrame(before, Drawing::Doc(next.part), drawingTheme(m_workbook.source), frame);
    if (fitted != frame && !CalcEng::setDrawingFrame(next, sheet, fitted, filtered, Ooxml::Geometry::isOpenPreset(newLook.geometry)))
        return fail(tr("The shape needs a valid size and must fit within the worksheet."));
    const auto snapshot = takeSnapshot(m_workbook, m_activeSheet);
    m_workbook.shapes[index] = std::move(next); pushUndo(snapshot, tr("Edit shape text")); setDirty(true);
    if (error) error->clear();
    return true;
}

bool SpreadsheetDocument::deleteShape(const QUuid &id, QString *error)
{
    const auto fail = [&](const QString &why) { if (error) *error = why; emit editRefused(why); return false; };
    const int index = shapeIndex(id);
    if (index < 0) return fail(tr("This shape is no longer in the workbook."));
    const auto &shape = m_workbook.shapes[index];
    if (shape.sheet < 0 || shape.sheet >= m_workbook.sheetCount()) return false;
    if (m_workbook.sheetAt(shape.sheet).isChartSheet()) return fail(tr("Edit shapes on a worksheet."));
    if (shape.locked && m_workbook.sheetAt(shape.sheet).protection().objects) return fail(tr("This shape is locked on a protected worksheet."));
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    m_workbook.shapes.removeAt(index); pushUndo(before, tr("Delete shape")); setDirty(true);
    if (error) error->clear();
    return true;
}
}
