// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// An XML tree and an XPath 1.0 evaluator over it, for FILTERXML (M102,
// D-118). Internal to calc_engine; no network, no files, no Qt GUI.
//
// What is covered (the rest is a parse error, so FILTERXML says #VALUE!):
//  * location paths: absolute (/a/b), anywhere (//b), relative (a/b, ./b,
//    ../b — the context is the document), all thirteen axes by name
//    (child:: descendant:: descendant-or-self:: parent:: ancestor::
//    ancestor-or-self:: following-sibling:: preceding-sibling::
//    following:: preceding:: self:: attribute::) and the abbreviations @ . ..
//    //; node tests: names, *, text(), node(), comment(), processing-
//    instruction() (the last two match nothing: the tree keeps neither);
//  * predicates, including positions ([2], [last()], [position()<3]),
//    attributes ([@id='x']), children ([b='y']), numbers and booleans;
//  * operators or and = != < <= > >= + - * div mod | and unary -, with
//    XPath 1.0's node-set comparison rules;
//  * functions: last position count local-name namespace-uri name string
//    concat starts-with contains substring-before substring-after substring
//    string-length normalize-space translate boolean not true false number
//    sum floor ceiling round.
// Not covered: variables, id(), lang(), namespace:: axes, user prefixes
// (a prefixed name test matches the prefix as written in the document).
//
// A name test without a prefix matches elements in NO namespace, as XPath
// 1.0 says: a document with xmlns="…" needs //*[local-name()='x'].

#include <QString>
#include <QVector>

#include <memory>
#include <vector>

namespace QindaOffice::Calc::Xml {

struct Node {
    enum class Kind { Document, Element, Attribute, Text };
    Kind kind = Kind::Element;
    QString name;      // Element / Attribute: as written (prefix:local)
    QString value;     // Text / Attribute
    QString uri;       // Element / Attribute: the namespace it is in
    Node *parent = nullptr;
    QVector<Node *> children;    // elements and text, in document order
    QVector<Node *> attributes;
    int order = 0;     // document order, attributes after their element
    int last = 0;      // the highest order inside this node's subtree

    [[nodiscard]] QString localName() const { return name.mid(name.indexOf(QLatin1Char(':')) + 1); }
    [[nodiscard]] QString stringValue() const;
};

class Document {
public:
    // Parses well-formed XML; null (with `error`) otherwise or past the limits.
    [[nodiscard]] static std::unique_ptr<Document> parse(const QString &xml, QString *error);
    [[nodiscard]] Node *root() { return m_nodes.front().get(); }
    [[nodiscard]] const std::vector<std::unique_ptr<Node>> &nodes() const { return m_nodes; }

private:
    Node *add(Node::Kind kind, Node *parent);
    std::vector<std::unique_ptr<Node>> m_nodes;
};

// What an XPath expression gives.
struct Value {
    enum class Type { NodeSet, Number, String, Boolean };
    Type type = Type::NodeSet;
    QVector<Node *> nodes; // in document order
    double number = 0;
    QString text;
    bool boolean = false;
};

// The value of `expression` with the document's root as context. False
// (with `error`) when the expression does not parse or uses something not
// covered.
[[nodiscard]] bool evaluate(Document &document, const QString &expression, Value *out, QString *error);

} // namespace QindaOffice::Calc::Xml
