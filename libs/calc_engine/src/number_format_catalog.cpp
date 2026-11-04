// SPDX-License-Identifier: GPL-3.0-or-later
// Format Cells ▸ Number's categories as format codes (number_format_catalog.h,
// M107, D-124).

#include "number_format_catalog.h"

#include "number_format.h"

#include <QCoreApplication>
#include <QRegularExpression>

namespace QindaOffice::Calc {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("NumberFormat", text);
}

QString core(int decimals, bool thousands)
{
    QString code = thousands ? QStringLiteral("#,##0") : QStringLiteral("0");
    if (decimals > 0) {
        code += QLatin1Char('.') + QString(decimals, QLatin1Char('0'));
    }
    return code;
}

QString withNegatives(const QString &plain, int style)
{
    switch (style) {
    case 1: return plain + QStringLiteral(";[Red]") + plain;
    case 2: return plain + QStringLiteral("_);\\(") + plain + QStringLiteral("\\)");
    case 3: return plain + QStringLiteral("_);[Red]\\(") + plain + QStringLiteral("\\)");
    default: return plain;
    }
}

const QStringList &fractionCodes()
{
    static const QStringList codes{QStringLiteral("# ?/?"),  QStringLiteral("# ?\?/??"), QStringLiteral("# ??\?/???"),
                                   QStringLiteral("# ?/2"),  QStringLiteral("# ?/4"),   QStringLiteral("# ?/8"),
                                   QStringLiteral("# ?\?/16"), QStringLiteral("# ?/10"),  QStringLiteral("# ?\?/100")};
    return codes;
}

const QStringList &specialCodes()
{
    // English (United States): Zip Code, Zip Code + 4, Phone Number, Social Security Number.
    static const QStringList codes{QStringLiteral("00000"), QStringLiteral("00000\\-0000"),
                                   QStringLiteral("[<=9999999]###\\-####;\\(###\\)\\ ###\\-####"), QStringLiteral("000\\-00\\-0000")};
    return codes;
}

const QStringList &dateCodes()
{
    static const QStringList codes{
        QStringLiteral("m/d/yyyy"),
        QStringLiteral("[$-F800]dddd\\,\\ mmmm\\ dd\\,\\ yyyy"),
        QStringLiteral("m/d"),
        QStringLiteral("m/d/yy"),
        QStringLiteral("mm/dd/yy"),
        QStringLiteral("d-mmm"),
        QStringLiteral("d-mmm-yy"),
        QStringLiteral("dd-mmm-yy"),
        QStringLiteral("mmm-yy"),
        QStringLiteral("mmmm-yy"),
        QStringLiteral("mmmm\\ d\\,\\ yyyy"),
        QStringLiteral("mmmmm"),
        QStringLiteral("mmmmm-yy"),
        QStringLiteral("m/d/yyyy\\ h:mm\\ AM/PM"),
        QStringLiteral("m/d/yyyy\\ h:mm"),
        QStringLiteral("yyyy-mm-dd"),
        QStringLiteral("dddd"),
        QStringLiteral("ddd"),
    };
    return codes;
}

const QStringList &timeCodes()
{
    static const QStringList codes{
        QStringLiteral("[$-F400]h:mm:ss\\ AM/PM"),
        QStringLiteral("h:mm"),
        QStringLiteral("h:mm:ss"),
        QStringLiteral("h:mm\\ AM/PM"),
        QStringLiteral("h:mm:ss\\ AM/PM"),
        QStringLiteral("hh:mm"),
        QStringLiteral("hh:mm:ss"),
        QStringLiteral("[h]:mm"),
        QStringLiteral("[h]:mm:ss"),
        QStringLiteral("mm:ss"),
        QStringLiteral("mm:ss.0"),
        QStringLiteral("[mm]:ss"),
    };
    return codes;
}

QString accounting(int decimals, const CurrencySymbol &symbol)
{
    const QString num = core(decimals, true);
    const QString dash = QStringLiteral("\"-\"") + (decimals > 0 ? QString(decimals, QLatin1Char('?')) : QString());
    if (symbol.suffix) {
        return QStringLiteral("_(* ") + num + symbol.text + QStringLiteral("_);_(* \\(") + num + QStringLiteral("\\)") + symbol.text
            + QStringLiteral(";_(* ") + dash + symbol.text + QStringLiteral("_);_(@_)");
    }
    return QStringLiteral("_(") + symbol.text + QStringLiteral("* ") + num + QStringLiteral("_);_(") + symbol.text + QStringLiteral("* \\(")
        + num + QStringLiteral("\\);_(") + symbol.text + QStringLiteral("* ") + dash + QStringLiteral("_);_(@_)");
}

