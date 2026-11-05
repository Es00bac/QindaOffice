// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_fragment_style.h"
#include "xlsx_theme.h"
#include "drawing_context.h"
#include "ooxml_copier.h"
#include "ooxml_namespaces.h"
#include "ooxml_theme.h"
#include "workbook.h"
namespace QindaOffice::Calc::IO {
namespace {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString a = QString::fromUtf16(Ooxml::Ns::A);
QString relType(const char *kind) { return QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/") + QString::fromLatin1(kind); }
}
// A clipboard fragment may follow picture media and hyperlinks, never a
// workbook/worksheet/cache relationship. Validate before using the generic
// OPC copier, which correctly follows ALL relationships for ordinary saves.
bool drawingFragmentRelationships(const Ooxml::XmlElement &element, const Ooxml::Package &source,
                           const QString &owner, QString *error, bool externalImages)
{
    for (const auto &attribute : element.attributes) {
        if (!Ooxml::isRelationshipIdAttribute(attribute) || attribute.value.isEmpty()) continue;
        const auto rel = source.relationship(owner, attribute.value);
        if (!rel) { if (error) *error = QStringLiteral("A drawing relationship is missing."); return false; }
        if (rel->external && (rel->type == relType("hyperlink") || (externalImages && rel->type == relType("image")))) continue;
        const QString target = source.targetPart(owner, *rel);
        if (rel->external || rel->type != relType("image") || !source.contentType(target).startsWith(u"image/")
            || !source.contains(target) || !source.relationships(target).isEmpty()) {
            if (error) *error = QStringLiteral("This drawing refers to a document part that cannot be copied independently.");
            return false;
        }
    }
    for (const auto &child : element.children)
        if (child.element && !drawingFragmentRelationships(*child.element, source, owner, error, externalImages)) return false;
    return true;
}

namespace {
void concreteFonts(Ooxml::XmlElement &node, const Drawing::IO::PartContext &context)
{
    if (node.ns == a && (node.name == u"latin" || node.name == u"ea" || node.name == u"cs")) {
        const auto family = Drawing::IO::resolveTypeface(context, node.attr(u"typeface"));
        if (!family.isEmpty()) node.setAttribute({}, QStringLiteral("typeface"), family);
    }
    for (auto &child : node.children) if (child.element) concreteFonts(*child.element, context);
}

void freezeTextDefaults(Ooxml::XmlElement &object, const Ooxml::XmlElement *themeRoot)
{
    auto *body = object.child(object.ns, u"txBody"); if (!body) return;
    const auto theme = Drawing::IO::parseThemeContext(themeRoot);
    Drawing::IO::PartContext context; context.theme = &theme;
    const auto *style = object.child(object.ns, u"style");
    const auto *fontRef = style ? style->child(a, u"fontRef") : nullptr;
    const auto family = fontRef && fontRef->attr(u"idx") == u"major" ? theme.theme.majorLatin : theme.theme.minorLatin;
    const auto color = Drawing::IO::childColor(context, fontRef);
    auto *list = body->child(a, u"lstStyle");
    if (!list) list = &body->insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("lstStyle")), {u"p"});
    auto *defaults = list->child(a, u"defPPr");
    if (!defaults) defaults = &list->insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("defPPr")),
        {u"lvl1pPr", u"lvl2pPr", u"lvl3pPr", u"lvl4pPr", u"lvl5pPr", u"lvl6pPr", u"lvl7pPr", u"lvl8pPr", u"lvl9pPr", u"extLst"});
    auto *font = defaults->child(a, u"defRPr");
    if (!font) font = &defaults->insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("defRPr")), {u"extLst"});
    if (!font->hasAttribute({}, u"sz")) font->setAttribute({}, QStringLiteral("sz"), QStringLiteral("1100"));
    if (!font->child(a, u"latin") && !family.isEmpty())
        font->insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("latin")),
            {u"ea", u"cs", u"sym", u"hlinkClick", u"hlinkMouseOver", u"rtl", u"extLst"}).setAttribute({}, QStringLiteral("typeface"), family);
    bool ownFill = false;
    for (const auto name : {u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill"}) ownFill = ownFill || font->child(a, name);
    if (!ownFill) {
        auto fill = std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("solidFill"));
        const QColor resolved = color.isValid() ? color : QColor(Qt::black);
        auto &rgb = fill->appendElement(a, QStringLiteral("srgbClr"));
        rgb.setAttribute({}, QStringLiteral("val"), resolved.name(QColor::HexRgb).mid(1).toUpper());
        if (resolved.alpha() != 255)
            rgb.appendElement(a, QStringLiteral("alpha")).setAttribute({}, QStringLiteral("val"), QString::number(qRound(resolved.alphaF() * 100000)));
        font->insertElementBefore(fill, {u"effectLst", u"effectDag", u"highlight", u"uLnTx", u"uLn", u"uFillTx", u"uFill", u"latin", u"ea", u"cs", u"sym", u"hlinkClick", u"hlinkMouseOver", u"rtl", u"extLst"});
    }
    concreteFonts(*body, context);
}

// Make theme colours explicit before crossing workbooks. Style references
// are expanded from the source matrix, retaining unknown effect markup.
void concreteColors(Ooxml::XmlElement &element, const Ooxml::Theme &theme, const QColor &placeholder = {})
{
    if (element.is(a, u"schemeClr")) {
        const QColor color = Ooxml::resolveColor(&element, theme, {}, placeholder);
        if (color.isValid()) {
            element.name = QStringLiteral("srgbClr"); element.attributes.clear(); element.children.clear();
            element.setAttribute({}, QStringLiteral("val"), color.name(QColor::HexRgb).mid(1).toUpper());
            if (color.alpha() != 255)
                element.appendElement(a, QStringLiteral("alpha")).setAttribute({}, QStringLiteral("val"), QString::number(qRound(color.alphaF() * 100000)));
        }
    }
    for (auto &child : element.children) if (child.element) concreteColors(*child.element, theme, placeholder);
}

