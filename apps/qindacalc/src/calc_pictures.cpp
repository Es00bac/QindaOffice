// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_pictures.h"
#include "calc_host.h"
#include "image_geometry.h"
#include "standard_actions.h"
#include <QBuffer>
#include <QImageReader>

namespace QindaOffice::Apps::QindaCalc {
namespace Id = Quick::ActionId;
namespace {
QString id(const char *value) { return QString::fromLatin1(value); }
QRectF frameOf(const Calc::ImageSpec &spec, const Calc::Sheet &sheet)
{
    QBuffer buffer; if (spec.bytes) buffer.setData(*spec.bytes); buffer.open(QIODevice::ReadOnly);
    return Calc::imageFrame(spec, sheet, QImageReader(&buffer).size(), sheet.filteredOutRows());
}
}
CalcPictures::CalcPictures(CalcHost *host) : QObject(host), m_host(host) {}
QUuid CalcPictures::current() const { return m_host->m_grid ? m_host->m_grid->selectedPicture() : QUuid(); }
void CalcPictures::select(const QUuid &value) { if (m_host->m_grid) m_host->m_grid->selectPicture(value); }

QVariantList CalcPictures::objects() const
{
    QVariantList out;
    for (const auto &image : m_host->m_document->workbook()->images) {
        if (image.sheet != m_host->m_document->activeSheet()) continue;
        const QString name = image.info.name.isEmpty() ? tr("Picture %1").arg(out.size() + 1) : image.info.name;
        out.append(QVariantMap{{QStringLiteral("id"), image.id}, {QStringLiteral("label"), image.hidden ? tr("%1 (hidden)").arg(name) : name}});
    }
    return out;
}

QVariantMap CalcPictures::state() const
{
    const auto *doc = m_host->m_document; const int index = doc->pictureIndex(current());
    if (index < 0) return {};
    const auto &image = doc->workbook()->images.at(index);
    const auto frame = frameOf(image, doc->workbook()->sheetAt(image.sheet));
    return {{QStringLiteral("id"), image.id}, {QStringLiteral("x"), frame.x()}, {QStringLiteral("y"), frame.y()},
        {QStringLiteral("width"), frame.width()}, {QStringLiteral("height"), frame.height()},
        {QStringLiteral("rotation"), image.rotation}, {QStringLiteral("flipH"), image.flipH}, {QStringLiteral("flipV"), image.flipV},
        {QStringLiteral("cropLeft"), image.cropLeft}, {QStringLiteral("cropTop"), image.cropTop},
        {QStringLiteral("cropRight"), image.cropRight}, {QStringLiteral("cropBottom"), image.cropBottom},
        {QStringLiteral("placement"), int(image.placement)}, {QStringLiteral("lockAspect"), image.lockAspect},
        {QStringLiteral("locked"), image.locked}, {QStringLiteral("printable"), image.printable}, {QStringLiteral("hidden"), image.hidden},
        {QStringLiteral("name"), image.info.name}, {QStringLiteral("title"), image.info.title},
        {QStringLiteral("description"), image.info.description}, {QStringLiteral("decorative"), image.info.decorative}};
}

QVariantMap CalcPictures::beginFormat()
{
    if (current().isNull() && !objects().isEmpty()) select(objects().first().toMap().value(QStringLiteral("id")).toUuid());
    m_dialogId = current();
    const auto *doc = m_host->m_document; const int index = doc->pictureIndex(m_dialogId);
    if (index < 0) { m_dialogId = {}; return {}; }
    m_before = doc->workbook()->images.at(index);
    m_sheetId = doc->workbook()->sheetAt(m_before.sheet).identity();
    m_beforeFrame = frameOf(m_before, doc->workbook()->sheetAt(m_before.sheet));
    return state();
}

QString CalcPictures::apply(const QUuid &value, const QVariantMap &changes)
{
    auto *doc = m_host->m_document; const int index = doc->pictureIndex(value);
    if (value != m_dialogId || index < 0 || doc->workbook()->images.at(index) != m_before
        || doc->workbook()->sheetAt(m_before.sheet).identity() != m_sheetId
        || frameOf(doc->workbook()->images.at(index), doc->workbook()->sheetAt(m_before.sheet)) != m_beforeFrame)
        return tr("The picture changed while this dialog was open. Reopen Format Picture to edit its current state.");
    QString error; doc->updatePicture(value, changes, &error); return error;
}

void CalcPictures::change(const QVariantMap &changes)
{
    QString error; m_host->m_document->updatePicture(current(), changes, &error);
}

void CalcPictures::createActions()
{
    const auto action = [&](const char *key, const QString &text, const char *icon, const std::function<void()> &run) {
        auto *entry = m_host->actions()->add(id(key), text, {}, id(icon));
        connect(entry, &Quick::ActionEntry::triggered, this, run);
    };
    action(Id::kCalcPictureFormat, tr("Format &Picture…"), "image", [this] { emit formatRequested(); });
    action(Id::kCalcPictureRotateLeft, tr("Rotate Left 90°"), "rotate-ccw", [this] { change({{QStringLiteral("rotation"), state().value(QStringLiteral("rotation")).toDouble() - 90}}); });
    action(Id::kCalcPictureRotateRight, tr("Rotate Right 90°"), "rotate-cw", [this] { change({{QStringLiteral("rotation"), state().value(QStringLiteral("rotation")).toDouble() + 90}}); });
    action(Id::kCalcPictureFlipH, tr("Flip Horizontal"), "flip-horizontal", [this] { change({{QStringLiteral("flipH"), !state().value(QStringLiteral("flipH")).toBool()}}); });
    action(Id::kCalcPictureFlipV, tr("Flip Vertical"), "flip-vertical", [this] { change({{QStringLiteral("flipV"), !state().value(QStringLiteral("flipV")).toBool()}}); });
    action(Id::kCalcPictureResetCrop, tr("Reset Crop"), "undo-2", [this] { change({{QStringLiteral("cropLeft"), 0}, {QStringLiteral("cropTop"), 0}, {QStringLiteral("cropRight"), 0}, {QStringLiteral("cropBottom"), 0}}); });
    action(Id::kCalcPictureDelete, tr("Delete Picture"), "trash-2", [this] { m_host->m_document->deletePicture(current()); });
}

void CalcPictures::insertMenus()
{
    QList<Quick::MenuNode> items;
    for (const auto key : {Id::kCalcPictureFormat, Id::kCalcPictureRotateLeft, Id::kCalcPictureRotateRight,
             Id::kCalcPictureFlipH, Id::kCalcPictureFlipV, Id::kCalcPictureResetCrop, Id::kCalcPictureDelete})
        items.append(Quick::MenuNode::action(id(key)));
    m_host->menuTree()->appendTo(QStringLiteral("calcInsertMenu"), Quick::MenuNode::submenu(QStringLiteral("calcPictureMenu"), tr("Picture Tools"), items));
}

void CalcPictures::wireGrid()
{
    auto *grid = m_host->m_grid.data();
    connect(grid, &SpreadsheetItem::selectedPictureChanged, m_host, [this] { m_host->syncFromCursor(); });
    connect(grid, &SpreadsheetItem::pictureActivated, this, [this] { emit formatRequested(); });
    connect(grid, &SpreadsheetItem::pictureDeleteRequested, this, [this] { m_host->actions()->trigger(id(Id::kCalcPictureDelete)); });
    connect(grid, &SpreadsheetItem::pictureRotationRequested, this, [this](const QUuid &value, qreal rotation) {
        m_host->m_document->updatePicture(value, {{QStringLiteral("rotation"), rotation}});
    });
    connect(grid, &SpreadsheetItem::pictureGeometryRequested, this, [this](const QUuid &value, const QRectF &frame) {
        m_host->m_document->updatePicture(value, {{QStringLiteral("x"), frame.x()}, {QStringLiteral("y"), frame.y()},
            {QStringLiteral("width"), frame.width()}, {QStringLiteral("height"), frame.height()}});
    });
    connect(grid, &SpreadsheetItem::pictureNudgeRequested, this, [this](const QUuid &value, qreal dx, qreal dy) {
        auto *doc = m_host->m_document; const int index = doc->pictureIndex(value); if (index < 0) return;
        const auto &image = doc->workbook()->images.at(index); const auto frame = frameOf(image, doc->workbook()->sheetAt(image.sheet));
        doc->updatePicture(value, {{QStringLiteral("x"), frame.x() + dx}, {QStringLiteral("y"), frame.y() + dy}});
    });
}

void CalcPictures::sync()
{
    const int index = m_host->m_document->pictureIndex(current());
    const bool selected = index >= 0;
    const auto *book = m_host->m_document->workbook();
    const auto &sheet = book->sheetAt(m_host->m_document->activeSheet());
    m_host->actions()->setEnabled(id(Id::kInsertImage), !sheet.isChartSheet() && !sheet.protection().objects);
    const bool editable = selected && !(book->images.at(index).locked && book->sheetAt(book->images.at(index).sheet).protection().objects);
    m_host->actions()->setEnabled(id(Id::kCalcPictureFormat), !objects().isEmpty());
    for (const auto key : {Id::kCalcPictureRotateLeft, Id::kCalcPictureRotateRight, Id::kCalcPictureFlipH,
             Id::kCalcPictureFlipV, Id::kCalcPictureResetCrop, Id::kCalcPictureDelete}) m_host->actions()->setEnabled(id(key), editable);
    auto contexts = m_host->ribbonContexts(); contexts.removeAll(QStringLiteral("picture"));
    if (selected) contexts.append(QStringLiteral("picture"));
    m_host->setRibbonContexts(contexts);
    // Until picture clipboard transport is implemented, these commands must
    // not silently copy or cut the previously selected cells beneath a picture.
    m_host->actions()->setEnabled(id(Id::kEditCopy), !selected);
    m_host->actions()->setEnabled(id(Id::kEditCut), !selected);
    emit changed();
}
} // namespace QindaOffice::Apps::QindaCalc
