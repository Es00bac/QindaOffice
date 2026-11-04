// SPDX-License-Identifier: GPL-3.0-or-later
// Home ▸ Styles ▸ Cell Styles (calc_cell_styles.h, M107, D-124).

#include "calc_cell_styles.h"

#include "calc_format_cells.h"
#include "calc_format_internal.h"
#include "calc_host.h"
#include "standard_actions.h"

#include "sheet.h"
#include "style_edit.h"
#include "xlsx_bridge.h"

#include <QFileInfo>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace FormatCells;
using Quick::ActionEntry;
using Quick::MenuNode;

namespace {

QVariantMap lineMap(const BorderEdge &edge)
{
    return QVariantMap{{QStringLiteral("style"), int(edge.style)},
                       {QStringLiteral("color"), edge.color.has_value() ? hexOf(*edge.color) : QStringLiteral("#000000")}};
}

QVariantMap previewOf(const NamedStyle &style, int index)
{
    const CellStyle &f = style.format;
    QVariantMap item{{QStringLiteral("id"), style.name},
                     {QStringLiteral("label"), style.name},
                     {QStringLiteral("index"), index},
                     {QStringLiteral("fill"), f.bg.has_value() && !f.gradient ? hexOf(*f.bg) : QString()},
                     {QStringLiteral("ink"), f.fg.has_value() ? hexOf(*f.fg) : QString()},
                     {QStringLiteral("bold"), f.bold},
                     {QStringLiteral("italic"), f.italic},
                     {QStringLiteral("underline"), bool(f.underline)},
                     {QStringLiteral("size"), double(f.fontSize)},
                     {QStringLiteral("left"), lineMap(f.borders.left)},
                     {QStringLiteral("right"), lineMap(f.borders.right)},
                     {QStringLiteral("top"), lineMap(f.borders.top)},
                     {QStringLiteral("bottom"), lineMap(f.borders.bottom)},
                     {QStringLiteral("builtin"), style.isBuiltin()}};
    return item;
}

QString describeNumber(const CellStyle &s)
{
    return s.numberFormat.isEmpty() ? QStringLiteral("General") : s.numberFormat;
}

} // namespace

CalcCellStyles::CalcCellStyles(CalcHost *host)
    : QObject(host)
    , m_host(host)
{
}

void CalcCellStyles::createActions(Quick::ActionModel *model)
{
    connect(model->add(QStringLiteral("calcCellStylesAction"), tr("Cell &Styles…"), {}, QStringLiteral("palette")),
            &ActionEntry::triggered, this, [this] { emit galleryRequested(); });
    connect(model->add(QStringLiteral("calcNewCellStyleAction"), tr("&New Cell Style…"), {}, QStringLiteral("plus")),
            &ActionEntry::triggered, this, [this] { emit dialogRequested(QString()); });
    connect(model->add(QStringLiteral("calcMergeStylesAction"), tr("&Merge Styles…"), {}, QStringLiteral("combine")),
            &ActionEntry::triggered, this, [this] { emit mergeRequested(); });
}

void CalcCellStyles::insertMenus(Quick::MenuTree *tree)
{
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    // One entry for the gallery (menu budget, see CalcFormatCells::insertMenus); New Cell Style and Merge
    // Styles are buttons of the gallery and ActionModel entries.
    tree->insertInto(QStringLiteral("calcFormatMenu"), QStringLiteral("calcBordersMenu"), a("calcCellStylesAction"));
}

QVariantList CalcCellStyles::gallery() const
{
    const Workbook &book = *m_host->m_document->workbook();
    QStringList order;
    QHash<QString, QVariantList> items;
    for (const StyleGalleryEntry &entry : styleGallery(book)) {
        if (!items.contains(entry.section)) {
            order.append(entry.section);
        }
        items[entry.section].append(previewOf(entry.style, entry.index));
    }
    QVariantList sections;
    for (const QString &label : std::as_const(order)) {
        sections.append(QVariantMap{{QStringLiteral("id"), label}, {QStringLiteral("label"), label}, {QStringLiteral("items"), items.value(label)}});
    }
    return sections;
}

