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

## M102 LAMBDA and the 365 formula language

M102 / D-118 adds Excel 365's function-valued formulas and the functions
that go with them. Everything is in the formula engine; the ribbon and the
formula bar gain nothing new except completion (below).

**LAMBDA.** `=LAMBDA(x, y, x+y)(1,2)` applies at once; a call applied to
any expression result works (`LAMBDA(x,LAMBDA(y,x+y))(1)(2)`, `IF(c,f,g)(3)`).
Parameters are names; `[y]` marks an optional one, `ISOMITTED(y)` tells
whether it was left out (an empty argument, `f(1,)`, counts as left out; a
blank cell given is not), and an omitted parameter reads as blank. A
LAMBDA closes over the LET names and parameters in scope where it is
written, not where it is applied. A cell whose result is an uncalled
LAMBDA shows `#CALC!`, as Excel does (a bare worksheet function name used
as a value is `#NAME?`, as `=SUM` is). A wrong argument count is `#VALUE!`.

**Named LAMBDAs.** A defined name whose body is a LAMBDA is called like a
function (`=MYFN(2)`, `=MYFN(MYFN(2))`), by LET names holding one
(`f(3)` after `LET(f,LAMBDA(…),…)`), and may call itself. Recursion
stops with `#NUM!` at 1,024 nested applications or when the applications
have used 4 MB of the thread's stack, whichever comes first (a plain `IF`
recursion reaches 1,024 in a debug build; a body with LET and MAP inside may
stop sooner). The name's definition is a dependency: the cell recalculates
when a cell the body reads changes, and redefining the name (the new body,
then the usual reindex) recalculates every caller. IF, IFS, IFERROR,
IFNA, CHOOSE and SWITCH now work out only the argument they return when the
deciding argument is one value (they used to evaluate every branch, which
no recursive LAMBDA survives); with an array there, the calls lift as before.

**Helpers.** MAP, REDUCE, SCAN, BYROW, BYCOL and MAKEARRAY take a LAMBDA or
the bare name of a worksheet function (`BYROW(A1:C3,SUM)`, `MAP(a,b,MAX)`).
MAP wants arrays of one shape (a single value stretches); BYROW hands the
function a row and BYCOL a column; REDUCE and SCAN walk row by row, REDUCE's
initial value is optional and its accumulator may be an array
(`REDUCE("",A1:A9,LAMBDA(a,v,VSTACK(a,v)))`). The function gives ONE value
for MAP, SCAN, BYROW, BYCOL and MAKEARRAY: an array is `#CALC!` for that
element (arrays do not nest). `HSTACK(SUM,COUNT)` of functions is a function
list, which only GROUPBY and PIVOTBY accept.

**Reference operators.** `(A1:A2,C1:C2)` is a reference of several areas:
`SUM`, `COUNT`, `COUNTA`, `AVERAGE`, `MAX`, `MIN`, `PRODUCT`, `MEDIAN`,
`STDEV*`, `VAR*`, `SUMSQ`, `GEOMEAN`, `HARMEAN` and `AVEDEV` read every
area, `AREAS` counts them and `INDEX(ref,r,c,area)` picks one; every other
function (LARGE, SMALL, SUBTOTAL, DEVSQ, SKEW … — they read one rectangle)
gives `#VALUE!` for it (a union used to sum its bounding box, middle
column included). A space between two references is
the intersection (`SUM(A1:C3 B2:D4)`, `RowName ColName`; `#NULL!` when
disjoint). The trim references `A1:.E10` (trailing blanks), `A1.:E10`
(leading) and `A1.:.E10` (both) and `TRIMRANGE(range,[rows],[cols])`
(0 none, 1 leading, 2 trailing, 3 both) cut a range to its data and give a
**reference**, so `SUM(A:.A)` follows a growing column. A range with no data
is `#CALC!`; in an array, empty text counts as blank. The operators apply
to cell and whole-column ranges (not whole rows `1:.3` or function results).

**GROUPBY, PIVOTBY, PERCENTOF.** `GROUPBY(row_fields, values, function,
[field_headers], [total_depth], [sort_order], [filter_array],
[field_relationship])` and `PIVOTBY(row_fields, col_fields, values, function,
[field_headers], [row_total_depth], [row_sort_order], [col_total_depth],
[col_sort_order], [filter_array], [relative_to])` with every argument.
Groups come out in the order of the sort keys (default: the fields
ascending); a key past the fields sorts by the group's aggregate; totals
(`Total`), subtotals (`East Total`, `total_depth` 2 and up) and negative
depths (totals first) as Excel's table. Several functions (`HSTACK(SUM,COUNT)`)
and several value columns give one output column each, headed `Sum of Sales`.
Choices the documentation leaves open, so stated: field headers are detected
when the values' first row is text over numbers (and then shown); in a
hierarchy an outer label is written on its group's first line only, and the
table relationship (1) repeats every label and has the grand total only;
PIVOTBY writes one label row per column field and a row naming the value
when there are several, and does not write the column fields' names; a
cross-tab cell without rows is empty text. `PERCENTOF(subset, all)` is the
share of the sums; `relative_to` picks the denominator (0 column, 1 row,
2 grand total, 3 parent column, 4 parent row).

