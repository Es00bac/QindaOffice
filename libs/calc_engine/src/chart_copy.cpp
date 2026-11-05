// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_copy.h"

#include "chart_data.h"
#include "chart_read.h"
#include "chart_xml.h"
#include "formula_names.h"
#include "parser.h"
#include <utility>

namespace QindaOffice::Calc {
namespace {
NodePtr requalify(const NodePtr &node, const QString &from, const QString &to)
{
    bool changed = false;
    const auto result = transformFormulaReferences(node, [&](const RangeRef &original) {
        RangeRef ref = original;
        if (!ref.isExternal()) {
            if (ref.sheet.isEmpty() || unquotedSheetName(ref.sheet).compare(from, Qt::CaseInsensitive) == 0) ref.sheet = to;
            if (unquotedSheetName(ref.sheetEnd).compare(from, Qt::CaseInsensitive) == 0) ref.sheetEnd = to;
        }
        changed |= ref != original;
        return Node::makeRef(ref);
    }, [&](const QString &name, bool) {
        const auto local = splitLocalName(name);
        const QString mapped = local && local->sheet.compare(from, Qt::CaseInsensitive) == 0 ? quotedSheetName(to) + QLatin1Char('!') + local->name : name;
        changed |= mapped != name;
        return mapped;
    });
    return changed ? result : node;
}

QString mappedPivot(const Workbook &book, qint32 source, const QString &binding, const QHash<QString, QString> &names)
{
    const QString name = binding.mid(binding.lastIndexOf(QLatin1Char('!')) + 1).trimmed();
    // Pivot names are workbook-unique. An imported binding may include its
    // original workbook filename, so resolve by the modelled source name.
    bool local = false;
    for (const auto &pivot : book.sheetAt(source).pivots())
        local |= pivot.name.compare(name, Qt::CaseInsensitive) == 0;
    if (local) for (auto it = names.cbegin(); it != names.cend(); ++it)
        if (it.key().compare(name, Qt::CaseInsensitive) == 0) return it.value();
    return {};
}
}

int copySheetCharts(Workbook &book, qint32 sourceSheet, qint32 targetSheet, const QHash<QString, QString> &copiedPivotNames)
{
    if (sourceSheet < 0 || targetSheet < 0 || sourceSheet >= book.sheetCount() || targetSheet >= book.sheetCount()
        || sourceSheet == targetSheet) return 0;
    const QString from = book.sheetName(sourceSheet), to = book.sheetName(targetSheet);
    QList<ChartSpec> copies;
    for (const auto &source : std::as_const(book.charts)) {
        if (source.sheet != sourceSheet) continue;
        const auto original = chartTree(source, book);
        if (!original) continue;
        const QString nativeBinding = Chart::readModel(*original).pivotSource;
        const QString binding = nativeBinding.isEmpty() ? source.pivotSource : nativeBinding;
        const QString pivot = mappedPivot(book, sourceSheet, binding, copiedPivotNames);
        auto tree = Chart::mapFormulas(*original, [&](const QString &formula) {
            // A pivot left on the original sheet remains the chart's source.
            if (!binding.isEmpty() && pivot.isEmpty()) return formula;
            const auto parsed = parseFormula(formula);
            if (!parsed.root || !parsed.error.isEmpty()) return formula;
            const auto mapped = requalify(parsed.root, from, to);
            if (mapped == parsed.root) return formula;
            QString result = nodeText(mapped);
            if (result.startsWith(QLatin1Char('='))) result.remove(0, 1);
            return result;
        });
        ChartSpec copy = source;
        copy.id = QUuid::createUuid();
        copy.sheet = targetSheet; copy.pivotSource = binding;
        // Old recovery payloads stored anchor provenance only in ChartPart.
        // Keep it in the drawing base for copied connector endpoint mapping.
        if (copy.sourceSheet.isEmpty() && source.part) {
            copy.sourceSheet = source.part->sourceSheet; copy.sourceObject = source.part->sourceObject;
        }
        if (!pivot.isEmpty()) {
            copy.pivotSource = quotedSheetName(to) + QLatin1Char('!') + pivot;
            if (auto *binding = tree->child(Chart::Xml::nsC(), u"pivotSource")) {
                auto name = Chart::Xml::make(QStringLiteral("name")); name->appendText(copy.pivotSource);
                Chart::Xml::replaceChild(*binding, QStringLiteral("name"), name);
            }
        }
        setChartTree(copy, tree);
        auto part = std::make_shared<ChartPart>(*copy.part);
        part->sourceSheet.clear(); part->sourceObject = -1;
        // sourcePart names the original asset graph, not ownership of its
        // drawing. The writer must copy that graph into the new chart part.
        copy.part = part;
        copy.geometryEdited = true; copy.info.edited = true;
        copies.append(copy);
    }
    book.charts.append(copies);
    return int(copies.size());
}
} // namespace QindaOffice::Calc
