// SPDX-License-Identifier: GPL-3.0-or-later
// Format as Table and the table styles (calc_table_styles.h, M107, D-124).

#include "calc_table_styles.h"

#include "calc_format_internal.h"
#include "calc_host.h"
#include "standard_actions.h"

#include "sheet.h"
#include "table_options.h"
#include "theme_colors.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace FormatCells;
using Quick::ActionEntry;
using Quick::MenuNode;

namespace {

struct OptionAction {
    const char *id;
    const char *key;
    const char *label;
    TableOption option;
};

const OptionAction kOptions[] = {
    {"calcTableHeaderRowAction", "headerRow", QT_TR_NOOP("&Header Row"), TableOption::HeaderRow},
    {"calcTableFirstColumnAction", "firstColumn", QT_TR_NOOP("&First Column"), TableOption::FirstColumn},
    {"calcTableLastColumnAction", "lastColumn", QT_TR_NOOP("&Last Column"), TableOption::LastColumn},
    {"calcTableBandedRowsAction", "bandedRows", QT_TR_NOOP("Banded &Rows"), TableOption::BandedRows},
    {"calcTableBandedColumnsAction", "bandedColumns", QT_TR_NOOP("Banded &Columns"), TableOption::BandedColumns},
    {"calcTableFilterButtonAction", "filterButton", QT_TR_NOOP("Filter &Button"), TableOption::FilterButton},
};

QString hex(const std::optional<StyleColor> &color)
{
    return color.has_value() ? hexOf(*color) : QString();
}

QVariantMap lineOf(const std::optional<BorderEdge> &edge)
{
    return QVariantMap{{QStringLiteral("style"), edge.has_value() ? int(edge->style) : 0},
                       {QStringLiteral("color"), edge.has_value() && edge->color.has_value() ? hexOf(*edge->color) : QStringLiteral("#000000")}};
}

QVariantMap cellOf(const ElementFormat &f)
{
    return QVariantMap{{QStringLiteral("fill"), hex(f.fill)},          {QStringLiteral("ink"), hex(f.fontColor)},
                       {QStringLiteral("bold"), f.bold.value_or(false)}, {QStringLiteral("italic"), f.italic.value_or(false)},
                       {QStringLiteral("left"), lineOf(f.left)},       {QStringLiteral("right"), lineOf(f.right)},
                       {QStringLiteral("top"), lineOf(f.top)},         {QStringLiteral("bottom"), lineOf(f.bottom)}};
}

QVariant tri(const std::optional<bool> &value)
{
    return value.has_value() ? QVariant(*value) : QVariant();
}

QVariantMap elementMap(const ElementFormat &f)
{
    return QVariantMap{{QStringLiteral("bold"), tri(f.bold)},
                       {QStringLiteral("italic"), tri(f.italic)},
                       {QStringLiteral("strike"), tri(f.strikeout)},
                       {QStringLiteral("fontColor"), colorMap(f.fontColor)},
                       {QStringLiteral("fill"), colorMap(f.fill)},
                       {QStringLiteral("left"), f.left ? edgeMap(*f.left) : QVariantMap()},
                       {QStringLiteral("right"), f.right ? edgeMap(*f.right) : QVariantMap()},
                       {QStringLiteral("top"), f.top ? edgeMap(*f.top) : QVariantMap()},
                       {QStringLiteral("bottom"), f.bottom ? edgeMap(*f.bottom) : QVariantMap()},
                       {QStringLiteral("vertical"), f.vertical ? edgeMap(*f.vertical) : QVariantMap()},
                       {QStringLiteral("horizontal"), f.horizontal ? edgeMap(*f.horizontal) : QVariantMap()},
                       {QStringLiteral("stripeSize"), f.stripeSize}};
}

std::optional<BorderEdge> edgeOrNone(const QVariant &value, const QVector<Rgb> &palette)
{
    const QVariantMap map = value.toMap();
    if (map.isEmpty()) {
        return std::nullopt;
    }
    const BorderEdge edge = edgeFrom(map, palette);
    return edge.visible() ? std::optional<BorderEdge>(edge) : std::nullopt;
}

} // namespace

CalcTableStyles::CalcTableStyles(CalcHost *host)
    : QObject(host)
    , m_host(host)
{
}

