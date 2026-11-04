// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_clipboard.h"

#include "spreadsheet_document.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QMimeData>
#include <QPointer>
#include <QUuid>

namespace QindaOffice::Apps::QindaCalc {

namespace {

const char kRichMime[] = "application/x-qindacalc-cells";
// A process-local capability beside the rich form. A serialized clip alone can never delete cells.
const char kCutMime[] = "application/x-qindacalc-cut";

struct PendingCut {
    QPointer<SpreadsheetDocument> document;
    qint32 sheet = -1;
    CalcEng::CellRange range;
    QByteArray token;
    QMetaObject::Connection changed;
    QMetaObject::Connection destroyed;
    bool applying = false;
};

PendingCut &pending()
{
    static PendingCut state;
    return state;
}

void forgetCut()
{
    PendingCut &state = pending();
    QObject::disconnect(state.changed);
    QObject::disconnect(state.destroyed);
    state = PendingCut{};
}

void publish(const ClipBlock &clip)
{
    auto *mime = new QMimeData;
    mime->setText(clipToText(clip));
    mime->setHtml(clipToHtml(clip));
    mime->setData(QString::fromLatin1(kRichMime), clipToJson(clip));
    if (clip.cut) {
        mime->setData(QString::fromLatin1(kCutMime), pending().token);
    }
    QGuiApplication::clipboard()->setMimeData(mime);
}

} // namespace

const char *richCellsMimeType()
{
    return kRichMime;
}

bool clipboardIsCut()
{
    const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
    return mime != nullptr && !pending().document.isNull() && !pending().token.isEmpty()
        && mime->data(QString::fromLatin1(kCutMime)) == pending().token;
}

void copyRangeToClipboard(SpreadsheetDocument *document, const CalcEng::CellRange &range, ClipShape shape)
{
    if (!range.isValid()) {
        return;
    }
    copyAreasToClipboard(document,{range},shape);
}

void copyBlockToClipboard(const ClipBlock &clip)
{
    if (clip.isEmpty()) return;
    forgetCut(); auto copied = clip; copied.cut = false; publish(copied);
}
bool copyAreasToClipboard(SpreadsheetDocument *document, const QList<CalcEng::CellRange> &areas, ClipShape shape, QString *error)
{
    auto clip = CalcTransfer::captureAreas(*document->workbook(),document->activeSheet(),areas,shape,clipDocumentId(document),error);
    if (clip.isEmpty()) return false;
    copyBlockToClipboard(clip); return true;
}

void cutRangeToClipboard(SpreadsheetDocument *document, const CalcEng::CellRange &range, ClipShape shape)
{
    if (!range.isValid()) {
        return;
    }
    ClipBlock clip = captureClip(*document, range, shape);
    if (clip.isEmpty()) {
        return;
    }
    forgetCut();
    PendingCut &state = pending();
    state.document = document;
    state.sheet = document->activeSheet();
    state.range = range;
    state.token = QUuid::createUuid().toByteArray();
    clip.cut = true;
    publish(clip);
    // AGENT-GUARD: an edit/undo/load invalidates the source coordinates. Never move
    // a later edit using a stale clipboard capability. Cursor and sheet changes are fine.
    state.changed = QObject::connect(document, &SpreadsheetDocument::contentChanged, qApp, [] {
        if (!pending().applying) {
            cancelPendingCut();
        }
    });
    state.destroyed = QObject::connect(document, &QObject::destroyed, qApp, [] { cancelPendingCut(); });
    static const auto clipboardWatch = QObject::connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, qApp, [] {
        if (!pending().token.isEmpty() && !clipboardIsCut()) {
            forgetCut();
        }
    });
    Q_UNUSED(clipboardWatch);
}

ClipBlock clipboardBlock(ClipboardSource *source)
{
    const auto say = [source](ClipboardSource found) {
        if (source != nullptr) {
            *source = found;
        }
    };
    say(ClipboardSource::None);
    const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
    if (mime == nullptr) {
        return {};
    }
    if (mime->hasFormat(QString::fromLatin1(kRichMime))) {
        ClipBlock clip = clipFromJson(mime->data(QString::fromLatin1(kRichMime)));
        if (!clip.isEmpty()) {
            say(ClipboardSource::QindaCalc);
            return clip;
        }
    }
    if (mime->hasHtml()) {
        ClipBlock clip = clipFromHtml(mime->html());
        if (!clip.isEmpty()) {
            say(ClipboardSource::Html);
            return clip;
        }
    }
    if (mime->hasText()) {
        ClipBlock clip = clipFromText(mime->text());
        if (!clip.isEmpty()) {
            say(ClipboardSource::Text);
            return clip;
        }
    }
    return {};
}