QString CalcCellStyles::apply(const QString &name)
{
    SpreadsheetDocument *doc = m_host->m_document;
    Workbook &book = *doc->workbook();
    const CellRange range = m_host->selection();
    const SheetProtection &protection = book.sheetAt(doc->activeSheet()).protection();
    if (!range.isValid() || (protection.enabled && protection.formatCells && doc->refuseLockedCells(range, false))) {
        return {};
    }
    const auto before = doc->snapshotNow();
    const qint32 index = ensureNamedStyle(book, name);
    if (index < 0) {
        return tr("There is no style called “%1”.").arg(name);
    }
    applyNamedStyleToRange(book, doc->activeSheet(), range, m_host->formatCells()->lineKind(), index);
    doc->commitSnapshotStep(*before, tr("Cell style: %1").arg(name));
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
    return {};
}

QVariantMap CalcCellStyles::begin(const QString &name)
{
    const Workbook &book = *m_host->m_document->workbook();
    m_original = name;
    if (name.isEmpty()) {
        m_draft = NamedStyle{};
        const CellStyle *current = book.style(m_host->sheet().styleIdAt(m_host->cursor()));
        m_draft.format = current != nullptr ? *current : CellStyle{};
        m_draft.format.parentStyle = 0;
        m_draft.format.quotePrefix = false;
        for (int n = 1;; ++n) {
            const QString candidate = tr("Style %1").arg(n);
            if (namedStyleNameProblem(book, candidate).isEmpty()) {
                m_draft.name = candidate;
                break;
            }
        }
    } else if (const qint32 index = namedStyleIndex(book, name); index >= 0) {
        m_draft = book.formats.namedStyles.at(index);
    } else {
        for (const BuiltinStyle &builtin : builtinNamedStyles(paletteOf(book))) {
            if (builtin.style.name.compare(name, Qt::CaseInsensitive) == 0) {
                m_draft = builtin.style;
            }
        }
    }
    return description();
}

QVariantMap CalcCellStyles::refresh() const
{
    return description();
}

QVariantMap CalcCellStyles::description() const
{
    const CellStyle &f = m_draft.format;
    QVariantList includes;
    for (int g = 0; g < kStyleGroupCount; ++g) {
        includes.append(hasGroup(m_draft.includes, StyleGroup(g)));
    }
    static const char *const horizontal[] = {"General", "Center", "Right", "Fill", "Left", "Justify", "Center Across Selection", "Distributed"};
    static const char *const vertical[] = {"Top", "Center", "Bottom", "Justify", "Distributed"};
    QString alignment = tr(horizontal[qBound(0, f.alignment, kAlignDistributed)]) + QStringLiteral(", ")
        + tr(vertical[qBound(0, f.vAlign, kVAlignDistributed)]);
    if (f.wrap) {
        alignment += tr(", Wrap Text");
    }
    QString font = (f.fontFamily.isEmpty() ? tr("Default") : f.fontFamily) + QLatin1Char(' ')
        + QString::number(f.fontSize > 0 ? f.fontSize : 11.0) + QStringLiteral(", ")
        + (f.fg.has_value() ? hexOf(*f.fg) : tr("Automatic"));
    if (f.bold) {
        font += tr(", Bold");
    }
    if (f.italic) {
        font += tr(", Italic");
    }
    QStringList sides;
    for (const auto &[label, edge] : {std::pair{tr("Left"), f.borders.left}, std::pair{tr("Right"), f.borders.right},
                                      std::pair{tr("Top"), f.borders.top}, std::pair{tr("Bottom"), f.borders.bottom}}) {
        if (edge.visible()) {
            sides.append(label);
        }
    }
    const QString border = sides.isEmpty() ? tr("No Borders") : sides.join(QStringLiteral(", "));
    const QString fill = f.gradient ? tr("Gradient") : f.bg.has_value() ? (f.pattern == FillPattern::Solid ? tr("Solid ") : tr("Pattern ")) + hexOf(*f.bg) : tr("No Shading");
    const QString protection = (f.locked ? tr("Locked") : tr("Unlocked")) + (f.hiddenFormula ? tr(", Hidden") : QString());
    const QStringList texts{describeNumber(f), alignment, font, border, fill, protection};
    QVariantList groups;
    for (int g = 0; g < kStyleGroupCount; ++g) {
        groups.append(QVariantMap{{QStringLiteral("label"), styleGroupName(StyleGroup(g))}, {QStringLiteral("text"), texts.at(g)}});
    }
    return QVariantMap{{QStringLiteral("name"), m_draft.name},
                       {QStringLiteral("original"), m_original},
                       {QStringLiteral("includes"), includes},
                       {QStringLiteral("groups"), groups},
                       {QStringLiteral("builtin"), m_draft.isBuiltin()}};
}

