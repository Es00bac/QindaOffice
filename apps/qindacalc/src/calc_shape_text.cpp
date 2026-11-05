// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_shapes.h"
#include "calc_host.h"
#include "calc_drawing_theme.h"
#include "drawing_geometry.h"
#include "ooxml_namespaces.h"
#include "ooxml_units.h"
#include <QQuickTextDocument>
#include <QTextBlock>
#include <QTextDocument>
#include <algorithm>
namespace QindaOffice::Apps::QindaCalc {
bool CalcShapes::currentTextSource() const
{
    const auto *doc = m_host->m_document; const int index = doc->shapeIndex(m_textId);
    if (index < 0 || doc->workbook()->shapes[index] != m_textBefore) return false;
    const auto &sheet = doc->workbook()->sheetAt(m_textBefore.sheet);
    return sheet.identity() == m_textSheet && Calc::drawingFrame(m_textBefore, sheet, {}, sheet.filteredOutRows()) == m_textFrame;
}
bool CalcShapes::beginText(const QString &initial)
{
    if (textEditing()) return true;
    auto *doc = m_host->m_document; const int index = doc->shapeIndex(current()); if (index < 0) return false;
    const auto &shape = doc->workbook()->shapes[index]; const auto &sheet = doc->workbook()->sheetAt(shape.sheet);
    if (shape.part->tree->name == u"cxnSp" || (shape.locked && sheet.protection().objects)
        || Drawing::Doc(shape.part).hasLock(u"noTextEdit")) {
        m_problem = tr("This shape's text cannot be edited."); emit changed(); return false;
    }
    m_textBefore = shape; m_textId = shape.id; m_textSheet = sheet.identity();
    m_textFrame = Calc::drawingFrame(shape, sheet, {}, sheet.filteredOutRows());
    m_textDraft = Drawing::Doc(shape.part); m_typingFormat.clear(); m_textUndo.clear(); m_textRedo.clear(); m_problem.clear();
    m_textStart = m_textEnd = int(m_textDraft.plainText().size()); m_typingPosition = m_textEnd;
    if (!initial.isEmpty()) editText(m_textDraft.plainText() + initial);
    if (m_host->m_grid) m_host->m_grid->setEditingShape(m_textId);
    emit textEditingChanged(); m_host->syncFromCursor(); return true;
}
QString CalcShapes::editorHtml() const
{
    const auto &theme = m_theme.get(m_host->m_document->workbook()->source);
    return textEditing() ? m_textDraft.html(&theme) : QString();
}
QVariantMap CalcShapes::textStyle() const
{
    if (!textEditing()) return {};
    const auto &theme = m_theme.get(m_host->m_document->workbook()->source); const auto look = m_textDraft.read(&theme);
    auto out = m_textDraft.state(&theme);
    const int at = m_textStart == m_textEnd ? qMax(0, m_textStart - 1) : m_textStart;
    int offset = 0; bool found = false;
    for (const auto &paragraph : look.text) {
        for (const auto &run : paragraph.runs) {
            if (!found && at >= offset && (at < offset + run.text.size() || run.text.isEmpty())) {
                out.insert(QStringLiteral("fontFamily"), run.fontFamily); out.insert(QStringLiteral("fontSize"), run.pointSize);
                out.insert(QStringLiteral("fontColor"), run.color); out.insert(QStringLiteral("bold"), run.bold);
                out.insert(QStringLiteral("italic"), run.italic); out.insert(QStringLiteral("underline"), run.underline);
                out.insert(QStringLiteral("strikeout"), !run.strike.isEmpty() && run.strike != u"noStrike"); found = true;
            }
            offset += int(run.text.size());
        }
        ++offset;
    }
    if (m_textStart == m_textEnd) for (auto i = m_typingFormat.cbegin(); i != m_typingFormat.cend(); ++i) out.insert(i.key(), i.value());
    const QRectF frame(0, 0, m_textFrame.width() * .75, m_textFrame.height() * .75);
    auto rect = look.customGeometry.isEmpty() ? Ooxml::Geometry::textRect(look.geometry, frame, look.adjustments)
                                             : Ooxml::Geometry::customTextRect(look.customGeometry, frame);
    rect = QRectF(rect.topLeft() / .75, rect.size() / .75);
    rect.adjust(look.body.insetLeft * 96.0 / 72, look.body.insetTop * 96.0 / 72,
                -look.body.insetRight * 96.0 / 72, -look.body.insetBottom * 96.0 / 72);
    out.insert(QStringLiteral("rect"), rect); out.insert(QStringLiteral("id"), m_textId);
    out.insert(QStringLiteral("rotation"), m_textBefore.rotation);
    return out;
}
void CalcShapes::updateEditor(QObject *editor)
{
    if (!textEditing() || !editor) return;
    const auto *quick = editor->property("textDocument").value<QQuickTextDocument *>();
    if (!quick || !quick->textDocument()) return;
    // QTextDocument::toPlainText folds soft line breaks into paragraphs.
    // Reading blocks separately preserves a:br as U+2028 and a:p as LF.
    QStringList blocks;
    for (auto block = quick->textDocument()->begin(); block.isValid(); block = block.next()) blocks.append(block.text());
    editText(blocks.join(QLatin1Char('\n')));
}
QString CalcShapes::pasteText(const QString &text)
{
    if (!textEditing() && !beginText()) return m_problem;
    auto next = m_textDraft.plainText(); const int start = qBound(0, m_textStart, int(next.size()));
    const int end = qBound(start, m_textEnd, int(next.size()));
    next.replace(start, end - start, text); editText(next);
    const int cursor = start + int(text.size()); m_textStart = m_textEnd = cursor;
    emit textReloadRequested(cursor, cursor); return m_problem;
}
void CalcShapes::editText(const QString &text)
{
    if (!textEditing()) return;
    const auto old = m_textDraft.plainText(); if (old == text) return;
    int prefix = 0, suffix = 0;
    while (prefix < old.size() && prefix < text.size() && old[prefix] == text[prefix]) ++prefix;
    while (suffix < old.size() - prefix && suffix < text.size() - prefix && old[old.size() - 1 - suffix] == text[text.size() - 1 - suffix]) ++suffix;
    const auto &theme = m_theme.get(m_host->m_document->workbook()->source); QString error;
    auto draft = m_textDraft;
    if (!draft.apply({{QStringLiteral("text"), text}}, &theme, &error)) { m_problem = error; emit changed(); return; }
    if (!m_typingFormat.isEmpty() && prefix == m_typingPosition && text.size() - suffix > prefix) {
        auto changes = m_typingFormat; changes.insert(QStringLiteral("rangeStart"), prefix); changes.insert(QStringLiteral("rangeEnd"), int(text.size()) - suffix);
        if (!draft.apply(changes, &theme, &error)) { m_problem = error; emit changed(); return; }
    }
    rememberText(); m_textDraft = draft; m_typingPosition = int(text.size()) - suffix;
    m_textStart = m_textEnd = m_typingPosition; m_problem.clear(); sync();
}
QString CalcShapes::replaceTextRanges(const QString &expectedText, const QVariantList &edits)
{
    if (!textEditing() || !currentTextSource() || m_textDraft.plainText() != expectedText)
        return tr("The shape draft changed. Restart spelling before correcting it.");
    struct Change { int start, length; QString text; };
    QList<Change> sorted;
    for (const auto &entry : edits) {
        const auto values = entry.toMap(); bool validStart = false, validLength = false;
        const int start = values.value(QStringLiteral("start")).toInt(&validStart);
        const int length = values.value(QStringLiteral("length")).toInt(&validLength);
        if (!validStart || !validLength || start < 0 || length <= 0 || qint64(start) + length > expectedText.size())
            return tr("The spelling correction has invalid text positions.");
        sorted.append({start, length, values.value(QStringLiteral("text")).toString()});
    }
    std::sort(sorted.begin(), sorted.end(), [](const Change &a, const Change &b) { return a.start < b.start; });
    int end = 0;
    for (const auto &change : sorted) {
        if (change.start < end) return tr("The spelling corrections overlap.");
        end = change.start + change.length;
    }
    auto draft = m_textDraft; QString text = expectedText, error;
    int startPosition = m_textStart, endPosition = m_textEnd;
    const auto &theme = m_theme.get(m_host->m_document->workbook()->source);
    for (auto it = sorted.crbegin(); it != sorted.crend(); ++it) {
        text.replace(it->start, it->length, it->text);
        if (!draft.apply({{QStringLiteral("text"), text}}, &theme, &error)) return error;
        const auto move = [&](int value) {
            return value >= it->start + it->length ? value + int(it->text.size()) - it->length
                : value > it->start ? it->start + int(it->text.size()) : value;
        };
        startPosition = move(startPosition); endPosition = move(endPosition);
    }
    if (text == expectedText) return {};
    rememberText(); m_textDraft = std::move(draft); m_typingFormat.clear();
    m_textStart = qBound(0, startPosition, int(text.size())); m_textEnd = qBound(0, endPosition, int(text.size()));
    m_typingPosition = m_textEnd; m_problem.clear();
    emit textReloadRequested(m_textStart, m_textEnd); sync(); return {};
}

void CalcShapes::textSelection(int start, int end)
{
    if (!textEditing()) return;
    m_textStart = start; m_textEnd = end;
    if (start != end || start != m_typingPosition) m_typingFormat.clear();
    m_typingPosition = end; sync();
}
QString CalcShapes::formatText(const QVariantMap &changes, int start, int end)
{
    if (!textEditing()) {
        QString error; m_host->m_document->updateShape(current(), changes, &error); return error;
    }
    if (start < 0) start = m_textStart;
    if (end < 0) end = m_textEnd;
    auto patch = changes;
    const QSet<QString> fontKeys{QStringLiteral("fontFamily"), QStringLiteral("fontSize"), QStringLiteral("fontColor"), QStringLiteral("fontSchemeColor"),
        QStringLiteral("bold"), QStringLiteral("italic"), QStringLiteral("underline"), QStringLiteral("strikeout")};
    bool onlyFont = !changes.isEmpty();
    for (auto i = changes.cbegin(); i != changes.cend(); ++i) onlyFont = onlyFont && fontKeys.contains(i.key());
    if (start == end && onlyFont) {
        auto check = m_textDraft; auto validation = changes;
        validation.insert(QStringLiteral("rangeStart"), start); validation.insert(QStringLiteral("rangeEnd"), end);
        const auto &theme = m_theme.get(m_host->m_document->workbook()->source); QString error;
        if (!check.apply(validation, &theme, &error)) return error;
        rememberText();
        for (auto i = changes.cbegin(); i != changes.cend(); ++i) m_typingFormat.insert(i.key(), i.value());
        m_textStart = m_textEnd = m_typingPosition = start;
        emit textTypingFormatRequested(changes); sync(); return {};
    }
    patch.insert(QStringLiteral("rangeStart"), start); patch.insert(QStringLiteral("rangeEnd"), end);
    const auto &theme = m_theme.get(m_host->m_document->workbook()->source); QString error;
    auto next = m_textDraft;
    if (!next.apply(patch, &theme, &error)) return error;
    if (next.part() != m_textDraft.part()) { rememberText(); m_textDraft = next; }
    m_textStart = start; m_textEnd = end; m_typingPosition = end; m_typingFormat.clear();
    emit textReloadRequested(start, end); sync(); return {};
}
void CalcShapes::rememberText()
{
    m_textUndo.append({m_textDraft, m_textStart, m_textEnd, m_typingFormat}); m_textRedo.clear();
}
bool CalcShapes::undoText(bool redo)
{
    if (!textEditing()) return false;
    auto &from = redo ? m_textRedo : m_textUndo; auto &to = redo ? m_textUndo : m_textRedo;
    if (from.isEmpty()) return false;
    to.append({m_textDraft, m_textStart, m_textEnd, m_typingFormat}); const auto step = from.takeLast();
    m_textDraft = step.doc; m_textStart = step.start; m_textEnd = step.end; m_typingFormat = step.typing; m_typingPosition = step.end;
    emit textReloadRequested(step.start, step.end);
    if (!m_typingFormat.isEmpty()) emit textTypingFormatRequested(m_typingFormat);
    sync(); return true;
}
bool CalcShapes::finishText(bool commit)
{
    if (!textEditing()) return true;
    if (commit && !currentTextSource()) {
        m_problem = tr("The shape changed while you were editing. Copy your draft or press Escape to cancel it."); emit changed(); return false;
    }
    const auto id = m_textId; const auto before = m_textBefore; const auto part = m_textDraft.part();
    // Clear the session before the Undo push publishes notifications. Its first
    // redo rebuilds sheets and synchronizes controllers synchronously.
    m_textId = {}; m_typingFormat.clear(); m_problem.clear();
    if (m_host->m_grid) m_host->m_grid->setEditingShape({});
    if (commit) {
        QString error; m_host->m_document->replaceShapePart(before, part, &error);
        if (!error.isEmpty()) { m_textId = id; m_problem = error; if (m_host->m_grid) m_host->m_grid->setEditingShape(id); emit changed(); return false; }
    }
    m_textUndo.clear(); m_textRedo.clear();
    emit textEditingChanged(); m_host->syncFromCursor(); return true;
}
bool CalcShapes::applyCellPatch(const StylePatch &patch)
{
    if (!selected()) return false;
    QVariantMap changes;
    if (patch.bold) changes.insert(QStringLiteral("bold"), *patch.bold);
    if (patch.italic) changes.insert(QStringLiteral("italic"), *patch.italic);
    if (patch.underline) changes.insert(QStringLiteral("underline"), !*patch.underline ? QStringLiteral("none") : patch.underline->isDouble() ? QStringLiteral("dbl") : QStringLiteral("sng"));
    if (patch.strikeout) changes.insert(QStringLiteral("strikeout"), *patch.strikeout);
    if (patch.fontFamily) changes.insert(QStringLiteral("fontFamily"), *patch.fontFamily);
    if (patch.fontSize) changes.insert(QStringLiteral("fontSize"), *patch.fontSize);
    const auto color = [](const Calc::Rgb &rgb) { return QColor(rgb.r, rgb.g, rgb.b); };
    if (patch.fg) { if (*patch.fg) changes.insert(QStringLiteral("fontColor"), color(**patch.fg)); else changes.insert(QStringLiteral("fontSchemeColor"), QStringLiteral("dk1")); }
    if (patch.bg) changes.insert(QStringLiteral("fillColor"), *patch.bg ? color(**patch.bg) : QColor(Qt::transparent));
    if (patch.alignment) changes.insert(QStringLiteral("alignment"), *patch.alignment == 1 ? int(Qt::AlignHCenter) : *patch.alignment == 2 ? int(Qt::AlignRight) : int(Qt::AlignLeft));
    if (patch.vAlign) changes.insert(QStringLiteral("verticalAlignment"), *patch.vAlign);
    if (patch.wrap) changes.insert(QStringLiteral("wrap"), *patch.wrap);
    if (changes.isEmpty()) { m_host->showStatusMessage(tr("This cell format does not apply to a shape."), 5000); return true; }
    const auto error = formatText(changes);
    if (!error.isEmpty()) m_host->showStatusMessage(error, 8000);
    return true;
}
}
