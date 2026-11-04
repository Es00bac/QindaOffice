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
Cells dialog (M107, below) is the other way to the same values. Wrap Text and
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
for the model and the limits: `slantDashDot` is drawn as the medium dash-dot
without the slant, and LibreOffice draws a pattern or gradient as the blend of
its colours. The default formats of whole rows and columns (`<row s>`,
`<col style>`), which M99 still dropped, are modelled since M107.

## Format Cells and styles (M107, D-124)

Excel's cell-format dialogs and styles, over the model of M99.

**Format Cells** (Ctrl+1, Home ▸ Cells ▸ Format ▸ Format Cells, the launcher
beside the Font, Alignment and Number groups, the cell's context menu) has
Excel's six tabs. *Number*: General, Number (decimal places, 1000 separator,
negative numbers black, red, in parentheses or both), Currency and Accounting
(sixteen symbols, negative styles), Date and Time (Excel's type lists and
locales, with the live Sample of the active cell's value), Percentage,
Fraction (Excel's nine types), Scientific, Text, Special (Zip Code, Zip + 4,
Phone Number, Social Security Number) and Custom — the codes in use in the
workbook and Excel's built-ins in a list, the Type field validated by the
engine's own number-format parser (the dialog says why a code is refused and
stays open), Delete for a code the workbook added. *Alignment*: horizontal and
vertical, indent, orientation (a dial and degrees, or vertical text), wrap,
shrink to fit, merge, text direction. *Font*: family, style, size, the four
underlines, colour (the workbook's theme colours with their tints, the
standard colours, Automatic, More Colors…), strikethrough, superscript and
subscript, and a preview drawn by the grid's painter. *Border*: the presets
None, Outline and Inside, a clickable diagram (the sides, the inside lines and
both diagonals) drawn with the real line styles, Excel's 13 styles and the
line colour. *Fill*: background colour (theme tints, standard colours, No
Color, More Colors…), Fill Effects (two-colour gradients: horizontal,
vertical, diagonal up and down, from the corner and from the centre, each in
four variants), pattern style and colour, and a Sample. *Protection*: Locked
and Hidden.

The dialog edits a draft. It opens on what the selection looks like — every
field's value, and the fields whose value differs across the selection (shown
partially checked or empty, Excel's mixed state) — and OK writes only the
fields the user touched, so a mixed selection keeps what it had where nothing
was chosen. Formats, the lines (the edges shared with the cells next to the
selection too) and merging are ONE undo step. A selection of whole rows or
columns sets their default formats (below).

