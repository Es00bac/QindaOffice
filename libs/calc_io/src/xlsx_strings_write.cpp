// SPDX-License-Identifier: GPL-3.0-or-later
// Rich text in shared strings (xlsx_strings_write.h, M99, D-115).

#include "xlsx_strings_write.h"

#include "xlsx_styles_elements.h"
#include "xlsx_text.h"
#include "xlsx_xml.h"

namespace QindaOffice::Calc::IO {

namespace {

constexpr char16_t kDelimiter = 0xE000;
const QByteArray kDelimiterUtf8 = QByteArrayLiteral("\xEE\x80\x80");

// <t> with the text escaped, xml:space="preserve" when white space matters.
QByteArray textXml(const QString &text)
{
    QByteArray body = encodeXString(text).toUtf8();
    body.replace('&', "&amp;").replace('<', "&lt;").replace('>', "&gt;");
    const bool spaced = !text.isEmpty()
        && (text.front().isSpace() || text.back().isSpace() || text.contains(QLatin1Char('\n')));
    return (spaced ? QByteArrayLiteral("<t xml:space=\"preserve\">") : QByteArrayLiteral("<t>")) + body + QByteArrayLiteral("</t>");
}

} // namespace

QString richMarker(int index)
{
    return QString(QChar(kDelimiter)) + QStringLiteral("QQORICH") + QString::number(index) + QString(QChar(kDelimiter));
}

QByteArray richStringXml(const RichString &string, StylesWriter *styles)
{
    const RichText &rich = *string.rich;
    QByteArray out = QByteArrayLiteral("<si>");
    if (rich.runs.isEmpty()) {
        out += textXml(string.text);
    }
    for (const TextRun &run : rich.runs) {
        out += QByteArrayLiteral("<r>");
        if (!run.font.isEmpty()) {
            out += QByteArrayLiteral("<rPr>") + fontChildrenXml(run.font, true) + QByteArrayLiteral("</rPr>");
        }
        out += textXml(run.text) + QByteArrayLiteral("</r>");
    }
    for (const PhoneticRun &guide : rich.phonetic) {
        out += QByteArrayLiteral("<rPh sb=\"") + QByteArray::number(guide.start) + QByteArrayLiteral("\" eb=\"")
            + QByteArray::number(guide.end) + QByteArrayLiteral("\">") + textXml(guide.text) + QByteArrayLiteral("</rPh>");
    }
    if (rich.phoneticSettings.present) {
        const PhoneticSettings &settings = rich.phoneticSettings;
        out += QByteArrayLiteral("<phoneticPr fontId=\"")
            + QByteArray::number(settings.font.has_value() ? styles->fontId(*settings.font) : 0) + '"';
        if (!settings.type.isEmpty()) {
            out += QByteArrayLiteral(" type=\"") + xmlAttribute(settings.type) + '"';
        }
        if (!settings.alignment.isEmpty()) {
            out += QByteArrayLiteral(" alignment=\"") + xmlAttribute(settings.alignment) + '"';
        }
        out += QByteArrayLiteral("/>");
    }
    return out + QByteArrayLiteral("</si>");
}

bool applyRichStrings(QByteArray *xml, const QList<RichString> &strings, StylesWriter *styles)
{
    if (strings.isEmpty()) {
        return true;
    }
    QByteArray out;
    out.reserve(xml->size() + strings.size() * 64);
    qsizetype copied = 0;
    qsizetype done = 0;
    for (qsizetype start = xml->indexOf("<si>"); start >= 0; start = xml->indexOf("<si>", start + 4)) {
        const qsizetype end = xml->indexOf("</si>", start);
        if (end < 0) {
            return false;
        }
        const qsizetype marker = xml->indexOf(kDelimiterUtf8 + "QQORICH", start);
        if (marker < 0 || marker > end) {
            continue;
        }
        const qsizetype digits = marker + kDelimiterUtf8.size() + 7;
        const qsizetype close = xml->indexOf(kDelimiterUtf8, digits);
        bool ok = false;
        const int index = xml->mid(digits, close - digits).toInt(&ok);
        if (close < 0 || close > end || !ok || index < 0 || index >= strings.size()) {
            return false;
        }
        out += xml->mid(copied, start - copied);
        out += richStringXml(strings.at(index), styles);
        copied = end + 5;
        ++done;
    }
    out += xml->mid(copied);
    *xml = out;
    return done == strings.size();
}

} // namespace QindaOffice::Calc::IO
