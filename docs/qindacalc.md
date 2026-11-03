<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# QindaCalc: Solver, sparklines and everyday Excel tools

M90 / D-098 adds Data ▸ Solver, Insert ▸ Sparklines, contextual Sparkline
and Table Design commands, PivotTable calculated fields and date filters,
visibility-sensitive totals, kept-rule edits and printed legacy assets.

## Solver

Choose an objective (maximize, minimize or a target value), variable
cells, and <=, >=, =, integer, binary or all-different constraints. Simplex
LP checks linearity; GRG Nonlinear is a local bounded augmented-Lagrangian
search; Evolutionary uses differential evolution. Options include time,
iterations, precision, convergence, integer tolerance, non-negativity and
method settings. Work runs on a private worker workbook with progress and
Cancel. Keep or Restore decides the variable values; an Answer Report can
be inserted. Keeping the solution, model and report is one undo step.
Excel's hidden sheet-scoped `solver_*` names store the parameters.

The methods are independent implementations. Sampled linearity checks can
miss specially constructed nonlinear expressions; a local nonlinear result
is not a certificate of global optimality. Models are bounded by the
limits in `solver.h` and invalid references/protected cells are refused.

## Sparklines and table design

Line, Column and Win/Loss sparklines store ranges, point highlights,
markers, theme or explicit colours, individual/group/custom vertical
limits, date axes, RTL direction, gaps/zero/connect and hidden-data policy.
The Sparkline tab supports edit, group, ungroup and clear. Screen and paper
share the renderer. `x14:sparklineGroups` read and write through calc_io;
source and location ranges move with structural edits. Undo and recovery
carry complete groups.

Table Design renames tables and all structured references, defined names,
calculated columns and pivot sources that use them. Resize validates
headers, overlap, merges and arrays, preserves retained columns and fills
calculated columns into new rows. Turn off Total Row before changing the
row extent of a table with a totals row.

## Totals and PivotTables

SUBTOTAL always omits filtered rows and nested subtotal/aggregate calls;
101–111 also omit hidden rows. AGGREGATE options 0–7 control hidden rows,
errors and nesting. Materialized arrays have no row visibility metadata.
Hide, Show, outline and filter edits recalculate affected workbook results.

PivotTable Analyze ▸ Calculated Field adds or modifies formulas referring
to source fields (quote names containing spaces). Formulas evaluate on
field sums, so `Sales/Qty` in the grand total divides total sales by total
quantity. A change updates all pivots sharing the cache in one undo step.
Cell references, unknown fields, cycles and unsupported formula forms are
refused. Cache formulas survive refresh, Excel save and recovery. Calculated
items, OLAP and Data Model pivots remain outside this implementation.

The Filter dialog adds Date: between, before, after, this/last/next month,
quarter or year, and year to date. Imported date filters also include
individual months/quarters and today/yesterday/tomorrow/week rules. Dynamic
periods use the local calendar date when the pivot is recomputed. Existing
value and Top 10 filters remain available.

## Rules and printing

Conditional-formatting/data-validation ranges and modelled formulas move
with row and column changes; retained XML formulas now move as well.
Unparseable kept formulas remain intact and are flagged on save.

Header/footer `&G` renders embedded pictures referenced by legacyDrawingHF;
images stay in the retained package for lossless save/recovery. Only
embedded relationships are read. Page Setup's notes-at-end mode wraps and
paginates current note text. As-displayed mode renders visible legacy VML
notes; hover-only notes created here have no persistent displayed state.
Printed notes use VML anchors and box sizes; legacy images honour crop
fractions. Notes with no anchor fall back to the cell's right edge. Modern
threaded comment layouts remain open. First/even VML image variants require manual
Excel corpus comparison.

## M103 3-D and external references

M103 / D-119 adds 3-D references, links to other workbooks, and Data ▸
Queries & Connections ▸ Edit Links.

### 3-D references

`=SUM(Sheet1:Sheet3!A1)`, `=SUM(Sheet1:Sheet3!$A$1:B5)`,
`=SUM('Jan 2026:Dec 2026'!B2)` and whole rows or columns over a span work
in formulas and defined names. The two end sheets are stored by name and
the sheets between them are read from the workbook's order at evaluation, so
a sheet inserted, copied or moved between the ends joins the span, one moved
out leaves it, and moving an end sheet changes what it reaches (a moved end
that passes the other is written first sheet first).
Deleting an end sheet moves that end one sheet inward; a span left on one
sheet is that sheet's ordinary reference, and deleting every sheet of a span
gives `#REF!`. A rename rewrites the text (`'Q1 Data:Sheet3'!A1`: one pair
of quotes round both names when either needs them). Row and column edits on
any sheet leave a span alone: it names the same cells on every sheet it
reaches. Every sheet of the span is a dependency, so an edit on any of them
recalculates the sum.