QString CalcCellStyles::save(const QString &name, const QVariantList &includes)
{
    SpreadsheetDocument *doc = m_host->m_document;
    Workbook &book = *doc->workbook();
    const QString trimmed = name.trimmed();
    StyleGroups mask = 0;
    for (int g = 0; g < kStyleGroupCount && g < includes.size(); ++g) {
        if (includes.at(g).toBool()) {
            mask |= groupBit(StyleGroup(g));
        }
    }
    const auto before = doc->snapshotNow();
    NamedStyle style = m_draft;
    style.includes = mask;
    if (m_original.isEmpty()) {
        if (const QString problem = namedStyleNameProblem(book, trimmed); !problem.isEmpty()) {
            return problem;
        }
        style.name = trimmed;
        const qint32 index = addNamedStyle(book, style);
        // The new style is applied to the selection, as Excel's New Cell Style does.
        applyNamedStyleToRange(book, doc->activeSheet(), m_host->selection(), m_host->formatCells()->lineKind(), index);
        doc->commitSnapshotStep(*before, tr("New cell style"));
    } else {
        // A built-in keeps its name; a style of the user's own may be renamed. The checks come
        // before anything changes, so a refusal leaves the workbook as it was.
        const qint32 stored = namedStyleIndex(book, m_original);
        const bool builtin = stored >= 0 ? book.formats.namedStyles.at(stored).isBuiltin() : true;
        if (stored < 0 && !builtin) {
            return tr("There is no style called “%1”.").arg(m_original);
        }
        if (!builtin) {
            if (const QString problem = namedStyleNameProblem(book, trimmed, stored); !problem.isEmpty()) {
                return problem;
            }
        }
        const qint32 index = ensureNamedStyle(book, m_original);
        if (index < 0) {
            return tr("There is no style called “%1”.").arg(m_original);
        }
        style.name = builtin ? book.formats.namedStyles.at(index).name : trimmed;
        modifyNamedStyle(book, index, style);
        doc->commitSnapshotStep(*before, tr("Modify cell style"));
    }
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
    return {};
}

QString CalcCellStyles::duplicate(const QString &name)
{
    SpreadsheetDocument *doc = m_host->m_document;
    Workbook &book = *doc->workbook();
    const auto before = doc->snapshotNow();
    const qint32 index = ensureNamedStyle(book, name);
    if (index < 0) {
        return {};
    }
    QString copy;
    for (int n = 2;; ++n) {
        copy = tr("%1 %2").arg(name).arg(n);
        if (namedStyleNameProblem(book, copy).isEmpty()) {
            break;
        }
    }
    duplicateNamedStyle(book, index, copy);
    doc->commitSnapshotStep(*before, tr("Duplicate cell style"));
    return copy;
}

bool CalcCellStyles::remove(const QString &name)
{
    SpreadsheetDocument *doc = m_host->m_document;
    Workbook &book = *doc->workbook();
    const qint32 index = namedStyleIndex(book, name);
    if (index <= 0) {
        return false; // Normal stays, and a built-in the workbook does not hold is nothing to delete
    }
    const auto before = doc->snapshotNow();
    deleteNamedStyle(book, index);
    doc->commitSnapshotStep(*before, tr("Delete cell style"));
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
    return true;
}

QVariantMap CalcCellStyles::merge(const QString &path, bool replace)
{
    SpreadsheetDocument *doc = m_host->m_document;
    Workbook other;
    QString error;
    if (!IO::readXlsxFile(path, &other, &error)) {
        return QVariantMap{{QStringLiteral("merged"), 0},
                           {QStringLiteral("error"), tr("Cannot read the styles of %1: %2").arg(QFileInfo(path).fileName(), error)}};
    }
    const auto before = doc->snapshotNow();
    const int merged = mergeNamedStyles(*doc->workbook(), other, replace);
    if (merged > 0) {
        doc->commitSnapshotStep(*before, tr("Merge styles"));
        m_host->refreshGrid();
        m_host->syncFromCursor();
        emit m_host->cursorChanged();
    }
    return QVariantMap{{QStringLiteral("merged"), merged}, {QStringLiteral("error"), QString()}};
}

} // namespace QindaOffice::Apps::QindaCalc
