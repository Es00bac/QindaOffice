// SPDX-License-Identifier: GPL-3.0-or-later
#include "number_format.h"

#include "number_format_internal.h"

#include <cmath>

#include <QCoreApplication>
#include <QMap>

namespace QindaOffice::Calc {

using NumFmt::Section;

NumberFormat::NumberFormat() = default;

NumberFormat::NumberFormat(const QString &code)
{
    compile(code);
}

QString NumberFormat::builtinCode(int numFmtId)
{
    static const QMap<int, QString> kBuiltin = {
        {0, QStringLiteral("General")}, {1, QStringLiteral("0")}, {2, QStringLiteral("0.00")},
        {3, QStringLiteral("#,##0")}, {4, QStringLiteral("#,##0.00")},
        // M107 (D-124): the currency and accounting ids a file may name without a numFmt row.
        {5, QStringLiteral("\"$\"#,##0_);\\(\"$\"#,##0\\)")}, {6, QStringLiteral("\"$\"#,##0_);[Red]\\(\"$\"#,##0\\)")},
        {7, QStringLiteral("\"$\"#,##0.00_);\\(\"$\"#,##0.00\\)")}, {8, QStringLiteral("\"$\"#,##0.00_);[Red]\\(\"$\"#,##0.00\\)")},
        {9, QStringLiteral("0%")}, {10, QStringLiteral("0.00%")},
        {11, QStringLiteral("0.00E+00")}, {12, QStringLiteral("# ?/?")}, {13, QStringLiteral("# ?\?/??")},
        // 14 is the system short date; Excel shows it as m/d/yyyy in en-US (D-124)
        {14, QStringLiteral("m/d/yyyy")}, {15, QStringLiteral("d-mmm-yy")}, {16, QStringLiteral("d-mmm")},
        {17, QStringLiteral("mmm-yy")}, {18, QStringLiteral("h:mm AM/PM")}, {19, QStringLiteral("h:mm:ss AM/PM")},
        {20, QStringLiteral("h:mm")}, {21, QStringLiteral("h:mm:ss")}, {22, QStringLiteral("m/d/yy h:mm")},
        {37, QStringLiteral("#,##0 ;(#,##0)")}, {38, QStringLiteral("#,##0 ;[Red](#,##0)")},
        {39, QStringLiteral("#,##0.00;(#,##0.00)")}, {40, QStringLiteral("#,##0.00;[Red](#,##0.00)")},
        {41, QStringLiteral("_(* #,##0_);_(* \\(#,##0\\);_(* \"-\"_);_(@_)")},
        {42, QStringLiteral("_(\"$\"* #,##0_);_(\"$\"* \\(#,##0\\);_(\"$\"* \"-\"_);_(@_)")},
        {43, QStringLiteral("_(* #,##0.00_);_(* \\(#,##0.00\\);_(* \"-\"??_);_(@_)")},
        {44, QStringLiteral("_(\"$\"* #,##0.00_);_(\"$\"* \\(#,##0.00\\);_(\"$\"* \"-\"??_);_(@_)")},
        {45, QStringLiteral("mm:ss")}, {46, QStringLiteral("[h]:mm:ss")}, {47, QStringLiteral("mmss.0")},
        {48, QStringLiteral("##0.0E+0")}, {49, QStringLiteral("@")},
    };
    return kBuiltin.value(numFmtId, QStringLiteral("General"));
}

bool NumberFormat::isGeneral() const
{
    return m_code.compare(QLatin1String("General"), Qt::CaseInsensitive) == 0 || m_code.isEmpty();
}

void NumberFormat::compile(const QString &code)
{
    m_code = code;
    auto sections = std::make_shared<std::vector<Section>>();
    for (const QString &raw : NumFmt::splitSections(code)) {
        sections->push_back(NumFmt::compileSection(raw));
    }
    m_valid = !sections->empty();
    m_sections = std::move(sections);
}

QString NumberFormat::problem() const
{
    const auto tr = [](const char *text) { return QCoreApplication::translate("NumberFormat", text); };
    if (m_code.trimmed().isEmpty()) {
        return tr("Type a number format code.");
    }
    if (m_sections == nullptr || m_sections->size() > 4) {
        return tr("A number format can have at most four sections.");
    }
    for (const Section &section : *m_sections) {
        if (!section.problem.isEmpty()) {
            return section.problem;
        }
    }
    return {};
}

bool NumberFormat::isDateTime() const
{
    return m_sections != nullptr && !m_sections->empty() && m_sections->front().isDate;
}

// Which section of a format shows `number`, as Excel picks it: by sign
// (positive; negative; zero), or by the sections' [conditions], a trailing
// text section never being one. `negativeSection` says whether the section
// was chosen for a negative number, so the number's own sign is not shown
// (the format carries it). Shared by formatNumber and roundedToDisplay, so
// Precision as Displayed rounds to exactly what is shown (M104 over M107).
static qsizetype pickSection(const std::vector<Section> &sections, double number, bool *negativeSection)
{
    const qsizetype count = qsizetype(sections.size());
    bool conditional = false;
    for (qsizetype i = 0; i < qMin<qsizetype>(count, 3); ++i) {
        conditional = conditional || sections.at(i).condition.has_value();
    }
    qsizetype numeric = count;
    while (numeric > 1 && sections.at(numeric - 1).isText) {
        --numeric; // the text section is no number section
    }
    qsizetype pick = 0;
    *negativeSection = false;
    if (!conditional) {
        if (numeric == 1) {
            pick = 0;
        } else if (numeric == 2) {
            pick = number < 0 ? 1 : 0;
        } else {
            pick = number > 0 ? 0 : number < 0 ? 1 : 2;
        }
        *negativeSection = pick == 1 && number < 0;
    } else {
        pick = numeric - 1;
        for (qsizetype i = 0; i < numeric; ++i) {
            const Section &section = sections.at(i);
            const bool last = i == numeric - 1;
            const bool match = section.condition.has_value() ? section.condition->matches(number)
                : last                                      ? true
                : i == 0                                    ? (numeric == 2 ? number >= 0 : number > 0)
                                                            : number < 0;
            if (match) {
                pick = i;
                break;
            }
        }
        *negativeSection = pick == 1 && number < 0 && !sections.at(1).condition.has_value();
    }
    return pick;
}

FormattedText NumberFormat::formatNumber(double number) const
{
    const auto general = [number] { return FormattedText{NumFmt::generalText(number), std::nullopt, -1, QChar()}; };
    if (!m_valid || isGeneral() || m_sections == nullptr) {
        return general();
    }
    const std::vector<Section> &sections = *m_sections;
    const qsizetype count = qsizetype(sections.size());
    // A format of text alone takes numbers as General.
    if (count == 1 && sections.front().isText) {
        return general();
    }
    bool negativeSection = false; // the sign belongs to the format, not to the number
    const qsizetype pick = pickSection(sections, number, &negativeSection);
    const Section &section = sections.at(pick);
    FormattedText out;
    out.colour = section.colour;
    if (section.isDate) {
        const NumFmt::Rendered r = NumFmt::renderDate(section, number);
        out.text = r.text;
        out.fillAt = r.fillAt;
        out.fillChar = r.fillChar;
        return out;
    }
    if (section.isText) {
        out.text = NumFmt::generalText(number);
        return out;
    }
    const bool negative = number < 0 && !negativeSection;
    const NumFmt::Rendered r = NumFmt::renderNumber(section, std::abs(number), negative);
    out.text = (negative ? QStringLiteral("-") : QString()) + r.text;
    if (r.fillAt >= 0) {
        out.fillAt = r.fillAt + (negative ? 1 : 0);
        out.fillChar = r.fillChar;
    }
    return out;
}

double NumberFormat::roundedToDisplay(double number) const
{
    if (!m_valid || isGeneral() || m_sections == nullptr || m_sections->empty() || !std::isfinite(number)) {
        return number;
    }
    const std::vector<Section> &sections = *m_sections;
    if (sections.size() == 1 && sections.front().isText) {
        return number; // text alone shows numbers as General
    }
    bool negativeSection = false;
    const Section &section = sections.at(pickSection(sections, number, &negativeSection));
    if (section.isText || section.isGeneral || section.scientific || section.fraction) {
        return number;
    }
    const auto has = [&section](std::initializer_list<NumFmt::Tok> kinds) {
        for (const NumFmt::Token &token : section.tokens) {
            for (const NumFmt::Tok kind : kinds) {
                if (token.kind == kind) {
                    return true;
                }
            }
        }
        return false;
    };
    using NumFmt::Tok;
    if (section.isDate) {
        // A date without a time of day shows its day only.
        const bool hasTime = has({Tok::Hour, Tok::Minute, Tok::Second, Tok::AmPm, Tok::ElapsedH, Tok::ElapsedM,
                                  Tok::ElapsedS});
        return hasTime ? number : std::floor(number);
    }
    // The decimals shown: the digit placeholders after the point.
    int digits = 0;
    int decimals = 0;
    bool afterPoint = false;
    for (const NumFmt::Token &token : section.tokens) {
        if (token.kind == Tok::Point) {
            afterPoint = true;
        } else if (token.kind == Tok::Digit0 || token.kind == Tok::DigitHash || token.kind == Tok::DigitQ) {
            ++digits;
            decimals += afterPoint ? 1 : 0;
        }
    }
    if (digits == 0) {
        return number; // a literal section
    }
    // Excel works on 15 significant digits: 1.005 shows as 1.01.
    const auto fifteen = [](double v) { return QString::number(v, 'g', 15).toDouble(); };
    const double scale = std::pow(100.0, section.percents) / std::pow(1000.0, section.scaleCommas);
    const double factor = std::pow(10.0, decimals);
    const double scaled = fifteen(fifteen(number * scale) * factor);
    return fifteen(std::round(scaled) / factor / scale);
}

FormattedText NumberFormat::formatText(const QString &text) const
{
    if (m_sections == nullptr) {
        return {text, std::nullopt, -1, QChar()};
    }
    const Section *section = nullptr;
    for (const Section &candidate : *m_sections) {
        if (candidate.isText) {
            section = &candidate;
            break;
        }
    }
    if (section == nullptr) {
        return {text, std::nullopt, -1, QChar()};
    }
    FormattedText out;
    out.colour = section->colour;
    for (const NumFmt::Token &t : section->tokens) {
        switch (t.kind) {
        case NumFmt::Tok::Literal: out.text += t.text; break;
        case NumFmt::Tok::Text: out.text += text; break;
        case NumFmt::Tok::Space: out.text += QLatin1Char(' '); break;
        case NumFmt::Tok::Fill:
            if (out.fillAt < 0) {
                out.fillAt = int(out.text.size());
                out.fillChar = t.text.isEmpty() ? QLatin1Char(' ') : t.text.at(0);
            }
            break;
        default: break;
        }
    }
    return out;
}

FormattedText NumberFormat::format(const Value &value) const
{
    if (const auto *d = std::get_if<double>(&value)) {
        return formatNumber(*d);
    }
    if (const auto *s = std::get_if<QString>(&value)) {
        return formatText(*s);
    }
    if (const auto *b = std::get_if<bool>(&value)) {
        return formatText(*b ? QStringLiteral("TRUE") : QStringLiteral("FALSE"));
    }
    if (const auto *e = std::get_if<Err>(&value)) {
        return {errText(*e), std::nullopt, -1, QChar()};
    }
    return {QString(), std::nullopt, -1, QChar()};
}

FormattedText formatWithCode(const Value &value, const QString &code)
{
    return NumberFormat(code).format(value);
}

} // namespace QindaOffice::Calc
