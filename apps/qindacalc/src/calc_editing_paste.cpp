// SPDX-License-Identifier: GPL-3.0-or-later
// CalcEditing's Paste (calc_editing.h, M106, D-123): Ctrl+V and the Home ▸
// Paste gallery, Paste Special's dialog, and the floating Paste Options
// button that makes the last paste again another way.

#include "calc_editing.h"

#include "calc_clipboard.h"
#include "calc_picture_clipboard.h"
#include "calc_shape_clipboard.h"
#include "calc_host.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item.h"
#include "standard_actions.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QKeySequence>
#include <QMimeData>
#include <QScopeGuard>
#include <QUndoStack>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

namespace {

const char *iconFor(const QString &id)
{
    if (id == QLatin1String("formulas") || id == QLatin1String("formulasNumberFormat")) {
        return "sigma";
    }
    if (id == QLatin1String("values") || id == QLatin1String("valuesNumberFormat") || id == QLatin1String("valuesSource")) {
        return "hash";
    }
    if (id == QLatin1String("keepSource") || id == QLatin1String("formatting")) {
        return "paintbrush";
    }
    if (id == QLatin1String("noBorders")) {
        return "square-dashed";
    }
    if (id == QLatin1String("keepWidths")) {
        return "move-horizontal";
    }
    if (id == QLatin1String("transpose")) {
        return "arrow-left-right";
    }
    if (id == QLatin1String("link")) {
        return "link";
    }
    return "clipboard-paste";
}

// The gallery entry whose options these are ("" for one Paste Special made up).
QString choiceIdOf(const PasteOptions &options)
{
    for (const PasteChoice &choice : pasteChoices()) {
        if (choice.options == options) {
            return choice.id;
        }
    }
    return {};
}

} // namespace

void CalcEditing::createPasteActions(Quick::ActionModel *model)
{
    ActionEntry *special = model->add(QString::fromLatin1(ActionId::kCalcPasteSpecial), tr("Paste &Special…"),
                                      QKeySequence(QStringLiteral("Ctrl+Alt+V")), QStringLiteral("clipboard-paste"));
    connect(special, &ActionEntry::triggered, this, [this] {
        if (!m_host->m_syncing) {
            emit pasteSpecialRequested();
        }
    });
    for (const PasteChoice &choice : pasteChoices()) {
        const QString id = choice.id;
        const PasteOptions options = choice.options;
        // An action's text marks mnemonics with '&': "Formulas & Number Formatting" needs its own doubled.
        QString text = choice.label;
        text.replace(QLatin1Char('&'), QLatin1String("&&"));
        ActionEntry *entry = model->add(QString::fromLatin1(ActionId::kCalcPasteChoicePrefix) + id, text, {},
                                        QString::fromLatin1(iconFor(id)));
        connect(entry, &ActionEntry::triggered, this, [this, options] {
            if (!m_host->m_syncing) {
                const QString why = pasteWith(options);
                if (!why.isEmpty()) {
                    m_host->showStatusMessage(why, 8000);
                }
            }
        });
        ActionEntry *again = model->add(QString::fromLatin1(ActionId::kCalcPasteOptionPrefix) + id, text, {},
                                        QString::fromLatin1(iconFor(id)));
        again->setCheckable(true);
        again->setRadioGroup(QStringLiteral("calcPasteOptions"));
        connect(again, &ActionEntry::triggered, this, [this, id] {
            if (!m_host->m_syncing) {
                const QString why = repaste(id);
                if (!why.isEmpty()) {
                    m_host->showStatusMessage(why, 8000);
                }
            }
        });
    }
    // The paste enabled state follows the clipboard; the button the undo stack.
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, [this] { m_host->syncFromCursor(); });
    watchUndo();
}

void CalcEditing::watchUndo()
{
    // AGENT-GUARD (D-123): the Paste Options and AutoFill Options buttons belong to the step they
    // followed. Once the undo stack moves off it — an undo, a new edit — they are gone for good; an
    // index that comes round again (undo, then another edit) is NOT that step, so the record is
    // dropped, not just compared. repaste and refill undo and redo on purpose (m_replaying).
    connect(m_host->m_document->undoStack(), &QUndoStack::indexChanged, this, [this](int index) {
        if (!m_replaying) {
            if (m_lastPaste.has_value() && m_lastPaste->undoIndex != index) {
                m_lastPaste.reset();
            }
            if (m_lastFill.has_value() && m_lastFill->undoIndex != index) {
                m_lastFill.reset();
            }
        }
        emit floatingChanged();
    });
}

