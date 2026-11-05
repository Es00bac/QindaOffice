// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_theme.h"
#include "xlsx_theme_internal.h"
#include "xlsx_carry_context.h"
#include "xlsx_styles_elements.h"
#include "document_theme.h"
#include "named_styles.h"
#include "workbook.h"
#include "ooxml_copier.h"
#include "ooxml_namespaces.h"
#include "xlsxtheme_p.h"
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QSet>
namespace QindaOffice::Calc::IO {
namespace {
const QString kThemeType = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme");
const QString kThemeMime = QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml");
const QString kManager = QStringLiteral("theme/themeManager.xml");
const QString kTheme = QStringLiteral("theme/theme/theme1.xml");
QString themePart(const Ooxml::Package &package)
{
    const QString main = package.mainPart();
    if (const auto rel = package.firstOfType(main, kThemeType)) return package.targetPart(main, *rel);
    for (const auto &part : package.partNames()) if (package.contentType(part) == kThemeMime) return part;
    return {};
}
std::shared_ptr<const Ooxml::Package> sharePackage(const Ooxml::Package &package)
{
    QList<std::pair<QString, QByteArray>> entries;
    for (const auto &part : package.partNames()) entries.append({part, package.data(part)});
    return Ooxml::Package::fromEntries(entries);
}
QString missingResource(const Ooxml::XmlElement &element, const ThemeResources &resources)
{
    for (const auto &attribute : element.attributes) {
        if (!Ooxml::isRelationshipIdAttribute(attribute) || attribute.value.isEmpty()) continue;
        if (!resources.package || resources.themePart.isEmpty()) return attribute.value;
        const auto rel = resources.package->relationship(resources.themePart, attribute.value);
        if (!rel || (!rel->external && !resources.package->contains(resources.package->targetPart(resources.themePart, *rel))))
            return attribute.value;
    }
    for (const auto &child : element.children) if (child.element) {
        const auto missing = missingResource(*child.element, resources); if (!missing.isEmpty()) return missing;
    }
    return {};
}
bool themeWriter(Ooxml::PackageWriter &writer, const QByteArray &xml, const ThemeResources &resources, QString *error, bool validate = true)
{
    const auto problem = validate ? documentThemeProblem(xml) : QString();
    if (!problem.isEmpty()) { if (error) *error = problem; return false; }
    auto root = Ooxml::parseXml(xml, error);
    if (!root) return false;
    if (!root->is(Ooxml::Ns::A, u"theme")) {
        if (error) *error = QObject::tr("The package does not contain a DrawingML document theme.");
        return false;
    }
    if (const auto missing = missingResource(*root, resources); !missing.isEmpty()) {
        if (error) *error = QObject::tr("The theme resource %1 is missing.").arg(missing);
        return false;
    }
    Ooxml::XmlElement manager(QString(Ooxml::Ns::A), QStringLiteral("themeManager"));
    writer.addXmlPart(kManager, manager, QStringLiteral("application/vnd.openxmlformats-officedocument.themeManager+xml"));
    writer.addRelationship({}, QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), kManager);
    if (resources.package) {
        Ooxml::RelationshipCopier copier(resources.package, &writer);
        copier.mapPart(resources.themePart, kTheme);
        // The source XML stays byte-for-byte intact: changing the owner part
        // needs new targets, not new relationship ids inside the definition.
        QSet<QString> ids;
        for (const auto &relationship : resources.package->relationships(resources.themePart)) {
            if (ids.contains(relationship.id)) { if (error) *error = QObject::tr("The theme has duplicate resource identities."); return false; }
            ids.insert(relationship.id);
            const auto target = relationship.external ? relationship.target
                : copier.copyPart(resources.package->targetPart(resources.themePart, relationship));
            if (!target.isEmpty()) writer.addRelationshipWithId(kTheme, relationship.id, relationship.type, target, relationship.external);
        }
    }
    writer.addPart(kTheme, xml, kThemeMime);
    writer.addRelationship(kManager, kThemeType, kTheme);
    return true;
}
}
ThemeResources workbookThemeResources(const WorkbookSource &source)
{
    const auto &bytes = !source.themeResources.isEmpty() ? source.themeResources : source.carried;
    if (bytes.isEmpty()) return {};
    const auto package = Ooxml::Package::fromData(bytes);
    if (!package) return {};
    const auto part = themePart(*package);
    return part.isEmpty() ? ThemeResources{} : ThemeResources{package, part};
}
QByteArray defaultThemeXml()
{
    const auto root = Ooxml::parseXml(QXlsx::Theme(QXlsx::AbstractOOXmlFile::F_NewFromScratch).saveToXmlData());
    root->setAttribute({}, QStringLiteral("name"), QStringLiteral("Office"));
    return Ooxml::serializeDocument(*root);
}
QByteArray captureThemeResources(const Ooxml::Package &package, const QString &part, QString *error)
{
    Ooxml::PackageWriter writer;
    if (!themeWriter(writer, package.data(part), {sharePackage(package), part}, error, false)) return {};
    return writer.toZip(error);
}
bool setDocumentTheme(Workbook &book, const QByteArray &xml, const ThemeResources &resources, QString *error,
                      const CellStyle *implicitDefaults)
{
    Ooxml::PackageWriter writer;
    if (!themeWriter(writer, xml, resources, error)) return false;
    const auto bytes = writer.toZip(error);
    if (bytes.isEmpty()) return false;
    const auto package = Ooxml::Package::fromData(bytes, error);
    if (!package) return false;
    const auto oldOwner = book.source.themeXml.isEmpty() ? workbookThemeResources(book.source) : ThemeResources{};
    const auto oldTheme = oldOwner.package ? oldOwner.package->data(oldOwner.themePart) : book.source.themeXml;
    rehydrateThemeMetadata(book);
    const bool newNormal = book.source.styles.fonts.isEmpty();
    const auto previousFormats = book.formats;
    if (newNormal && implicitDefaults) {
        ensureNormalStyle(book);
        auto &normal = book.formats.namedStyles.first().format;
        if (normal.fontSize <= 0) normal.fontSize = implicitDefaults->fontSize;
        if (normal.fontFamily.isEmpty() && !implicitDefaults->fontFamily.isEmpty()) {
            normal.fontFamily = implicitDefaults->fontFamily;
            normal.fontTraits = implicitDefaults->fontTraits;
        }
    }
    if (!applyDocumentTheme(book, package->data(themePart(*package)), error)) {
        book.formats = previousFormats;
        return false;
    }
    if (newNormal) {
        auto &normal = book.formats.namedStyles.first().format;
        if (normal.fontSize <= 0) normal.fontSize = 11; // Excel's implicit Normal font, in document points
        book.source.styles.fonts = {QStringLiteral("<font>") + QString::fromUtf8(fontChildrenXml(fontOf(normal), false))
                                    + QStringLiteral("</font>")};
    }
    refreshThemeColorCriteria(book, oldTheme, book.source.themeXml);
    book.source.themeResources = bytes;
    return true;
}
bool importDocumentTheme(Workbook &book, const QString &path, QString *error, const CellStyle *implicitDefaults)
{
    if (QFileInfo(path).suffix().compare(QStringLiteral("xml"), Qt::CaseInsensitive) == 0) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) { if (error) *error = file.errorString(); return false; }
        if (file.size() > 16 * 1024 * 1024) { if (error) *error = QObject::tr("The theme exceeds 16 MiB."); return false; }
        return setDocumentTheme(book, file.readAll(), {}, error, implicitDefaults);
    }
    const auto package = Ooxml::Package::load(path, error);
    if (!package) return false;
    const auto part = themePart(*package);
    if (part.isEmpty()) { if (error) *error = QObject::tr("The package contains no document theme."); return false; }
    return setDocumentTheme(book, package->data(part), {package, part}, error, implicitDefaults);
}
bool setDocumentThemeEffects(Workbook &book, const QByteArray &xml, const ThemeResources &resources,
                             QString *error, const CellStyle *implicitDefaults)
{
    if (const auto problem = documentThemeProblem(xml); !problem.isEmpty()) { if (error) *error = problem; return false; }
    const auto incoming = Ooxml::parseXml(xml);
    const auto *effects = incoming->child(Ooxml::Ns::A, u"themeElements")->child(Ooxml::Ns::A, u"fmtScheme");
    if (const auto missing = missingResource(*effects, resources); !missing.isEmpty()) {
        if (error) *error = QObject::tr("The theme resource %1 is missing.").arg(missing);
        return false;
    }
    const auto current = book.source.themeXml.isEmpty() ? defaultThemeXml() : book.source.themeXml;
    Ooxml::PackageWriter writer;
    if (!themeWriter(writer, current, workbookThemeResources(book.source), error)) return false;
    const auto root = Ooxml::parseXml(current);
    auto next = effects->clone();
    if (resources.package) {
        Ooxml::RelationshipCopier copier(resources.package, &writer);
        copier.mapPart(resources.themePart, kTheme);
        copier.rewrite(*next, resources.themePart, kTheme);
    }
    auto *elements = root->child(Ooxml::Ns::A, u"themeElements");
    for (auto &child : elements->children) if (child.element && child.element->is(Ooxml::Ns::A, u"fmtScheme")) {
        child.element = next;
        break;
    }
    writer.addXmlPart(kTheme, *root, kThemeMime);
    const auto package = Ooxml::Package::fromEntries(writer.entries(), error);
    return package && setDocumentTheme(book, package->data(kTheme), {package, kTheme}, error, implicitDefaults);
}
bool importDocumentThemeEffects(Workbook &book, const QString &path, QString *error, const CellStyle *implicitDefaults)
{
    if (QFileInfo(path).suffix().compare(QStringLiteral("xml"), Qt::CaseInsensitive) == 0) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) { if (error) *error = file.errorString(); return false; }
        if (file.size() > 16 * 1024 * 1024) { if (error) *error = QObject::tr("The theme exceeds 16 MiB."); return false; }
        return setDocumentThemeEffects(book, file.readAll(), {}, error, implicitDefaults);
    }
    const auto package = Ooxml::Package::load(path, error);
    if (!package) return false;
    const auto part = themePart(*package);
    if (part.isEmpty()) { if (error) *error = QObject::tr("The package contains no document theme."); return false; }
    return setDocumentThemeEffects(book, package->data(part), {package, part}, error, implicitDefaults);
}
bool exportDocumentTheme(const Workbook &book, const QString &path, QString *error)
{
    Ooxml::PackageWriter writer;
    const auto xml = book.source.themeXml.isEmpty() ? defaultThemeXml() : book.source.themeXml;
    if (!themeWriter(writer, xml, workbookThemeResources(book.source), error)) return false;
    return writer.save(path, error);
}
bool readThemeResources(const QString &packagePath, WorkbookSource *source, QString *error)
{
    if (source == nullptr || source->themeXml.isEmpty()) return true;
    const auto original = Ooxml::Package::load(packagePath, error);
    if (!original) return false;
    const auto part = themePart(*original);
    const auto bytes = captureThemeResources(*original, part, error);
    if (bytes.isEmpty()) return false;
    const auto captured = Ooxml::Package::fromData(bytes, error);
    if (!captured) return false;
    source->themeResources = bytes; // capture retained the source XML and ids verbatim
    return true;
}
bool applyThemeResources(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, QString *error)
{
    const auto &source = manifest.source;
    if (source.themeXml.isEmpty()) return true;
    auto root = Ooxml::parseXml(source.themeXml, error); if (!root) return false;
    const auto resources = workbookThemeResources(source);
    if (const auto missing = missingResource(*root, resources); !missing.isEmpty()) {
        if (error) *error = QObject::tr("The theme resource %1 is missing; the workbook was not saved.").arg(missing);
        return false;
    }
    const QString destination = QStringLiteral("xl/theme/theme1.xml");
    parts->remove(Ooxml::relationshipsPartFor(destination));
    if (resources.package && !resources.themePart.isEmpty()) {
        Carry::Context context(parts, manifest, resources.package);
        const auto before = Ooxml::serializeDocument(*root);
        context.rewrite(*root, resources.themePart, destination);
        if (!context.flush(error)) return false;
        const auto rewritten = Ooxml::serializeDocument(*root);
        parts->insert(destination, before == rewritten ? source.themeXml : rewritten);
    } else parts->insert(destination, source.themeXml);
    return true;
}
}
