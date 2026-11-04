// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_clipboard.h"

#include "spreadsheet_document.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QMimeData>

namespace QindaOffice::Apps::QindaCalc {

namespace {

const char kRichMime[] = "application/x-qindacalc-cells";
// A flag beside the rich form: the copy was a cut (Insert Cut Cells), readable without parsing it.
const char kCutMime[] = "application/x-qindacalc-cut";

void publish(const ClipBlock &clip)
{
    auto *mime = new QMimeData;
    mime->setText(clipToText(clip));
    mime->setHtml(clipToHtml(clip));
    mime->setData(QString::fromLatin1(kRichMime), clipToJson(clip));
    if (clip.cut) {
        mime->setData(QString::fromLatin1(kCutMime), QByteArrayLiteral("1"));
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
    return mime != nullptr && mime->hasFormat(QString::fromLatin1(kCutMime));
}

void copyRangeToClipboard(SpreadsheetDocument *document, const CalcEng::CellRange &range, ClipShape shape)
{
    if (!range.isValid()) {
        return;
    }
    publish(captureClip(*document, range, shape));
}

void cutRangeToClipboard(SpreadsheetDocument *document, const CalcEng::CellRange &range, ClipShape shape)
{
    if (!range.isValid()) {
        return;
    }
    ClipBlock clip = captureClip(*document, range, shape);
    clip.cut = true; // pasted as it was: relative references stay put
    publish(clip);
    document->clearCells(range);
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

bool pasteClipboard(SpreadsheetDocument *document, const CalcEng::CellRange &target, const PasteOptions &options,
                    QString *refusal)
{
    const ClipBlock clip = clipboardBlock();
    if (clip.isEmpty()) {
        if (refusal != nullptr) {
            *refusal = QCoreApplication::translate("CalcClipboard", "There is nothing to paste.");
        }
        return false;
    }
    const PasteOutcome outcome = document->pasteClip(clip, target, options);
    if (!outcome.ok && refusal != nullptr) {
        *refusal = outcome.refusal;
    }
    return outcome.ok;
}

bool pasteClipboardAt(SpreadsheetDocument *document, const CalcEng::CellAddr &at)
{
    return pasteClipboard(document, {at, at}, PasteOptions{});
}

} // namespace QindaOffice::Apps::QindaCalc