void CalcEditing::syncPaste(Quick::ActionModel *model)
{
    const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
    const bool picture = clipboardHasShape(mime) || clipboardHasPicture(mime);
    const bool selector = m_host->grid() && !m_host->grid()->selectedSelector().isNull();
    const bool anything = !selector && !m_host->m_shapes->selected() && !picture && mime != nullptr
        && (mime->hasText() || mime->hasHtml() || mime->hasFormat(QString::fromLatin1(richCellsMimeType())));
    model->setEnabled(QString::fromLatin1(ActionId::kCalcPasteSpecial), anything);
    model->setEnabled(QString::fromLatin1(ActionId::kEditPaste), mime && (!selector || picture)
        && (picture || mime->hasText() || mime->hasHtml() || mime->hasFormat(QString::fromLatin1(richCellsMimeType()))));
    for (const PasteChoice &choice : pasteChoices()) {
        model->setEnabled(QString::fromLatin1(ActionId::kCalcPasteChoicePrefix) + choice.id, anything || (picture && choice.options == PasteOptions{}));
        ActionEntry *again = model->entry(QString::fromLatin1(ActionId::kCalcPasteOptionPrefix) + choice.id);
        if (again != nullptr) {
            again->setEnabled(!selector && m_lastPaste.has_value());
            again->setChecked(m_lastPaste.has_value() && m_lastPaste->choice == choice.id);
        }
    }
}

void CalcEditing::paste()
{
    const QString why = pasteWith(PasteOptions{});
    if (!why.isEmpty()) {
        m_host->showStatusMessage(why, 8000);
    }
}

QString CalcEditing::pasteWith(const PasteOptions &options)
{
    SpreadsheetDocument *doc = m_host->m_document;
    if (clipboardHasShape(QGuiApplication::clipboard()->mimeData())) {
        if (options != PasteOptions{}) return tr("Use Paste to insert this shape. Cell Paste Special options do not apply to shapes.");
        if (!m_host->m_shapes->finishText(true)) return m_host->m_shapes->problem();
        QString error; const auto id = pasteShapeFromClipboard(doc, m_host->selection().topLeft, &error);
        if (id.isNull()) return error;
        m_lastPaste.reset(); m_host->refreshGrid();
        if (m_host->m_grid) m_host->m_grid->selectShape(id);
        emit floatingChanged(); m_host->syncFromCursor(); return {};
    }
    if (clipboardHasPicture(QGuiApplication::clipboard()->mimeData())) {
        if (options != PasteOptions{}) return tr("Use Paste to insert this picture. Cell Paste Special options do not apply to pictures.");
        QString error;
        const auto id = pastePictureFromClipboard(doc, m_host->selection().topLeft, &error);
        if (id.isNull()) return error;
        m_lastPaste.reset();
        m_host->refreshGrid();
        if (m_host->m_grid) m_host->m_grid->selectPicture(id);
        emit floatingChanged(); m_host->syncFromCursor();
        return {};
    }
    if (m_host->m_shapes->selected()) {
        if (options != PasteOptions{}) return tr("Cell Paste Special options do not apply to shape text.");
        const auto *mime = QGuiApplication::clipboard()->mimeData();
        if (!mime || mime->hasFormat(QString::fromLatin1(richCellsMimeType())) || (mime->hasHtml() && mime->html().contains(QStringLiteral("<table"), Qt::CaseInsensitive)))
            return tr("Select worksheet cells to paste a cell range.");
        return m_host->m_shapes->pasteText(mime->text());
    }
    if (m_host->grid() && !m_host->grid()->selectedSelector().isNull())
        return tr("Select worksheet cells before pasting cell data. Selector clipboard transfers are not available.");
    const ClipBlock clip = clipboardBlock();
    if (clip.isEmpty()) {
        return tr("There is nothing to paste.");
    }
    const CellRange target = m_host->selection();
    QString refused;
    const QMetaObject::Connection connection =
        connect(doc, &SpreadsheetDocument::editRefused, this, [&refused](const QString &why) { refused = why; });
    const PasteOutcome outcome = pasteClipboardInto(doc, target, options);
    disconnect(connection);
    if (!outcome.ok) {
        return outcome.refusal.isEmpty() ? refused : outcome.refusal;
    }
    // Excel selects what it pasted.
    if (SpreadsheetItem *grid = m_host->grid(); grid != nullptr) {
        grid->setCursorCell(outcome.area.topLeft);
        grid->setCursorCell(outcome.area.bottomRight, true);
    }
    m_host->refreshGrid();
    const QString choice = choiceIdOf(options);
    if (clip.cut) {
        m_lastPaste.reset(); // a move cannot be replayed as a Paste Special copy
    } else {
        m_lastPaste = LastPaste{clip, target, outcome.area, choice, doc->undoStack()->index()};
    }
    emit floatingChanged();
    m_host->syncFromCursor();
    return {};
}