void CalcTableStyles::createActions(Quick::ActionModel *model)
{
    connect(model->add(QStringLiteral("calcTableStylesAction"), tr("Format as &Table…"), {}, QStringLiteral("grid-3x3")),
            &ActionEntry::triggered, this, [this] { emit galleryRequested(); });
    connect(model->add(QStringLiteral("calcNewTableStyleAction"), tr("New Table &Style…"), {}, QStringLiteral("plus")), &ActionEntry::triggered,
            this, [this] { emit dialogRequested(QString()); });
    connect(model->add(QStringLiteral("calcClearTableStyleAction"), tr("C&lear Table Style"), {}, QStringLiteral("eraser")),
            &ActionEntry::triggered, this, [this] { static_cast<void>(clear()); });
    for (const OptionAction &option : kOptions) {
        ActionEntry *entry = model->add(QString::fromLatin1(option.id), tr(option.label));
        entry->setCheckable(true);
        connect(entry, &ActionEntry::toggled, this, [this, key = QString::fromLatin1(option.key)](bool on) {
            if (!m_host->m_syncing) {
                static_cast<void>(setOption(key, on));
            }
        });
    }
}

void CalcTableStyles::insertMenus(Quick::MenuTree *tree)
{
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    // One entry for the gallery (menu budget, see CalcFormatCells::insertMenus); the Table Style Options
    // are ribbon-only toggles (Table Design), ActionModel entries all the same.
    tree->insertInto(QStringLiteral("calcFormatMenu"), QStringLiteral("calcBordersMenu"), a("calcTableStylesAction"));
}

int CalcTableStyles::tableIndexAtCursor() const
{
    const QList<TableSpec> &tables = m_host->sheet().tables();
    for (qsizetype i = 0; i < tables.size(); ++i) {
        if (tables.at(i).range.contains(m_host->cursor())) {
            return int(i);
        }
    }
    return -1;
}

void CalcTableStyles::sync(Quick::ActionModel *model)
{
    const int index = tableIndexAtCursor();
    const TableSpec *table = index >= 0 ? &m_host->sheet().tables().at(index) : nullptr;
    for (const OptionAction &option : kOptions) {
        model->setEnabled(QString::fromLatin1(option.id), table != nullptr);
        model->setChecked(QString::fromLatin1(option.id), table != nullptr && tableOptionIsOn(*table, option.option));
    }
    model->setEnabled(QStringLiteral("calcClearTableStyleAction"), table != nullptr);
}

QVariantList CalcTableStyles::previewCells(const TableStyleDef &style) const
{
    TableSpec table;
    table.range = {{0, 0}, {4, 3}};
    table.headerRow = true;
    table.rowStripes = true;
    QVariantList cells;
    for (qint32 row = 0; row < 5; ++row) {
        for (qint32 col = 0; col < 4; ++col) {
            cells.append(cellOf(resolveTableCell(style, table, row, col)));
        }
    }
    return cells;
}

QVariantList CalcTableStyles::gallery() const
{
    const Workbook &book = *m_host->m_document->workbook();
    const int index = tableIndexAtCursor();
    const QString current = index >= 0 ? m_host->sheet().tables().at(index).styleName : QString();
    const QVector<Rgb> palette = themePalette(book.source.themeXml);
    const auto item = [&](const TableStyleDef &style, const QString &label) {
        return QVariantMap{{QStringLiteral("id"), style.name},
                           {QStringLiteral("label"), label},
                           {QStringLiteral("current"), style.name.compare(current, Qt::CaseInsensitive) == 0},
                           {QStringLiteral("cells"), previewCells(style)}};
    };
    QVariantList sections;
    QVariantList custom;
    for (const TableStyleDef &style : book.formats.tableStyles.custom) {
        if (style.forTable) {
            custom.append(item(style, style.name));
        }
    }
    if (!custom.isEmpty()) {
        sections.append(QVariantMap{{QStringLiteral("id"), QStringLiteral("Custom")}, {QStringLiteral("label"), tr("Custom")}, {QStringLiteral("items"), custom}});
    }
    for (const QString &family : {QStringLiteral("Light"), QStringLiteral("Medium"), QStringLiteral("Dark")}) {
        QVariantList items;
        for (const QString &name : builtinTableStyleNames()) {
            if (name.startsWith(QLatin1String("TableStyle") + family)) {
                if (const auto style = builtinTableStyle(name, palette)) {
                    items.append(item(*style, tableStyleDisplayName(name)));
                }
            }
        }
        sections.append(QVariantMap{{QStringLiteral("id"), family}, {QStringLiteral("label"), tableStyleFamily(items.isEmpty() ? QString() : QStringLiteral("TableStyle") + family + QLatin1Char('1'))},
                                    {QStringLiteral("items"), items}});
    }
    return sections;
}