**Text.** `TEXTSPLIT` (arrays of delimiters, the longest match wins,
`ignore_empty`, `match_mode`, `pad_with`), `REGEXTEST`, `REGEXEXTRACT`
(modes 0 first, 1 all, 2 groups; 1 and 2 return a row) and `REGEXREPLACE`
(occurrence incl. negative; `$1`, `${name}`, `$0`, `$$`) over PCRE2 without
Unicode properties, `ARRAYTOTEXT` and `VALUETOTEXT` (formats 0 and 1;
numbers as General), `ENCODEURL` (RFC 3986 unreserved characters stay).
`LENB LEFTB RIGHTB MIDB FINDB SEARCHB REPLACEB` count a double-byte
character as two bytes **only when the application's locale is Japanese,
Chinese or Korean**, as Excel does when a double-byte language is enabled —
otherwise they equal their character twins; a byte count that cuts a
character takes a space for it. `ASC`, `DBCS` (= `JIS`) convert full- and
half-width characters, katakana with their voiced marks, in every locale.
`BAHTTEXT` spells a number in Thai (a final 1 after any higher digit is
เอ็ด, where LibreOffice writes หนึ่ง after a zero tens digit).

**Information.** `CELL` answers address, col, color, contents, filename,
format (Excel's codes `G F2 ,0 C0- P2 S2 D1`…, `-` for coloured negatives,
`()` for parentheses), parentheses, prefix, protect, row, type and width (an
array of the width in characters and whether it is the default); any other
type is `#VALUE!`. `INFO` answers directory, numfile, origin (`$A:$A$1`),
osversion (kernel name and version), recalc (`Automatic`), release
(`16.0`) and system (`linux`; `mac` and `pcdos` on those platforms);
memavail, memused and totmem are `#N/A` as in current Excel. The file name
comes from the document (`Workbook::setDocumentPath`, kept by the document
layer across load, save, recovery and undo); a workbook never saved has
none. Both are volatile.

**Web and euro.** `FILTERXML(xml, xpath)` evaluates XPath 1.0 over XML held
in a cell — paths and all axes, predicates with positions, the operators and
the core function library (the list is in `functions/xpath.h`); no match,
bad XML and bad XPath are `#VALUE!`, several nodes a column, numeric text a
number; no network. `EUROCONVERT(number, source, target, [full_precision],
[triangulation_precision])` converts between EUR, ATS, BEF, DEM, ESP, FIM,
FRF, GRD, IEP, ITL, LUF, NLG and PTE at the official fixed rates, through
the euro, rounding to the target's decimals unless full precision;
triangulation_precision is read as significant digits, as Microsoft's text
says (LibreOffice reads decimals). WEBSERVICE is not implemented.

**Files.** Excel's spellings are read and written exactly:
`_xlfn.LAMBDA(_xlpm.x,[_xlpm.y],…)`, `_xlfn.MAP`/`REDUCE`/`SCAN`/`BYROW`/
`BYCOL`/`MAKEARRAY`/`ISOMITTED`/`GROUPBY`/`PIVOTBY`/`PERCENTOF`/`TRIMRANGE`/
`TEXTSPLIT`/`REGEX*`/`ARRAYTOTEXT`/`VALUETOTEXT`/`ENCODEURL`/`FILTERXML`/
`DBCS`, a named LAMBDA as a `definedName` with the same body, a worksheet
function named as a helper's argument as `_xlfn.NAME` when it is a post-2007
function, and the trim operators as calls of `_xlfn._TRO_TRAILING`,
`_xlfn._TRO_LEADING` and `_xlfn._TRO_ALL` (the engine's own parse of the dot
syntax, and the only name this lane could settle for them without Excel: a
file from Excel that spells them otherwise keeps the call it has and shows
the function name). Formula completion offers LAMBDA, LET and ISOMITTED
and every defined name that holds a LAMBDA, with its parameters.

## Verification

Synthetic test files contain no owner records. Run the calc_engine,
calc_io and qindacalc ctests headlessly with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` to activate the
ECMA schema gate. See [verification.md](verification.md) for exact results,
reviewed grabs and manual checks. No live desktop application is launched
by these tests.
