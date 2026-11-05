// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_shapes.h"
#include "calc_shape_clipboard.h"
#include "calc_host.h"
#include "calc_drawing_theme.h"
#include "drawing_geometry.h"
#include "standard_actions.h"
#include <QRegularExpression>
#include <QUndoStack>
namespace QindaOffice::Apps::QindaCalc {
namespace Id = Quick::ActionId;
namespace {
QString key(const char *name) { return QString::fromLatin1(name); }
QRectF frameOf(const Calc::ShapeSpec &shape, const Calc::Sheet &sheet)
{ return Calc::drawingFrame(shape, sheet, {}, sheet.filteredOutRows()); }
}
CalcShapes::CalcShapes(CalcHost *host) : QObject(host), m_host(host) {}
QUuid CalcShapes::current() const { return m_host->m_grid ? m_host->m_grid->selectedShape() : QUuid{}; }
void CalcShapes::select(const QUuid &id) { if (m_host->m_grid) m_host->m_grid->selectShape(id); }
QVariantList CalcShapes::presets() const
{
    QVariantList out;
    for (const auto &geometry : Ooxml::Geometry::presetNames()) {
        auto label = geometry; label.replace(QRegularExpression(QStringLiteral("([a-z])([A-Z0-9])")), QStringLiteral("\\1 \\2"));
        if (!label.isEmpty()) label[0] = label[0].toUpper();
        out.append(QVariantMap{{QStringLiteral("id"), geometry}, {QStringLiteral("label"), label}});
    }
    return out;
}
QVariantList CalcShapes::objects() const
{
    QVariantList out; const auto *doc = m_host->m_document;
    for (const auto &shape : doc->workbook()->shapes) {
        if (shape.sheet != doc->activeSheet()) continue;
        const auto name = shape.info.name.isEmpty() ? tr("Shape %1").arg(out.size() + 1) : shape.info.name;
        out.append(QVariantMap{{QStringLiteral("id"), shape.id}, {QStringLiteral("label"), shape.hidden ? tr("%1 (hidden)").arg(name) : name}});
    }
    return out;
}
QString CalcShapes::insert(const QString &geometry, bool textBox)
{
    if (!finishText(true)) return m_problem;
    auto *doc = m_host->m_document; const auto at = m_host->cursor(); QString error;
    const auto id = doc->insertShape(geometry, textBox, at.row, at.col, &error);
    if (!id.isNull()) { select(id); if (textBox) beginText(); }
    return error;
}
QVariantMap CalcShapes::state() const
{
    const auto *doc = m_host->m_document; const int index = doc->shapeIndex(current());
    if (index < 0) return {};
    const auto &shape = doc->workbook()->shapes[index]; const auto frame = frameOf(shape, doc->workbook()->sheetAt(shape.sheet));
    const auto &theme = m_theme.get(doc->workbook()->source);
    auto result = Drawing::Doc(shape.part).state(&theme);
    const QVariantMap placement{{QStringLiteral("id"), shape.id}, {QStringLiteral("x"), frame.x()}, {QStringLiteral("y"), frame.y()},
        {QStringLiteral("width"), frame.width()}, {QStringLiteral("height"), frame.height()}, {QStringLiteral("rotation"), shape.rotation},
        {QStringLiteral("flipH"), shape.flipH}, {QStringLiteral("flipV"), shape.flipV}, {QStringLiteral("lockAspect"), shape.lockAspect},
        {QStringLiteral("placement"), int(shape.placement)}, {QStringLiteral("locked"), shape.locked},
        {QStringLiteral("printable"), shape.printable}, {QStringLiteral("hidden"), shape.hidden},
        {QStringLiteral("name"), shape.info.name}, {QStringLiteral("title"), shape.info.title},
        {QStringLiteral("description"), shape.info.description}, {QStringLiteral("decorative"), shape.info.decorative}};
    for (auto i = placement.cbegin(); i != placement.cend(); ++i) result.insert(i.key(), i.value());
    return result;
}
QVariantMap CalcShapes::beginFormat()
{
    if (!finishText(true)) return {};
    if (current().isNull() && !objects().isEmpty()) select(objects().first().toMap().value(QStringLiteral("id")).toUuid());
    const auto *doc = m_host->m_document; m_formatId = current(); const int index = doc->shapeIndex(m_formatId);
    if (index < 0) return {};
    m_formatBefore = doc->workbook()->shapes[index]; const auto &sheet = doc->workbook()->sheetAt(m_formatBefore.sheet);
    m_formatSheet = sheet.identity(); m_formatFrame = frameOf(m_formatBefore, sheet); return state();
}
QString CalcShapes::apply(const QUuid &id, const QVariantMap &changes)
{
    auto *doc = m_host->m_document; const int index = doc->shapeIndex(id);
    if (id != m_formatId || index < 0 || doc->workbook()->shapes[index] != m_formatBefore
        || doc->workbook()->sheetAt(m_formatBefore.sheet).identity() != m_formatSheet
        || frameOf(doc->workbook()->shapes[index], doc->workbook()->sheetAt(m_formatBefore.sheet)) != m_formatFrame)
        return tr("The shape changed while this dialog was open. Reopen Format Shape to edit its current state.");
    QString error; doc->updateShape(id, changes, &error); return error;
}
void CalcShapes::createActions()
{
    const auto add = [&](const char *id, const QString &text, const char *icon, const std::function<void()> &run) {
        auto *action = m_host->actions()->add(key(id), text, {}, key(icon)); connect(action, &Quick::ActionEntry::triggered, this, run);
    };
    add(Id::kCalcInsertShape, tr("&Shape…"), "shapes", [this] { if (finishText(true)) emit insertRequested(); });
    add(Id::kCalcInsertTextBox, tr("&Text Box"), "type", [this] { insert(QStringLiteral("rect"), true); });
    add(Id::kCalcShapeFormat, tr("Format &Shape…"), "square", [this] { if (finishText(true)) emit formatRequested(); });
    add(Id::kCalcShapeEditText, tr("Edit Shape Text"), "text-cursor-input", [this] { beginText(); });
    add(Id::kCalcShapeDelete, tr("Delete Shape"), "trash-2", [this] { if (finishText(true)) m_host->m_document->deleteShape(current()); });
}
void CalcShapes::insertMenus()
{
    for (const auto id : {Id::kCalcInsertShape, Id::kCalcInsertTextBox})
        m_host->menuTree()->appendTo(QStringLiteral("calcInsertMenu"), Quick::MenuNode::action(key(id)));
    QList<Quick::MenuNode> items;
    for (const auto id : {Id::kCalcShapeFormat, Id::kCalcShapeEditText, Id::kCalcShapeDelete}) items.append(Quick::MenuNode::action(key(id)));
    m_host->menuTree()->appendTo(QStringLiteral("calcInsertMenu"), Quick::MenuNode::submenu(QStringLiteral("calcShapeMenu"), tr("Shape Tools"), items));
}
void CalcShapes::wireGrid()
{
    auto *grid = m_host->m_grid.data();
    connect(grid, &SpreadsheetItem::escapePressed, this, [] { cancelPendingShapeCut(); });
    connect(grid, &SpreadsheetItem::selectedShapeChanged, this, [this] {
        if (textEditing() && current() != m_textId) finishText(true);
        m_host->syncFromCursor(); emit m_host->cursorChanged();
    });
    connect(grid, &SpreadsheetItem::shapeActivated, this, [this] { beginText(); });
    connect(grid, &SpreadsheetItem::shapeTextRequested, this, [this](const QUuid &, const QString &text) { beginText(text); });
    connect(grid, &SpreadsheetItem::shapeDeleteRequested, this, [this](const QUuid &id) { if (finishText(true)) m_host->m_document->deleteShape(id); });
    connect(grid, &SpreadsheetItem::shapeRotationRequested, this, [this](const QUuid &id, qreal rotation) {
        m_host->m_document->updateShape(id, {{QStringLiteral("rotation"), rotation}});
    });
    connect(grid, &SpreadsheetItem::shapeGeometryRequested, this, [this](const QUuid &id, const QRectF &frame) {
        m_host->m_document->updateShape(id, {{QStringLiteral("x"), frame.x()}, {QStringLiteral("y"), frame.y()},
            {QStringLiteral("width"), frame.width()}, {QStringLiteral("height"), frame.height()}});
    });
    connect(grid, &SpreadsheetItem::shapeNudgeRequested, this, [this](const QUuid &id, qreal dx, qreal dy) {
        const auto *doc = m_host->m_document; const int index = doc->shapeIndex(id); if (index < 0) return;
        const auto &shape = doc->workbook()->shapes[index]; const auto frame = frameOf(shape, doc->workbook()->sheetAt(shape.sheet));
        m_host->m_document->updateShape(id, {{QStringLiteral("x"), frame.x() + dx}, {QStringLiteral("y"), frame.y() + dy}});
    });
}
void CalcShapes::sync()
{
    const auto *book = m_host->m_document->workbook(); const auto &sheet = book->sheetAt(m_host->m_document->activeSheet());
    const int index = m_host->m_document->shapeIndex(current()); const bool selected = index >= 0 && book->shapes[index].isValid();
    const bool editable = selected && !(book->shapes[index].locked && sheet.protection().objects);
    for (const auto id : {Id::kCalcInsertShape, Id::kCalcInsertTextBox}) m_host->actions()->setEnabled(key(id), !sheet.isChartSheet() && !sheet.protection().objects);
    m_host->actions()->setEnabled(key(Id::kCalcShapeFormat), !objects().isEmpty());
    m_host->actions()->setEnabled(key(Id::kCalcShapeDelete), editable);
    m_host->actions()->setEnabled(key(Id::kCalcShapeEditText), editable && book->shapes[index].part->tree->name != u"cxnSp");
    auto contexts = m_host->ribbonContexts(); contexts.removeAll(QStringLiteral("shape"));
    if (selected) contexts.append(QStringLiteral("shape"));
    m_host->setRibbonContexts(contexts);
    if (selected) {
        const auto style = textEditing() ? textStyle() : state(); const bool syncing = m_host->m_syncing; m_host->m_syncing = true;
        m_host->actions()->setChecked(key(Id::kFormatBold), style.value(QStringLiteral("bold")).toBool());
        m_host->actions()->setChecked(key(Id::kFormatItalic), style.value(QStringLiteral("italic")).toBool());
        const auto underline = style.value(QStringLiteral("underline")).toString();
        m_host->actions()->setChecked(key(Id::kFormatUnderline), !underline.isEmpty() && underline != u"none");
        m_host->actions()->setChecked(key(Id::kFormatStrikeOut), style.value(QStringLiteral("strikeout")).toBool());
        m_host->m_syncing = syncing;
    }
    m_host->actions()->setEnabled(key(Id::kEditUndo), textEditing() ? !m_textUndo.isEmpty() : m_host->m_document->undoStack()->canUndo());
    m_host->actions()->setEnabled(key(Id::kEditRedo), textEditing() ? !m_textRedo.isEmpty() : m_host->m_document->undoStack()->canRedo());
    if (selected || textEditing()) {
        const bool copyable = textEditing() ? m_textStart != m_textEnd : selected;
        m_host->actions()->setEnabled(key(Id::kEditCopy), copyable);
        m_host->actions()->setEnabled(key(Id::kEditCut), copyable && editable
            && (textEditing() || !Drawing::Doc(book->shapes[index].part).hasLock(u"noMove")));
    }
    emit changed();
}
}