CalcEng::CellRange pendingCutRange(const SpreadsheetDocument *document, qint32 sheet)
{
    return clipboardIsCut() && pending().document == document && pending().sheet == sheet
        ? pending().range : CalcEng::CellRange{};
}

void cancelPendingCut()
{
    const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
    const bool owned = mime != nullptr && !pending().token.isEmpty()
        && mime->data(QString::fromLatin1(kCutMime)) == pending().token;
    ClipBlock clip = owned ? clipboardBlock() : ClipBlock{};
    forgetCut();
    if (owned) {
        clip.cut = false;
        publish(clip);
    }
}

PasteOutcome pasteClipboardInto(SpreadsheetDocument *document, const CalcEng::CellRange &target,
                                const PasteOptions &options, std::optional<CalcEng::CellShiftKind> insert)
{
    const ClipBlock clip = clipboardBlock();
    PasteOutcome outcome;
    if (clip.isEmpty() || !target.isValid()) {
        outcome.refusal = QCoreApplication::translate("CalcClipboard", "There is nothing to paste.");
        return outcome;
    }
    if (!clip.cut) {
        if (insert.has_value()) {
            outcome.ok = document->insertClipCells(clip, target.topLeft, *insert);
            outcome.area = pasteArea(clip, {target.topLeft, target.topLeft}, options);
        } else {
            outcome = document->pasteClip(clip, target, options);
        }
        return outcome;
    }
    // Never turn an unavailable Cut into a copy or delete a source in another process.
    if (!clipboardIsCut() || pending().document != document || pending().sheet != document->activeSheet()) {
        outcome.refusal = QCoreApplication::translate("CalcClipboard", "Cut cells can currently be moved within their source worksheet. Use Copy for another worksheet or workbook.");
        return outcome;
    }
    if (options != PasteOptions{}) {
        outcome.refusal = QCoreApplication::translate("CalcClipboard", "Paste Special is not available for cut cells. Use Copy instead.");
        return outcome;
    }
    if (document->isGrouped()) {
        outcome.refusal = QCoreApplication::translate("CalcClipboard", "Ungroup the worksheets before moving cut cells.");
        return outcome;
    }
    const CalcEng::CellRange source = pending().range;
    const qint32 dr = target.topLeft.row - source.topLeft.row;
    const qint32 dc = target.topLeft.col - source.topLeft.col;
    outcome.area = {{source.topLeft.row + dr, source.topLeft.col + dc},
                    {source.bottomRight.row + dr, source.bottomRight.col + dc}};
    pending().applying = true;
    outcome.ok = target.topLeft == source.topLeft && !insert.has_value();
    if (!outcome.ok) {
        const auto refused = QObject::connect(document, &SpreadsheetDocument::editRefused, document,
                                              [&outcome](const QString &why) { outcome.refusal = why; });
        outcome.ok = document->moveCells(source, target.topLeft, false, insert.has_value(), insert);
        QObject::disconnect(refused);
    }
    pending().applying = false;
    if (outcome.ok) {
        // A cut is consumed exactly once; a second Ctrl+V must not duplicate the move.
        forgetCut();
        QGuiApplication::clipboard()->clear();
    }
    return outcome;
}

bool pasteClipboard(SpreadsheetDocument *document, const CalcEng::CellRange &target, const PasteOptions &options,
                    QString *refusal)
{
    const PasteOutcome outcome = pasteClipboardInto(document, target, options);
    if (refusal != nullptr) {
        *refusal = outcome.refusal;
    }
    return outcome.ok;
}

bool pasteClipboardAt(SpreadsheetDocument *document, const CalcEng::CellAddr &at)
{
    return pasteClipboard(document, {at, at}, PasteOptions{});
}

} // namespace QindaOffice::Apps::QindaCalc