QString currency(const NumberChoice &c)
{
    const CurrencySymbol &symbol = currencySymbols().at(qBound(0, c.symbol, int(currencySymbols().size()) - 1));
    const QString num = core(c.decimals, true);
    return withNegatives(symbol.suffix ? num + symbol.text : symbol.text + num, c.negative);
}

QString withLocale(const QString &code, int locale)
{
    const QList<DateLocale> &locales = dateLocales();
    if (locale <= 0 || locale >= locales.size() || code.startsWith(QLatin1String("[$-"))) {
        return code;
    }
    return locales.at(locale).tag + code;
}

} // namespace

QString categoryName(NumberCategory category)
{
    switch (category) {
    case NumberCategory::General: return tr("General");
    case NumberCategory::Number: return tr("Number");
    case NumberCategory::Currency: return tr("Currency");
    case NumberCategory::Accounting: return tr("Accounting");
    case NumberCategory::Date: return tr("Date");
    case NumberCategory::Time: return tr("Time");
    case NumberCategory::Percentage: return tr("Percentage");
    case NumberCategory::Fraction: return tr("Fraction");
    case NumberCategory::Scientific: return tr("Scientific");
    case NumberCategory::Text: return tr("Text");
    case NumberCategory::Special: return tr("Special");
    case NumberCategory::Custom: return tr("Custom");
    }
    return {};
}

QList<NumberCategory> allCategories()
{
    return {NumberCategory::General,    NumberCategory::Number,   NumberCategory::Currency, NumberCategory::Accounting,
            NumberCategory::Date,       NumberCategory::Time,     NumberCategory::Percentage, NumberCategory::Fraction,
            NumberCategory::Scientific, NumberCategory::Text,     NumberCategory::Special,  NumberCategory::Custom};
}

const QList<CurrencySymbol> &currencySymbols()
{
    static const QList<CurrencySymbol> symbols{
        {tr("None"), QString(), false},
        {QStringLiteral("$ ") + tr("English (United States)"), QStringLiteral("\"$\""), false},
        {QStringLiteral("$ ") + tr("English (Canada)"), QStringLiteral("[$$-1009]"), false},
        {QStringLiteral("$ ") + tr("English (Australia)"), QStringLiteral("[$$-C09]"), false},
        {QStringLiteral("€ ") + tr("Euro (€ 123)"), QStringLiteral("[$€-2]\\ "), false},
        {QStringLiteral("€ ") + tr("Euro (123 €)"), QStringLiteral("\\ [$€-1]"), true},
        {QStringLiteral("£ ") + tr("English (United Kingdom)"), QStringLiteral("[$£-809]"), false},
        {QStringLiteral("¥ ") + tr("Japanese"), QStringLiteral("[$¥-411]"), false},
        {QStringLiteral("¥ ") + tr("Chinese (PRC)"), QStringLiteral("[$¥-804]"), false},
        {QStringLiteral("₹ ") + tr("Hindi"), QStringLiteral("[$₹-4009]"), false},
        {QStringLiteral("₩ ") + tr("Korean"), QStringLiteral("[$₩-412]"), false},
        {QStringLiteral("CHF ") + tr("Swiss Franc"), QStringLiteral("[$CHF-100C]\\ "), false},
        {QStringLiteral("R$ ") + tr("Portuguese (Brazil)"), QStringLiteral("[$R$-416]\\ "), false},
        {QStringLiteral("kr ") + tr("Swedish"), QStringLiteral("\\ [$kr-41D]"), true},
        {QStringLiteral("zł ") + tr("Polish"), QStringLiteral("\\ [$zł-415]"), true},
        {QStringLiteral("₽ ") + tr("Russian"), QStringLiteral("\\ [$₽-419]"), true},
    };
    return symbols;
}

