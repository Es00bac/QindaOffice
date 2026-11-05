// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_theme.h"
#include "document_theme.h"
#include "cond_theme.h"
#include "xlsx_bridge.h"
#include "theme_colors.h"
#include "calc_io_schema.h"
#include "ooxml_namespaces.h"
#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QtTest>
using namespace QindaOffice;
namespace {
const QString themeType = QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml");
const QString imageRel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/image");
QByteArray imageBytes(const QColor &shade = QColor(QStringLiteral("#34aacc")))
{
    QImage image(4, 3, QImage::Format_RGB32); image.fill(shade);
    QByteArray data; QBuffer buffer(&data); buffer.open(QIODevice::WriteOnly); image.save(&buffer, "PNG"); return data;
}
Calc::IO::ThemeResources imageTheme(const QColor &shade = QColor(QStringLiteral("#34aacc")))
{
    const auto root = Ooxml::parseXml(Calc::IO::defaultThemeXml());
    auto *fills = root->child(Ooxml::Ns::A, u"themeElements")->child(Ooxml::Ns::A, u"fmtScheme")->child(Ooxml::Ns::A, u"fillStyleLst");
    auto fill = std::make_shared<Ooxml::XmlElement>(QString(Ooxml::Ns::A), QStringLiteral("blipFill"));
    fill->appendElement(QString(Ooxml::Ns::A), QStringLiteral("blip"))
        .setAttribute(QString(Ooxml::Ns::R), QStringLiteral("embed"), QStringLiteral("rIdTexture"));
    fill->appendElement(QString(Ooxml::Ns::A), QStringLiteral("tile"));
    fills->children[0].element = fill;
    Ooxml::PackageWriter writer;
    const auto part = QStringLiteral("xl/theme/theme1.xml");
    writer.addXmlPart(part, *root, themeType);
    writer.addPart(QStringLiteral("xl/media/texture.png"), imageBytes(shade), QStringLiteral("image/png"));
    writer.addRelationshipWithId(part, QStringLiteral("rIdTexture"), imageRel, QStringLiteral("xl/media/texture.png"));
    return {Ooxml::Package::fromEntries(writer.entries()), part};
}
QByteArray texture(const Calc::IO::ThemeResources &resources)
{
    if (!resources.package) return {};
    const auto root = resources.package->xml(resources.themePart);
    const auto *blip = root ? root->descendant(Ooxml::Ns::A, u"blip") : nullptr;
    if (!blip) return {};
    const auto rel = resources.package->relationship(resources.themePart, blip->attribute(Ooxml::Ns::R, u"embed"));
    return rel ? resources.package->data(resources.package->targetPart(resources.themePart, *rel)) : QByteArray();
}
}
class CalcIoThemesTest : public QObject {
    Q_OBJECT
private slots:
    void themeColorsFontsAndRichTextKeepExplicitFormatting()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1"));
        Calc::CellStyle themed;
        themed.fg = Calc::StyleColor::theme(4, 0, {79, 129, 189});
        themed.bg = Calc::Rgb{240, 241, 242};
        themed.fontFamily = QStringLiteral("Calibri"); themed.fontTraits.scheme = QStringLiteral("minor");
        const int themedId = book.addStyle(themed);
        Calc::CellStyle direct; direct.fg = Calc::Rgb{11, 22, 33}; direct.fontFamily = QStringLiteral("Explicit Font");
        const int directId = book.addStyle(direct);
        book.sheetAt(0).setTabColor(Calc::StyleColor::theme(4, 0, {79, 129, 189}));
        book.setCellValue(0, {0, 0}, QStringLiteral("Heading"));
        auto rich = std::make_shared<Calc::RichText>();
        Calc::TextRun run; run.text = QStringLiteral("Heading");
        run.font.color = Calc::StyleColor::theme(4, 0, {79, 129, 189});
        run.font.traits = Calc::FontTraits{.scheme = QStringLiteral("major")}; rich->runs.append(run);
        QVERIFY(book.setRichText(0, {0, 0}, rich));
        QString error;
        const auto xml = Calc::editDocumentTheme(Calc::IO::defaultThemeXml(),
            {{QStringLiteral("name"), QStringLiteral("Editorial")}, {QStringLiteral("major"), QStringLiteral("Heading Font")},
             {QStringLiteral("minor"), QStringLiteral("Body Font")},
             {QStringLiteral("colors"), QVariantMap{{QStringLiteral("accent1"), QStringLiteral("#12ab34")}}}}, &error);
        QVERIFY2(!xml.isEmpty(), qPrintable(error));
        QVERIFY2(Calc::IO::setDocumentTheme(book, xml, {}, &error), qPrintable(error));
        QCOMPARE(static_cast<Calc::Rgb>(*book.style(themedId)->fg), (Calc::Rgb{18, 171, 52}));
        QCOMPARE(book.style(themedId)->fontFamily, QStringLiteral("Body Font"));
        QCOMPARE(book.style(themedId)->bg, themed.bg);
        QCOMPARE(*book.style(directId), direct);
        QCOMPARE(static_cast<Calc::Rgb>(*book.sheetAt(0).tabColor()), (Calc::Rgb{18, 171, 52}));
        const auto changed = std::as_const(book).sheetAt(0).cellAt({0, 0})->rich;
        QCOMPARE(changed->runs.first().font.family.value(), QStringLiteral("Heading Font"));
        QCOMPARE(static_cast<Calc::Rgb>(*changed->runs.first().font.color), (Calc::Rgb{18, 171, 52}));
        QCOMPARE(static_cast<Calc::Rgb>(*rich->runs.first().font.color), (Calc::Rgb{79, 129, 189}));
        QVERIFY(!book.source.themeResources.isEmpty());
    }
    void imageThemeSurvivesXlsxAndThemeExport()
    {
        const auto source = imageTheme(); QVERIFY(source.package);
        Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1")); QString error;
        QVERIFY2(Calc::IO::setDocumentTheme(book, source.package->data(source.themePart), source, &error), qPrintable(error));
        const auto captured = Calc::IO::workbookThemeResources(book.source);
        QCOMPARE(texture(captured), imageBytes());
        const auto authored = Ooxml::parseXml(book.source.themeXml);
        const auto id = authored->descendant(Ooxml::Ns::A, u"blip")->attribute(Ooxml::Ns::R, u"embed");
        QVERIFY(captured.package->relationship(captured.themePart, id).has_value());
        QTemporaryDir directory;
        const auto xlsx = directory.filePath(QStringLiteral("image-theme.xlsx"));
        QVERIFY2(Calc::IO::writeXlsxFile(book, xlsx, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(xlsx);
        const auto saved = Ooxml::Package::load(xlsx, &error); QVERIFY2(saved, qPrintable(error));
        QCOMPARE(texture({saved, QStringLiteral("xl/theme/theme1.xml")}), imageBytes());
        Calc::Workbook reopened; QVERIFY2(Calc::IO::readXlsxFile(xlsx, &reopened, &error), qPrintable(error));
        QCOMPARE(texture(Calc::IO::workbookThemeResources(reopened.source)), imageBytes());
        const auto thmx = directory.filePath(QStringLiteral("image-theme.thmx"));
        QVERIFY2(Calc::IO::exportDocumentTheme(reopened, thmx, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(thmx);
        Calc::Workbook imported; QVERIFY2(Calc::IO::importDocumentTheme(imported, thmx, &error), qPrintable(error));
        QCOMPARE(texture(Calc::IO::workbookThemeResources(imported.source)), imageBytes());
    }
    void explicitAssetFreeThemeDoesNotReuseLegacyResources()
    {
        const auto source = imageTheme(); Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1")); QString error;
        QVERIFY2(Calc::IO::setDocumentTheme(book, source.package->data(source.themePart), source, &error), qPrintable(error));
        book.source.carried = book.source.themeResources; // legacy source still contains the old bitmap theme
        QVERIFY2(Calc::IO::setDocumentTheme(book, Calc::IO::defaultThemeXml(), {}, &error), qPrintable(error));
        QVERIFY(!book.source.themeResources.isEmpty());
        QVERIFY(texture(Calc::IO::workbookThemeResources(book.source)).isEmpty());
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("plain.thmx"));
        QVERIFY2(Calc::IO::exportDocumentTheme(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        const auto package = Ooxml::Package::load(path); QVERIFY(package);
        for (const auto &part : package->partNames()) QVERIFY(!part.endsWith(QLatin1String(".png")));
    }
    void independentEffectsKeepColorsFontsAndBindIncomingAssets()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1")); QString error;
        const auto original = imageTheme();
        const auto customized = Calc::editDocumentTheme(original.package->data(original.themePart),
            {{QStringLiteral("name"), QStringLiteral("Custom")}, {QStringLiteral("minor"), QStringLiteral("Body Font")},
             {QStringLiteral("colors"), QVariantMap{{QStringLiteral("accent1"), QStringLiteral("#112233")}}}}, &error);
        QVERIFY2(Calc::IO::setDocumentTheme(book, customized, original, &error), qPrintable(error));
        const auto prior = Calc::documentThemeState(book.source.themeXml);
        const QColor nextColor(QStringLiteral("#bc4b16")); const auto incoming = imageTheme(nextColor);
        QVERIFY2(Calc::IO::setDocumentThemeEffects(book, incoming.package->data(incoming.themePart), incoming, &error), qPrintable(error));
        const auto after = Calc::documentThemeState(book.source.themeXml);
        for (const auto *key : {"name", "major", "minor", "colors"}) QCOMPARE(after.value(QLatin1String(key)), prior.value(QLatin1String(key)));
        QCOMPARE(texture(Calc::IO::workbookThemeResources(book.source)), imageBytes(nextColor));
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("effects.xlsx"));
        QVERIFY2(Calc::IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook reopened; QVERIFY2(Calc::IO::readXlsxFile(path, &reopened, &error), qPrintable(error));
        QCOMPARE(texture(Calc::IO::workbookThemeResources(reopened.source)), imageBytes(nextColor));
        QVERIFY2(Calc::IO::setDocumentThemeEffects(reopened, Calc::IO::defaultThemeXml(), {}, &error), qPrintable(error));
        QVERIFY(texture(Calc::IO::workbookThemeResources(reopened.source)).isEmpty());
        QCOMPARE(Calc::documentThemeState(reopened.source.themeXml).value(QStringLiteral("colors")), prior.value(QStringLiteral("colors")));
    }
    void conditionalThemeReferencesSurviveColorScalesBarsAndDxfEdits()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1")); QString error;
        QVERIFY2(Calc::IO::setDocumentTheme(book, Calc::IO::defaultThemeXml(), {}, &error), qPrintable(error));
        const auto palette = Calc::themePalette(book.source.themeXml);
        const auto reference = [&palette](int index, double tint = 0.0) {
            return Calc::StyleColor::theme(index, tint, Calc::themeColor(palette, index, tint, {}));
        };
        Calc::CondFormatRule expression; expression.op = Calc::CondFormatRule::Op::Expression;
        expression.range = {{0, 0}, {2, 0}}; expression.formula = QStringLiteral("1");
        expression.format.foreground = reference(4, 0.25); expression.format.background = reference(5);
        expression.themeColors = {{QStringLiteral("foreground"), reference(4, 0.25)}, {QStringLiteral("background"), reference(5)}};
        Calc::CondFormatRule scale; scale.op = Calc::CondFormatRule::Op::ColorScale; scale.range = {{0, 1}, {2, 1}};
        scale.thresholds = {{Calc::CfThreshold::Type::Min, {}}, {Calc::CfThreshold::Type::Max, {}}};
        scale.colors = {reference(4), reference(5)};
        scale.themeColors = {{QStringLiteral("scale0"), reference(4)}, {QStringLiteral("scale1"), reference(5)}};
        Calc::CondFormatRule bar; bar.op = Calc::CondFormatRule::Op::DataBar; bar.range = {{0, 2}, {2, 2}};
        bar.thresholds = scale.thresholds; bar.barColor = reference(6); bar.bar.x14 = true;
        bar.bar.border = reference(4); bar.bar.negativeColor = reference(5); bar.bar.negativeBorder = reference(6, 0.5);
        bar.bar.axisColor = reference(1, 0.3); bar.bar.axis = Calc::DataBarStyle::Axis::Middle;
        bar.themeColors = {{QStringLiteral("bar"), reference(6)}, {QStringLiteral("border"), reference(4)},
            {QStringLiteral("negative"), reference(5)}, {QStringLiteral("negativeBorder"), reference(6, 0.5)},
            {QStringLiteral("axis"), reference(1, 0.3)}};
        book.sheetAt(0).setCondFormats({expression, scale, bar});
        for (int row = 0; row < 3; ++row) for (int col = 0; col < 3; ++col) book.setCellValue(0, {row, col}, double(row * 10 - 5));
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("rules.xlsx"));
        QVERIFY2(Calc::IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook opened; QVERIFY2(Calc::IO::readXlsxFile(path, &opened, &error), qPrintable(error));
        QCOMPARE(opened.sheetAt(0).condFormats().size(), 3);
        for (const auto &rule : opened.sheetAt(0).condFormats()) QVERIFY(!rule.themeColors.isEmpty());
        const auto changed = Calc::editDocumentTheme(opened.source.themeXml, {{QStringLiteral("colors"), QVariantMap{
            {QStringLiteral("accent1"), QStringLiteral("#901020")}, {QStringLiteral("accent2"), QStringLiteral("#087642")},
            {QStringLiteral("accent3"), QStringLiteral("#2468ab")}, {QStringLiteral("dk1"), QStringLiteral("#102030")}}}}, &error);
        QVERIFY2(Calc::IO::setDocumentTheme(opened, changed, Calc::IO::workbookThemeResources(opened.source), &error), qPrintable(error));
        const auto nextPalette = Calc::themePalette(changed);
        for (const auto &rule : opened.sheetAt(0).condFormats()) for (auto it = rule.themeColors.cbegin(); it != rule.themeColors.cend(); ++it) {
            const auto value = Calc::conditionalRuleColor(rule, it.key()); QVERIFY(value);
            QCOMPARE(*value, Calc::themeColor(nextPalette, it->index, it->tint, {}));
        }
        auto rules = opened.sheetAt(0).condFormats();
        rules[0].format.bold = true; // dxf edit must retain both theme identities
        opened.sheetAt(0).setCondFormats(rules);
        QVERIFY2(Calc::IO::writeXlsxFile(opened, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook again; QVERIFY2(Calc::IO::readXlsxFile(path, &again, &error), qPrintable(error));
        QVERIFY(Calc::conditionalThemeColor(again.sheetAt(0).condFormats().at(0), u"foreground"));
        QCOMPARE(again.sheetAt(0).condFormats().at(0).format.bold, std::optional<bool>(true));
        rules = again.sheetAt(0).condFormats(); rules[0].format.foreground = Calc::Rgb{1, 2, 3};
        again.sheetAt(0).setCondFormats(rules);
        QVERIFY2(Calc::IO::setDocumentTheme(again, Calc::IO::defaultThemeXml(), {}, &error), qPrintable(error));
        QCOMPARE(again.sheetAt(0).condFormats().at(0).format.foreground, std::optional<Calc::Rgb>(Calc::Rgb{1, 2, 3}));
        QVERIFY(!again.sheetAt(0).condFormats().at(0).themeColors.contains(QStringLiteral("foreground")));
    }
    void savedColorCriteriaFollowTheirThemeWithoutReapplyingRows()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1")); QString error;
        QVERIFY2(Calc::IO::setDocumentTheme(book, Calc::IO::defaultThemeXml(), {}, &error), qPrintable(error));
        book.source.dxfs = {QStringLiteral("<dxf><fill><patternFill patternType=\"solid\"><bgColor theme=\"4\"/></patternFill></fill></dxf>")};
        Calc::AutoFilter filter; filter.active = true; filter.range = {{0, 0}, {2, 0}};
        Calc::FilterColumn criterion; criterion.kind = Calc::FilterColumn::Kind::Color; criterion.dxfId = 0;
        criterion.color = Calc::themePalette(book.source.themeXml).at(4); filter.columns.insert(0, criterion);
        book.sheetAt(0).setAutoFilter(filter);
        const auto before = book.sheetAt(0).outline();
        const auto changed = Calc::editDocumentTheme(book.source.themeXml, {{QStringLiteral("colors"),
            QVariantMap{{QStringLiteral("accent1"), QStringLiteral("#123456")}}}}, &error);
        QVERIFY2(Calc::IO::setDocumentTheme(book, changed, Calc::IO::workbookThemeResources(book.source), &error), qPrintable(error));
        QCOMPARE(book.sheetAt(0).autoFilter().columns.value(0).color, std::optional<Calc::Rgb>(Calc::Rgb{18, 52, 86}));
        QCOMPARE(book.sheetAt(0).outline(), before);
    }
    void missingAssetsRejectBeforeMutation()
    {
        const auto source = imageTheme(); Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1")); const auto before = book.source; QString error;
        QVERIFY(!Calc::IO::setDocumentTheme(book, source.package->data(source.themePart), {}, &error));
        QVERIFY(!error.isEmpty()); QCOMPARE(book.source, before);
        QVERIFY(!Calc::IO::setDocumentTheme(book, QByteArrayLiteral("<invalid/>"), {}, &error));
        QCOMPARE(book.source, before);
        const auto incomplete = Ooxml::parseXml(Calc::IO::defaultThemeXml());
        incomplete->child(Ooxml::Ns::A, u"themeElements")->child(Ooxml::Ns::A, u"fmtScheme")->children.clear();
        QVERIFY(!Calc::IO::setDocumentTheme(book, Ooxml::serializeDocument(*incomplete), {}, &error));
        QCOMPARE(book.source, before);
    }
};
QTEST_GUILESS_MAIN(CalcIoThemesTest)
#include "tst_calc_io_themes.moc"
