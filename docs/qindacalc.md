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

## Cell formatting (M99, D-115)

QindaCalc keeps what Excel stores about a cell's look, shows it, prints it and
writes it back.

**Borders.** Excel's 13 line styles in a colour per side (theme, indexed,
literal or automatic) and the diagonals up, down and both. Where two cells
share an edge the heavier line wins and the later cell (below, to the right)
wins a tie, as Excel draws it; a double line is two lines, dashes and dots
are drawn as such. Home ▸ Borders (and Format ▸ Borders) lists Bottom, Top,
Left, Right, No Border, All Borders, Outside Borders, Thick Outside Borders,
Bottom Double, Thick Bottom, Top and Bottom, Top and Thick Bottom, Top and
Double Bottom; the Line Style and Line Color beside it choose the line the
next command draws (Automatic is the ink). A command sets the same line on
the cell across the selection's outline, so the edge is stored on both
cells, and is one undo step.

**Alignment.** General, Left, Center, Right, Fill, Justify, Center Across
Selection and Distributed; Top, Middle, Bottom, Justify and Distributed;
indent (three spaces of the Normal font a step), text turned 1°–180° or
stacked upright, wrap, shrink to fit, reading order. The Home tab's
Alignment group has the horizontal-alignment and Orientation dropdowns
(Angle Counterclockwise and Clockwise, Vertical Text, Rotate Text Up and
Down), Increase and Decrease Indent and Top / Middle / Bottom Align; Format ▸
Alignment and Format ▸ Orientation list the same commands, and the Format
Cells dialog (M107) will be the other way to the same values. Wrap Text and
Shrink to Fit exclude each other, as in Excel (choosing one clears the
other); an indent on a General cell makes it Left, as Excel does.

**Font and fill.** Single, double and the two accounting underlines
(accounting ones run the cell's whole width), superscript and subscript,
theme colours that keep their slot and tint while the resolved colour is
painted. All 18 patterns over a paper colour, linear gradients at an angle
and path gradients with stops.

**Rich text and phonetic guides.** A text cell's runs (shared strings,
inline strings) keep their fonts, are painted and printed run by run, and
travel through undo, the clipboard and the recovery journal. Retyping a cell
replaces its runs, as in Excel; committing the editor with the text unchanged
keeps them. Phonetic runs and settings round-trip, and `PHONETIC(ref)`
returns the guide text, or the cell's own text when it has none. The in-cell
editor is plain text: runs cannot yet be edited character by character.

**Tab colour.** `<sheetPr><tabColor>` (rgb or theme) is read and written;
the colour shows as a bar on the tab; Sheet ▸ Tab Color and the sheet-tab
menu offer Excel's ten standard colours, No Color and More Colors…
(undoable).

**Files.** `xl/styles.xml` is written by QindaCalc, not QXlsx: the font,
fill and border rows of the source keep their index, so named cell styles
stay valid, and only what an edited format needs is appended. See
[decisions.md](decisions.md#d-115-qindacalc-keeps-and-shows-every-cell-format-excel-stores)
for the model and the limits: the default formats of whole rows and columns
(`<row s>`, `<col style>`) are still not modelled (a save drops them, as it
did before), `slantDashDot` is drawn as the medium dash-dot without the
slant, and LibreOffice draws a pattern or gradient as the blend of its
colours.

## Verification

Synthetic test files contain no owner records. Run the calc_engine,
calc_io and qindacalc ctests headlessly with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` to activate the
ECMA schema gate. See [verification.md](verification.md) for exact results,
reviewed grabs and manual checks. No live desktop application is launched
by these tests.
