// SPDX-License-Identifier: GPL-3.0-or-later
#include "workbook.h"
#include "number_format.h"
#include "row_visibility.h"
#include "formula_names.h"

namespace QindaOffice::Calc {

Workbook::Workbook()
{
    // Style id 0 is the implicit default style so user styles start at 1;
    // the io bridge and the view treat 0 as "no explicit style".
    m_styles.append(CellStyle{});
    m_styleIndex.insert(styleHash(m_styles.first()), 0);
}

void Workbook::recordRangeEdit(const RangeRevisionEdit &edit)
{
    const qint32 source = std::visit([](const auto &e) { return e.sheet; }, edit);
    qint32 target = source;
    if (const auto *move = std::get_if<CellMove>(&edit); move && move->targetSheet >= 0) target = move->targetSheet;
    m_rangeRevision = nextRangeRevision(m_rangeRevision, edit, sheetAt(source).identity(), sheetAt(target).identity());
}

QString Workbook::sheetName(qint32 index) const
{
    if (index >= kExternalSheetBase) {
        return externalSheetName(index); // M103: empty for a sheet with no cache
    }
    return index >= 0 && index < qint32(m_sheets.size()) ? m_sheets.at(size_t(index))->name() : QString();
}

qint32 Workbook::sheetIndex(const QString &name) const
{
    return m_sheetIndex.value(name, -1);
}

Sheet &Workbook::addSheet(const QString &name)
{
    auto sheet = std::make_unique<Sheet>(name);
    Sheet &ref = *sheet;
    m_sheetIndex.insert(name, qint32(m_sheets.size()));
    m_sheets.push_back(std::move(sheet));
    return ref;
}

Sheet &Workbook::insertSheet(qint32 index, const QString &name)
{
    const qint32 at = qBound(qint32(0), index, qint32(m_sheets.size()));
    auto sheet = std::make_unique<Sheet>(name);
    Sheet &ref = *sheet;
    m_sheets.insert(m_sheets.begin() + at, std::move(sheet));
    rebuildSheetIndex();
    return ref;
}

bool Workbook::removeSheetAt(qint32 index)
{
    // A workbook always has a sheet: removing the last one would leave the
    // view with nothing to show and every address unresolvable.
    if (index < 0 || index >= qint32(m_sheets.size()) || m_sheets.size() <= 1) {
        return false;
    }
    m_sheets.erase(m_sheets.begin() + index);
    rebuildSheetIndex();
    return true;
}

bool Workbook::renameSheetAt(qint32 index, const QString &name)
{
    if (index < 0 || index >= qint32(m_sheets.size()) || name.isEmpty()) {
        return false;
    }
    const qint32 clash = sheetIndex(name);
    if (clash >= 0 && clash != index) {
        return false; // sheet names are the addressing identity; keep unique
    }
    m_sheets.at(size_t(index))->setName(name);
    rebuildSheetIndex();
    return true;
}

bool Workbook::moveSheetTo(qint32 from, qint32 to)
{
    const qint32 count = qint32(m_sheets.size());
    if (from < 0 || from >= count || to < 0 || to >= count || from == to) {
        return false;
    }
    auto moved = std::move(m_sheets.at(size_t(from)));
    m_sheets.erase(m_sheets.begin() + from);
    m_sheets.insert(m_sheets.begin() + to, std::move(moved));
    rebuildSheetIndex();
    return true;
}

void Workbook::rebuildSheetIndex()
{
    m_sheetIndex.clear();
    for (size_t i = 0; i < m_sheets.size(); ++i) {
        m_sheetIndex.insert(m_sheets.at(i)->name(), qint32(i));
    }
}

bool Workbook::removeName(const QString &name)
{
    const QString spelled = m_nameSpelling.take(name.toUpper());
    return !spelled.isEmpty() && m_names.remove(spelled) > 0;
}

void Workbook::reindexAll()
{
    // Cells moved (an insert, a sort, a sheet removed): spilled values sit
    // where their anchors used to be. Drop them all; the recalculation
    // below spills every anchor afresh.
    resetSpills();
    m_dependencies.clear();
    m_stale.clear(); // everything is calculated below; sheet indices may have moved (M104)
    m_cycleCells.clear();
    QSet<CellKey> all;
    for (qint32 s = 0; s < qint32(m_sheets.size()); ++s) {
        Sheet &sheet = *m_sheets.at(size_t(s));
        for (const auto &[packed, cell] : sheet.cells().asKeyValueRange()) {
            if (!cell.ast) {
                continue;
            }
            const CellAddr addr{qint32(packed & 0xffffffffu), qint32(packed >> 32)};
            const CellKey key(s, addr.row, addr.col);
            EvalContext ctx{this, s, addr};
            m_dependencies.updateCell(key, collectTargets(cell.ast, ctx));
            if (cell.isVolatile) {
                m_dependencies.addVolatile(key);
            }
            all.insert(key);
        }
    }
    recalc(all);
}

Sheet &Workbook::sheetAt(qint32 index)
{
    return *m_sheets.at(size_t(index));
}

const Sheet &Workbook::sheetAt(qint32 index) const
{
    return *m_sheets.at(size_t(index));
}

Value Workbook::parseLiteral(const QString &input, bool *isFormula, NodePtr *ast,
                             QString *formulaText)
{
    *isFormula = false;
    ast->reset();
    if (input.startsWith(QLatin1Char('='))) {
        *isFormula = true;
        *formulaText = input.mid(1);
        ParseResult parsed = parseFormula(*formulaText);
        if (!parsed.error.isEmpty() || !parsed.root) {
            // Unparseable formulas stay visible as text (fail honestly).
            *isFormula = false;
            ast->reset();
            return input;
        }
        *ast = parsed.root;
        return Value();
    }
    if (input.startsWith(QLatin1Char('\''))) {
        return input.mid(1);
    }
    if (input.compare(QLatin1String("TRUE"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    if (input.compare(QLatin1String("FALSE"), Qt::CaseInsensitive) == 0) {
        return false;
    }
    if (input.endsWith(QLatin1Char('%'))) {
        bool ok = false;
        const double pct = input.left(input.size() - 1).toDouble(&ok);
        if (ok) {
            return pct / 100.0;
        }
    }
    bool ok = false;
    const double num = input.toDouble(&ok);
    if (ok && !input.isEmpty()) {
        return num;
    }
    static const QStringList kDatePatterns = {
        QStringLiteral("yyyy-MM-dd"), QStringLiteral("yyyy/MM/dd"),
    };
    for (const QString &pattern : kDatePatterns) {
        const QDate date = QDate::fromString(input, pattern);
        if (date.isValid()) {
            return serialFromDate(date);
        }
    }
    return input;
}

bool Workbook::setCellInput(qint32 sheet, const CellAddr &addr, const QString &input)
{
    bool isFormula = false;
    NodePtr ast;
    QString formulaText;
    const Value literal = parseLiteral(input, &isFormula, &ast, &formulaText);
    if (isFormula && ast) {
        // Every typed formula is a dynamic-array formula, as in Excel 365:
        // an array result spills (M66, D-075).
        installFormula(sheet, addr, ast, formulaText, true);
        return true;
    }
    setCellValue(sheet, addr, literal);
    return true;
}

void Workbook::setCellValue(qint32 sheet, const CellAddr &addr, const Value &value)
{
    // Literal: drop any formula state and dependency edges. Typing into a
    // spilled cell makes it the user's (its anchor then shows #SPILL!); an
    // array formula's anchor lets go of its block first (M69).
    QSet<CellKey> changed;
    releaseArrayBlock(sheet, addr, &changed);
    Cell &cell = sheetAt(sheet).ensureCell(addr);
    cell.rich.reset(); // retyping a cell replaces its runs (M99)
    cell.formula.clear();
    cell.ast.reset();
    cell.isVolatile = false;
    cell.dynamicArray = false;
    cell.arrayRange = {};
    claimCell(cell);
    cell.value = value;
    if (!m_calc.fullPrecision) {
        // Set precision as displayed (M104): a number is kept as its cell's format shows it.
        if (auto *number = std::get_if<double>(&cell.value)) {
            if (const CellStyle *cellStyle = style(sheetAt(sheet).styleIdAt(addr))) {
                *number = NumberFormat(cellStyle->numberFormat).roundedToDisplay(*number);
            }
        }
    }
    m_dependencies.updateCell(CellKey(sheet, addr.row, addr.col), {});
    changed.insert(CellKey(sheet, addr.row, addr.col));
    editedCells(changed);
}

void Workbook::installFormula(qint32 sheet, const CellAddr &addr, const NodePtr &ast,
                              const QString &formula)
{
    installFormula(sheet, addr, ast, formula, false);
}

void Workbook::installFormula(qint32 sheet, const CellAddr &addr, const NodePtr &typed,
                              const QString &typedText, bool dynamicArray)
{
    // M103 (D-119): a typed [Book2.xlsx]Sheet1!A1 is the link's number from
    // here on, and a 3-D span has its first sheet first.
    const NodePtr ast = resolveExternalBooks(*this, typed);
    const QString formula = ast == typed ? typedText : nodeText(ast);
    QSet<CellKey> released;
    releaseArrayBlock(sheet, addr, &released); // before ensureCell: it may rehash
    Cell &cell = sheetAt(sheet).ensureCell(addr);
    cell.rich.reset();
    cell.formula = formula;
    cell.ast = ast;
    cell.isVolatile = formulaIsVolatile(ast); // M114: volatile UDFs too
    cell.dynamicArray = dynamicArray;
    cell.arrayRange = {};
    claimCell(cell);
    const CellKey key(sheet, addr.row, addr.col);
    EvalContext ctx{this, sheet, addr};
    // AGENT-GUARD: addVolatile must come after updateCell — updateCell calls
    // removeCell, which clears the volatile registration. Missing this made
    // TODAY()/NOW()/RAND() go stale on every edit (they were only re-registered
    // by the app's undo path).
    m_dependencies.updateCell(key, collectTargets(ast, ctx));
    if (cell.isVolatile) {
        m_dependencies.addVolatile(key);
    }
    released.insert(key);
    editedCells(released);
}

Value Workbook::inputValue(const QString &input)
{
    bool formula = false;
    NodePtr ast;
    QString text;
    return parseLiteral(input, &formula, &ast, &text);
}

void Workbook::editedCells(const QSet<CellKey> &edited)
{
    if (m_bulkLoading) {
        return;
    }
    if (m_batchDepth > 0) {
        m_batchEdited |= edited;
        return;
    }
    applyEdit(edited);
}

// An edit under the workbook's calculation mode (M104, D-121): automatic
// calculates what it reaches; automatic except for data tables leaves the
// tables; manual calculates the formulas just written and leaves what reads
// them stale (needsCalculation) until Calculate Now.
void Workbook::applyEdit(const QSet<CellKey> &edited)
{
    switch (m_calc.mode) {
    case CalcSettings::Mode::Automatic:
        recalc(edited);
        return;
    case CalcSettings::Mode::AutomaticExceptTables: {
        m_condCache.clear();
        QSet<CellKey> spillChanged;
        recalcPass(edited, true, &spillChanged);
        finishCalculation(std::move(spillChanged), false);
        return;
    }
    case CalcSettings::Mode::Manual:
        break;
    }
    m_condCache.clear();
    QSet<CellKey> written;
    for (const CellKey &key : edited) {
        const Cell *cell = sheetAt(key.sheet()).cellAt({key.row(), key.col()});
        if (cell != nullptr && cell->ast) {
            written.insert(key);
        }
    }
    QSet<CellKey> spillChanged;
    evaluateDirty(written, &spillChanged);
    QSet<CellKey> stale = m_dependencies.dependentsOf(edited);
    stale |= m_dependencies.dependentsOf(spillChanged);
    m_stale |= stale;
    for (const CellKey &key : edited) {
        m_stale.remove(key); // a literal is its own value; a formula was just calculated
    }
}

void Workbook::endBatch()
{
    if (m_batchDepth > 0 && --m_batchDepth == 0 && !m_batchEdited.isEmpty()) {
        const QSet<CellKey> edited = std::move(m_batchEdited);
        m_batchEdited.clear();
        applyEdit(edited);
    }
}

void Workbook::endBulkLoad()
{
    if (m_bulkLoading > 0) --m_bulkLoading;
    if (m_bulkLoading > 0) return;
    // AGENT-GUARD (M61, D-069): rebuild the dependency index, not just the
    // values. A formula installed during the load resolved its sheet
    // references against the sheets that existed THEN — Summary reading
    // Detail, which is read later, recorded no edge at all — so recalcAll
    // over that index ordered such cells by hash order: a real workbook
    // opened with a different set of #DIV/0! cells on every run, and editing
    // Detail afterwards never reached Summary.
    reindexAll();
}

void Workbook::recalc(const QSet<CellKey> &edited)
{
    // Values the conditional formats measure against are moving; drop
    // their statistics.
    m_condCache.clear();
    QSet<CellKey> spillChanged;
    recalcPass(edited, true, &spillChanged);
    // The spill rounds, the visibility totals and the data tables are the
    // tail of every calculation (calc_iterate.cpp, M104).
    finishCalculation(std::move(spillChanged), true);
}

void Workbook::recalcAll()
{
    resetSpills(); // every anchor is recalculated below and spills afresh
    m_stale.clear();
    m_cycleCells.clear();
    QSet<CellKey> all;
    for (qint32 s = 0; s < qint32(m_sheets.size()); ++s) {
        const Sheet &sheet = *m_sheets.at(size_t(s));
        for (const auto &[key, cell] : sheet.cells().asKeyValueRange()) {
            if (cell.ast) {
                // AGENT-GUARD: CellAddr::key() packs COL in the high dword
                // and ROW in the low one. This used to read them the other
                // way round, so every formula cell off the diagonal was
                // marked dirty at a transposed address that holds no cell —
                // recalcAll() then skipped it, which is exactly the stale
                // forward cross-sheet reference it exists to fix.
                all.insert(CellKey(s, qint32(key & 0xffffffffu), qint32(key >> 32)));
            }
        }
    }
    recalc(all);
}

void Workbook::defineName(const QString &name, const RangeRef &typed)
{
    // A name for [Book2.xlsx]Sheet1!$A$1 holds the link's number (M103).
    const NodePtr resolved = resolveExternalBooks(*this, Node::makeRef(typed));
    const RangeRef &target = resolved->kind == Node::Kind::Ref ? resolved->ref : typed;
    removeName(name); // a redefinition may change the spelling's case
    m_names.insert(name, target);
    m_nameSpelling.insert(name.toUpper(), name);
}

void Workbook::setDefinedNames(QList<DefinedName> names)
{
    m_definedIndex.clear();
    for (qsizetype i = 0; i < names.size(); ++i) {
        DefinedName &entry = names[i];
        if (!entry.ast && !entry.formula.isEmpty()) {
            const ParseResult parsed = parseFormula(entry.formula);
            if (parsed.error.isEmpty()) {
                entry.ast = parsed.root;
            }
        }
        m_definedIndex[entry.name.toUpper()].append(i);
    }
    m_definedNames = std::move(names);
}

NodePtr Workbook::nameFormula(const QString &name, qint32 sheet) const
{
    if (const auto qualified = splitLocalName(name)) {
        const auto scope = sheetIndex(qualified->sheet);
        if (scope < 0) return Node::makeError(Err::Ref);
        const auto body = nameFormula(qualified->name, scope);
        if (body) return qualifyFormulaContext(*this, body, scope, true);
        if (auto ref = namedRange(qualified->name)) {
            if (ref->sheet.isEmpty()) ref->sheet = quotedSheetName(sheetName(scope));
            return Node::makeRef(*ref);
        }
        return Node::makeError(Err::Name);
    }
    const auto found = m_definedIndex.constFind(name.toUpper());
    if (found == m_definedIndex.constEnd()) {
        return {};
    }
    // Excel's precedence: the name scoped to the sheet the formula lives on
    // hides a workbook-wide one of the same name.
    const auto bodyOf = [](const DefinedName &entry) {
        return entry.ast ? entry.ast : Node::makeError(Err::Name);
    };
    for (const qsizetype index : found.value()) {
        if (m_definedNames.at(index).sheet == sheet) {
            return bodyOf(m_definedNames.at(index));
        }
    }
    if (m_nameSpelling.contains(name.toUpper())) {
        return {}; // a plain workbook range: namedRange() answers
    }
    for (const qsizetype index : found.value()) {
        if (m_definedNames.at(index).sheet < 0) {
            return bodyOf(m_definedNames.at(index));
        }
    }
    return {};
}

QString Workbook::cellFormula(qint32 sheet, qint32 row, qint32 col) const
{
    if (sheet < 0 || sheet >= qint32(m_sheets.size())) {
        return {};
    }
    const Cell *cell = m_sheets.at(size_t(sheet))->cellAt({row, col});
    // FORMULATEXT shows another workbook as the formula bar does (M103).
    return cell != nullptr && cell->ast ? externalFormulaForDisplay(*this, cell->formula) : QString();
}

CellFacts Workbook::cellFacts(qint32 sheet, qint32 row, qint32 col) const
{
    CellFacts facts;
    if (sheet < 0 || sheet >= qint32(m_sheets.size()) || row < 0 || col < 0) {
        return facts;
    }
    const Sheet &s = *m_sheets.at(size_t(sheet));
    if (const CellStyle *cellStyle = style(s.styleIdAt({row, col}))) {
        facts.numberFormat = cellStyle->numberFormat;
        facts.locked = cellStyle->locked;
        facts.alignment = cellStyle->alignment;
    }
    facts.columnWidthPx = s.columnWidth(col);
    facts.defaultColumnWidth = !s.columnWidths().contains(col);
    return facts;
}

std::optional<RangeRef> Workbook::namedRange(const QString &name) const
{
    const auto it = m_names.constFind(m_nameSpelling.value(name.toUpper()));
    if (it != m_names.constEnd()) {
        return it.value();
    }
    return std::nullopt;
}

bool Workbook::isCellLocked(qint32 sheet, const CellAddr &addr) const
{
    if (sheet < 0 || sheet >= qint32(m_sheets.size()) || !m_sheets.at(size_t(sheet))->protection().enabled) {
        return false;
    }
    const CellStyle *cellStyle = style(m_sheets.at(size_t(sheet))->styleIdAt(addr));
    return cellStyle == nullptr || cellStyle->locked;
}

bool Workbook::isFormulaHidden(qint32 sheet, const CellAddr &addr) const
{
    if (sheet < 0 || sheet >= qint32(m_sheets.size()) || !m_sheets.at(size_t(sheet))->protection().enabled) {
        return false;
    }
    const CellStyle *cellStyle = style(m_sheets.at(size_t(sheet))->styleIdAt(addr));
    return cellStyle != nullptr && cellStyle->hiddenFormula;
}

Value Workbook::cellValue(qint32 sheet, qint32 row, qint32 col) const
{
    if (sheet >= kExternalSheetBase) {
        return externalCellValue(sheet, row, col); // another workbook's cache (M103)
    }
    if (sheet < 0 || sheet >= qint32(m_sheets.size()) || row < 0 || col < 0) {
        return Err::Ref;
    }
    const Cell *cell = m_sheets.at(size_t(sheet))->cellAt({row, col});
    return cell != nullptr ? cell->value : Value(std::monostate{});
}

CondFormat Workbook::condFormatFor(qint32 sheet, const CellAddr &addr) const
{
    if (sheet < 0 || sheet >= qint32(m_sheets.size())) {
        return {};
    }
    return condFormatForHost(m_sheets.at(size_t(sheet))->condFormats(), sheet, addr, *this,
                             m_condCache);
}

QVector<QPair<CellAddr, Value>> Workbook::nonBlankCellsIn(qint32 sheet, const CellRange &range) const
{
    QVector<QPair<CellAddr, Value>> out;
    if (sheet >= kExternalSheetBase) {
        return externalCellsIn(sheet, range); // M103
    }
    if (sheet < 0 || sheet >= qint32(m_sheets.size()) || !range.isValid()) {
        return out;
    }
    const QHash<quint64, Cell> &cells = m_sheets.at(size_t(sheet))->cells();
    // Iterate the hash once when the range is large; direct lookups when small.
    const qint64 count = range.cellCount();
    if (count < 4096) {
        for (qint32 r = range.topLeft.row; r <= range.bottomRight.row; ++r) {
            for (qint32 c = range.topLeft.col; c <= range.bottomRight.col; ++c) {
                const Cell *cell = m_sheets.at(size_t(sheet))->cellAt({r, c});
                if (cell != nullptr && !isBlank(cell->value)) {
                    out.append({{r, c}, cell->value});
                }
            }
        }
        return out;
    }
    for (auto it = cells.constBegin(); it != cells.constEnd(); ++it) {
        const quint64 key = it.key();
        const CellAddr addr{qint32(key & 0xffffffffu), qint32(key >> 32)};
        if (range.contains(addr) && !isBlank(it.value().value)) {
            out.append({addr, it.value().value});
        }
    }
    return out;
}

} // namespace QindaOffice::Calc
