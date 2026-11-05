// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_doc.h"
#include "drawing_text_edit.h"
#include "drawing_write.h"
#include "ooxml_namespaces.h"
#include "ooxml_xml_text.h"
#include <QCoreApplication>
#include <QSet>
#include <cmath>
#include <limits>

namespace QindaOffice::Drawing {
namespace {
const QString a = QString::fromUtf16(Ooxml::Ns::A);
const QList<QStringView> fills{u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill"};
const QList<QStringView> afterFill{u"ln", u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"};
Ooxml::XmlElement &ensure(Ooxml::XmlElement &parent, const char16_t *name, const QList<QStringView> &before)
{
    if (auto *child = parent.child(a, name)) return *child;
    return parent.insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QString::fromUtf16(name)), before);
}
void setFill(Ooxml::XmlElement &node, const QVariant &value, bool theme, const QList<QStringView> &before)
{
    for (const auto name : fills) node.removeChildren(a, name);
    auto fill = std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("solidFill"));
    if (theme) fill->appendElement(a, QStringLiteral("schemeClr")).setAttribute({}, QStringLiteral("val"), value.toString());
    else fill->appendElement(IO::colorElement(value.value<QColor>()));
    node.insertElementBefore(fill, before);
}
}

bool Doc::apply(const QVariantMap &requested, const IO::ThemeContext *, QString *error)
{
    const auto fail = [&](const QString &why) { if (error) *error = why; return false; };
    const auto tr = [](const char *text) { return QCoreApplication::translate("DrawingDoc", text); };
    if (!isValid()) return fail(tr("This drawing is unavailable."));
    QVariantMap changes = requested;
    const QSet<QString> numeric{QStringLiteral("fontSize"), QStringLiteral("strokeWidth"), QStringLiteral("marginLeft"),
        QStringLiteral("marginTop"), QStringLiteral("marginRight"), QStringLiteral("marginBottom")};
    const QSet<QString> booleans{QStringLiteral("bold"), QStringLiteral("italic"), QStringLiteral("strikeout"), QStringLiteral("wrap"), QStringLiteral("noFill")};
    const QSet<QString> fonts{QStringLiteral("fontSize"), QStringLiteral("fontFamily"), QStringLiteral("fontColor"),
        QStringLiteral("fontSchemeColor"), QStringLiteral("bold"), QStringLiteral("italic"), QStringLiteral("strikeout"), QStringLiteral("underline")};
    const QSet<QString> dashes{QString(), QStringLiteral("solid"), QStringLiteral("dot"), QStringLiteral("dash"),
        QStringLiteral("lgDash"), QStringLiteral("dashDot"), QStringLiteral("lgDashDot"), QStringLiteral("lgDashDotDot"),
        QStringLiteral("sysDot"), QStringLiteral("sysDash"), QStringLiteral("sysDashDot"), QStringLiteral("sysDashDotDot")};
    const QSet<QString> arrows{QString(), QStringLiteral("none"), QStringLiteral("triangle"), QStringLiteral("stealth"),
        QStringLiteral("diamond"), QStringLiteral("oval"), QStringLiteral("arrow")};
    bool textFormat = false;
    for (auto it = changes.begin(); it != changes.end(); ++it) {
        const auto &key = it.key();
        if ((key == u"text" || key == u"fontFamily") && !Ooxml::isXmlText(it->toString()))
            return fail(tr("Drawing text contains characters that an Office file cannot store."));
        textFormat = textFormat || fonts.contains(key) || key == u"alignment";
        if (numeric.contains(key)) {
            bool ok = false; const double value = it->toDouble(&ok);
            if (!ok || !std::isfinite(value)) return fail(tr("Enter a finite number for %1.").arg(key));
            if (key == u"fontSize" && (value < 1 || value > 4000)) return fail(tr("Font size must be between 1 and 4000 points."));
            if (key == u"strokeWidth" && (value < 0 || value > 1584)) return fail(tr("Outline width must be between 0 and 1584 points."));
            if (key.startsWith(u"margin") && (value * 12700 < std::numeric_limits<qint32>::min() || value * 12700 > std::numeric_limits<qint32>::max()))
                return fail(tr("The text margin is outside the DrawingML range."));
        } else if (key == u"fillColor" || key == u"strokeColor" || key == u"fontColor") {
            QColor color = it->value<QColor>(); if (!color.isValid()) color = QColor(it->toString());
            if (!color.isValid()) return fail(tr("Choose a valid color for %1.").arg(key));
            *it = color;
        } else if (key == u"fillScheme" || key == u"strokeScheme" || key == u"fontSchemeColor") {
            if (!Ooxml::defaultOfficeTheme().colors.contains(it->toString())) return fail(tr("Choose a valid theme color."));
        } else if (key == u"geometry") {
            if (!Ooxml::Geometry::presetNames().contains(it->toString())) return fail(tr("This shape geometry is not available."));
            if (m_part->tree->name == u"cxnSp" && it->toString() != u"line" && it->toString() != u"lineInv" && !it->toString().contains(QStringLiteral("Connector")))
                return fail(tr("A connector and a closed shape use different geometry types."));
        } else if (key == u"strokeDash") {
            if (!dashes.contains(it->toString())) return fail(tr("Choose a valid outline dash."));
        } else if (key == u"startArrow" || key == u"endArrow") {
            if (!arrows.contains(it->toString())) return fail(tr("Choose a valid arrowhead."));
        } else if (key == u"alignment") {
            if (!QList<int>{int(Qt::AlignLeft), int(Qt::AlignRight), int(Qt::AlignHCenter), int(Qt::AlignJustify)}.contains(it->toInt()))
                return fail(tr("Choose a valid text alignment."));
        } else if (key == u"verticalAlignment" || key == u"autoFit") {
            bool ok = false; const int value = it->toInt(&ok);
            if (!ok || value < 0 || value > (key == u"autoFit" ? 2 : 4)) return fail(tr("Choose a valid text layout."));
        } else if (key == u"underline") {
            const QString value = it->toString();
            if (!QSet<QString>{QString(), QStringLiteral("none"), QStringLiteral("sng"), QStringLiteral("dbl"),
                QStringLiteral("words"), QStringLiteral("heavy"), QStringLiteral("dotted"), QStringLiteral("dash"),
                QStringLiteral("wavy"), QStringLiteral("wavyDbl")}.contains(value)) return fail(tr("Choose a valid underline style."));
        } else if (!booleans.contains(key) && key != u"text" && key != u"fontFamily" && key != u"rangeStart" && key != u"rangeEnd") {
            return fail(tr("This drawing setting is not supported: %1.").arg(key));
        }
    }
    auto next = std::make_shared<Part>(*m_part); next->tree = m_part->tree->clone();
    auto &root = *next->tree; auto &shape = *root.child(root.ns, u"spPr");
    if (changes.contains(QStringLiteral("geometry"))) {
        shape.removeChildren(a, u"prstGeom"); shape.removeChildren(a, u"custGeom");
        auto geometry = std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("prstGeom"));
        geometry->setAttribute({}, QStringLiteral("prst"), changes.value(QStringLiteral("geometry")).toString());
        geometry->appendElement(a, QStringLiteral("avLst"));
        auto before = fills; before.append(afterFill); shape.insertElementBefore(geometry, before);
    }
    if (changes.contains(QStringLiteral("fillColor"))) setFill(shape, changes.value(QStringLiteral("fillColor")), false, afterFill);
    if (changes.contains(QStringLiteral("fillScheme"))) setFill(shape, changes.value(QStringLiteral("fillScheme")), true, afterFill);
    if (changes.value(QStringLiteral("noFill")).toBool()) {
        for (const auto name : fills) shape.removeChildren(a, name);
        shape.insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("noFill")), afterFill);
    }
    for (auto it = changes.cbegin(); it != changes.cend(); ++it) {
        const auto &key = it.key();
        if (!key.startsWith(u"stroke") && key != u"startArrow" && key != u"endArrow") continue;
        auto &line = ensure(shape, u"ln", {u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
        if (key == u"strokeWidth") line.setAttribute({}, QStringLiteral("w"), IO::emu(it->toDouble()));
        else if (key == u"strokeColor" || key == u"strokeScheme") setFill(line, *it, key == u"strokeScheme", {u"prstDash", u"custDash", u"round", u"bevel", u"miter", u"headEnd", u"tailEnd", u"extLst"});
        else if (key == u"strokeDash") {
            line.removeChildren(a, u"prstDash"); line.removeChildren(a, u"custDash");
            ensure(line, u"prstDash", {u"round", u"bevel", u"miter", u"headEnd", u"tailEnd", u"extLst"})
                .setAttribute({}, QStringLiteral("val"), it->toString().isEmpty() ? QStringLiteral("solid") : it->toString());
        } else ensure(line, key == u"startArrow" ? u"headEnd" : u"tailEnd", key == u"startArrow" ? QList<QStringView>{u"tailEnd", u"extLst"} : QList<QStringView>{u"extLst"})
                .setAttribute({}, QStringLiteral("type"), it->toString().isEmpty() ? QStringLiteral("none") : it->toString());
    }
    auto *body = root.child(root.ns, u"txBody");
    bool bodyChanged = changes.contains(QStringLiteral("text")) || textFormat;
    for (auto it = changes.cbegin(); it != changes.cend(); ++it)
        bodyChanged = bodyChanged || it.key().startsWith(u"margin") || it.key() == u"wrap" || it.key() == u"verticalAlignment" || it.key() == u"autoFit";
    if (bodyChanged && !body && root.name == u"sp") {
        auto created = std::make_shared<Ooxml::XmlElement>(root.ns, QStringLiteral("txBody"));
        created->appendElement(a, QStringLiteral("bodyPr")); created->appendElement(a, QStringLiteral("lstStyle"));
        created->appendElement(a, QStringLiteral("p")).appendElement(a, QStringLiteral("r")).appendElement(a, QStringLiteral("t"));
        body = &root.insertElementBefore(created, {u"extLst"});
    }
    if (bodyChanged && !body) return fail(tr("This connector has no editable text body."));
    if (body) {
        if (changes.contains(QStringLiteral("text"))) Edit::replaceText(*body, changes.value(QStringLiteral("text")).toString());
        int start = 0, end = -1;
        if (changes.contains(QStringLiteral("rangeStart")) || changes.contains(QStringLiteral("rangeEnd"))) {
            bool ok1 = false, ok2 = false;
            start = changes.value(QStringLiteral("rangeStart"), 0).toInt(&ok1); end = changes.value(QStringLiteral("rangeEnd"), Edit::plainText(*body).size()).toInt(&ok2);
            if (!ok1 || !ok2 || start < 0 || end < start || end > Edit::plainText(*body).size()) return fail(tr("The text selection is no longer valid."));
            const auto text = Edit::plainText(*body);
            const auto splitSurrogate = [&](int at) { return at > 0 && at < text.size() && text[at - 1].isHighSurrogate() && text[at].isLowSurrogate(); };
            if (splitSurrogate(start) || splitSurrogate(end)) return fail(tr("The text selection splits a Unicode character."));
        }
        if (textFormat) Edit::formatText(*body, changes, start, end);
        auto &props = ensure(*body, u"bodyPr", {u"lstStyle", u"p"});
        for (const auto &[key, attribute] : {std::pair{u"marginLeft", u"lIns"}, {u"marginTop", u"tIns"}, {u"marginRight", u"rIns"}, {u"marginBottom", u"bIns"}})
            if (changes.contains(QString::fromUtf16(key))) props.setAttribute({}, QString::fromUtf16(attribute), IO::emu(changes.value(QString::fromUtf16(key)).toDouble()));
        if (changes.contains(QStringLiteral("wrap"))) props.setAttribute({}, QStringLiteral("wrap"), changes.value(QStringLiteral("wrap")).toBool() ? QStringLiteral("square") : QStringLiteral("none"));
        if (changes.contains(QStringLiteral("verticalAlignment"))) props.setAttribute({}, QStringLiteral("anchor"),
            QStringList{QStringLiteral("t"), QStringLiteral("ctr"), QStringLiteral("b"), QStringLiteral("just"), QStringLiteral("dist")}.at(changes.value(QStringLiteral("verticalAlignment")).toInt()));
        if (changes.contains(QStringLiteral("autoFit"))) {
            for (const auto name : {u"noAutofit", u"normAutofit", u"spAutoFit"}) props.removeChildren(a, name);
            props.insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringList{QStringLiteral("noAutofit"), QStringLiteral("normAutofit"), QStringLiteral("spAutoFit")}.at(changes.value(QStringLiteral("autoFit")).toInt())), {u"scene3d", u"sp3d", u"flatTx", u"extLst"});
        }
    }
    if (Ooxml::serializeFragment(*next->tree) != Ooxml::serializeFragment(*m_part->tree)) m_part = std::move(next);
    if (error) error->clear();
    return true;
}
} // namespace QindaOffice::Drawing
