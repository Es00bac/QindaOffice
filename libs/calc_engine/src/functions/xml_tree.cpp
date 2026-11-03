// SPDX-License-Identifier: GPL-3.0-or-later
// The XML tree behind FILTERXML (xpath.h, M102, D-118).

#include "xpath.h"

#include <QXmlStreamReader>

namespace QindaOffice::Calc::Xml {

namespace {

// A formula cell holds at most 32,767 characters, so a document is small;
// the limits only stop a pathological one (a deeply nested or huge file
// passed in from elsewhere) from costing the sheet its responsiveness.
constexpr int kMaxDepth = 256;
constexpr qsizetype kMaxNodes = 200000;

} // namespace

QString Node::stringValue() const
{
    if (kind == Kind::Text || kind == Kind::Attribute) {
        return value;
    }
    // The text inside, in document order — iteratively: nesting is bounded
    // (kMaxDepth) but a long chain would still be a deep recursion here.
    QString out;
    QVector<const Node *> stack{this};
    while (!stack.isEmpty()) {
        const Node *node = stack.takeLast();
        if (node->kind == Kind::Text) {
            out += node->value;
        }
        for (qsizetype i = node->children.size(); i-- > 0;) {
            stack.append(node->children.at(i));
        }
    }
    return out;
}

Node *Document::add(Node::Kind kind, Node *parent)
{
    m_nodes.push_back(std::make_unique<Node>());
    Node *node = m_nodes.back().get();
    node->kind = kind;
    node->parent = parent;
    node->order = int(m_nodes.size()) - 1;
    return node;
}

std::unique_ptr<Document> Document::parse(const QString &xml, QString *error)
{
    auto document = std::unique_ptr<Document>(new Document);
    Node *current = document->add(Node::Kind::Document, nullptr);
    QXmlStreamReader reader(xml);
    int depth = 0;
    bool sawRoot = false;
    while (!reader.atEnd()) {
        switch (reader.readNext()) {
        case QXmlStreamReader::StartElement: {
            if (++depth > kMaxDepth || qsizetype(document->m_nodes.size()) > kMaxNodes) {
                *error = QStringLiteral("too deep or too large");
                return nullptr;
            }
            sawRoot = true;
            Node *element = document->add(Node::Kind::Element, current);
            element->name = reader.prefix().isEmpty() ? reader.name().toString()
                                                      : reader.prefix().toString() + QLatin1Char(':') + reader.name().toString();
            element->uri = reader.namespaceUri().toString();
            current->children.append(element);
            for (const QXmlStreamAttribute &attribute : reader.attributes()) {
                Node *node = document->add(Node::Kind::Attribute, element);
                node->name = attribute.prefix().isEmpty() ? attribute.name().toString()
                                                          : attribute.prefix().toString() + QLatin1Char(':') + attribute.name().toString();
                node->uri = attribute.namespaceUri().toString();
                node->value = attribute.value().toString();
                element->attributes.append(node);
            }
            current = element;
            break;
        }
        case QXmlStreamReader::EndElement:
            current->last = int(document->m_nodes.size()) - 1;
            current = current->parent;
            --depth;
            break;
        case QXmlStreamReader::Characters:
        case QXmlStreamReader::EntityReference:
            if (current->kind != Node::Kind::Document) {
                // Adjacent character data is one text node.
                if (!current->children.isEmpty() && current->children.last()->kind == Node::Kind::Text) {
                    current->children.last()->value += reader.text().toString();
                } else {
                    Node *text = document->add(Node::Kind::Text, current);
                    text->value = reader.text().toString();
                    current->children.append(text);
                }
            }
            break;
        default:
            break;
        }
    }
    if (reader.hasError() || !sawRoot) {
        *error = reader.hasError() ? reader.errorString() : QStringLiteral("no root element");
        return nullptr;
    }
    // Text nodes close where they open.
    for (const auto &node : document->m_nodes) {
        if (node->kind == Node::Kind::Text || node->kind == Node::Kind::Attribute) {
            node->last = node->order;
        }
    }
    document->root()->last = int(document->m_nodes.size()) - 1;
    return document;
}

} // namespace QindaOffice::Calc::Xml
