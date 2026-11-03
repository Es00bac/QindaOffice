// SPDX-License-Identifier: GPL-3.0-or-later
// CELL and INFO (M102, D-118).
//
// CELL(info_type, [reference]) answers about the top-left cell of the
// reference (the formula's own cell when there is none):
//   address      $B$3, or Sheet2!$B$3 (with [book.xlsx] before the sheet when
//                the workbook has a file) for another sheet's cell
//   col, row     the column and row numbers
//   color        1 when the format shows negative numbers in colour, else 0
//   contents     the cell's value
//   filename     /dir/[book.xlsx]Sheet1; "" for a workbook never saved
//   format       Excel's code for the number format — G, F2, ",0", C0-, P2,
//                S2, D1 … D9; "-" after it when negatives are coloured, "()"
//                when positives or all numbers are in parentheses
//   parentheses  1 for parentheses around positive or all numbers
//   prefix       ' for left-aligned text (the General alignment of text),
//                " right, ^ centered, \ fill; "" for anything but text
//   protect      1 when the cell is locked (Excel's default), else 0
//   type         b blank, l a label (text), v any other value
//   width        the column width in characters of the default font,
//                rounded, and whether it is the default width - an array of
//                the two (a column), as Excel 365 returns
// Anything else is #VALUE!. The types are matched without regard to case.
// CELL and INFO are volatile, as in Excel.
//
// INFO(type_text): directory (the folder of the workbook's file with a
// trailing '/', else the process's working folder), numfile (the number of
// sheets), origin ($A:$A$1 — the engine has no window), osversion (kernel
// name and version), recalc (Automatic — the engine always recalculates),
// release (16.0), system (linux; mac and pcdos on the platforms Excel
// has). memavail, memused and totmem were removed from Excel: #N/A.

#include "functions.h"

#include <QDir>
#include <QRegularExpression>
#include <QFileInfo>
#include <QSysInfo>

#include <cmath>