const QList<DateLocale> &dateLocales()
{
    static const QList<DateLocale> locales{
        {tr("English (United States)"), QString()},
        {tr("English (United Kingdom)"), QStringLiteral("[$-809]")},
        {tr("English (Australia)"), QStringLiteral("[$-C09]")},
        {tr("English (Canada)"), QStringLiteral("[$-1009]")},
        {tr("French (France)"), QStringLiteral("[$-40C]")},
        {tr("German (Germany)"), QStringLiteral("[$-407]")},
        {tr("Spanish (Spain)"), QStringLiteral("[$-C0A]")},
        {tr("Italian (Italy)"), QStringLiteral("[$-410]")},
        {tr("Portuguese (Brazil)"), QStringLiteral("[$-416]")},
        {tr("Dutch (Netherlands)"), QStringLiteral("[$-413]")},
        {tr("Russian"), QStringLiteral("[$-419]")},
        {tr("Polish"), QStringLiteral("[$-415]")},
        {tr("Swedish"), QStringLiteral("[$-41D]")},
        {tr("Japanese"), QStringLiteral("[$-411]")},
        {tr("Chinese (PRC)"), QStringLiteral("[$-804]")},
        {tr("Korean"), QStringLiteral("[$-412]")},
    };
    return locales;
}

QString codeFor(const NumberChoice &c)
{
    const int d = qBound(0, c.decimals, 30);
    switch (c.category) {
    case NumberCategory::General: return QStringLiteral("General");
    case NumberCategory::Number: return withNegatives(core(d, c.thousands), c.negative);
    case NumberCategory::Currency: {
        NumberChoice copy = c;
        copy.decimals = d;
        return currency(copy);
    }
    case NumberCategory::Accounting:
        return accounting(d, currencySymbols().at(qBound(0, c.symbol, int(currencySymbols().size()) - 1)));
    case NumberCategory::Date: return withLocale(dateCodes().at(qBound(0, c.type, int(dateCodes().size()) - 1)), c.locale);
    case NumberCategory::Time: return withLocale(timeCodes().at(qBound(0, c.type, int(timeCodes().size()) - 1)), c.locale);
    case NumberCategory::Percentage: return core(d, false) + QLatin1Char('%');
    case NumberCategory::Fraction: return fractionCodes().at(qBound(0, c.type, int(fractionCodes().size()) - 1));
    case NumberCategory::Scientific: return core(d, false) + QStringLiteral("E+00");
    case NumberCategory::Text: return QStringLiteral("@");
    case NumberCategory::Special: return specialCodes().at(qBound(0, c.type, int(specialCodes().size()) - 1));
    case NumberCategory::Custom: return c.custom;
    }
    return QStringLiteral("General");
}

NumberChoice choiceFor(const QString &code)
{
    NumberChoice custom;
    custom.category = NumberCategory::Custom;
    custom.custom = code;
    const QString trimmed = code.trimmed();
    if (trimmed.isEmpty() || trimmed.compare(QLatin1String("General"), Qt::CaseInsensitive) == 0) {
        return NumberChoice{};
    }
    if (trimmed == QLatin1String("@")) {
        NumberChoice c;
        c.category = NumberCategory::Text;
        return c;
    }
    for (int i = 0; i < specialCodes().size(); ++i) {
        if (specialCodes().at(i) == code) {
            NumberChoice c;
            c.category = NumberCategory::Special;
            c.type = i;
            return c;
        }
    }
    for (int i = 0; i < fractionCodes().size(); ++i) {
        if (fractionCodes().at(i) == code) {
            NumberChoice c;
            c.category = NumberCategory::Fraction;
            c.type = i;
            return c;
        }
    }
    for (const auto &[category, codes] : {std::pair{NumberCategory::Date, dateCodes()}, std::pair{NumberCategory::Time, timeCodes()}}) {
        for (int locale = 0; locale < dateLocales().size(); ++locale) {
            for (int i = 0; i < codes.size(); ++i) {
                if (withLocale(codes.at(i), locale) == code) {
                    NumberChoice c;
                    c.category = category;
                    c.type = i;
                    c.locale = locale;
                    return c;
                }
            }
        }
    }
    // The numeric families: read the first number pattern, then confirm the
    // choice writes exactly this code.
    static const QRegularExpression pattern(QStringLiteral("(#,##0|0)(?:\\.(0+))?"));
    QString plain = code;
    plain.remove(QRegularExpression(QStringLiteral("\"[^\"]*\"|\\[[^\\]]*\\]")));
    const QRegularExpressionMatch match = pattern.match(plain);
    if (!match.hasMatch()) {
        return custom;
    }
    NumberChoice c;
    c.decimals = int(match.captured(2).size());
    c.thousands = match.captured(1).startsWith(QLatin1Char('#'));
    if (trimmed.startsWith(QLatin1String("_("))) {
        for (int s = 0; s < currencySymbols().size(); ++s) {
            c.category = NumberCategory::Accounting;
            c.symbol = s;
            c.thousands = false; // Accounting always groups: not an option of its own
            if (codeFor(c) == code) {
                return c;
            }
        }
        return custom;
    }
    if (trimmed.endsWith(QLatin1Char('%')) && c.decimals <= 30) {
        c.category = NumberCategory::Percentage;
        if (codeFor(c) == code) {
            return c;
        }
    }
    if (trimmed.contains(QLatin1String("E+00"))) {
        c.category = NumberCategory::Scientific;
        if (codeFor(c) == code) {
            return c;
        }
    }
    for (int negative = 0; negative < 4; ++negative) {
        c.negative = negative;
        c.category = NumberCategory::Number;
        if (codeFor(c) == code) {
            return c;
        }
        NumberChoice priced = c;
        priced.category = NumberCategory::Currency;
        priced.thousands = false; // Currency always groups: not an option of its own
        for (int s = 1; s < currencySymbols().size(); ++s) {
            priced.symbol = s;
            if (codeFor(priced) == code) {
                return priced;
            }
        }
    }
    return custom;
}