**Number and Font groups.** Accounting Number Format (a split button with
Excel's currency choices), Percent Style, Comma Style, Increase and Decrease
Decimal (each cell moves its own number of places; a General cell starts from
the places it shows), Increase and Decrease Font Size (Excel's size list), and
the number-format combo with Excel's list — General, Number, Currency,
Accounting, Short Date, Long Date, Time, Percentage, Fraction, Scientific,
Text, More Number Formats… — which shows the category of a format that is not
in the list (Date, Custom…) instead of nothing. The formats Excel writes for
these are produced and read by one catalog (`number_format_catalog.h`), so the
dialog, the combo and the commands agree on every code. Accounting's `*`
repeat-fill puts the symbol at the cell's left edge and the number at its
right, on screen and on paper.

**Cell Styles.** Home ▸ Styles ▸ Cell Styles opens Excel's gallery: Custom,
Good, Bad and Neutral, Data and Model, Titles and Headings, Themed Cell Styles
(20 %, 40 % and 60 % – Accent1…6, Accent1…6) and Number Format, 47 styles with
Excel's definitions and `builtinId`s (their colours follow the workbook's
theme), each tile a live preview of the style's own font, fill and lines.
Click applies the style to the selection — only the groups it includes
(Number, Alignment, Font, Border, Fill, Protection) — and links the cells to
it; right click selects one for Modify…, Duplicate and Delete; New Cell
Style… takes a name, the *Style includes* check boxes and Format… (Format
Cells over the style's own format); Merge Styles… brings the styles of another
workbook file in (a style with the same name keeps this workbook's unless
asked to replace it; its theme colours follow this workbook's theme). The
styles are model state (`cellStyleXfs`, `cellStyles` with `builtinId`,
`customBuiltin`, `iLevel`, `hidden`, and each cell format's `xfId`): modifying
a style restyles, group by group, every cell that still follows it; deleting
one sends its cells back to Normal; each is one undo step.

**Format Painter.** One click picks up the selection's formatting (number
format, font, alignment, borders, fill, protection and the conditional
formats on it) and the next selection made with the mouse receives it, once;
a double click keeps the brush until Esc or another click on the button.
Whole rows or columns also carry their heights or widths. A larger selection
is painted tile by tile; every paint is one undo step. Not copied: merged
cells, data validation, comments, contents; a conditional-format rule whose
formula points outside the copied block is skipped.

**Format as Table and Table Styles.** Home ▸ Format as Table and Table
Design ▸ Quick Styles list Excel's 60 table styles (Light 1–21, Medium 1–28,
Dark 1–11) and the workbook's own as tiles drawn from the style's element
formats; a style applied to a range turns it into a table (the sheet's table
rules of M69 apply), applied inside a table it restyles it; Clear removes the
style. Table Style Options are Excel's: Header Row, Total Row, Banded Rows,
First Column, Last Column, Banded Columns, Filter Button (Header Row off turns
the header into data; on needs the row above to be empty). New Table Style…
takes a name and, for each element — whole table, the stripes (and how wide),
first and last column, header and total rows, their corner cells — a font
style and colour, a fill and six lines; the style is saved in the workbook
(`tableStyles`, with `dxfs`) as Excel writes custom table styles, "Set as
default table style for this document" is what Insert ▸ Table and Ctrl+T use,
and Modify, Duplicate and Delete work on custom styles. A table's look is
resolved by the engine (`table_styles.h`: the whole table at the bottom, the
stripes, first and last column, the header and total rows and last their
corner cells; a property a later element states wins) and painted — and
printed — under the cell's own format and the conditional formats.

**Home ▸ Cells ▸ Format.** Row Height, AutoFit Row Height, Column Width,
AutoFit Column Width, Default Width (the sheet's `defaultColWidth`, in
characters of the default font), Hide / Unhide Rows, Columns and Sheet, Rename
Sheet, Move or Copy Sheet, Tab Color, Protect Sheet, Lock Cell and Format
Cells. Move or Copy puts the active sheet before another sheet of this
workbook or at the end, optionally as a copy (named "Sheet (2)" unless a name
is typed), as ONE undo step. The "To book" list Excel shows has one entry
here: a QindaCalc window owns one workbook and the windows do not exchange
sheets, so moving to another open book is not offered.

**Formats of whole rows and columns.** Formatting a selection of whole rows or
columns sets the line's default format (`<row s customFormat="1">`,
`<col style>`): a cell typed there takes it, the far cells of the line paint
it, it prints, it is read and written, a line inserted takes the format of the
line before it, and deleting or moving lines carries the formats along. A cell
a file lists with no format is xf 0 whatever its row or column says, and a cell
explicitly in the default format inside such a line is written as an xf that is
xf 0 and read as the default again.

**Files.** `cellStyleXfs`, `cellStyles` (a second name for the same xf is
read as a copy and written back), `dxfs` and `tableStyles` are read into the
model and written from it; what an edit does not touch is written as it was
read. Built-in table styles are written by name only, as Excel writes them.

Limits, said plainly: the 60 built-in table-style definitions are
reconstructed from the structure of Excel's families (no preset file is
available here), so a table is tinted with the workbook's theme accents as
Excel does but a detail of a border or a stripe may differ; Modify on Normal
changes the cells that have a format of their own, not the unformatted ones
(they use the application's default font); number formatting uses en-US
separators — the locale tags of Date, Time and Currency choose names and
symbols only; deleting a built-in style removes it from the workbook but it
stays in the gallery as a built-in; the galleries open as dialogs rather than
inline strips of the ribbon.

## Verification

Synthetic test files contain no owner records. Run the calc_engine,
calc_io and qindacalc ctests headlessly with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` to activate the
ECMA schema gate. See [verification.md](verification.md) for exact results,
reviewed grabs and manual checks. No live desktop application is launched
by these tests.
