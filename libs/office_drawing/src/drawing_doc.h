// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_context.h"
#include "ooxml_geometry.h"
#include <QVariantMap>

class QPainter;
namespace QindaOffice::Drawing {
struct Asset {
    QString type; // complete OPC relationship type
    QString contentType;
    QByteArray bytes; // implicitly shared; never modified in place
    QString target; // external hyperlink only
    bool external = false;
    bool operator==(const Asset &) const = default;
};
// Published trees/assets are immutable. Every command clones before editing;
// document Undo histories can share a Part without sharing mutable state.
struct Part {
    Ooxml::XmlElementPtr tree; // xdr:sp or xdr:cxnSp; unknown children stay intact
    QHash<QString, Asset> assets;
    bool operator==(const Part &) const = default;
};
struct Look {
    QString geometry;
    QString customGeometry;
    Ooxml::Geometry::Adjustments adjustments;
    IO::ResolvedFill fill;
    IO::ResolvedLine line;
    QList<TextParagraph> text;
    TextBodyStyle body;
    bool textBox = false;
};

class Doc {
public:
    explicit Doc(std::shared_ptr<const Part> part = {}) : m_part(std::move(part)) {}
    static Doc create(const QString &geometry, bool textBox = false);
    bool isValid() const;
    bool hasLock(QStringView name) const;
    std::shared_ptr<const Part> part() const { return m_part; }
    IO::PartContext context(const IO::ThemeContext *theme) const;
    Look read(const IO::ThemeContext *theme = nullptr) const;
    QVariantMap state(const IO::ThemeContext *theme = nullptr) const;
    // Detached, atomic edits. False reports a refusal, leaving the part intact.
    // Placement and object identity belong to the hosting document's anchor.
    bool apply(const QVariantMap &, const IO::ThemeContext *, QString *error = nullptr);
    QString plainText(const IO::ThemeContext *theme = nullptr) const;
    // HTML is an editing view only; edits go through native XML operations.
    QString html(const IO::ThemeContext *theme = nullptr) const;
    // Coordinates and text sizes are points (72 dpi), matching DrawingML text.
    void paint(QPainter *, const QRectF &, const IO::ThemeContext *theme = nullptr, bool drawText = true) const;
private:
    std::shared_ptr<const Part> m_part;
};
} // namespace QindaOffice::Drawing