QString sampleFor(const QString &code, const Value &value)
{
    return NumberFormat(code).format(value).text;
}

QList<NegativeStyle> negativeStyles(const NumberChoice &choice)
{
    QList<NegativeStyle> styles;
    for (int i = 0; i < 4; ++i) {
        NumberChoice c = choice;
        c.negative = i;
        const FormattedText text = NumberFormat(codeFor(c)).formatNumber(-1234.1);
        styles.append({text.text, text.colour.has_value()});
    }
    return styles;
}

QList<NumberType> numberTypes(NumberCategory category, const NumberChoice &choice, double sample)
{
    QList<NumberType> types;
    const auto add = [&types, sample](const QString &code) {
        types.append({code, NumberFormat(code).formatNumber(sample).text});
    };
    switch (category) {
    case NumberCategory::Date:
        for (const QString &code : dateCodes()) {
            add(withLocale(code, choice.locale));
        }
        break;
    case NumberCategory::Time:
        for (const QString &code : timeCodes()) {
            add(withLocale(code, choice.locale));
        }
        break;
    case NumberCategory::Fraction:
        for (const QString &code : fractionCodes()) {
            add(code);
        }
        break;
    case NumberCategory::Special:
        for (const QString &code : specialCodes()) {
            add(code);
        }
        break;
    default:
        break;
    }
    return types;
}

QStringList builtinCustomCodes()
{
    return {QStringLiteral("General"),
            QStringLiteral("0"),
            QStringLiteral("0.00"),
            QStringLiteral("#,##0"),
            QStringLiteral("#,##0.00"),
            QStringLiteral("#,##0_);(#,##0)"),
            QStringLiteral("#,##0_);[Red](#,##0)"),
            QStringLiteral("#,##0.00_);(#,##0.00)"),
            QStringLiteral("#,##0.00_);[Red](#,##0.00)"),
            QStringLiteral("$#,##0_);($#,##0)"),
            QStringLiteral("$#,##0_);[Red]($#,##0)"),
            QStringLiteral("$#,##0.00_);($#,##0.00)"),
            QStringLiteral("$#,##0.00_);[Red]($#,##0.00)"),
            QStringLiteral("0%"),
            QStringLiteral("0.00%"),
            QStringLiteral("0.00E+00"),
            QStringLiteral("##0.0E+0"),
            QStringLiteral("# ?/?"),
            QStringLiteral("# ?\?/??"),
            QStringLiteral("m/d/yyyy"),
            QStringLiteral("d-mmm-yy"),
            QStringLiteral("d-mmm"),
            QStringLiteral("mmm-yy"),
            QStringLiteral("h:mm AM/PM"),
            QStringLiteral("h:mm:ss AM/PM"),
            QStringLiteral("h:mm"),
            QStringLiteral("h:mm:ss"),
            QStringLiteral("m/d/yyyy h:mm"),
            QStringLiteral("mm:ss"),
            QStringLiteral("mm:ss.0"),
            QStringLiteral("@"),
            QStringLiteral("[h]:mm:ss"),
            QStringLiteral("_(* #,##0_);_(* (#,##0);_(* \"-\"_);_(@_)"),
            QStringLiteral("_($* #,##0_);_($* (#,##0);_($* \"-\"_);_(@_)"),
            QStringLiteral("_(* #,##0.00_);_(* (#,##0.00);_(* \"-\"??_);_(@_)"),
            QStringLiteral("_($* #,##0.00_);_($* (#,##0.00);_($* \"-\"??_);_(@_)")};
}

} // namespace QindaOffice::Calc