QString CalcTableStyles::apply(const QString &name)
{
    SpreadsheetDocument *doc = m_host->m_document;
    Workbook &book = *doc->workbook();
    const int index = tableIndexAtCursor();
    QString error;
    if (index >= 0) {
        const TableSpec table = m_host->sheet().tables().at(index);
        if (doc->refuseOnProtectedSheet(m_host->sheet().protection().formatCells, tr("format table cells"))) {
            return {};
        }
        const auto before = doc->snapshotNow();
        QList<TableSpec> tables = m_host->sheet().tables();
        tables[index].styleName = name;
        book.sheetAt(doc->activeSheet()).setTables(tables);
        doc->commitSnapshotStep(*before, tr("Table style"));
    } else {
        // Format as Table over the selection, or the block around the cursor.
        const CellRange range = m_host->blockAroundSelection();
        const Cell *cell = m_host->sheet().cellAt(m_host->cursor());
        if (range.cellCount() < 2 && (cell == nullptr || isBlank(cell->value))) {
            return tr("Select a cell in your data first.");
        }
        if (doc->refuseCellEdit(range)) {
            return {};
        }
        const auto before = doc->snapshotNow();
        if (!createStyledTable(book, doc->activeSheet(), range, name, &error)) {
            return error;
        }
        doc->commitSnapshotStep(*before, tr("Format as table"));
    }
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
    emit tableChanged();
    return {};
}

QString CalcTableStyles::clear()
{
    return tableIndexAtCursor() < 0 ? tr("Put the cursor in a table first.") : apply(QString());
}

QVariantMap CalcTableStyles::options() const
{
    const int index = tableIndexAtCursor();
    QVariantMap out{{QStringLiteral("inTable"), index >= 0}};
    if (index >= 0) {
        const TableSpec &table = m_host->sheet().tables().at(index);
        for (const OptionAction &option : kOptions) {
            out.insert(QString::fromLatin1(option.key), tableOptionIsOn(table, option.option));
        }
        out.insert(QStringLiteral("totalRow"), table.totalsRow);
        out.insert(QStringLiteral("style"), table.styleName);
    }
    return out;
}

QString CalcTableStyles::setOption(const QString &key, bool on)
{
    SpreadsheetDocument *doc = m_host->m_document;
    const int index = tableIndexAtCursor();
    if (index < 0) {
        return tr("Put the cursor in a table first.");
    }
    for (const OptionAction &option : kOptions) {
        if (key != QLatin1String(option.key)) {
            continue;
        }
        const TableSpec table = m_host->sheet().tables().at(index);
        if (doc->refuseOnProtectedSheet(m_host->sheet().protection().formatCells, tr("format table cells"))) {
            return {};
        }
        const auto before = doc->snapshotNow();
        QString error;
        if (!CalcEng::setTableOption(*doc->workbook(), doc->activeSheet(), index, option.option, on, &error)) {
            emit doc->editRefused(error);
            m_host->syncFromCursor();
            return error;
        }
        doc->commitSnapshotStep(*before, tr("Table style option"));
        m_host->refreshGrid();
        m_host->syncFromCursor();
        emit m_host->cursorChanged();
        emit tableChanged();
        return {};
    }
    return {};
}

