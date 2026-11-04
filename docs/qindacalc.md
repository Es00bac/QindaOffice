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

## M100 functions

M100 / D-116 adds 74 Excel worksheet functions that a formula could not use
(it evaluated to `#NAME?`): 32 financial, 35 engineering and 7 maths. Each is
a registry entry in `libs/calc_engine/src/functions/` with a completion
signature, and each reads and writes as Excel spells it in a file (`_xlfn.`
only on the 2013-and-later names).

**Financial.** The coupon functions (`COUPDAYBS`, `COUPDAYS`, `COUPDAYSNC`,
`COUPNCD`, `COUPNUM`, `COUPPCD`), `PRICE`, `YIELD`, `DURATION`, `MDURATION`,
the discount securities (`DISC`, `PRICEDISC`, `YIELDDISC`, `INTRATE`,
`RECEIVED`), `ACCRINT`, `ACCRINTM`, `PRICEMAT`, `YIELDMAT`, the odd-coupon
pair `ODDFPRICE`/`ODDFYIELD` and `ODDLPRICE`/`ODDLYIELD`, `TBILLEQ`,
`TBILLPRICE`, `TBILLYIELD`, `AMORDEGRC`, `AMORLINC`, `VDB`, `ISPMT`,
`DOLLARDE` and `DOLLARFR`. Day counts for `basis` 0-4 come from one module
(`day_count.h`) that `YEARFRAC` now shares, so a bond function and
`YEARFRAC` can no longer disagree about two dates; this also corrects
`YEARFRAC`'s 30/360 end-of-February cases and its actual/actual year over
more than a year. Coupon dates run back from maturity in steps of 12/frequency
months (a maturity on a month's last day keeps every coupon there). A
security with one coupon left accrues simple interest to its redemption, as
Microsoft's `YIELD` page writes it; `YIELD` and `ODDFYIELD` are solved to full
precision from the price formula and are `#NUM!` when no yield reaches the
price. `ACCRINT`, `ODDF*` and `ODDL*` sum over the quasi-coupon periods the
Microsoft formulas name (`A_i/NL_i`), so a long odd period and `calc_method`
work. Frequency and basis are truncated; an error value or text argument
stops the read left to right before any range check gives `#NUM!`; date
arguments may be text that `DATEVALUE` reads.

**Engineering.** `COMPLEX` and the complex family `IMABS`, `IMARGUMENT`,
`IMREAL`, `IMAGINARY`, `IMCONJUGATE`, `IMEXP`, `IMLN`, `IMLOG10`, `IMLOG2`,
`IMSQRT`, `IMPOWER`, the trigonometric and hyperbolic functions with their
reciprocals, `IMSUM`, `IMSUB`, `IMPRODUCT` and `IMDIV` work on Excel's text
form (`3+4i`, `j` kept, 15 significant digits, `E` notation, `#NUM!` for text
that is no complex number, `#VALUE!` for a logical or for `i` and `j`
mixed); `IMSUM`/`IMPRODUCT` take ranges. `BESSELI/J/K/Y` reproduce Excel's own
values, which come from the classic polynomial approximations and are not
exact (`BESSELJ(1.9,2)` is `0.329925829`, not `0.329925728`). `ERF` (any
limits, also negative), `ERF.PRECISE`, `ERFC`, `ERFC.PRECISE` use the C
library's. `CONVERT` has Excel's unit table (13 groups, case-sensitive,
metric prefixes `Y` to `y` and `da`/`e`, squared and cubed on area and volume
units, binary prefixes `Yi` to `ki` on bit and byte, temperature through
Celsius); an unknown unit or a mix of groups is `#N/A`.

**Maths.** `ACOT`, `ACOTH`, `FACTDOUBLE`, `ISO.CEILING` (`CEILING.PRECISE`
under the name ISO/IEC 29500 gives it), `MULTINOMIAL` (exact until it leaves
a double), `ROMAN` (all five forms; `TRUE` classic, `FALSE` simplified) and
`SERIESSUM`.

**Honest limits.** `STOCKHISTORY` is not here (it needs a data provider).
Microsoft publishes no constants for `CONVERT`: the table is the reference
engine's, to 15 digits, with its quirks (1 lbm = 453.592309748811 g). The
odd-coupon functions are checked against Microsoft's examples and identities
(an odd first coupon of exactly one period equals `PRICE`), not against
another implementation, because LibreOffice has none; `PRICE`, `DURATION`,
the T-bill functions, `ACCRINT` and the AMOR functions are hand-worked where
LibreOffice differs from Microsoft's pages (`docs/decisions.md`, D-116, lists
each). No Microsoft Excel was available: every claim of Excel behaviour is
from Microsoft's documentation or from the ISO/IEC 29500 and `[MS-XLSX]`
function lists.