bool concreteStyle(Ooxml::XmlElement &pic, const QByteArray &themeXml,
                   const Ooxml::Package &source, Ooxml::RelationshipCopier &copier,
                   const QString &themePart, const QString &destinationPart, QString *error)
{
    const auto root = Ooxml::parseXml(themeXml);
    const auto theme = root ? Ooxml::parseTheme(*root) : Ooxml::defaultOfficeTheme();
    auto *shape = pic.child(xdr, u"spPr");
    const auto *style = pic.child(xdr, u"style");
    const auto *elements = root ? root->child(a, u"themeElements") : nullptr;
    const auto *matrix = elements ? elements->child(a, u"fmtScheme") : nullptr;
    bool valid = true;
    if (shape && style && matrix) {
        const auto inherited = [&](const char16_t *refName, const char16_t *listName) -> Ooxml::XmlElementPtr {
            const auto *ref = style->child(a, refName);
            int index = ref ? ref->attr(u"idx").toInt() - 1 : -1;
            const auto *list = matrix->child(a, listName);
            if (QStringView(refName) == u"fillRef" && index >= 1000) {
                list = matrix->child(a, u"bgFillStyleLst"); index -= 1000;
            }
            const auto entries = list ? list->elements() : QList<const Ooxml::XmlElement *>{};
            if (index < 0 || index >= entries.size()) return {};
            auto value = entries.at(index)->clone();
            concreteColors(*value, theme, Ooxml::resolveChildColor(ref, theme));
            // Matrix assets belong to the theme part, not the drawing. Drawing
            // relationships were copied before this expansion so ids cannot collide.
            if (!drawingFragmentRelationships(*value, source, themePart, error, true)) { valid = false; return {}; }
            copier.rewrite(*value, themePart, destinationPart);
            return value;
        };
        const auto hasAny = [](const Ooxml::XmlElement &element, const QList<QStringView> &names) {
            for (const auto name : names) if (element.child(a, name)) return true;
            return false;
        };
        const QList<QStringView> fills{u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill"};
        if (!hasAny(*shape, fills)) {
            if (auto fill = inherited(u"fillRef", u"fillStyleLst"))
                shape->insertElementBefore(fill, {u"ln", u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
        }
        if (auto line = inherited(u"lnRef", u"lnStyleLst")) {
            if (auto *own = shape->child(a, u"ln")) {
                for (const auto &attribute : line->attributes)
                    if (!own->hasAttribute(attribute.ns, attribute.name)) own->setAttribute(attribute.ns, attribute.name, attribute.value);
                const QList<QStringView> dashes{u"prstDash", u"custDash"}, joins{u"round", u"bevel", u"miter"};
                for (const auto *child : line->elements()) {
                    if (own->child(child->ns, child->name)) continue;
                    if (fills.contains(child->name) && hasAny(*own, fills)) continue;
                    if (dashes.contains(child->name) && hasAny(*own, dashes)) continue;
                    if (joins.contains(child->name) && hasAny(*own, joins)) continue;
                    QList<QStringView> before;
                    if (fills.contains(child->name)) before = {u"prstDash", u"custDash", u"round", u"bevel", u"miter", u"headEnd", u"tailEnd", u"extLst"};
                    else if (dashes.contains(child->name)) before = {u"round", u"bevel", u"miter", u"headEnd", u"tailEnd", u"extLst"};
                    else if (joins.contains(child->name)) before = {u"headEnd", u"tailEnd", u"extLst"};
                    else if (child->name == u"headEnd") before = {u"tailEnd", u"extLst"};
                    else if (child->name == u"tailEnd") before = {u"extLst"};
                    own->insertElementBefore(child->clone(), before);
                }
            } else shape->insertElementBefore(line, {u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
        }
        if (auto effects = inherited(u"effectRef", u"effectStyleLst")) {
            for (const auto *effect : effects->elements()) {
                if (shape->child(effect->ns, effect->name)) continue;
                if ((effect->name == u"effectLst" || effect->name == u"effectDag") && hasAny(*shape, {u"effectLst", u"effectDag"})) continue;
                const QList<QStringView> before = effect->name == u"scene3d" ? QList<QStringView>{u"sp3d", u"extLst"}
                    : effect->name == u"sp3d" ? QList<QStringView>{u"extLst"} : QList<QStringView>{u"scene3d", u"sp3d", u"extLst"};
                shape->insertElementBefore(effect->clone(), before);
            }
        }
    }
    freezeTextDefaults(pic, root.get());
    concreteColors(pic, theme);
    return valid;
}

} // namespace
bool freezeDrawingTheme(Ooxml::XmlElement &object, const WorkbookSource &source,
                         Ooxml::PackageWriter &writer, const QString &owner, QString *error)
{
    const auto resources = workbookThemeResources(source);
    auto package = resources.package;
    if (!package) {
        Ooxml::PackageWriter empty;
        package = Ooxml::Package::fromEntries(empty.entries(), error);
        if (!package) return false;
    }
    auto xml = source.themeXml;
    if (xml.isEmpty()) xml = package->data(resources.themePart);
    if (xml.isEmpty()) xml = defaultThemeXml();
    Ooxml::RelationshipCopier copier(package, &writer);
    return concreteStyle(object, xml, *package, copier, resources.themePart, owner, error);
}
}
