<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# QindaCalc: Solver, sparklines and everyday Excel tools

M90 / D-098 adds Data ▸ Solver, Insert ▸ Sparklines, contextual Sparkline
and Table Design commands, PivotTable calculated fields and date filters,
visibility-sensitive totals, kept-rule edits and printed legacy assets.
M105 / D-122 adds Excel's charts on one DrawingML model shared with QindaShow
and QindaWrite: [M105 charts](#m105-charts).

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

## M105 charts

M105 / D-122 gives QindaCalc Excel's charts. A chart is a DrawingML
`c:chartSpace` held as an XML tree, the same model QindaShow and QindaWrite
draw (`libs/office_chart`); in Calc its series are formulas into the workbook
(`Sheet1!$B$2:$B$9`), drawn from the live cells, so editing a cell moves the
bars. Nothing is regenerated from a smaller model: what Excel wrote is what
is edited, and what was not touched is written back as it was.

**Insert ▸ Chart** (action id `insertChartAction`, unchanged) opens one
dialog with every family and kind: column and bar (clustered, stacked, 100 %),
line (with markers, stacked, 100 %), pie (exploded, pie of pie, bar of pie)
and doughnut, area, scatter (markers, smooth, straight), bubble, radar,
stock (high-low-close, open-high-low-close, and the volume variants), surface
(wireframe and contour) and Excel's combo presets, the 3-D variants, a live
preview of the user's own cells in the chosen kind, the data range, the title,
whether the first row and column hold names and whether series run in columns
or rows (Excel's rule of thumb picks, the boxes override). OK waits until the
cells can make that kind (stock needs three or four series).

**On the sheet.** A chart is drawn over the cells it covers, scrolling and
freezing with them. A click selects it (frame and eight handles), a drag moves
it and a handle resizes it, Delete removes it, Escape and a click on the cells
let go, a double click opens the Format pane, a right click opens its menu;
each is one undo step. A chart is refused on a sheet whose objects are
protected. A chart sheet shows its chart in the window's place and the same
tabs edit it.

**Chart Design and Format.** Selecting a chart (or opening a chart sheet)
shows two contextual tabs and enables *Insert ▸ Chart Tools*; every command is an
`ActionEntry` with a stable id (`calcChart…Action`, and the families
`calcChartLayout_1..11`, `calcChartColors_1..11`, `calcChartStyle_1..14`):

- *Add Chart Element* — Axes, Axis Titles, Chart Title, Data Labels (position
  per kind: only what Excel allows), Data Table, Error Bars (standard error,
  percentage, standard deviation), Gridlines, Legend, Lines (drop, high-low,
  series), Trendline (linear, exponential, linear forecast, moving average)
  and Up/Down Bars, each with its *More … Options* that opens the Format
  pane on that element. The ribbon shows them as one dropdown per group.
  The exported menu tree is capped (1,024 items, each id once —
  `menu_limits.h`) and QindaCalc's is close to it, so the *Chart Tools* menu
  is lean: Select Data, Change Chart Type, Move Chart, Switch Row/Column, Format
  Selection, a *Format Element* submenu of the nine *More … Options*, Reset to
  Match Style and Delete Chart. The element options and the three galleries
  are ribbon-only `ActionEntry`s (the panel cannot activate them and the
  command palette, which lists the tree, does not find them). A command that
  does not apply is disabled,
  as Excel disables it (a trendline on a stacked chart, up/down bars on
  columns).
- *Quick Layout*, *Change Colors* (4 colourful and 7 monochromatic palettes
  that follow the theme's accents), *Chart Styles* (14), *Switch Row/Column*,
  *Select Data*, *Change Chart Type*, *Move Chart*, *Format Selection*,
  *Reset to Match Style*, *Delete Chart*, and the Format tab's Current
  Selection box and Size (pixels).
- *Select Data* edits the data range, the series (name, values, categories;
  X, Y and sizes for XY charts) as references, adds, removes and reorders
  them, and sets Hidden and Empty Cell Settings (show hidden rows and
  columns; empty cells as gaps, zero or connected). A bad reference keeps OK
  off and says why.
- *Change Chart Type* replaces the type of every series, or — Combo — gives
  each series a type of its own and a *Secondary Axis* box (a second value
  axis, as Excel writes it).
- *Move Chart* puts the chart on a new chart sheet, back onto a worksheet,
  or onto another worksheet; it keeps its data and formatting.
- The *Format pane* (a dock panel) edits the element Current Selection names:
  Chart Area and Plot Area (fill, border), titles, legend, data table,
  gridlines, an axis (bounds, units, log scale, reverse order, crossing,
  tick marks, label position, number format, display units), a series (fill,
  line, marker, smoothing, gap width, overlap, vary colours, a pie's angle,
  hole and explosion), its data labels (what they show, where, separator,
  number format, leader lines), trendline (type, order, period, forecast,
  intercept, equation, R²) and error bars (direction, amount, custom ranges).
  Every change is one undo step.

**The file.** A read chart keeps its part, its style and colour parts and
its anchor: saved untouched they are written byte for byte, a row insertion
only rewrites the references inside them, and a changed cell refreshes only
the caches that show it. A chart changed here is a patched copy of its part
(an edit touches only the elements it names, so extensions and formatting it
did not touch survive); a chart made here is written as Excel writes one.
3-D charts, ChartEx charts (M110) and PivotCharts (M112) are read, drawn as
well as the model allows, and written back byte for byte when untouched.

**Limits, said plainly.** 3-D charts are drawn flat (no 3-D renderer) and a
surface chart is drawn as its contour; picture fills draw as a colour;
Pie of Pie and Bar of Pie use their automatic split approximately; the 14
Chart Styles, 11 palettes and 11 Quick Layouts are the suite's own (written
as explicit formatting), not Excel's catalogue; Data Callout shapes are not
offered; with no series selected the series commands apply to every series
(Excel asks which); elements are chosen with Current Selection, not by
clicking inside the chart; the Format pane has no gradient, pattern, shadow
or text-formatting editors (what a file holds there is kept until the user
replaces it); moving a chart between worksheets writes its parts again
(style and colour parts are not carried); QindaCalc's own print and PDF output
does not draw charts yet (a saved .xlsx keeps them, and LibreOffice prints
them); chart commands act on the chart selected on the sheet or shown by a
chart sheet, and moving the cell cursor lets go of the selection; QindaShow's
data-patching writer stays in `show_model`.

## Verification

Synthetic test files contain no owner records. Run the calc_engine,
calc_io and qindacalc ctests headlessly with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` to activate the
ECMA schema gate. See [verification.md](verification.md) for exact results,
reviewed grabs and manual checks. No live desktop application is launched
by these tests.
