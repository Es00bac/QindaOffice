// SPDX-License-Identifier: GPL-3.0-or-later
#include "document_theme.h"
#include "cond_theme.h"
#include "workbook.h"
#include "theme_colors.h"
#include "named_styles.h"
#include "ooxml_namespaces.h"
#include "ooxml_theme.h"
#include "ooxml_xml.h"
#include <QCoreApplication>
#include <QColor>
namespace QindaOffice::Calc {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("DocumentTheme", text); }
const QStringList schemeSlots{QStringLiteral("lt1"), QStringLiteral("dk1"), QStringLiteral("lt2"), QStringLiteral("dk2"),
    QStringLiteral("accent1"), QStringLiteral("accent2"), QStringLiteral("accent3"), QStringLiteral("accent4"),
    QStringLiteral("accent5"), QStringLiteral("accent6"), QStringLiteral("hlink"), QStringLiteral("folHlink")};
QString fontFor(const QString &scheme, const Ooxml::Theme &theme)
{
    return scheme == u"major" ? theme.majorLatin : scheme == u"minor" ? theme.minorLatin : QString();
}
void color(std::optional<StyleColor> &value, const QVector<Rgb> &palette)
{
    if (value && value->kind == StyleColor::Kind::Theme)
        static_cast<Rgb &>(*value) = themeColor(palette, value->index, value->tint, *value);
}
void style(CellStyle &value, const QVector<Rgb> &palette, const Ooxml::Theme &theme)
{
    resolveThemeColors(&value, palette);
    const auto font = fontFor(value.fontTraits.scheme, theme);
    if (!font.isEmpty()) value.fontFamily = font;
}
void table(ElementFormat &value, const QVector<Rgb> &palette)
{
    color(value.fontColor, palette); color(value.fill, palette);
    for (auto *edge : {&value.left, &value.right, &value.top, &value.bottom, &value.vertical, &value.horizontal})
        if (*edge) color((*edge)->color, palette);
}
}
QString documentThemeProblem(const QByteArray &xml)
{
    if (xml.isEmpty() || xml.size() > 16 * 1024 * 1024) return tr("The theme is empty or exceeds 16 MiB.");
    QString error; const auto root = Ooxml::parseXml(xml, &error);
    if (!root) return tr("The theme XML is invalid: %1").arg(error);
    if (!root->is(Ooxml::Ns::A, u"theme")) return tr("The file does not contain a DrawingML document theme.");
    const auto *elements = root->child(Ooxml::Ns::A, u"themeElements");
    if (!elements || !elements->child(Ooxml::Ns::A, u"clrScheme")
        || !elements->child(Ooxml::Ns::A, u"fontScheme") || !elements->child(Ooxml::Ns::A, u"fmtScheme"))
        return tr("A document theme must contain its colors, fonts and effects.");
    const auto *fonts = elements->child(Ooxml::Ns::A, u"fontScheme");
    for (const auto name : {u"majorFont", u"minorFont"}) {
        const auto *group = fonts->child(Ooxml::Ns::A, name);
        if (!group || !group->child(Ooxml::Ns::A, u"latin") || !group->child(Ooxml::Ns::A, u"ea") || !group->child(Ooxml::Ns::A, u"cs"))
            return tr("The theme's font scheme is incomplete.");
    }
    const auto *matrix = elements->child(Ooxml::Ns::A, u"fmtScheme");
    for (const auto name : {u"fillStyleLst", u"lnStyleLst", u"effectStyleLst", u"bgFillStyleLst"}) {
        const auto *list = matrix->child(Ooxml::Ns::A, name);
        int count = 0;
        if (list) for (const auto &child : list->children) if (child.element && child.element->ns == QStringView(Ooxml::Ns::A)) ++count;
        if (count < 3) return tr("The theme's style matrix must contain at least three styles in each list.");
    }
    const auto theme = Ooxml::parseTheme(*root);
    for (const auto &slot : schemeSlots) if (!theme.colors.value(slot).isValid()) return tr("The theme is missing color %1.").arg(slot);
    if (theme.majorLatin.isEmpty() || theme.minorLatin.isEmpty()) return tr("The theme must name its heading and body fonts.");
    return {};
}
QVariantMap documentThemeState(const QByteArray &xml)
{
    const auto root = Ooxml::parseXml(xml);
    if (!root) return {};
    const auto theme = Ooxml::parseTheme(*root);
    QVariantMap colors;
    for (const auto &slot : schemeSlots) colors.insert(slot, theme.colors.value(slot).name(QColor::HexRgb));
    const auto *effects = root->descendant(Ooxml::Ns::A, u"fmtScheme");
    return {{QStringLiteral("effects"), effects ? effects->attr(u"name") : QString()},
            {QStringLiteral("name"), theme.name}, {QStringLiteral("major"), theme.majorLatin},
            {QStringLiteral("minor"), theme.minorLatin}, {QStringLiteral("colors"), colors}};
}
QByteArray editDocumentTheme(const QByteArray &base, const QVariantMap &changes, QString *error)
{
    if (const auto problem = documentThemeProblem(base); !problem.isEmpty()) { if (error) *error = problem; return {}; }
    const auto root = Ooxml::parseXml(base);
    auto *elements = root->child(Ooxml::Ns::A, u"themeElements");
    const auto name = changes.value(QStringLiteral("name"), root->attr(u"name")).toString().trimmed();
    if (name.isEmpty()) { if (error) *error = tr("Type a theme name."); return {}; }
    root->setAttribute({}, QStringLiteral("name"), name);
    auto *scheme = elements->child(Ooxml::Ns::A, u"clrScheme");
    scheme->setAttribute({}, QStringLiteral("name"), name);
    const auto colors = changes.value(QStringLiteral("colors")).toMap();
    for (const auto &slot : schemeSlots) {
        if (!colors.contains(slot)) continue;
        const QColor selected(colors.value(slot).toString());
        if (!selected.isValid()) { if (error) *error = tr("Color %1 is invalid.").arg(slot); return {}; }
        auto *entry = scheme->child(Ooxml::Ns::A, slot);
        if (!entry) continue; // validation already requires every slot
        entry->children.clear();
        entry->appendElement(QString(Ooxml::Ns::A), QStringLiteral("srgbClr"))
            .setAttribute({}, QStringLiteral("val"), selected.name(QColor::HexRgb).mid(1).toUpper());
    }
    auto *fonts = elements->child(Ooxml::Ns::A, u"fontScheme");
    fonts->setAttribute({}, QStringLiteral("name"), name);
    for (const auto &key : {QStringLiteral("major"), QStringLiteral("minor")}) {
        if (!changes.contains(key)) continue;
        const auto selected = changes.value(key).toString().trimmed();
        if (selected.isEmpty()) { if (error) *error = tr("Choose both heading and body fonts."); return {}; }
        auto *group = fonts->child(Ooxml::Ns::A, key + QStringLiteral("Font"));
        if (group) if (auto *latin = group->child(Ooxml::Ns::A, u"latin"))
            latin->setAttribute({}, QStringLiteral("typeface"), selected);
    }
    return Ooxml::serializeDocument(*root);
}
bool applyDocumentTheme(Workbook &book, const QByteArray &xml, QString *error)
{
    if (const auto problem = documentThemeProblem(xml); !problem.isEmpty()) { if (error) *error = problem; return false; }
    const auto theme = Ooxml::parseTheme(*Ooxml::parseXml(xml));
    const auto palette = themePalette(xml);
    ensureNormalStyle(book);
    if (book.source.styles.fonts.isEmpty()) {
        auto &normal = book.formats.namedStyles.first().format;
        if (normal.fontFamily.isEmpty()) {
            normal.fontTraits.scheme = QStringLiteral("minor");
            normal.fontFamily = theme.minorLatin;
        }
        if (!normal.fg) normal.fg = StyleColor::theme(1, 0, palette.at(1));
    }
    QVector<CellStyle> styles;
    for (qint32 id = 1; id < book.styleCount(); ++id) {
        auto value = *book.style(id); style(value, palette, theme); styles.append(value);
    }
    book.replaceStyles(styles);
    for (auto &named : book.formats.namedStyles) style(named.format, palette, theme);
    for (auto &definition : book.formats.tableStyles.custom)
        for (auto &entry : definition.elements) table(entry.second, palette);
    for (qint32 index = 0; index < book.sheetCount(); ++index) {
        auto &sheet = book.sheetAt(index);
        auto tab = sheet.tabColor(); color(tab, palette); sheet.setTabColor(tab);
        auto rules = sheet.condFormats();
        for (auto &rule : rules) resolveConditionalTheme(rule, palette);
        sheet.setCondFormats(rules);
        // Take the keys before detaching the shared cell map. A theme edit must
        // not mutate rich-text pointers held by earlier undo snapshots.
        const auto keys = sheet.cells().keys();
        for (const auto key : keys) {
            const CellAddr at{qint32(key & 0xffffffffu), qint32(key >> 32)};
            const auto *cell = std::as_const(sheet).cellAt(at);
            if (!cell || !cell->rich) continue;
            auto rich = std::make_shared<RichText>(*cell->rich);
            for (auto &run : rich->runs) {
                color(run.font.color, palette);
                if (run.font.traits) {
                    const auto font = fontFor(run.font.traits->scheme, theme);
                    if (!font.isEmpty()) run.font.family = font;
                }
            }
            sheet.ensureCell(at).rich = std::move(rich);
        }
    }
    // Kept font records include Normal's metrics and scheme-based fallbacks.
    // Update their literal fallback names too, so XLSX and screen agree.
    for (auto &fontXml : book.source.styles.fonts) {
        auto root = Ooxml::parseFragment(fontXml); if (!root) continue;
        const auto *scheme = root->child(root->ns, u"scheme");
        const auto font = scheme ? fontFor(scheme->attr(u"val"), theme) : QString();
        if (font.isEmpty()) continue;
        auto *name = root->child(root->ns, u"name");
        if (name && name->attr(u"val") != font) {
            name->setAttribute({}, QStringLiteral("val"), font);
            fontXml = Ooxml::serializeFragment(*root);
        }
    }
    book.source.themeXml = xml;
    return true;
}
}