QVariantMap CalcTableStyles::begin(const QString &name)
{
    const Workbook &book = *m_host->m_document->workbook();
    m_original = name;
    if (name.isEmpty()) {
        m_draft = TableStyleDef{};
        for (int n = 1;; ++n) {
            const QString candidate = tr("Table Style %1").arg(n);
            bool taken = false;
            for (const TableStyleDef &style : book.formats.tableStyles.custom) {
                taken = taken || style.name.compare(candidate, Qt::CaseInsensitive) == 0;
            }
            if (!taken) {
                m_draft.name = candidate;
                break;
            }
        }
        m_draft.forTable = true;
        m_draft.forPivot = false;
    } else {
        for (const TableStyleDef &style : book.formats.tableStyles.custom) {
            if (style.name.compare(name, Qt::CaseInsensitive) == 0) {
                m_draft = style;
            }
        }
    }
    QVariantList elements;
    for (int e = 0; e < kTableElementsOfTables; ++e) {
        const TableElement type = TableElement(e);
        const ElementFormat *f = m_draft.element(type);
        elements.append(QVariantMap{{QStringLiteral("type"), QString::fromLatin1(tableElementName(type))},
                                    {QStringLiteral("label"), tableElementLabel(type)},
                                    {QStringLiteral("set"), f != nullptr},
                                    {QStringLiteral("stripe"), type == TableElement::FirstRowStripe || type == TableElement::SecondRowStripe
                                         || type == TableElement::FirstColumnStripe || type == TableElement::SecondColumnStripe}});
    }
    return QVariantMap{{QStringLiteral("name"), m_draft.name},
                       {QStringLiteral("original"), m_original},
                       {QStringLiteral("makeDefault"), !name.isEmpty() && book.formats.tableStyles.defaultTable.compare(name, Qt::CaseInsensitive) == 0},
                       {QStringLiteral("elements"), elements}};
}

QVariantMap CalcTableStyles::element(const QString &type) const
{
    const auto which = tableElementFromName(type);
    const ElementFormat *f = which ? m_draft.element(*which) : nullptr;
    return elementMap(f != nullptr ? *f : ElementFormat{});
}

void CalcTableStyles::setElement(const QString &type, const QVariantMap &format)
{
    const auto which = tableElementFromName(type);
    if (!which) {
        return;
    }
    const QVector<Rgb> palette = paletteOf(*m_host->m_document->workbook());
    ElementFormat f;
    const ElementFormat *existing = m_draft.element(*which);
    if (existing != nullptr) {
        f.dxfId = existing->dxfId;
    }
    const auto flag = [&format](const char *key) -> std::optional<bool> {
        const QVariant value = format.value(QString::fromLatin1(key));
        return value.isValid() && !value.isNull() ? std::optional<bool>(value.toBool()) : std::nullopt;
    };
    f.bold = flag("bold");
    f.italic = flag("italic");
    f.strikeout = flag("strike");
    f.fontColor = colorFrom(format.value(QStringLiteral("fontColor")), palette);
    f.fill = colorFrom(format.value(QStringLiteral("fill")), palette);
    f.left = edgeOrNone(format.value(QStringLiteral("left")), palette);
    f.right = edgeOrNone(format.value(QStringLiteral("right")), palette);
    f.top = edgeOrNone(format.value(QStringLiteral("top")), palette);
    f.bottom = edgeOrNone(format.value(QStringLiteral("bottom")), palette);
    f.vertical = edgeOrNone(format.value(QStringLiteral("vertical")), palette);
    f.horizontal = edgeOrNone(format.value(QStringLiteral("horizontal")), palette);
    f.stripeSize = qBound(1, format.value(QStringLiteral("stripeSize"), 1).toInt(), 9);
    if (existing != nullptr) {
        f.extra = existing->extra;
    }
    m_draft.setElement(*which, f);
}

QVariantList CalcTableStyles::draftPreview() const
{
    return previewCells(m_draft);
}

