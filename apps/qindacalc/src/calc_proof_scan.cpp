// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_proof_text.h"
#include "calc_proof_addresses.h"
#include "drawing_doc.h"
#include "drawing_text_edit.h"
#include "ooxml_namespaces.h"
#include <QCoreApplication>
#include <QRegularExpression>
#include <algorithm>
#include <array>

namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
namespace {
const std::array<QString Sheet::PageSetup::*, 6> headers = {&Sheet::PageSetup::oddHeader, &Sheet::PageSetup::oddFooter,
    &Sheet::PageSetup::evenHeader, &Sheet::PageSetup::evenFooter, &Sheet::PageSetup::firstHeader, &Sheet::PageSetup::firstFooter};
QString tr(const char *text) { return QCoreApplication::translate("CalcSpelling", text); }
QString maskedHeader(QString text)
{
    // Mirror header_footer.cpp's argumentEnd without reserializing its source.
    // Masking preserves offsets, so correcting prose never rewrites a field,
    // font name, colour or formatting code.
    for (int i = 0; i + 1 < text.size(); ++i) {
        if (text.at(i) != QLatin1Char('&')) continue;
        const int start = i++;
        const QChar code = text.at(i);
        int end = i + 1;
        if (code == QLatin1Char('"')) {
            const auto close = text.indexOf(QLatin1Char('"'), i + 1);
            end = close < 0 ? int(text.size()) : int(close) + 1;
        } else if (code.isDigit()) {
            end = i;
            while (end < text.size() && end < i + 3 && text.at(end).isDigit()) ++end;
        } else if (code == QLatin1Char('K')) end = qMin(int(text.size()), i + 7);
        else if (code == QLatin1Char('P') && end + 1 < text.size()
                 && (text.at(end) == QLatin1Char('+') || text.at(end) == QLatin1Char('-')) && text.at(end + 1).isDigit()) {
            ++end;
            while (end < text.size() && text.at(end).isDigit()) ++end;
        }
        for (int j = start; j < end; ++j) text[j] = QLatin1Char(' ');
        i = end - 1;
    }
    return text;
}
QString paragraphText(const QindaOffice::Ooxml::XmlElement &node)
{
    if (node.is(QindaOffice::Ooxml::Ns::A, u"t")) return node.text();
    QString text;
    for (const auto *child : node.elements()) text += paragraphText(*child);
    return text;
}
void chartTexts(const QindaOffice::Ooxml::XmlElement &node, const ProofText &base, QList<ProofText> *out,
                const QString &parent = {}, bool stringLiteral = false)
{
    namespace Ns = QindaOffice::Ooxml::Ns;
    if (node.is(Ns::C, u"strRef") || node.is(Ns::C, u"numRef")) return; // derived from cells
    ProofText target = base;
    if (node.is(Ns::A, u"p")) {
        target.kind = ProofKind::ChartParagraph;
        target.text = paragraphText(node);
        if (!target.text.isEmpty()) out->append(target);
        return;
    }
    stringLiteral = stringLiteral || node.is(Ns::C, u"strLit");
    if (node.is(Ns::C, u"v") && (parent == QLatin1String("tx") || stringLiteral)) {
        target.kind = ProofKind::ChartLiteral;
        target.text = node.text();
        if (!target.text.isEmpty()) out->append(target);
        return;
    }
    for (int i = 0; i < node.children.size(); ++i) {
        if (!node.children.at(i).element) continue;
        target.path = base.path;
        target.path.append(i);
        chartTexts(*node.children.at(i).element, target, out, node.name, stringLiteral);
    }
}
}
QString proofVisibleText(const ProofText &text) { return text.kind == ProofKind::HeaderFooter ? maskedHeader(text.text) : text.text; }
QList<ProofSpan> proofWords(const QString &text, bool headerFooter, bool ignoreAddresses)
{
    QString visible = headerFooter ? maskedHeader(text) : text;
    if (ignoreAddresses) for (const auto &address : proofAddressSpans(visible))
        for (qsizetype at = address.start; at < address.start + address.length; ++at) visible[at] = QLatin1Char(' ');
    static const QRegularExpression words(QStringLiteral(R"([\p{L}\p{M}\p{N}]+(?:['’][\p{L}\p{M}\p{N}]+)*)"), QRegularExpression::UseUnicodePropertiesOption);
    QList<ProofSpan> out;
    auto matches = words.globalMatch(visible);
    while (matches.hasNext()) {
        const auto match = matches.next();
        const auto word = match.captured();
        if (std::none_of(word.cbegin(), word.cend(), [](QChar c) { return c.isLetter(); })) continue;
        out.append({int(match.capturedStart()), int(match.capturedLength())});
    }
    return out;
}
QList<ProofSpan> proofRepeatedWords(const QString &text, bool headerFooter, bool ignoreAddresses)
{
    QList<ProofSpan> result;
    const auto visible = headerFooter ? maskedHeader(text) : text;
    const auto words = proofWords(text, headerFooter, ignoreAddresses);
    for (int i = 1; i < words.size(); ++i) {
        const auto previous = words.at(i - 1), current = words.at(i);
        const int end = previous.start + previous.length;
        const auto gap = text.mid(end, current.start - end);
        if (gap.isEmpty() || !std::all_of(gap.cbegin(), gap.cend(), [](QChar ch) { return ch.isSpace(); })) continue;
        if (visible.mid(previous.start, previous.length).compare(visible.mid(current.start, current.length), Qt::CaseInsensitive) == 0)
            result.append({current.start, current.length, end});
    }
    return result;
}
QList<ProofText> collectProofTexts(const Workbook &book, const QList<qint32> &sheets, const QList<CellRange> &areas, bool cellsOnly)
{
    QList<ProofText> out;
    for (const auto s : sheets) {
        if (s < 0 || s >= book.sheetCount()) continue;
        const auto &sheet = book.sheetAt(s);
        const auto inArea = [&](CellAddr at) {
            return !cellsOnly || std::any_of(areas.cbegin(), areas.cend(), [&](const auto &a) { return a.contains(at); });
        };
        QList<CellAddr> cells;
        for (auto it = sheet.cells().cbegin(); it != sheet.cells().cend(); ++it) {
            const auto &c = it.value();
            if (c.hasFormula() || !c.formula.isEmpty() || c.isSpilled() || !isText(c.value)) continue;
            const CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (inArea(at)) cells.append(at);
        }
        std::sort(cells.begin(), cells.end(), [](const auto &a, const auto &b) { return a.row == b.row ? a.col < b.col : a.row < b.row; });
        const QString prefix = sheet.name() + QLatin1Char('!');
        for (const auto &at : cells) out.append({ProofKind::Cell, s, at, {}, -1, {}, std::get<QString>(sheet.cellAt(at)->value), prefix + addrText(at)});
        if (cellsOnly) continue;
        QList<quint64> notes = sheet.comments().keys();
        std::sort(notes.begin(), notes.end());
        for (const auto key : notes) {
            const CellAddr at{qint32(key & 0xffffffffu), qint32(key >> 32)};
            if (commentThreadAt(sheet.threadedComments(), at)) continue; // legacy proxy
            out.append({ProofKind::Note, s, at, {}, -1, {}, sheet.comments().value(key).text, prefix + addrText(at) + tr(" — note")});
        }
        for (const auto &message : sheet.threadedComments().comments)
            out.append({ProofKind::Thread, s, message.cell, message.id, -1, {}, message.text, prefix + addrText(message.cell) + tr(" — comment")});
        for (int i = 0; i < int(headers.size()); ++i) {
            if (i >= 4 && !sheet.pageSetup().differentFirst) continue;
            if (i >= 2 && i < 4 && !sheet.pageSetup().differentOddEven) continue;
            out.append({ProofKind::HeaderFooter, s, {}, {}, i, {}, sheet.pageSetup().*headers.at(i), sheet.name() + (i % 2 == 0 ? tr(" — header") : tr(" — footer"))});
        }
        for (const auto &shape : book.shapes) {
            if (shape.sheet != s || !shape.isValid()) continue;
            const auto *body = shape.part->tree->child(shape.part->tree->ns, u"txBody");
            if (!body) continue;
            const auto text = Drawing::Edit::plainText(*body);
            if (!text.isEmpty()) out.append({ProofKind::Shape, s, {shape.anchorRow, shape.anchorCol}, shape.id.toString(), -1, {}, text,
                sheet.name() + tr(" — %1").arg(shape.info.name.isEmpty() ? tr("shape") : shape.info.name)});
        }
        for (int i = 0; i < book.charts.size(); ++i) {
            const auto &chart = book.charts.at(i);
            if (chart.sheet != s || !chart.part || !chart.part->tree) continue;
            chartTexts(*chart.part->tree, {ProofKind::ChartParagraph, s, {chart.anchorRow, chart.anchorCol}, {}, i, {}, {}, sheet.name() + tr(" — chart %1").arg(i + 1)}, &out);
        }
    }
    return out;
}
QString replacedProofText(QString text, QList<ProofReplacement> replacements)
{
    std::sort(replacements.begin(), replacements.end(), [](const auto &a, const auto &b) { return a.start > b.start; });
    for (const auto &edit : replacements) text.replace(edit.start, edit.length, edit.text);
    return text;
}
} // namespace QindaOffice::Apps::QindaCalc