Excel's functions that take 3-D references evaluate them: SUM, AVERAGE,
AVERAGEA, COUNT, COUNTA, MAX, MAXA, MIN, MINA, PRODUCT, STDEV, STDEVP,
STDEV.S, STDEV.P, STDEVA, STDEVPA, VAR, VARP, VAR.S, VAR.P, VARA, VARPA
(STDEVPA and VARPA are new here; the *A functions now read every argument).
In any other function — and as a bare `=Sheet1:Sheet3!A1`, in arithmetic or
in INDIRECT — the answer is `#VALUE!` (`#REF!` for INDIRECT), whichever
function it is. Microsoft's list above is what is followed: a function
outside it (MEDIAN, LARGE, …) refuses a span here.

Insert Sheet now adds the new sheet after the active one, as Excel's
new-sheet button does (with the last sheet active — the usual case — that is
still the end); Duplicate Sheet puts the copy after its source, and Move
Sheet Left / Right and dragging a tab move one. Any of these between the two
end sheets puts the sheet in the span. A sheet name cannot contain
`: \ / ? * [ ]` (Excel's rule, and a ':' would read as a span).

### Links to other workbooks

A file's `[1]Sheet1!A1`, `[1]Sheet1!A1:B2`, `[1]!Name`, `[1]Sheet1:Sheet3!A1`
and `'[1]Q1 Sales'!A1` are formulas that evaluate from the cache the file
carries (`xl/externalLinks/externalLinkN.xml`: the other workbook's sheet
names, defined names and the cells Excel last saw). The formula bar and the
clipboard show the file by name — `[Book2.xlsx]Sheet1!A1`, or
`'/data/[Book2.xlsx]Sheet1'!A1` when the link names a directory — and either
spelling can be typed. A typed reference to a workbook no link names makes a
link (its part is written on save); a reference to a sheet the cache holds
no values for is `#REF!`, which is Excel's answer too. Nothing reads the
other workbook's file except Update Values. A name of the other workbook that
is a constant or a formula, rather than a reference, is `#NAME?`. DDE and OLE
links are kept as the file had them and listed as not supported.

A link the session does not change is saved byte for byte (its part and its
relationships, renumbered only if an earlier link was broken). A refreshed
link is written as Excel writes one: `sheetNames`, the `definedNames` the
formulas use and a `sheetDataSet` of just the cells they read, with
`t="str"`, `"b"` and `"e"` cells and `refreshError` kept. Change Source
writes the new relationship target (relative to the workbook when the file
lies beside it or below, else a `file:///` address); a link typed here gets
a new part and workbook relationship.

### Data ▸ Queries & Connections ▸ Edit Links

The dialog lists each source file, its type (Worksheet, DDE, OLE), the update
mode (Manual: nothing updates by itself) and its status — OK, Source not
found, Sheet not found or Not updated.

- **Update Values** re-reads the source through calc_io, from the path
  relative to this workbook or absolute (`.xlsx` and `.xlsm` sources only),
  refreshes the cache and recalculates.
- **Change Source** takes a workbook from the file dialog and updates from it.
- **Open Source** opens it in a new QindaCalc window through the ordinary
  open path.
- **Break Link** (after asking) turns every formula that uses the source,
  directly or through a name, into the value it shows — an array formula or
  a spill as all its cells. A name that points into the source becomes
  `#REF!`, the link goes and later links are renumbered.

A workbook opened with links shows Excel's notice bar, *Update* or *Don't
Update*, and reads no other file before the answer. Each of Update Values,
Change Source and Break Link is one undo step, and links with their caches
and statuses are in the crash-recovery payload. The command is greyed in a
workbook without links.

### Limits

- Sources are read from `.xlsx`/`.xlsm` files on this computer. An `.xls` or
  `.ods` source is refused with a message saying so, and a web address is
  "source not found".
- The cache holds the cells formulas read when it was last refreshed. A
  reference typed to other cells of a linked sheet reads them as blank until
  the next Update Values.
- External references in conditional formats, validations and charts are
  not evaluated.

## Verification

Synthetic test files contain no owner records. Run the calc_engine,
calc_io and qindacalc ctests headlessly with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` to activate the
ECMA schema gate. See [verification.md](verification.md) for exact results,
reviewed grabs and manual checks. No live desktop application is launched
by these tests.