QString CalcTableStyles::save(const QString &name, bool makeDefault)
{
    SpreadsheetDocument *doc = m_host->m_document;
    Workbook &book = *doc->workbook();
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return tr("Type a name for the table style.");
    }
    qsizetype originalIndex = -1;
    for (qsizetype i = 0; i < book.formats.tableStyles.custom.size(); ++i) {
        const QString existing = book.formats.tableStyles.custom.at(i).name;
        if (!m_original.isEmpty() && existing.compare(m_original, Qt::CaseInsensitive) == 0) {
            originalIndex = i;
        } else if (existing.compare(trimmed, Qt::CaseInsensitive) == 0) {
            return tr("A table style called “%1” already exists. Type a different name.").arg(trimmed);
        }
    }
    if (builtinTableStyleNames().contains(trimmed, Qt::CaseInsensitive) || tableStyleDisplayName(trimmed) != trimmed) {
        return tr("A table style called “%1” already exists. Type a different name.").arg(trimmed);
    }
    const auto before = doc->snapshotNow();
    TableStyleDef style = m_draft;
    style.name = trimmed;
    style.forTable = true;
    style.forPivot = false;
    if (originalIndex >= 0) {
        book.formats.tableStyles.custom[originalIndex] = style;
        if (m_original.compare(trimmed, Qt::CaseInsensitive) != 0) {
            // Renamed: the tables that used it and the default follow.
            for (qint32 s = 0; s < book.sheetCount(); ++s) {
                QList<TableSpec> tables = book.sheetAt(s).tables();
                for (TableSpec &table : tables) {
                    if (table.styleName.compare(m_original, Qt::CaseInsensitive) == 0) {
                        table.styleName = trimmed;
                    }
                }
                book.sheetAt(s).setTables(tables);
            }
            if (book.formats.tableStyles.defaultTable.compare(m_original, Qt::CaseInsensitive) == 0) {
                book.formats.tableStyles.defaultTable = trimmed;
            }
        }
    } else {
        book.formats.tableStyles.custom.append(style);
    }
    if (makeDefault) {
        book.formats.tableStyles.defaultTable = trimmed;
    }
    doc->commitSnapshotStep(*before, originalIndex >= 0 ? tr("Modify table style") : tr("New table style"));
    m_host->refreshGrid();
    emit tableChanged();
    return {};
}

QString CalcTableStyles::duplicate(const QString &name)
{
    SpreadsheetDocument *doc = m_host->m_document;
    Workbook &book = *doc->workbook();
    const auto source = findTableStyle(book, name);
    if (!source) {
        return {};
    }
    QString copy;
    for (int n = 2;; ++n) {
        copy = tr("%1 %2").arg(tableStyleDisplayName(name)).arg(n);
        bool taken = false;
        for (const TableStyleDef &style : book.formats.tableStyles.custom) {
            taken = taken || style.name.compare(copy, Qt::CaseInsensitive) == 0;
        }
        if (!taken) {
            break;
        }
    }
    const auto before = doc->snapshotNow();
    TableStyleDef style = *source;
    style.name = copy;
    for (auto &entry : style.elements) {
        entry.second.dxfId = -1; // a copy has dxfs of its own
    }
    book.formats.tableStyles.custom.append(style);
    doc->commitSnapshotStep(*before, tr("Duplicate table style"));
    return copy;
}

bool CalcTableStyles::remove(const QString &name)
{
    SpreadsheetDocument *doc = m_host->m_document;
    Workbook &book = *doc->workbook();
    for (qsizetype i = 0; i < book.formats.tableStyles.custom.size(); ++i) {
        if (book.formats.tableStyles.custom.at(i).name.compare(name, Qt::CaseInsensitive) != 0) {
            continue;
        }
        const auto before = doc->snapshotNow();
        book.formats.tableStyles.custom.removeAt(i);
        for (qint32 s = 0; s < book.sheetCount(); ++s) {
            QList<TableSpec> tables = book.sheetAt(s).tables();
            for (TableSpec &table : tables) {
                if (table.styleName.compare(name, Qt::CaseInsensitive) == 0) {
                    table.styleName.clear(); // a table whose style is gone has none
                }
            }
            book.sheetAt(s).setTables(tables);
        }
        if (book.formats.tableStyles.defaultTable.compare(name, Qt::CaseInsensitive) == 0) {
            book.formats.tableStyles.defaultTable = QStringLiteral("TableStyleMedium2");
        }
        doc->commitSnapshotStep(*before, tr("Delete table style"));
        m_host->refreshGrid();
        emit tableChanged();
        return true;
    }
    return false;
}

QString CalcTableStyles::defaultStyle() const
{
    return m_host->m_document->workbook()->formats.tableStyles.defaultTable;
}

} // namespace QindaOffice::Apps::QindaCalc
