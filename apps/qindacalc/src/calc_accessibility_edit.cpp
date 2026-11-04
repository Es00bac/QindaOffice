// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_accessibility.h"
#include "calc_host.h"
#include "xlsx_accessibility_edit.h"
#include "number_format.h"
#include "range_math.h"
#include "structure.h"
#include "table_edit.h"
#include "table_options.h"
#include <QRegularExpression>
#include <cmath>
namespace QindaOffice::Apps::QindaCalc {
namespace {
using namespace QindaOffice::Calc;
QString withoutColors(const QString &code)
{
    static const QRegularExpression color(QStringLiteral("^\\[(Black|Blue|Cyan|Green|Magenta|Red|White|Yellow|Color\\s*[0-9]+)\\]$"), QRegularExpression::CaseInsensitiveOption);
    QString out;
    bool quoted = false;
    for (qsizetype i = 0; i < code.size(); ++i) {
        const auto c = code.at(i);
        if (c == QLatin1Char('"')) quoted = !quoted;
        if (!quoted && (c == QLatin1Char('\\') || c == QLatin1Char('_') || c == QLatin1Char('*'))) {
            out += c;
            if (i + 1 < code.size()) out += code.at(++i);
        } else if (!quoted && c == QLatin1Char('[')) {
            const auto end = code.indexOf(QLatin1Char(']'), i + 1);
            if (end >= 0 && color.match(code.mid(i, end - i + 1)).hasMatch()) i = end;
            else out += c;
        } else out += c;
    }
    return out;
}
QString blackOnWhite(Workbook &book, int s, CellAddr at)
{
    auto &sheet = book.sheetAt(s);
    const auto *old = book.style(sheet.styleIdAt(at));
    CellStyle style = old ? *old : CellStyle{};
    style.fg = StyleColor(Rgb{0, 0, 0});
    style.bg = StyleColor(Rgb{255, 255, 255});
    style.pattern = FillPattern::Solid;
    style.patternBg.reset();
    style.gradient.reset();
    style.numberFormat = withoutColors(style.numberFormat);
    sheet.setStyleIdAt(at, book.addStyle(style));
    if (const auto *cell = sheet.cellAt(at); cell && cell->rich && isText(cell->value)) {
        auto rich = std::make_shared<RichText>(*cell->rich);
        for (auto &run : rich->runs) run.font.color = StyleColor(Rgb{0, 0, 0});
        if (!book.setRichText(s, at, rich)) return QStringLiteral("The cell's rich text could not be updated.");
    }
    auto rules = sheet.condFormats();
    bool conditional = false;
    for (const auto &rule : rules) {
        if (rule.range.contains(at)) conditional = true;
        for (const auto &range : rule.moreRanges) if (range.contains(at)) conditional = true;
    }
    if (conditional) {
        // AGENT-CONTRACT: a direct format cannot override a conditional
        // color. This explicit fix suppresses lower rules for THIS cell;
        // their relative order and behavior on all other cells are retained.
        CondFormatRule rule;
        rule.range = {at, at};
        rule.op = CondFormatRule::Op::Expression;
        rule.formula = QStringLiteral("TRUE");
        rule.format.foreground = Rgb{0, 0, 0};
        rule.format.background = Rgb{255, 255, 255};
        rule.stopIfTrue = true;
        rule.priority = 1;
        if (!prepareCondRule(rule)) return QStringLiteral("The contrast override could not be prepared.");
        for (int i = 0; i < rules.size(); ++i) rules[i].priority = i + 2;
        rules.prepend(std::move(rule));
        sheet.setCondFormats(std::move(rules));
    }
    return {};
}
}
QString CalcAccessibility::apply(const QVariantMap &draft)
{
    const auto item = current();
    if (!item.refusal.isEmpty()) return item.refusal;
    if (item.sheet < 0) return tr("Select a finding or object.");
    auto *doc = m_host->spreadsheetDocument();
    const QString name = draft.value(QStringLiteral("name")).toString().trimmed();
    const QString format = draft.value(QStringLiteral("format")).toString();
    if (item.mode == QLatin1String("rename")) {
        if (name == doc->workbook()->sheetName(item.sheet)) return tr("Choose a descriptive new sheet name.");
        if (const auto problem = doc->sheetNameProblem(name); !problem.isEmpty()) return problem;
    }
    if (item.mode == QLatin1String("format")) {
        const NumberFormat parsed(format);
        if (!parsed.isValid() || !parsed.problem().isEmpty()) return parsed.problem().isEmpty() ? tr("Enter a valid number format.") : parsed.problem();
        const auto value = doc->workbook()->cellValue(item.sheet, item.issue->range.topLeft.row, item.issue->range.topLeft.col);
        const auto *number = std::get_if<double>(&value);
        const double sample = number && std::isfinite(*number) && *number != 0 ? std::abs(*number) : 1;
        if (parsed.formatNumber(-sample).text.trimmed() == parsed.formatNumber(sample).text.trimmed())
            return tr("Choose a format that distinguishes negative numbers with a sign, parentheses or meaningful text.");
    }
    DrawingInfo info;
    info.title = draft.value(QStringLiteral("title")).toString();
    info.description = draft.value(QStringLiteral("description")).toString();
    info.decorative = draft.value(QStringLiteral("decorative")).toBool();
    if (item.mode == QLatin1String("alt") && !m_objectMode && !info.decorative && info.title.trimmed().isEmpty() && info.description.trimmed().isEmpty())
        return tr("Enter meaningful alt text or mark the object decorative.");
    QString error;
    const bool structural = item.mode == QLatin1String("rename") || item.mode == QLatin1String("delete");
    const bool ok = doc->editWorkbook(tr("Accessibility: %1").arg(item.actionText), [&](Workbook &book, qint32 *active) -> QString {
        auto &sheet = book.sheetAt(item.sheet);
        if (item.mode == QLatin1String("alt")) return IO::setObjectDrawingInfo(book, item.sheet, item.object->key, info);
        if (item.mode == QLatin1String("rename")) return renameSheet(book, item.sheet, name) ? QString() : tr("The sheet could not be renamed.");
        if (item.mode == QLatin1String("delete")) {
            if (!removeSheet(book, item.sheet)) return tr("The blank sheet could not be deleted.");
            if (*active >= item.sheet) *active = qBound(0, *active - (*active > item.sheet ? 1 : 0), book.sheetCount() - 1);
            return {};
        }
        if (item.mode == QLatin1String("headers")) {
            QString why;
            if (!sheet.tables().at(item.issue->table).headerRow && !setTableOption(book, item.sheet, item.issue->table, TableOption::HeaderRow, true, &why)) return why;
            syncTableHeaders(book, item.sheet);
            return {};
        }
        if (item.mode == QLatin1String("unmerge")) return sheet.removeMergeAt(item.issue->range.topLeft) ? QString() : tr("The merged block changed. Refresh the check.");
        if (item.mode == QLatin1String("format")) {
            const auto at = item.issue->range.topLeft;
            const auto *old = book.style(sheet.styleIdAt(at));
            CellStyle style = old ? *old : CellStyle{};
            style.numberFormat = format;
            sheet.setStyleIdAt(at, book.addStyle(style));
            return {};
        }
        if (item.mode == QLatin1String("contrast")) return blackOnWhite(book, item.sheet, item.issue->range.topLeft);
        return tr("This finding requires a manual change.");
    }, structural, &error);
    if (!ok) return error;
    if (auto *grid = m_host->grid()) grid->refreshAll();
    refresh();
    return {};
}
QVariantMap CalcAccessibility::formatPreview(const QString &code) const
{
    const NumberFormat format(code);
    return {{QStringLiteral("positive"), format.formatNumber(1234.5).text}, {QStringLiteral("negative"), format.formatNumber(-1234.5).text},
        {QStringLiteral("error"), format.problem()}};
}
} // namespace QindaOffice::Apps::QindaCalc