## M101 statistics

M101 / D-117 adds the 64 statistical worksheet functions QindaCalc lacked
(each evaluated to `#NAME?`): the distributions and their inverses, the
significance tests, `LINEST`/`LOGEST`/`TREND`/`GROWTH` and the
`FORECAST.ETS` family, and the twenty pre-2010 spellings.

**Distributions.** `BETA`, `CHISQ`, `F`, `GAMMA`, `LOGNORM`, `T` and
`WEIBULL` (`.DIST`, `.INV`, and Excel's right-tail and two-tail forms),
`GAUSS`, `PHI`, `BINOM.DIST.RANGE`, `BINOM.INV`, `HYPGEOM.DIST`,
`NEGBINOM.DIST`. Every distribution is computed as both tails, from the
regularized incomplete gamma and beta functions with Loader's saddle-point
prefactors, so a right tail of 1e-37 keeps its digits and degrees of freedom
up to the 10^10 Excel allows stay accurate (about 1e-12 relative to 10^6
degrees of freedom, 1e-9 at 10^10; LibreOffice's own values start to drift
at 10^5). An inverse solves the smaller tail by safeguarded Newton on its
logarithm and returns `#N/A` when it cannot converge (Excel: after 100
iterations); a `BINOM.INV(…, BINOM.DIST(k, …))` round trip answers `k`.
Argument rules are Microsoft's help: degrees of freedom and counts are
truncated, degrees of freedom outside [1, 10^10) are `#NUM!`, a probability
outside [0, 1] is `#NUM!`. Where the help is silent the answer is the
mathematical one, or `#NUM!` when it is not finite (a density that is
infinite at 0, an inverse at probability 1); `GAMMA.DIST(0, α<1, …, FALSE)`
is `#DIV/0!`, as Excel shows it. A function that takes one value is lifted
over a range in a dynamic-array formula (`=T.DIST(A1:A9,10,TRUE)` spills).

**Tests.** `CHISQ.TEST` (a 1x1 table or mismatched sizes is `#N/A`),
`F.TEST` (fewer than two points or a zero variance is `#DIV/0!`), `T.TEST`
(paired samples of different sizes `#N/A`; tails 1 or 2, type 1 to 3, else
`#NUM!`; Welch's degrees of freedom are fractional), `Z.TEST`, `PROB`
(probabilities outside [0, 1] or not adding up to 1 within 1e-7 are
`#NUM!`; a zero probability is accepted, though Microsoft's help lists
`<= 0`), `CONFIDENCE.T`, `STEYX`, `MODE.MULT` (a column, in order of first
appearance), `STDEVPA`/`VARPA`. `STDEVA`/`VARA` now take several arguments
and typed values like their population twins (they read only a range).

**Regression.** `LINEST` and `LOGEST` return one row, or with `stats` the
five of Excel (standard errors; r² and se_y; F and df; ss_reg and
ss_resid), `#N/A` where Excel has no value; coefficients come in reverse
order, intercept last. The factorization is modified Gram-Schmidt with a
second pass. A collinear column is dropped as Excel does: coefficient 0,
standard error 0, residual df counting the columns that stayed; columns are
taken in the order [intercept, x1, …], so the later of two dependent columns
goes and a constant x is dropped in favour of the intercept. `const` FALSE
fits through the origin with r² and F against the uncentred sum of squares;
`LOGEST`/`GROWTH` fit ln y (their statistics are those of that fit).
`TREND`/`GROWTH` take a column or row of points; a result is one value per
`new_x`, shaped like it for one variable. Blocks that do not line up are
`#REF!`, text, blanks or logicals in the data `#VALUE!`, a non-positive y in
the log forms `#NUM!`. With no residual degrees of freedom the standard
errors, se_y and F are `#NUM!` (Excel's cell contents there are not
published), and r² of a constant y fitted with an intercept is 1. Results
spill through the dynamic-array machinery; a formula Excel stored without the
dynamic-array mark shows the first element.

**Forecasting.** `FORECAST.ETS` and its three companions fit Excel's AAA
exponential triple smoothing (additive error, trend and season: level, trend
and seasonal indices updated with parameters α, β, γ in [0, 1] chosen to
minimise the one-step squared error). Microsoft documents the arguments,
statistics and errors, not the optimiser or the starting states, so
the numbers are the engine's own: a series the model fits exactly (a line, a
line plus a repeating pattern) is continued exactly, as in Excel and in
LibreOffice 25.2 (checked: 27, 31, 43, 42, 52), while on noisy data α, β, γ
and the forecasts differ from Excel's by the optimiser's last digits to a few
percent. What it does: starting states by least squares (one solve for the
level, trend and season indices at fixed parameters), alternated twice with
coordinate descent on the parameters from three starts; the time line may be
unsorted and has a constant step (the smallest gap; larger gaps are missing
points, filled by interpolation, `data_completion` 1, or zeros, 0; Excel's 30 %
limit is not enforced) or is a series of dates on one day of the month
(monthly, quarterly, yearly: the step is counted in months); duplicate time
stamps are aggregated (`aggregation` 1 to 7: AVERAGE, COUNT, COUNTA, MAX,
MEDIAN, MIN, SUM). Seasonality 1 detects the season length: for each
length of 2 to n/2 the series is detrended by a centred moving average
that long and the phase means tested (F test, Bonferroni, 1 % overall);
the best-explained length is taken, or a shorter one it is nearly a
multiple of; "none" is 1. It needs more than two seasons of data to find
one (a given `seasonality` needs two); seasons longer than 64 keep their
heuristic starting states. A target before the end of the timeline is
`#NUM!` (Microsoft's help; LibreOffice answers a fitted value); at the last
date it is the model's one-step forecast for that date, and between two steps
the forecast is interpolated. `FORECAST.ETS.STAT` returns α, β, γ,
MASE (against repeating the value one season, or one step, back), SMAPE (a
fraction), MAE, RMSE of the in-sample one-step forecasts, and the step;
`FORECAST.ETS.CONFINT` is the normal quantile times the RMSE times
sqrt(1 + Σ c_j²), c_j = α + jαβ (+ (1-α)γ at a whole season). Fits are kept
for the last eight data sets per thread, so a column of forecasts over one
series fits once.

**File spelling.** The dotted 2010 names, `GAUSS`, `PHI` and the four
`FORECAST.ETS` names are stored with `_xlfn.`; `LINEST`, `LOGEST`, `TREND`,
`GROWTH`, `PROB`, `STEYX`, `STDEVPA`, `VARPA` and the compatibility names
are not. Both directions are covered by `tst_calc_io_stats`.

**Fixed on the way.** `BINOM.DIST` (M69) summed products of binomial
coefficients: `nan` from 1000 trials and quadratic time; it now uses the same
exact density and incomplete beta as `BINOM.INV`.

**Honest limits.** The forecast numbers on noisy data are not Excel's (above).
`FORECAST.ETS` gives a fitted value for a target date before the end of the
timeline in LibreOffice but `#NUM!` here and in Microsoft's help. The
accuracy of the incomplete beta falls to about 1e-9 relative at 10^10 degrees
of freedom. Season detection is a statistical test, so a weak pattern in a
short series is reported as none and a noisy series can report a multiple.
The pre-2010 names follow Microsoft's rules even where LibreOffice's
differ (`BETADIST(1.5, …)`, `CHIDIST(-1, …)` are `#NUM!`).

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

## M108 data tools

M108 / D-125 adds the Data-tab tools QindaCalc lacked. The engine is Qt Core
only (`libs/calc_engine`), interchange is `libs/calc_io`, the dialogs are in
`apps/qindacalc` (`CalcDataDialogs.qml` seats them; `CalcAnalysis` and
`CalcQueries` are the host objects of the last two groups).

### Sort

Data ▸ Sort (and Home ▸ Sort & Filter ▸ Custom Sort) opens Excel's dialog:
levels (Add, Delete, Copy, Move Up and Down, at most 64), each on a Column
(a Row when sorting left to right), sorted on Cell Values, Cell Color, Font
Color or Conditional Formatting Icon, in an Order — A to Z / Z to A (smallest
to largest, oldest to newest for numbers and dates), a custom list, or a
colour or icon On Top / On Bottom — with My data has headers and Options
(case sensitive, top to bottom or left to right). `sortWorkbookRange`
(`sort_range.h`) sorts stably and moves, with each row, its values, formulas
(relative references follow the row), formats, notes, hyperlinks, merged
cells, and the conditional-format and validation ranges. One undo step. A
table's or sheet filter's `sortState` is modelled, read and written
(`filter_model.h`, `xlsx_read_filter.cpp`).

AGENT-CONTRACT: the built-in custom lists (days, months, full and short) come
from `sortOrderLists()` (`sort_lists.cpp`); M106's custom-list store
(`custom_lists.*`) plugs in there. Nothing else keeps a second store.

### AutoFilter and Advanced Filter

The header dropdown is Excel's: Sort A to Z / Z to A / by Color, Clear Filter
From "<column>", Filter by Color (cell colour, font colour, conditional-format
icon), Text / Number / Date Filters (Equals … Between, Top 10, Above and Below
Average, the date periods Tomorrow … Year to Date and All Dates in the Period
▸ quarters and months), the Custom AutoFilter dialog (two conditions, And / Or,
`?` and `*`), and the checklist with a Search box (dates grouped Year ▸ Month
▸ Day). The status bar shows "N of M records found". Data ▸ Clear and Reapply
are commands; Advanced Filter takes a criteria range (AND across a row, OR
down rows; operators, wildcards, formula criteria), filters in place or copies
to another location, unique records only, and defines `_FilterDatabase`,
`Criteria` and `Extract` as Excel does.

AGENT-NOTE: filtering is MATERIALIZED, as in Excel. Applying a filter marks
rows (`LineOutline::filtered`), so a typed value does not re-filter a row and
Reapply is a command. Rows hidden by a filter and rows hidden by hand are
different marks; clearing a filter shows only the first.

`<autoFilter>` is read and written in full for sheets and tables (filters with
blank and dateGroupItem, customFilters, top10, dynamicFilter with its val and
maxVal, colorFilter on a dxf, iconFilter, hiddenButton), with `sortState`,
surviving structural edits.

### Subtotal and Auto Outline

Data ▸ Subtotal inserts, at each change in a column, a row labelled
"<value> Total" (Count, Average …) holding `SUBTOTAL(function, range)` under
each chosen column, and a Grand row; Replace current subtotals, Page break
between groups, Summary below data, Remove All. Detail rows are outline level
2, subtotal rows 1, the grand row 0. Data ▸ Group ▸ Auto Outline reads the
formulas (a row that adds up the rows just above it, or below with summary
rows above, and likewise for columns), Ungroup ▸ Clear Outline removes them,
Outline Settings sets the summary rows and columns.

### Forecast Sheet

Data ▸ Forecast Sheet previews the history and the forecast (line or column)
from the real numbers and creates, before the source sheet, a table of the
timeline, the values, `FORECAST.ETS`, and the lower and upper
`FORECAST.ETS.CONFINT` bounds, optionally the seven `FORECAST.ETS.STAT`
statistics, with a chart appended to the workbook's chart list. Options:
Forecast Start, Confidence Interval, Seasonality (detected or set), Timeline
and Values ranges, Fill Missing Points (interpolation or zeros), Aggregate
Duplicates. The timeline needs a constant step (numbers, days, whole months on
a day or at the month end, years). Forecast values are the M101 functions',
which agree with Excel's only where the answer does not depend on the
optimiser (docs "M101 statistics").

### Analysis ToolPak

Data ▸ Data Analysis lists Excel's nineteen tools; each has its own dialog
with Excel's labels and writes Excel's tables as STATIC values and labels (the
ToolPak writes no formulas): Anova (Single Factor, Two-Factor With and Without
Replication), Correlation, Covariance, Descriptive Statistics, Exponential
Smoothing, F-Test, Fourier Analysis, Histogram (Pareto, Cumulative
Percentage), Moving Average, Random Number Generation (Uniform, Normal,
Bernoulli, Binomial, Poisson, Patterned, Discrete; a seed), Rank and
Percentile, Regression (residuals, standardized residuals), Sampling
(periodic, random), the three t-Tests and the z-Test. Output goes to a new
worksheet or an Output Range; a range that would cover data is refused. The
distributions and the regression come from the worksheet functions' own
kernels (`functions/stats_math.h`, `regression_fit.h`), so a tool and the
function that computes the same quantity agree.

### From Text/CSV, Refresh and Connections

Data ▸ From Text/CSV reads the file the owner chooses, detects File Origin
(byte-order marks, valid UTF-8, else Windows-1252) and the delimiter, shows
the first rows typed (numbers, percentages, ISO and M/D/YYYY dates, date-times,
booleans; a number with a leading zero stays text; a field that starts with
`=` is text, never a formula) and loads them as a TABLE on a new sheet or at a
cell. The settings are kept as a legacy text query: `xl/connections.xml`
holds a `<connection type="6">` with a `<textPr>`, and a `queryTable` part
hangs from the table part. Refresh and Refresh All (and the Connections
dialog's Refresh) read the file again and replace the table's rows in one undo
step; the table grows or shrinks, a renamed column keeps its name, and a
refresh that would overwrite cells below the table, or meets columns the owner
added beside it, is refused with the reason and changes nothing.
Connections ▸ Properties sets the name and description, Refresh data when
opening the file and Refresh every N minutes; Remove deletes the connection
and keeps the table and its data.

AGENT-CONTRACT (consent): no file is read except by the owner's action —
choosing it in the dialog, or Refresh / Refresh All. A workbook opened with
queries set to refresh on open or every N minutes reads nothing until its
notice bar is answered Enable; a setting the owner makes in the session counts
as that answer. `Workbook::textQueries` and `TableSpec::queryId` ride undo
snapshots and the recovery journal; `WorkbookSource::textConnections` lists the
connections of the carried package the model took over, so a save drops those
from the carried `connections.xml` and writes the model's (every other
connection — Power Query, ODBC, web — stays in the carried copy byte for byte).

### Limits

- Sort: the M106 custom-list store is not wired (see the contract above);
  "Sort by row of a selection that spans a table and other cells" follows the
  engine's refusal rules (merged cells of different sizes, arrays).
- AutoFilter: the right-click Filter ▸ By Selected Cell's Value commands are
  not added (menu budget, D-125); everything else is on the dropdown.
- Forecast Sheet: the chart is the existing chart model's line or column chart
  (M105 replaces that model; the forecast sheet appends a `ChartSpec`).
- Analysis ToolPak: no chart output (Residual, Line Fit and Normal Probability
  plots, Histogram, smoothing and moving-average charts) and no New Workbook
  output; layouts follow Excel's documented tables and could not be compared
  with Excel itself (D-120). Random numbers repeat for a seed within QindaCalc;
  Excel's generator is not reproduced.
- Text/CSV: delimited files only (no fixed width); a text import into a plain
  range (no table) is carried but not refreshable; there is no background
  refresh (a refresh runs in the foreground); Power Query is M116.

## Verification

Synthetic test files contain no owner records. Run the calc_engine,
calc_io and qindacalc ctests headlessly with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` to activate the
ECMA schema gate. See [verification.md](verification.md) for exact results,
reviewed grabs and manual checks. No live desktop application is launched
by these tests.
