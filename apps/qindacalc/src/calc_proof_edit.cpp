// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_proof_text.h"
#include "drawing_doc.h"
#include "drawing_text_edit.h"
#include "chart_read.h"
#include "ooxml_namespaces.h"
#include "sheet_rules.h"
#include "table_edit.h"
#include "cell_protection.h"
#include <QCoreApplication>
#include <algorithm>
#include <array>

namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
namespace {
QString tr(const char *text) { return QCoreApplication::translate("CalcSpelling", text); }
const std::array<QString Sheet::PageSetup::*, 6> headers = {&Sheet::PageSetup::oddHeader, &Sheet::PageSetup::oddFooter,
    &Sheet::PageSetup::evenHeader, &Sheet::PageSetup::evenFooter, &Sheet::PageSetup::firstHeader, &Sheet::PageSetup::firstFooter};
QindaOffice::Ooxml::XmlElement *atPath(QindaOffice::Ooxml::XmlElement *root, const QList<int> &path)
{
    for (const auto i : path) {
        if (!root || i < 0 || i >= root->children.size()) return nullptr;
        root = root->children[i].element.get();
    }
    return root;
}
void textLeaves(QindaOffice::Ooxml::XmlElement &root, QList<QindaOffice::Ooxml::XmlElement *> *leaves)
{
    if (root.is(QindaOffice::Ooxml::Ns::A, u"t")) { leaves->append(&root); return; }
    for (auto &child : root.children) if (child.element) textLeaves(*child.element, leaves);
}
QString currentText(const Workbook &book, const ProofText &source)
{
    if (source.sheet < 0 || source.sheet >= book.sheetCount()) return {};
    const auto &sheet = book.sheetAt(source.sheet);
    switch (source.kind) {
    case ProofKind::Cell: {
        const auto *cell = sheet.cellAt(source.cell);
        return cell && !cell->hasFormula() && isText(cell->value) ? std::get<QString>(cell->value) : QString();
    }
    case ProofKind::Note: return sheet.commentAt(source.cell) ? sheet.commentAt(source.cell)->text : QString();
    case ProofKind::Thread: {
        const auto *message = commentById(sheet.threadedComments(), source.id);
        return message ? message->text : QString();
    }
    case ProofKind::HeaderFooter: return source.part >= 0 && source.part < int(headers.size()) ? sheet.pageSetup().*headers.at(source.part) : QString();
    case ProofKind::ChartParagraph:
    case ProofKind::ChartLiteral: {
        if (source.part < 0 || source.part >= book.charts.size()) return {};
        const auto &chart = book.charts.at(source.part);
        if (chart.sheet != source.sheet || !chart.part) return {};
        auto *node = atPath(chart.part->tree.get(), source.path);
        if (!node) return {};
        if (source.kind == ProofKind::ChartLiteral) return node->text();
        QList<QindaOffice::Ooxml::XmlElement *> leaves;
        textLeaves(*node, &leaves);
        QString text;
        for (const auto *leaf : leaves) text += leaf->text();
        return text;
    }
    case ProofKind::Shape: {
        for (const auto &shape : book.shapes) if (shape.id == QUuid(source.id) && shape.sheet == source.sheet && shape.isValid()) {
            const auto *body = shape.part->tree->child(shape.part->tree->ns, u"txBody");
            return body ? Drawing::Edit::plainText(*body) : QString();
        }
        return {};
    }
    case ProofKind::Draft: return {};
    }
    return {};
}
QString refusal(const Workbook &book, const ProofText &source, const QString &after, const ProofEditPermission &permission)
{
    if (source.sheet < 0 || source.sheet >= book.sheetCount()) return tr("The worksheet no longer exists.");
    const auto &sheet = book.sheetAt(source.sheet);
    if (currentText(book, source) != source.text) return tr("This text changed. Restart spelling before applying corrections.");
    if (source.kind == ProofKind::Cell) {
        if (sheet.isChartSheet()) return tr("A chart sheet has no cells.");
        const auto *cell = sheet.cellAt(source.cell);
        if (!cell || cell->hasFormula() || !cell->formula.isEmpty() || cell->isSpilled()) return tr("Formula results cannot be corrected as text.");
        const bool allowed = permission ? permission(source.sheet, source.cell)
            : !lockedCellInRange(book, source.sheet, {source.cell, source.cell}, passwordlessEditAreas(book, source.sheet));
        if (!allowed) return tr("Unlock the cell's edit range or unprotect the sheet before correcting it.");
        for (const auto &pivot : sheet.pivots()) if (pivot.extent.contains(source.cell)) return tr("Correct the source data instead of a PivotTable result.");
        for (const auto &table : sheet.dataTables()) if (table.ref.contains(source.cell)) return tr("Cannot change part of a data table.");
        if (book.arrayBlockAt(source.sheet, source.cell)) return tr("Cannot change part of an array formula.");
        if (const auto *rule = sheet.validationAt(source.cell); rule && rule->showError
            && !validationAcceptsValue(*rule, source.cell, Value(after), book, source.sheet))
            return tr("This correction does not meet the cell's data validation: %1.").arg(validationDescription(*rule));
    } else if (source.kind == ProofKind::Shape) {
        const auto found = std::find_if(book.shapes.cbegin(), book.shapes.cend(), [&](const auto &shape) { return shape.id == QUuid(source.id); });
        if (found == book.shapes.cend() || !found->isValid()) return tr("The shape no longer exists.");
        if ((found->locked && sheet.protection().isProtected() && sheet.protection().objects)
            || Drawing::Doc(found->part).hasLock(u"noTextEdit")) return tr("Unlock the shape's text before correcting it.");
    } else if (source.kind != ProofKind::HeaderFooter && sheet.protection().isProtected() && sheet.protection().objects)
        return tr("Unprotect the sheet before correcting comments or chart text.");
    if (source.kind == ProofKind::Thread || source.kind == ProofKind::Note) {
        const auto &state = sheet.threadedComments();
        if (!state.managed && !state.sourcePart.isEmpty()) return tr("This worksheet's comment metadata is read-only.");
        if (source.kind == ProofKind::Thread) {
            const auto *root = commentById(state, commentRootId(state, source.id));
            if (!root || root->done) return tr("Reopen the comment thread before correcting it.");
        }
    }
    return {};
}
// Retain each original formatting segment. Replacement text inherits the first
// replaced character's format; later segments keep their untouched suffixes.
QStringList replaceSegments(QStringList segments, QList<ProofReplacement> replacements)
{
    std::sort(replacements.begin(), replacements.end(), [](const auto &a, const auto &b) { return a.start > b.start; });
    for (const auto &edit : replacements) {
        int offset = 0;
        bool inserted = false;
        for (auto &segment : segments) {
            const int length = int(segment.size());
            const int first = qBound(0, edit.start - offset, length);
            const int last = qBound(0, edit.start + edit.length - offset, length);
            if (last > first) {
                segment = segment.left(first) + (!inserted ? edit.text : QString()) + segment.mid(last);
                inserted = true;
            }
            offset += length;
        }
    }
    return segments;
}
RichTextPtr replacedRich(const Cell &cell, const QList<ProofReplacement> &replacements)
{
    if (!cell.rich) return {};
    auto rich = std::make_shared<RichText>(*cell.rich);
    if (!rich->runs.isEmpty()) {
        QStringList pieces;
        for (const auto &run : rich->runs) pieces.append(run.text);
        pieces = replaceSegments(pieces, replacements);
        for (int i = 0; i < rich->runs.size(); ++i) rich->runs[i].text = pieces.at(i);
        rich->runs.removeIf([](const auto &run) { return run.text.isEmpty(); });
    }
    auto sorted = replacements;
    std::sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.start > b.start; });
    for (const auto &edit : sorted) {
        rich->phonetic.removeIf([&](const auto &guide) { return guide.start < edit.start + edit.length && guide.end > edit.start; });
        for (auto &guide : rich->phonetic) if (guide.start >= edit.start + edit.length) {
            guide.start += int(edit.text.size()) - edit.length;
            guide.end += int(edit.text.size()) - edit.length;
        }
    }
    return rich;
}
}
QString applyProofChanges(Workbook &book, const QList<ProofChange> &changes, const ProofEditPermission &permission)
{
    // AGENT-GUARD: Change All is atomic, including protection/validation on a
    // later sheet. No source text or dependency changes before this loop ends.
    for (const auto &change : changes) {
        if (change.replacements.isEmpty()) return tr("The spelling correction has no text positions.");
        auto sorted = change.replacements;
        std::sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.start < b.start; });
        int end = 0;
        for (const auto &edit : sorted) {
            if (edit.start < end || edit.length <= 0 || qint64(edit.start) + edit.length > change.source.text.size())
                return tr("The spelling correction has invalid text positions.");
            end = edit.start + edit.length;
        }
        if (const auto why = refusal(book, change.source, replacedProofText(change.source.text, change.replacements), permission); !why.isEmpty())
            return change.source.label + QStringLiteral(": ") + why;
    }
    for (const auto &change : changes) {
        const auto &source = change.source;
        auto &sheet = book.sheetAt(source.sheet);
        const QString after = replacedProofText(source.text, change.replacements);
        switch (source.kind) {
        case ProofKind::Cell: {
            const auto rich = replacedRich(*sheet.cellAt(source.cell), change.replacements);
            // Never reinterpret a correction as a number, boolean or formula.
            setTableAwareInput(book, source.sheet, source.cell, QLatin1Char('\'') + after);
            if (rich) static_cast<void>(book.setRichText(source.sheet, source.cell, rich));
            break;
        }
        case ProofKind::Note: {
            auto note = *sheet.commentAt(source.cell);
            note.text = after;
            sheet.setCommentAt(source.cell, note);
            break;
        }
        case ProofKind::Thread: {
            auto threads = sheet.threadedComments();
            if (const auto why = editThreadComment(&threads, source.id, after); !why.isEmpty()) return why;
            sheet.setThreadedComments(std::move(threads));
            break;
        }
        case ProofKind::HeaderFooter: {
            auto setup = sheet.pageSetup();
            setup.*headers.at(source.part) = after;
            sheet.setPageSetup(setup);
            break;
        }
        case ProofKind::ChartParagraph:
        case ProofKind::ChartLiteral: {
            auto &chart = book.charts[source.part];
            auto part = std::make_shared<ChartPart>(*chart.part);
            part->tree = part->tree->clone();
            auto *node = atPath(part->tree.get(), source.path);
            QList<QindaOffice::Ooxml::XmlElement *> leaves;
            if (source.kind == ProofKind::ChartLiteral) leaves.append(node); else textLeaves(*node, &leaves);
            QStringList pieces;
            for (const auto *leaf : leaves) pieces.append(leaf->text());
            pieces = replaceSegments(pieces, change.replacements);
            for (int i = 0; i < leaves.size(); ++i) {
                leaves[i]->children.clear();
                leaves[i]->appendText(pieces.at(i));
            }
            part->edited = true;
            chart.title = QindaOffice::Chart::readModel(*part->tree).title.text;
            chart.part = std::move(part);
            break;
        }
        case ProofKind::Shape: {
            auto found = std::find_if(book.shapes.begin(), book.shapes.end(), [&](const auto &shape) { return shape.id == QUuid(source.id); });
            auto part = std::make_shared<Drawing::Part>(*found->part); part->tree = part->tree->clone();
            auto *body = part->tree->child(part->tree->ns, u"txBody");
            auto replacements = change.replacements;
            std::sort(replacements.begin(), replacements.end(), [](const auto &a, const auto &b) { return a.start > b.start; });
            // Each native edit preserves its untouched prefix/suffix. Applying
            // disjoint corrections separately retains the formatting between
            // them, instead of treating their entire span as replacement text.
            for (const auto &replacement : replacements) {
                auto text = Drawing::Edit::plainText(*body); text.replace(replacement.start, replacement.length, replacement.text);
                Drawing::Edit::replaceText(*body, text);
            }
            found->part = std::move(part); break;
        }
        case ProofKind::Draft: return tr("An editor draft is not workbook content.");
        }
    }
    return {};
}
} // namespace QindaOffice::Apps::QindaCalc