namespace QindaOffice::Calc {

namespace {

// ---- the number format as Excel's CELL("format") names it ----

struct FormatTraits {
    QString code = QStringLiteral("G");
    bool redNegatives = false;
    bool parentheses = false;
};

// The format split at its unquoted ';'.
QStringList sectionsOf(const QString &format)
{
    QStringList sections{QString()};
    bool quoted = false;
    int brackets = 0;
    for (qsizetype i = 0; i < format.size(); ++i) {
        const QChar c = format.at(i);
        if (c == QLatin1Char('\\') && i + 1 < format.size()) {
            sections.last() += format.mid(i, 2);
            ++i;
            continue;
        }
        quoted = c == QLatin1Char('"') ? !quoted : quoted;
        brackets += quoted ? 0 : (c == QLatin1Char('[') ? 1 : (c == QLatin1Char(']') ? -1 : 0));
        if (c == QLatin1Char(';') && !quoted && brackets == 0) {
            sections.append(QString());
        } else {
            sections.last() += c;
        }
    }
    return sections;
}

// The tokens of a date or time format, quotes and escapes dropped, with a
// month's 'm' told from a minute's.
QString dateKey(const QString &section)
{
    QString text;
    bool quoted = false;
    for (qsizetype i = 0; i < section.size(); ++i) {
        const QChar c = section.at(i).toLower();
        if (c == QLatin1Char('"')) {
            quoted = !quoted;
        } else if (c == QLatin1Char('\\')) {
            ++i;
        } else if (!quoted) {
            text += c;
        }
    }
    text.remove(QRegularExpression(QStringLiteral("\\[[^\\]]*\\]")));
    text.replace(QStringLiteral("am/pm"), QStringLiteral("P")).replace(QStringLiteral("a/p"), QStringLiteral("P"));
    QString key;
    for (qsizetype i = 0; i < text.size();) {
        const QChar c = text.at(i);
        qsizetype end = i;
        while (end < text.size() && text.at(end) == c) {
            ++end;
        }
        const qsizetype run = end - i;
        if (c == QLatin1Char('m')) {
            const QString before = key;
            const bool afterHour = before.endsWith(QLatin1Char('h')) || before.endsWith(QStringLiteral("h:"));
            const bool beforeSecond = text.mid(end).startsWith(QLatin1Char('s')) || text.mid(end).startsWith(QStringLiteral(":s"));
            key += afterHour || beforeSecond ? QStringLiteral("n") : (run >= 3 ? QStringLiteral("M") : QStringLiteral("m"));
        } else if (QStringLiteral("ydhsP").contains(c)) {
            key += c;
        } else if (c == QLatin1Char('-') || c == QLatin1Char('/') || c == QLatin1Char(':')) {
            key += c;
        }
        i = end;
    }
    return key;
}

int decimalPlaces(const QString &section)
{
    const qsizetype dot = section.indexOf(QLatin1Char('.'));
    int places = 0;
    for (qsizetype i = dot < 0 ? section.size() : dot + 1; i < section.size(); ++i) {
        const QChar c = section.at(i);
        if (c == QLatin1Char('0') || c == QLatin1Char('#') || c == QLatin1Char('?')) {
            ++places;
        } else if (!(c == QLatin1Char('_') || c == QLatin1Char(')'))) {
            break;
        }
    }
    return dot < 0 ? 0 : places;
}

FormatTraits formatTraits(const QString &format)
{
    FormatTraits traits;
    const QStringList sections = sectionsOf(format);
    const QString positive = sections.first();
    traits.redNegatives = sections.value(1).contains(QLatin1String("[red]"), Qt::CaseInsensitive);
    traits.parentheses = positive.contains(QLatin1Char('(')) && positive.contains(QLatin1Char(')'));
    if (positive.isEmpty() || positive.compare(QLatin1String("General"), Qt::CaseInsensitive) == 0
        || positive == QLatin1String("@")) {
        return traits;
    }
    // Quoted text and escaped characters are not part of the pattern.
    QString pattern = positive;
    pattern.remove(QRegularExpression(QStringLiteral("\"[^\"]*\"")));
    pattern.remove(QRegularExpression(QStringLiteral("\\\\.")));
    const QString key = dateKey(positive);
    const bool temporal = key.contains(QRegularExpression(QStringLiteral("[ydhs]")))
        || (key.contains(QLatin1Char('n')) && key.contains(QLatin1Char(':')));
    if (temporal) {
        const bool clock = key.contains(QLatin1Char('h'));
        const bool seconds = key.contains(QLatin1Char('s'));
        const bool meridiem = key.contains(QLatin1Char('P'));
        if (clock && (key.contains(QLatin1Char('y')) || key.contains(QLatin1Char('d')))) {
            traits.code = QStringLiteral("D4"); // m/d/yy h:mm
        } else if (clock) {
            traits.code = meridiem ? (seconds ? QStringLiteral("D6") : QStringLiteral("D7"))
                                   : (seconds ? QStringLiteral("D8") : QStringLiteral("D9"));
        } else if (key.contains(QLatin1Char('M')) && key.contains(QLatin1Char('y'))) {
            traits.code = key.contains(QLatin1Char('d')) ? QStringLiteral("D1") : QStringLiteral("D3");
        } else if (key.contains(QLatin1Char('M'))) {
            traits.code = QStringLiteral("D2");
        } else if (!key.contains(QLatin1Char('y')) && key.contains(QLatin1Char('d'))) {
            traits.code = QStringLiteral("D5"); // mm/dd
        } else {
            traits.code = QStringLiteral("D4");
        }
        return traits;
    }
    QString body;
    const int places = decimalPlaces(pattern);
    if (pattern.contains(QLatin1Char('%'))) {
        body = QStringLiteral("P") + QString::number(places);
    } else if (pattern.contains(QRegularExpression(QStringLiteral("[eE][+-]")))) {
        body = QStringLiteral("S") + QString::number(places);
    } else if (pattern.contains(QLatin1Char('/')) && pattern.contains(QLatin1Char('?'))) {
        return traits; // a fraction format: G
    } else if (pattern.contains(QRegularExpression(QStringLiteral("[$€£¥]")))) {
        body = QStringLiteral("C") + QString::number(places);
    } else if (pattern.contains(QRegularExpression(QStringLiteral("[0#?]")))) {
        body = (pattern.contains(QRegularExpression(QStringLiteral("[0#?],[0#?]"))) ? QStringLiteral(",") : QStringLiteral("F"))
            + QString::number(places);
    } else {
        return traits;
    }
    traits.code = body + (traits.redNegatives ? QStringLiteral("-") : QString()) + (traits.parentheses ? QStringLiteral("()") : QString());
    return traits;
}

// ---- CELL ----

QString addressText(const EvalContext &ctx, qint32 sheet, const CellAddr &at)
{
    const QString cell = addrText(at, true, true);
    if (sheet == ctx.sheet) {
        return cell;
    }
    const QString path = ctx.host->documentPath();
    const QString book = path.isEmpty() ? QString() : QLatin1Char('[') + QFileInfo(path).fileName() + QLatin1Char(']');
    const QString name = book + ctx.host->sheetName(sheet);
    const bool quote = sheetNameNeedsQuotes(ctx.host->sheetName(sheet)) || !book.isEmpty();
    return (quote ? QLatin1Char('\'') + QString(name).replace(QLatin1Char('\''), QStringLiteral("''")) + QLatin1Char('\'')
                  : name)
        + QLatin1Char('!') + cell;
}

Arg cellFunction(EvalContext &ctx, const QVector<Arg> &args)
{
    const Value typeValue = scalarOrValue(args.at(0));
    if (isErr(typeValue)) {
        return typeValue;
    }
    const QString type = toText(typeValue).trimmed().toLower();
    RangeView ref{ctx.sheet, {ctx.here, ctx.here}};
    if (args.size() > 1) {
        const auto *view = std::get_if<RangeView>(&args.at(1));
        if (view == nullptr) {
            const Value *value = std::get_if<Value>(&args.at(1));
            return value != nullptr && isErr(*value) ? *value : Value(Err::Value);
        }
        if (!view->isValid()) {
            return Value(Err::Ref);
        }
        ref = *view;
    }
    const qint32 sheet = ref.sheet;
    const CellAddr at = ref.range.topLeft;
    const CellFacts facts = ctx.host->cellFacts(sheet, at.row, at.col);
    const FormatTraits traits = formatTraits(facts.numberFormat);
    if (type == QLatin1String("address")) {
        return addressText(ctx, sheet, at);
    }
    if (type == QLatin1String("col")) {
        return double(at.col + 1);
    }
    if (type == QLatin1String("row")) {
        return double(at.row + 1);
    }
    if (type == QLatin1String("color")) {
        return traits.redNegatives ? 1.0 : 0.0;
    }
    if (type == QLatin1String("parentheses")) {
        return traits.parentheses ? 1.0 : 0.0;
    }
    if (type == QLatin1String("format")) {
        return traits.code;
    }
    if (type == QLatin1String("protect")) {
        return facts.locked ? 1.0 : 0.0;
    }
    if (type == QLatin1String("contents")) {
        return ctx.host->cellValue(sheet, at.row, at.col);
    }
    if (type == QLatin1String("type")) {
        const Value v = ctx.host->cellValue(sheet, at.row, at.col);
        return isBlank(v) ? QStringLiteral("b") : (isText(v) ? QStringLiteral("l") : QStringLiteral("v"));
    }
    if (type == QLatin1String("prefix")) {
        if (!isText(ctx.host->cellValue(sheet, at.row, at.col))) {
            return QString();
        }
        static const QString prefixes[] = {QStringLiteral("'"), QStringLiteral("^"), QStringLiteral("\""), QStringLiteral("\\")};
        return prefixes[qBound(0, facts.alignment, 3)];
    }
    if (type == QLatin1String("width")) {
        // Characters of the default font (Calibri 11: 7 px a digit, 5 px of padding).
        ArrayValue out{2, 1, {Value(std::round((facts.columnWidthPx - 5.0) / 7.0)), Value(facts.defaultColumnWidth)}};
        return out;
    }
    if (type == QLatin1String("filename")) {
        const QString path = ctx.host->documentPath();
        if (path.isEmpty()) {
            return QString();
        }
        const QFileInfo info(path);
        return info.absolutePath() + QLatin1Char('/') + QLatin1Char('[') + info.fileName() + QLatin1Char(']')
            + ctx.host->sheetName(sheet);
    }
    return Value(Err::Value);
}

// ---- INFO ----

Arg infoFunction(EvalContext &ctx, const QVector<Arg> &args)
{
    const Value typeValue = scalarOrValue(args.at(0));
    if (isErr(typeValue)) {
        return typeValue;
    }
    const QString type = toText(typeValue).trimmed().toLower();
    if (type == QLatin1String("directory")) {
        const QString path = ctx.host->documentPath();
        const QString dir = path.isEmpty() ? QDir::currentPath() : QFileInfo(path).absolutePath();
        return dir.endsWith(QLatin1Char('/')) ? dir : dir + QLatin1Char('/');
    }
    if (type == QLatin1String("numfile")) {
        return double(ctx.host->sheetCount());
    }
    if (type == QLatin1String("origin")) {
        return QStringLiteral("$A:$A$1");
    }
    if (type == QLatin1String("osversion")) {
        return QSysInfo::kernelType() + QLatin1Char(' ') + QSysInfo::kernelVersion();
    }
    if (type == QLatin1String("recalc")) {
        return QStringLiteral("Automatic");
    }
    if (type == QLatin1String("release")) {
        return QStringLiteral("16.0");
    }
    if (type == QLatin1String("system")) {
#if defined(Q_OS_MACOS)
        return QStringLiteral("mac");
#elif defined(Q_OS_WIN)
        return QStringLiteral("pcdos");
#else
        return QStringLiteral("linux");
#endif
    }
    if (type == QLatin1String("memavail") || type == QLatin1String("memused") || type == QLatin1String("totmem")) {
        return Value(Err::NA);
    }
    return Value(Err::Value);
}

} // namespace

void registerCellInfoFunctions(QHash<QString, FunctionSpec> &r)
{
    FunctionSpec cell{1, 2, true, cellFunction, true};
    r.insert(QStringLiteral("CELL"), cell);
    r.insert(QStringLiteral("INFO"), FunctionSpec{1, 1, true, infoFunction});
}

} // namespace QindaOffice::Calc