QVariantMap CalcEditing::pasteButton() const
{
    QVariantMap out;
    const bool live = (!m_host->grid() || m_host->grid()->selectedSelector().isNull()) && m_lastPaste.has_value() && m_lastPaste->undoIndex == m_host->m_document->undoStack()->index();
    out.insert(QStringLiteral("visible"), live);
    if (live) {
        const CellRange &area = m_lastPaste->area;
        out.insert(QStringLiteral("row0"), area.topLeft.row);
        out.insert(QStringLiteral("col0"), area.topLeft.col);
        out.insert(QStringLiteral("row1"), area.bottomRight.row);
        out.insert(QStringLiteral("col1"), area.bottomRight.col);
        out.insert(QStringLiteral("choice"), m_lastPaste->choice);
    }
    return out;
}

QVariantList CalcEditing::pasteOptionNodes() const
{
    QVariantList nodes;
    for (const PasteChoice &choice : pasteChoices()) {
        nodes.append(QVariantMap{{QStringLiteral("kind"), QStringLiteral("action")},
                                 {QStringLiteral("id"), QString::fromLatin1(ActionId::kCalcPasteOptionPrefix) + choice.id}});
    }
    return nodes;
}

void CalcEditing::dismissPasteButton()
{
    m_lastPaste.reset();
    emit floatingChanged();
    m_host->syncFromCursor();
}

QVariantMap CalcEditing::pasteSpecialState() const
{
    ClipboardSource source = ClipboardSource::None;
    const ClipBlock clip = clipboardBlock(&source);
    QVariantMap out;
    out.insert(QStringLiteral("source"), source == ClipboardSource::QindaCalc ? QStringLiteral("qindacalc")
                                             : source == ClipboardSource::Html ? QStringLiteral("html")
                                             : source == ClipboardSource::Text ? QStringLiteral("text")
                                                                                : QString());
    out.insert(QStringLiteral("canLink"), source == ClipboardSource::QindaCalc && clip.source.isValid()
                                              && clip.documentId == clipDocumentId(m_host->m_document));
    out.insert(QStringLiteral("rows"), clip.rows);
    out.insert(QStringLiteral("cols"), clip.cols);
    return out;
}

QString CalcEditing::applyPasteSpecial(int what, int operation, bool skipBlanks, bool transpose, bool link)
{
    PasteOptions options;
    options.what = PasteWhat(qBound(0, what, int(PasteWhat::ValuesAndSourceFormatting)));
    options.operation = PasteOperation(qBound(0, operation, int(PasteOperation::Divide)));
    options.skipBlanks = skipBlanks;
    options.transpose = transpose;
    options.link = link;
    if (link) {
        options.operation = PasteOperation::None;
    }
    return pasteWith(options);
}

QString CalcEditing::repaste(const QString &id)
{
    if (m_host->grid() && !m_host->grid()->selectedSelector().isNull()) return tr("Select worksheet cells before changing Paste Options.");
    if (!m_lastPaste.has_value()) {
        return {};
    }
    SpreadsheetDocument *doc = m_host->m_document;
    QUndoStack *stack = doc->undoStack();
    if (stack->index() != m_lastPaste->undoIndex) {
        dismissPasteButton(); // something else was done since
        return {};
    }
    PasteOptions options;
    bool found = false;
    for (const PasteChoice &choice : pasteChoices()) {
        if (choice.id == id) {
            options = choice.options;
            found = true;
        }
    }
    if (!found) {
        return {};
    }
    const LastPaste last = *m_lastPaste;
    m_replaying = true;
    const auto done = qScopeGuard([this] { m_replaying = false; });
    stack->undo();
    QString refused;
    const QMetaObject::Connection connection =
        connect(doc, &SpreadsheetDocument::editRefused, this, [&refused](const QString &why) { refused = why; });
    const PasteOutcome outcome = doc->pasteClip(last.clip, last.target, options);
    disconnect(connection);
    if (!outcome.ok) {
        stack->redo(); // the way it was
        return outcome.refusal.isEmpty() ? refused : outcome.refusal;
    }
    m_lastPaste = LastPaste{last.clip, last.target, outcome.area, id, stack->index()};
    m_host->refreshGrid();
    emit floatingChanged();
    m_host->syncFromCursor();
    return {};
}

} // namespace QindaOffice::Apps::QindaCalc
