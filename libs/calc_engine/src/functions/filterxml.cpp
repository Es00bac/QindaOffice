// SPDX-License-Identifier: GPL-3.0-or-later
// FILTERXML(xml, xpath) (M102, D-118): the data an XPath 1.0 expression
// selects from XML held in the sheet (xpath.h lists what is covered). The
// function never reads a file or the network - WEBSERVICE feeds it in Excel;
// here the text comes from a cell.
//
//  * A node-set gives each node's text (an element's string-value, an
//    attribute's value, a text node): one match is a value, several are a
//    column; no match, malformed XML and an expression that does not parse
//    are #VALUE!, as Excel answers.
//  * count(), sum(), string-length() … give numbers, comparisons booleans.
//  * Text that reads as a plain decimal number is returned as a number, as
//    Excel does (FILTERXML(…, "//rate")*2 works on a feed's rates).

#include "functions.h"

#include "xpath.h"

#include <QRegularExpression>

namespace QindaOffice::Calc {

namespace {

Value cellValueOf(const QString &text)
{
    bool ok = false;
    const QString trimmed = text.trimmed();
    static const QRegularExpression kPlain(QStringLiteral("^[+-]?(\\d+(\\.\\d*)?|\\.\\d+)([eE][+-]?\\d+)?$"));
    if (kPlain.match(trimmed).hasMatch()) {
        const double number = trimmed.toDouble(&ok);
        if (ok) {
            return number;
        }
    }
    return text;
}

Arg filterXml(EvalContext &, const QVector<Arg> &args)
{
    const Value xml = scalarOrValue(args.at(0));
    const Value path = scalarOrValue(args.at(1));
    if (isErr(xml)) {
        return xml;
    }
    if (isErr(path)) {
        return path;
    }
    QString error;
    const auto document = Xml::Document::parse(toText(xml), &error);
    if (!document) {
        return Value(Err::Value);
    }
    Xml::Value result;
    if (!Xml::evaluate(*document, toText(path), &result, &error)) {
        return Value(Err::Value);
    }
    switch (result.type) {
    case Xml::Value::Type::Number:
        return result.number;
    case Xml::Value::Type::Boolean:
        return result.boolean;
    case Xml::Value::Type::String:
        return cellValueOf(result.text);
    case Xml::Value::Type::NodeSet:
        break;
    }
    if (result.nodes.isEmpty()) {
        return Value(Err::Value);
    }
    ArrayValue out{qint32(result.nodes.size()), 1, {}};
    for (const Xml::Node *node : std::as_const(result.nodes)) {
        out.cells.append(cellValueOf(node->stringValue()));
    }
    return out.isSingleCell() ? Arg(out.cells.first()) : Arg(out);
}

} // namespace

void registerXmlFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("FILTERXML"), FunctionSpec{2, 2, false, filterXml});
}

} // namespace QindaOffice::Calc
