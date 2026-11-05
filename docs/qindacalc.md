<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# QindaCalc: Solver, sparklines and everyday Excel tools

M114 / D-131 adds macros: VBA projects read and written, the Visual Basic
editor, a bounded VBA runtime over the Excel object model, macro security,
user-defined functions and the Developer tab
([below](#m114-macros-and-the-developer-tab)).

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

**Format Painter.** One click picks up the selection's formatting; a double
click keeps the brush until Esc or another click on the button. It carries
number/font/alignment/border/fill/protection formats, merges and modeled
conditional formatting. Whole-row and whole-column sources include distant
formats and their heights/widths. Larger destinations repeat the source,
including partial unmerged tiles. Conditional formulas and thresholds follow
the copied coordinates; copies of one rule retain a shared statistical scope.

Every non-overlapping selected destination area is painted on every grouped
sheet as one Undo step. A later permission, merge or size refusal leaves all
targets unchanged. Explicit Normal and source default geometry replace old
overrides. A held brush keeps its captured formats even after source edits or
Undo, including named-style definitions whose original indices were reused.
Contents, validations and comments remain at their destinations. Nonadjacent
sources, overlapping destinations and opaque conditional rules currently refuse;
rich-run font behavior and exact native edge comparisons remain open (D-149).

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

## M104 the Formulas tab

M104 / D-121 adds Excel's Formulas tab, between Page Layout and Data, with
Excel's four groups. Every command is an action with a stable id and is in the
panel's **Formulas** menu. The 505 function commands (`calcFunction_<NAME>`,
`.` written `_`) are in the ribbon's category drop-downs and Insert Function
only: the desktop's menu validator takes 1,024 items in a whole tree, and every
function would have used half of them (the panel and Search Commands are built
from the menu tree). The panel has Formulas ▸ Function Library with the twelve
categories (`calcFunctionCategory_<Category>`), each opening Insert Function on
its list, and AutoSum's Average, Count, Max, Min and More Functions (Sum is the
Data menu's existing item: an id may appear once in the panel). F3 is Paste
Names here, as in Excel, so Find Next moved to Shift+F4 (Ctrl+Shift+F4 for
Previous). **Formula Options…** (under Calculation Options) holds the
per-workbook settings of Excel's File ▸ Options ▸ Formulas — calculation,
iteration, precision as displayed, the error-checking rules; Preferences stay
the per-user ones.

**Function Library.** *Insert Function* (Shift+F3, the fx button) searches the
names and descriptions of every function or lists a category (Most Recently
Used, All, Financial, Date & Time, Math & Trig, Statistical, Lookup &
Reference, Database, Text, Logical, Information, Engineering, Compatibility,
Web), with the syntax and a one-line description; OK opens *Function
Arguments*: a field per argument from `function_signatures.txt` (a field more
once the last one is used, up to the function's limit), each argument's
value, the result and the formula OK enters in the cell as one undo step. A
call already in the formula reopens with its arguments — the innermost call
the formula bar's caret is in (fx on a cell holds no caret, so it takes the
call at the start of the formula; with none, Insert Function opens). Every
reference field has Excel's collapse button: the dialog hides, a small pick bar
that does not block the grid shows the selection as a reference (with the
sheet's name when another sheet is on show), and Done returns to the
dialog and the formula's sheet. The category drop-downs list every function of
the category; Recently Used (the last ten, in the app's `functions.json` under
its config dir) and AutoSum's Sum, Average, Count Numbers, Max and Min work
like the Home tab's AutoSum. The
catalogue is `libs/calc_engine/data/function_catalogue.txt` (category and
description for each of the 505 functions the engine registers, LAMBDA, LET
and ISOMITTED among them); `tst_calc_catalogue` fails for a registered
function without a line and for a line without a function. Cube functions do
not exist here, so there is no Cube category.

**Defined Names.** *Name Manager* (Ctrl+F3) lists every name and table —
Name, Value, Refers To, Scope, Comment — with New…, Edit… and Delete (each its
own undo step) and Excel's filters; its Refers-to box edits the selected name
in place. *Define Name* checks Excel's rules (a letter, `_` or `\` first;
letters, digits, `.` and `_`; no spaces; not a cell reference in A1 or R1C1
style, not TRUE/FALSE, not a table's name; 255 characters) and takes a scope,
a comment and what it refers to — a reference picked on the sheet, a value, a
formula or a LAMBDA. A relative reference is counted from the active cell and
stored as Excel stores it. Renaming a name rewrites the cells, other names,
conditional formats and validations that use it; deleting leaves `#NAME?`.
*Use in Formula* lists the names a formula on the sheet can use; *Paste Names*
(F3) pastes one into the formula bar or writes the whole list. *Create from
Selection* makes names from the labels of the top row, left column, bottom row
and right column, saying how many it makes and which it replaces. Comments are
`definedName@comment`; the name box goes to scoped and constant names too.

**Formula Auditing.** *Trace Precedents / Dependents* draw Excel's arrows over
the grid — a dot where a range starts, a box round a block, blue arrows, red
where the source shows an error, dashed black to or from a worksheet icon for
another sheet — and each repeat goes one level further; *Remove Arrows* takes
all, precedent or dependent ones off. An arrow set is dropped when the cell it
was drawn for no longer holds the formula it had (edited, or moved by an insert
or delete), and is drawn again from the model after any other edit. *Show Formulas* (Ctrl+`) is per sheet
(`sheetView@showFormulas`). *Error Checking* paints Excel's green triangles
(background checking) and steps through the sheet's errors with the fix of
each rule, Help on this error, Show Calculation Steps, Ignore Error
(`<ignoredErrors>`, read and written) and Edit in Formula Bar; the nine rules
and their switches are in Formula Options. *Trace Error* draws the chain back
to the source; *Circular References* lists the cells of each cycle and goes to
one; *Evaluate Formula* underlines the next part, replaces it with its value
and has Step In, Step Out and Restart over the engine's real evaluator
(`eval_steps.h`: every step is what `evalNode`/`evalArg` answer, so the last is
the cell's value — checked on a corpus including LET, LAMBDA, arrays and
errors). The *Watch Window* is a window of its own listing Book, Sheet, Name,
Cell, Value and Formula that follow every recalculation; watches are the
sheets' `<cellWatches>`, undoable and recovered.

**Calculation.** Automatic, Automatic Except for Data Tables and Manual are
`<calcPr calcMode>`; in Manual an edit calculates the formula it wrote and
leaves what reads it (and every volatile cell) stale — the status bar says
*Calculate* — until Calculate Now (F9) or Calculate Sheet (Shift+F9);
*Recalculate workbook before saving* (`calcOnSave`) does it on save.
**Iterative calculation** (`iterate`, `iterateCount` 100, `iterateDelta`
0.001): with it on, a circular reference is calculated again and again — in
sheet, row, column order, each cell reading the newest value of the others —
until no cell of it moved by more than Maximum Change or Maximum Iterations
sweeps were made, and what only reads the cycle is calculated once after it;
the cycle's cells are calculated by every calculation, so a counter
`=A1+1` steps by the iteration count, and the status bar does not name them
(it says `Circular References: B2` only while iteration is off). With it off
the cycle (and what reads it) is the error value `Err:522`, as before M104
(Excel shows 0 where this shows an error), and a new cycle shows Excel's
warning once per workbook session. **Precision as displayed** (`fullPrecision="0"`) rounds the numbers
to their formats, permanently, after a warning.

**Honest limits.** R1C1 reference style is not implemented (no partial option:
the workbook's `refMode` is kept as read). Define Name has no Apply Names, and
Excel's smart tag next to an error cell is replaced by the Error Checking
dialog. Error Checking's rules are the engine's reading of Excel's nine (they
are listed in `error_check.h`; Excel does not publish its algorithms) — in
particular "inconsistent formula" needs formulas on both sides of the cell,
"omits adjacent cells" looks at one-row and one-column ranges only, and a
two-digit year is recognised in m/d/yy, d-Mon-yy and Mon d, yy text. Evaluate
Formula does not step into a LAMBDA's body (an application is one part) or
into names. Show Formulas does not widen the columns and does not print
formulas. Precision as displayed rounds General-format numbers not at all and
date-and-time or scientific formats not at all; a number format changed
afterwards does not round what is already stored. Calculate Sheet brings the
active sheet up to date and leaves the other sheets' stale cells marked
(*Calculate*) until Calculate Now, as in Excel.

## M114 macros and the Developer tab

M114 (D-131) reads, edits, runs and writes a workbook's VBA project.
**Nothing in a workbook runs until you allow it.** That covers macros,
event handlers and user-defined functions alike.

**Security.** A workbook with macros opens with the message bar
"SECURITY WARNING Macros have been disabled.". *Enable Content* runs the
workbook's code for this document until it closes. *Trust this file* also
puts it on your trusted documents, which run when they open. The list
keeps at most 32 per user (QindaCalc's own `macro-security.json` under
`$XDG_CONFIG_HOME`). Each entry pairs the path with a SHA-256 of the
project's code, so a file replaced at that path, or changed elsewhere, is
asked about again. Code you write in the Visual Basic editor runs without
asking. Reopening or recovering a document asks again unless it is
trusted. Developer ▸ Macro Security chooses between disabling with or
without the bar, and lists or clears the trusted documents. There is no
"enable all macros".

**Running.** Developer ▸ Macros (Alt+F8) lists the public Subs without
arguments, using the `Sheet1.Name` form for Subs in sheet and workbook
modules. The dialog offers Run, Edit, Create (a new Sub in a standard
module), Delete and Options. Options sets the shortcut key (Ctrl+letter,
or Ctrl+Shift for a capital) and the description, stored as Excel stores
them: `Attribute <Sub>.VB_ProcData.VB_Invoke_Func` and `VB_Description`.
A shortcut runs the macro from the document window, and as in Excel it
outranks the window's own command on that key (Ctrl+K runs the macro, not
Insert Link). It does not act while one of the window's dialogs is open.
A run that lasts more than 400 ms shows *Running macro* with Stop;
Ctrl+Break and Esc stop it too. While code runs, the windows take no
other input and no shortcut fires, except for the macro's own MsgBox and
InputBox, so nothing but the run changes the workbook. The whole run is
ONE undo step named after the macro (Excel clears undo instead). A run-time error shows Excel's "Run-time error
'n':" with End and Debug, and Debug opens the editor at the line.
Step Into is absent because there is no debugger.

**The Visual Basic editor** (Developer ▸ Visual Basic, Alt+F11) is a
window of its own. It shows the project tree (Microsoft Excel Objects,
Forms, Modules, Class Modules) and one module's code with line numbers,
VBA colouring and the module's compile error at its line. Insert Module,
Insert Class Module and Remove are on its toolbar. F5 or Run runs the Sub
at the cursor, and the Immediate pane shows `Debug.Print`. A sheet without
a module gets one, and a code name, when code is first written for it.
The hidden `Attribute` lines are kept and never shown. An edit becomes the
document's, as one undo step "Edit macro code", when the editor loses
focus, another module is chosen, a macro runs, the document is saved or
the window closes. It is saved and crash-recovered with the workbook.
UserForms are listed and their code shown read-only. A project locked for
viewing is run but not shown. A project whose code page this build cannot
write is shown and run but not edited.

**Files.** Untouched projects are saved byte for byte, signature included
(`xl/vbaProject.bin` and its relationship, `.xlsm` content types). An
edited project is written anew by MS-OVBA's rules for writers, so Office
recompiles it: `_VBA_PROJECT` version 0xFFFF and no performance cache,
compressed module source, and a dir stream that matches. Writing it drops
the signature, which no longer matches, and the modules of deleted
sheets. Saving a workbook with macros as `.xlsx` asks Excel's question:
Yes saves without them, No goes back to Save As.

**Language.** The runtime supports:

- `Option Explicit/Base/Compare/Private Module`.
- `Sub`, `Function`, `Property Get/Let/Set` (Public, Private, Friend,
  Static), with `ByRef`/`ByVal`, `Optional` with defaults, `IsMissing`
  and `ParamArray`.
- `Dim`/`ReDim [Preserve]`/`Erase`/`Const`/`Static`/`Public`/`Private`.
- Every data type, `Type` blocks, `Enum`, fixed and dynamic arrays of any
  rank, and `Empty`/`Null`/`Nothing`/`Missing`.
- All operators with VBA's coercions: `Like`, `Is`, `TypeOf … Is`, `&`,
  `\`, `Mod`, `Eqv`, `Imp`, and Currency/Date arithmetic.
- `If`/`ElseIf` and single-line `If … Then … Else`; `Select Case` with
  `Is`, `To` and lists.
- `For`/`For Each`/`Do … Loop` (While/Until at either end) and
  `While … Wend`; `Exit`, `GoTo` and line labels and numbers.
- `On Error GoTo label/0/-1` and `On Error Resume Next`; `Resume`,
  `Resume Next` and `Resume label`; the `Err` object and `Erl`.
- `With`, `Call`, `Set`, `End` and `Stop` (which ends the run).
- Class modules with `New`, `Me`, properties and `Class_Initialize`.
  `Class_Terminate` is never called.

The library is:

- Text: Len, Left, Right, Mid, InStr, InStrRev, Replace, Trim/LTrim/RTrim,
  UCase/LCase, StrComp, StrReverse, Space, String, Asc/AscW, Chr/ChrW,
  Split, Join, Filter, StrConv, and the `$` forms.
- Math: Abs, Sgn, Int, Fix, Round (banker's rounding), Sqr, Exp, Log, Sin,
  Cos, Tan, Atn, Rnd, Randomize.
- Conversion: CBool, CByte, CCur, CDate, CDbl, CInt, CLng, CLngLng, CSng,
  CStr, CVar, CVErr, Val, Str, Hex, Oct, IIf, Choose, Switch, RGB,
  QBColor.
- Dates: Now, Date, Time, Timer, DateSerial, TimeSerial, DateValue,
  TimeValue, Year … Second, Weekday, WeekdayName, MonthName, DateAdd,
  DateDiff, DatePart, IsDate.
- Format, FormatNumber, FormatCurrency, FormatPercent, FormatDateTime.
- Inspection: IsNumeric, IsEmpty, IsNull, IsObject, IsError, IsArray,
  TypeName, VarType, Array, UBound, LBound, CallByName.
- MsgBox and InputBox, both QindaTK dialogs with VBA's constants and
  return values; Debug.Print; DoEvents; Beep.

**Excel objects.**

- Application: ActiveCell, ActiveSheet, ActiveWorkbook, ThisWorkbook,
  Selection, Range, Cells, Rows, Columns, Sheets, Worksheets, Names,
  Intersect, Union, Evaluate, Run, WorksheetFunction (every calc_engine
  function), Calculate, Calculation, ScreenUpdating, EnableEvents,
  DisplayAlerts, StatusBar, Volatile, Caller, InputBox, Wait, Name
  ("QindaCalc") and Version ("16.0"). Interactive, EnableCancelKey and
  Cursor are accepted and not acted on. Calculation and ScreenUpdating
  are restored when the run ends.
- Workbook: Name, FullName, Path, CodeName, Sheets, Worksheets, Names,
  ActiveSheet, Save, Saved, Protect, Unprotect, ProtectStructure and ProtectWindows.
- Worksheets and Sheets: Item, Count, Add, Delete, Copy, Move, Name,
  CodeName, Index, Visible, Activate, Select, Range, Cells, Rows, Columns,
  UsedRange, Protect, Unprotect, Calculate, Evaluate, Paste and
  ShowAllData.
- Worksheet.Protection: the read-only AllowFormatting/AllowInserting/
  AllowDeleting/AllowSorting/AllowFiltering/AllowUsingPivotTables flags and
  AllowEditRanges. Editable-range collections support Count, Item by title or
  index, Add and For Each. A range exposes Title, Range, Users, ChangePassword,
  Delete and Unprotect. User lists support Count, Item by account/SID or index,
  Add, DeleteAll and For Each; each user supports Name, AllowEdit and Delete.
- Range: Value, Value2, Formula, FormulaR1C1, FormulaLocal, Text,
  NumberFormat, HasFormula, Address (every argument), Row, Column, Rows,
  Columns, Cells, Areas, Count, CountLarge, Item, Offset, Resize, End, CurrentRegion,
  EntireRow, EntireColumn, Select, Activate, Clear, ClearContents,
  ClearFormats, ClearComments, AddComment, Copy, Cut, PasteSpecial,
  Insert, Delete, Merge, UnMerge, MergeCells, Find, FindNext,
  FindPrevious, Sort, AutoFilter, AutoFit, Calculate, ColumnWidth,
  RowHeight, Hidden, Locked, WrapText, the alignments, Font (Bold,
  Italic, Underline, Strikethrough, Size, Name, Color, ColorIndex) and
  Interior (Color, ColorIndex, Pattern). Arrays are read from and
  assigned to ranges.
- Names: Add, Item, Count, Delete, RefersTo and RefersToRange; `xl*`
  constants.

Edits go through the engine operations the window uses: table-aware
input, structural edits, sort and the style table.

**Events** are `Workbook_Open` and `Auto_Open` (when content is enabled),
`Workbook_BeforeSave` and `Workbook_BeforeClose` (both can cancel),
`Worksheet_Change`/`Workbook_SheetChange` for typed and cleared cells
and for a macro's own changes (32 levels deep at most),
`Worksheet_SelectionChange`, and `Worksheet_Calculate` after an edit
outside a run, for the active sheet when it holds formulas.
`Application.EnableEvents` turns them off. An event raised by an edit is
its own undo step after the edit.

**Functions in cells.** A Public Function in a standard module can be
used in a formula (`=Twice(A1)`). Until the workbook's content is enabled
it is `#NAME?`. `Application.Volatile` makes it recalculate with every
change. Each call outside a run has a 2-second budget, and a failure or
overrun shows `#VALUE!` with the reason in the status bar.

**Refused, with a run-time error that says why.**

- These reach outside the workbook: `Declare` (Windows DLLs),
  CreateObject/GetObject (COM), Shell, SendKeys, AppActivate, Environ,
  Command, the registry (GetSetting, SaveSetting and the rest), every
  file statement and function (`Open`, `Print #`, `Kill`, `Dir`,
  `FileCopy` …), Application.OnTime, Quit, GetOpenFilename,
  Workbooks.Open/Add, Workbook.SaveAs/SaveCopyAs/Close and showing
  UserForms.
- These language features are not supported: GoSub/Return, computed
  `On … GoTo`, the Mid statement, LSet/RSet, `Implements`, `Event`/
  `RaiseEvent` and `WithEvents` handlers.

**Not in M114.** Record Macro and Use Relative References, the form
controls (Insert, Design Mode, Properties) and the Add-ins group are not
built yet. Form controls and ActiveX controls in files are still carried
byte for byte (D-075).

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
3-D charts and ChartEx charts (M110) are read, drawn as well as the model
allows, and written back byte for byte when untouched. M112 adds editable
PivotCharts, including filtering/refresh, source renames and chart sheets.
Their native source association follows Save As; same-filename untouched
imports retain their original chart part.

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
(style and colour parts are not carried); chart commands act on the chart selected on the sheet or shown by a
chart sheet, and moving the cell cursor lets go of the selection; QindaShow's
data-patching writer stays in `show_model`.

## M106 everyday editing (D-123)

The tools a spreadsheet is edited with all day. Everything is one undo step,
works through the real window and the clipboard, and is implemented in
`libs/calc_engine` (the maths, Qt Core/Gui only) and `apps/qindacalc`
(`CalcEditing`, the host side of every dialog in `CalcEditingDialogs.qml`).

**Paste.** Ctrl+V pastes everything the clipboard carries. Home ▸ Clipboard ▸
Paste is a split button whose gallery is Paste, Formulas, Formulas & Number
Formatting, Keep Source Formatting, No Borders, Keep Source Column Widths,
Transpose, Values, Values & Number Formatting, Values & Source Formatting,
Formatting, Paste Link and Paste Special… (Ctrl+Alt+V). Paste Special has All,
All using Source theme, Formulas, Values, Formats, Comments and Notes,
Validation, All except borders, Column widths, Formulas and number formats,
Values and number formats and All merging conditional formats; the operations
None, Add, Subtract, Multiply and Divide; Skip blanks; Transpose; and Paste
Link (only inside the document the cells came from). After a paste the floating
Paste Options button takes it back and makes it again another way. A copy
carries notes, validation, conditional formats, merges, hyperlinks, column
widths and row heights, and puts `text/html` (an Excel-shaped table with inline
CSS) and tab-separated text on the clipboard next to the private block; a paste
of an HTML table from LibreOffice, Excel, a browser or QindaWrite is typed in
cell by cell. Paste Picture and Linked Picture are not offered: the drawing
layer cannot hold a picture of cells.

**AutoFill.** The fill handle (lower-right corner of the selection) drags in
any direction: one number copies and Ctrl makes it a series, two or more
continue their step; dates continue by day, weekday, month or year (read from
the format and the gap); times; text with a number (`Item 1`, `1st`, `007`);
day and month names, short and long; and every custom list. A formula fills
with its relative references adjusted. Double-clicking the handle fills down to
the end of the data beside the selection. The AutoFill Options button then
offers Copy Cells, Fill Series, Fill Formatting Only, Fill Without Formatting,
Fill Days / Weekdays / Months / Years, Linear Trend, Growth Trend and Flash
Fill. Home ▸ Fill is Down, Right, Up, Left, Across Worksheets, Series… and
Justify; the Series dialog has Rows/Columns, Linear/Growth/Date/AutoFill, the
date unit, Trend, Step value and Stop value. Settings ▸ Edit Custom Lists… holds
the built-in day and month lists and the owner's, stored per user and
importable from cells.

**Cells.** Ctrl+Shift+= inserts and Ctrl+- deletes cells: shift cells right or
down (left or up), or the entire row or column; over selected rows or columns
they insert or delete those with no question. Insert Copied Cells and Insert
Cut Cells put the clipboard in and shift the rest. Dragging the selection by
its border moves it (references follow the cells), Ctrl copies it and Shift
inserts it between the cells at the drop. A shift follows Excel's reference
rule — a range follows only when it lies wholly inside the shifted stripe — and
carries conditional formats, validation, merges, hyperlinks, notes, names and
chart references; where Excel refuses, so does QindaCalc, with its message.

**Selections.** Ctrl+click and Ctrl+drag add areas; Shift+F8 (Home ▸ Find &
Select ▸ Add to Selection) makes plain clicks add. The name box and the status
bar list and total every area; formatting, borders and the Clear commands act
on all of them; Copy and Cut say "This action won't work on multiple
selections." F5 or Ctrl+G is Go To (a reference, a name, several references
such as `A1:B2,D4`, or one of the last four); Go To Special selects Notes,
Constants and Formulas (by numbers, text, logicals, errors), Blanks, Current
region, Current array, Objects, Row and Column differences, Precedents and
Dependents (direct or all levels), Last cell, Visible cells only, Conditional
formats and Data validation (all or the same). Find & Select also has the
quick selects Formulas, Constants, Notes, Conditional Formatting and Data
Validation.

**Find and Replace.** Ctrl+F and Ctrl+H open Excel's dialog beside the grid: Within
Sheet or Workbook, Search By Rows or By Columns, Look in Formulas, Values or
Notes, Match case, Match entire cell contents and the wildcards `?`, `*` and
`~`. Format… finds cells by number format, bold, italic, underline,
strikethrough, font or fill colour, alignment or wrapping (Choose Format From
Cell takes the cursor cell's look); Replace Format… gives them one. Find All
lists Book, Sheet, Name, Cell, Value and Formula and a click goes to the cell;
Select All Results selects them. Replace All is one undo step and says how many
cells it changed. Shift+F4 and Ctrl+Shift+F4 repeat the search (Excel's keys; F3 is
Paste Names).

**Clear.** Home ▸ Editing ▸ Clear: Clear All, Clear Formats, Clear Contents,
Clear Comments and Notes, Clear Hyperlinks (the link, not its blue look) and
Remove Hyperlinks (both). The Delete key is Clear Contents: it keeps the cell's
format.

**Sheet groups.** Ctrl+click on a sheet tab adds the sheet to a group and shows
it, Shift+click selects the run from the active sheet, Ctrl+click on a grouped
sheet takes it out, a click on an outside sheet ends the group, and Sheet ▸
Group ▸ Select All Sheets / Ungroup Sheets (also on the tab's menu) do it
without the mouse. The title says `[Group]`. Typing, formatting, clearing,
paste, fills, inserted and deleted rows and columns, widths and heights happen
on every grouped sheet as one undo step; Fill ▸ Across Worksheets copies the
selected cells to the same cells of the others (All, Contents or Formats). The
group is saved as `sheetView@tabSelected` and kept by undo and recovery.

Limits: D-135 adds pending Cut/Paste with reference tracking within one worksheet;
Cut across worksheets/workbooks and grouped-sheet moves remain open. A cell
shift refuses sparklines and scenarios; the
menus export only the dialogs (Go To…, Fill ▸ Series…, Insert Cells… and the
like) — the options of the ribbon dropdowns are ribbon-only to keep the
exported menu tree inside its budget. Gates are in
[verification.md](verification.md#m106-everyday-editing-gates-d-123).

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
- AutoFilter: D-137 adds Filter by Selection to Data and Home ▸ Sort & Filter;
  the sheet's right-click context menu is not extended.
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

## Pending Cut and Paste (M106 follow-up, D-135)

Cut leaves the selected cells in place under an animated dashed outline. Plain
Paste moves them and makes formulas referring to those cells follow, including
references from other sheets and live DrawingML chart series. Insert Cut Cells
uses the same move after inserting room in the chosen direction. Each completed
move is one undo step. A failed paste changes nothing and leaves Cut pending.
Escape cancels the pending move. A later edit to the source or replacement of
the clipboard cancels it too, so stale coordinates cannot remove newer data.

Cut/Paste currently moves within one worksheet. Transfers to another worksheet
or workbook, grouped worksheets and Paste Special of cut cells are refused;
Copy remains available for those transfers. A completed cut is consumed once.

## Chart printing (M105 follow-up, D-136)

Print, Print Preview and Export PDF now include floating charts from their live
cell data. Charts crossing page breaks continue on later pages, clipped to the
page body without covering repeated title rows or columns. Chart sheets print
one chart per page. Page Setup scale, margins, hidden lines, anchor offsets and
Black and White apply. Color charts remain vector in PDF; Black and White uses
a grayscale image. Draft worksheet output omits floating charts.

## Filter by Selection (M108 follow-up, D-137)

Data ▸ Filter by Selection and Home ▸ Sort & Filter can filter by the current
cell's value, fill color, font color or conditional-format icon. A table keeps
its own criteria; a cell in an ordinary data region creates AutoFilter if needed.
Creation and filtering undo together. Other columns keep their criteria. No Fill,
automatic font color and No Cell Icon work too, and saved workbooks preserve the
criteria and hidden rows. Select a data cell below the column headings. Protected
sheets require permission to filter, and creating a filter requires unprotecting.

## M111 Review (in progress)

Review ▸ New Comment (`Ctrl+Alt+M`) starts a native conversation at the current
cell or opens its existing thread. Show Comments lists conversations across
the workbook; Previous/Next navigate by sheet and cell. The dialog supports
replies, editing messages, deleting replies, resolving/reopening and deleting
the whole thread. `Ctrl+Return` posts the draft. The Author field supplies a
local author label; the saved workbook retains authors and UTC creation times.

Edit Note (`Shift+F2`) keeps the legacy note workflow. Convert Notes to Comments
converts all workbook notes in one undo step, preserving their author labels;
compatibility notes belonging to existing native conversations are skipped.
Modern comments and legacy notes both follow cells through edits and sorting.
Copy/Paste and Paste Special ▸ Comments and Notes copy conversations with fresh
message IDs, including tiled and transposed pastes. Undo and crash recovery
retain the full conversation. Sheet object protection prevents annotation edits.

Page Setup ▸ Sheet ▸ Comments and notes ▸ At end of sheet prints each root and
all replies with its cell address and authors. Native conversation text replaces
imported legacy placeholders in the printout. As displayed on sheet prints
legacy notes only. Native threaded-comment/person XML is read and written;
untouched thread parts retain their original bytes. Unknown extensions survive
edits; editing text removes stale mention offsets. Malformed comment metadata
is read-only and retains its original anchors, with a save warning after recorded
row/column edits. Duplicating such a sheet is refused before changing it.
The UI does not send cloud notifications or author mentions.

### Spelling

Review ▸ Spelling (`F7`) checks literal text using the installed Sonnet
dictionaries. A single selected cell checks its worksheet, including notes,
comments, printed headers/footers and native chart text; a multiple-cell
selection checks only those cells. The dialog can instead check selected
worksheets or the entire workbook. Formula results and spill output are skipped.
While editing, select words in a formula or use F7 on a text draft: corrections
stay in the editor until the normal commit, and Escape can still cancel it.

Choose a dictionary language, a suggested or typed replacement, Change or
Change All, Ignore Once/All, Add to Dictionary, or Undo Last. Uppercase words
and words containing numbers can be ignored; URLs and email addresses are
skipped. Added words persist per language in Calc's user settings and apply
across its workbooks. A missing dictionary is reported visibly; dictionaries
and their Sonnet backend are installed through Portage.

Each correction is one undo step; Change All preflights the whole batch across
sheets. It preserves rich runs, unrelated phonetic guides, header fields/font
codes, chart XML and annotation authors/identities. Text stays text even when
a replacement looks like a number or formula. Locked cells, generated output,
protected annotations, resolved conversations and validation conflicts refuse
correction with a reason. An unrelated edit invalidates the current pass;
Restart Spelling reads the current document again.

### Workbook Statistics

Review ▸ Workbook Statistics (`Ctrl+Shift+G`) compares a selected sheet with
the entire workbook: cells with data, tables, PivotTables, formulas, charts,
images, form controls, objects, comment conversations and notes. Workbook-only
rows show sheets, data connections and macros. The last-cell row includes
explicit formatting, merged cells, tables and PivotTable extents, along with
data/formulas; floating drawings and annotations do not extend it. Whole-row
or whole-column formatting can put the last cell at the grid boundary.

Hidden and chart sheets contribute to totals and can be inspected in the
selector without activating them. Counts update after edits and undo. Groups
count once in Objects; their images and charts also count by kind. Retained
drawings and controls are included, while comments' legacy note placeholders
are excluded. Comments count conversations, not replies. Data connections
exclude external workbook links. Macros count the public Subs eligible for the
Macros dialog, by static parsing without running code. An unreadable part or
VBA compile error produces Unknown or At least N and an explanation.

### Check Accessibility

Review ▸ Check Accessibility lists errors and warnings for missing or
placeholder alt text, table headers and structure, default sheet names, blank
sheets, red-only negative number formats and worksheet text contrast. Select
a finding to read its explanation, then use Go to or the offered fix. The
check refreshes after edits while open. Large result sets have Previous/Next
pages; counts include every finding. Hidden sheets are inspected, and must be
unhidden before navigating to their cells.

Fixes add header rows, rename sheets, unmerge cells, change negative-number
formats or use black text on white. Number-format previews show both signs.
The contrast fix also changes rich-text colors and overrides conditional
formatting in the selected cell; other cells keep their behavior. Each fix
is one undo step. Sheet/workbook protection and stale findings refuse changes
with a reason. Blank-sheet deletion keeps at least one visible sheet.

Use All Drawing Objects to edit an existing description, alternate title or
decorative status, including retained shapes/groups and controls. A group's
description summarizes its members. Modern/fallback representations are
edited together. Legacy VML supports title/description and retains its layout;
requesting a decorative flag it cannot store is refused before changing it.

Picture and chart alternate titles, descriptions and decorative flags are
retained through XLSX saves, chart moves, undo and recovery. Metadata edits to
carried charts preserve unrelated drawing extensions and chart content. Older
recovery journals recover this metadata when the source object can be matched
unambiguously; otherwise the recovery notice asks you to review its alt text.
Contrast checks include rich text, conditional formats and table/PivotTable
colors. Inspection reads cached cell values and cannot call macro providers.
Unavailable conditional-format functions and unreadable retained parts produce
coverage notices. Review drawing text, images of text, rights-management
permissions and color-only meaning manually; a check cannot certify that all
content is accessible.

### Allow Edit Ranges

Review ▸ Allow Edit Ranges manages exceptions for locked cells on a protected
sheet. On an unprotected sheet, choose New or Modify, enter a unique title and
cell references such as `=$A$2:$B$4,$E$8`, and keep, replace or remove the range's
password. Use Current Selection fills the reference field. Save Range and
Delete each make one undo step. Protect Sheet opens the normal protection
dialog. Definitions survive saves, copies, undo/recovery and structural edits,
including Excel 2010 definitions and their password verifiers/descriptors.

On a protected sheet, editing a password range asks for its password and then
continues the pending edit. A wrong password keeps the prompt open; Cancel
leaves that edit unapplied. You can also unlock a selected range in the manager.
An accepted password lasts for this document session. Lock Password Ranges
Again revokes password grants; passwordless ranges remain editable by everyone.
Reload/recovery and protection cycles require passwords again. Formatting and
sorting still follow their command-specific protection rules.

User Permissions inspects a range's Windows user/group list. Choose Modify on
an unprotected sheet to add a SID, resolve `DOMAIN\account` with Check Name,
allow editing, require the password, or remove an entry. Done keeps a draft;
Save Range commits it with the rest of the definition in one undo step. Cancel
discards the permission draft. Without a range password everyone can edit,
regardless of the Windows list.

On a domain-configured Linux system, QindaCalc checks the current system UID
through Winbind and obtains its full Windows group token. A matching permission
lets that account edit without a range password. No domain password is collected.
Account results expire after 30 seconds; Check Signed-in Account refreshes them.
Lock Password Ranges Again revokes password grants while legitimate account
permissions remain effective. Failed identity lookup falls back to the range
password and explains the missing system integration. Literal SID authoring
works without Winbind or a domain connection.

Ordinary explicit allow/deny edit lists can be authored. Conditional,
object-specific, generic-mapped or additional integrity rules remain retained
metadata and cannot grant access here; the password route remains available.
Unfamiliar rules are never silently rewritten. Excel's ignored descriptor child
elements are retained but do not authorize edits. Identity state is never saved,
copied into a workbook or recovered from a journal.

VBA exposes these definitions through `Worksheet.Protection.AllowEditRanges`:

```vb
Dim editable As Object
Set editable = ActiveSheet.Protection.AllowEditRanges.Add("BudgetEntry", Range("B2:B8"), "range-key")
ActiveSheet.Protect
editable.Unprotect Password:="range-key"
Range("B2").Value = 12
```

Definitions and user lists can be changed on an unprotected sheet. Collection
items remain attached to the same range after a title change, structural edit
or collection-index shift; deleting and recreating a title cannot retarget a
held object. `Range` is read-only and exposes every area through the VBA
Areas collection (D-139). `Title`, user
`Name` and user `AllowEdit` are writable. Name resolution uses the same bounded
system Winbind bridge as the manager, with literal SID support offline.

`Unprotect` unlocks the range for this document session, leaving the sheet's
protection and cell Locked formatting intact. Supplying a password checks it
on a worker. Omitting it uses account access, an existing grant, or the normal
range-password dialog. Unlocking alone creates no Undo step or recovery change.
Stopping a macro cancels a pending prompt/check and prevents a late grant. All
definition edits in a macro share its one Undo step. Worksheet functions cannot
change definitions or unlock ranges.

M111 remains in progress for advanced Windows rule coverage and mention/cloud
notification authoring. M114 still requires the remaining multi-area
copy/paste and structural integration described below.
Native DrawingML shape/text-box spelling and the implemented AutoCorrect,
address-skipping, repeated-word and personal-dictionary options are described
under Calc Options below. Text in unmodelled drawing objects still follows M109.
See [the parity tracker](plans/excel-parity.md).


### Worksheet and workbook protection from VBA (D-138)

Worksheet.Protect accepts all sixteen Excel arguments, both by name and by
position. Contents, DrawingObjects and Scenarios default to True; the Allow
permissions and UserInterfaceOnly default to False. Targets are independent:
a drawing-only protected sheet can still accept cell input. Locked and hidden
scenario definitions follow scenario protection separately from cell contents;
unlocked scenarios remain editable.

```vb
ActiveSheet.Protect Password:="sheet-key", UserInterfaceOnly:=True, AllowFormattingCells:=True
Debug.Print ActiveSheet.ProtectContents, ActiveSheet.ProtectDrawingObjects, ActiveSheet.ProtectScenarios
Debug.Print ActiveSheet.ProtectionMode
Range("A1").Value = 12
```

UserInterfaceOnly keeps user edits protected and lets macros make changes.
ProtectionMode reports that session mode. It survives code reload and ordinary
cell Undo, but expires after a protection change or document/session reopening.
Save and recovery never store it: reapply Protect in the newly opened session.
Reapplying password protection requires the current password. Reapplying only
the mode creates no Undo entry or recovery change. Held Worksheet and Range
objects survive snapshot Undo; sheet copies have fresh identities and inherit
neither this mode nor password-range access.

Unprotect clears all worksheet protection targets. If a password is required
and omitted, Calc opens a masked password prompt; Cancel or Stop refuses the
pending operation. Explicit wrong passwords report a VBA run-time error.
Global formatting permissions cover unlocked cells too, and sorting requires
both AllowSorting and authorization for every affected cell, including granted
Allow Edit Ranges. Range.Locked cannot be changed by ordinary protected macros.

Workbook.Protect accepts Password, Structure and Windows. Structure and Windows
both default to False. ProtectStructure and ProtectWindows report them.
Workbook.Unprotect checks the current password and clears those two targets,
while retaining separate revision/sharing protection metadata.


### Multiple-area VBA ranges (D-139, in progress)

```vb
Dim inputs As Range, area As Range
Set inputs = Range("A1:A3,C1:C3")
inputs.Value = 7
inputs.Font.Bold = True
For Each area In inputs.Areas
    Debug.Print area.Address, area.Count
Next
Debug.Print WorksheetFunction.Sum(inputs)
```

The gaps stay untouched. Areas is read-only, indexed from one, and supports
Item(Index:=...), Count and For Each. Address includes every area. Union and
Intersect work with separated ranges on one worksheet; an empty intersection
returns Nothing. Reference names, Evaluate, worksheet functions and UDF range
arguments preserve the areas. Functions that require a rectangular argument
report an error for multiple areas.

Value/Value2 reads return the first area's value or two-dimensional array.
Rows, Columns and Item indexing also refer to the first area. For Each over
Cells or the range itself visits all cells. Scalar values and formulas,
Font/Interior formatting, clears, dimension writes and Find cover all areas.
HasFormula is True for all formulas, False for none and Null for mixed cells.
Count raises overflow beyond 2,147,483,647 cells; CountLarge handles the whole
worksheet without materializing its cells.

A content write checks all cell permissions and array boundaries before
writing. Canceling the password for a later area leaves all cells unchanged
and creates no Undo step. A successful macro still creates one Undo step, and
its change event receives the complete multi-area Target. Previously granted
access remains session state; cancellation does not rewrite range definitions.
Assign arrays to individual Areas: Excel's multi-area array assignment is not
properly supported, and Calc refuses it explicitly.

D-140 adds Select for multiple areas. Activate requires one cell inside the
current selection and moves the active cell without resizing any area. Selection
imports the complete grid selection; the final view keeps it even if the macro
used ScreenUpdating = False. Worksheet_SelectionChange and
Workbook_SheetSelectionChange receive the whole Target, honor EnableEvents and
share one Undo step when their handlers edit cells. An active-cell move alone
does not fire SelectionChange. The selected areas and active cell survive
sheet switches within the session. Ctrl+click, Delete/Undo and ordinary cursor
navigation also work after a macro changes the selection.

Remaining work includes multi-area destination paste and partial-cell structural operations,
multi-area name authoring, exact complex-overlap
area topology/order and mixed formatting/Text/geometry getters. D-144 adds
whole-line/default-format property writes and nonadjacent line edits. D-142 adds held coordinates following structural edits and Insert
CopyOrigin inheritance. Operations that
still require one rectangle refuse before mutation. These remain required
parity work alongside Record Macro, form controls and the other M114 follow-ups.


### Nonadjacent Copy and shared VBA Paste Special (D-141)

Copy accepts separated selections that become one rectangle when unused rows
and columns are removed. For example, A1,C1,A3,C3 copies as a 2-by-2 block.
Selections with holes in that layout refuse and leave the clipboard intact.
Cut requires adjacent cells. The copied block keeps original cell addresses,
so Paste Link and copied formulas still refer to the correct source positions.
Rich clipboard version 5 carries those mappings; older versions 3/4 still read.

VBA uses the same capture and Paste Special engine as the desktop:

```vb
Range("A1,C1,A3,C3").Copy
Range("F5").PasteSpecial Paste:=xlPasteValues, Transpose:=True
Range("J5").PasteSpecial Operation:=xlPasteSpecialOperationAdd, SkipBlanks:=True
```

A copy is a detached snapshot. Changing the original cells afterward does not
change its copied constants. Copy without Destination also publishes rich data,
formatted HTML and display text to the system clipboard; VBA Paste reads the
current clipboard, including data copied by other applications. All twelve
native Paste types are available, along with Add/Subtract/Multiply/Divide,
SkipBlanks and Transpose. Notes, conversations, validation, conditional formats,
rich text, merges, dimensions and style parts use the existing desktop behavior.

Pastes check destination geometry, array/data-table/PivotTable boundaries,
merges, comments and cell permissions before creating their macro Undo step.
Same-sheet VBA Cut uses the structural move engine so formulas referencing the
moved cells and their annotations follow. Multi-area destination paste,
cross-sheet/workbook Cut and pending system-cut consumption from VBA remain
required work. Large transfers are bounded to four million cells; sparse
whole-line transfers and filtered-copy visibility also remain to be completed.


### Live Range references and Insert/Delete (D-142)

Held VBA Range, Areas and Font/Interior objects follow whole-row/column edits,
cell shifts and same-sheet moves made by either the engine or the window. They
also follow document Undo/Redo, including a new branch of edits. Fully deleted
references fail with error 1004 instead of writing to replacement cells; Undo
can restore them. A recovered/newly loaded workbook starts a fresh reference
lineage. Pending VBA Cut follows its source coordinates until Paste, and
FindNext/FindPrevious keeps the search scope with its original cells.

Rectangular Insert/Delete supports cell shifts and named arguments:

```vb
Range("B2:C4").Insert Shift:=xlShiftDown, CopyOrigin:=xlFormatFromRightOrBelow
Range("B2:C4").Delete Shift:=xlShiftUp
Rows(2).Insert CopyOrigin:=xlFormatFromRightOrBelow
```

CopyOrigin defaults to the left/above format and can instead use right/below.
Whole-line insertion preserves sparse row/column default formats and explicit
cell overrides. Invalid directions/origins, partial arrays, occupied grid edges
and protection refusals leave history and cells unchanged. Omitted Shift uses
a shape heuristic (vertical for squares/wider ranges, horizontal for taller
ranges); exact equivalence for every native Excel edge case remains open.
D-144 adds nonadjacent whole-line structural edits and general whole-line
format-property writes. Partial multi-area shifts and the remaining M114
features are still required work.


### Cut between worksheets and shared desktop/VBA Cut (D-143)

Cut/Paste moves cells between worksheets in the same workbook, including Insert
Cut Cells. Formulas that refer to moved cells follow them; moved formulas keep
references to cells left on the original sheet. Formatting, notes, conversation
identities, merges, tables, links and modeled rules move together. Undo restores
both sheets in one step.

```vb
Dim held As Range
Set held = Worksheets("Source").Range("A1:B3")
held.Cut Worksheets("Destination").Range("D5")
Debug.Print held.Worksheet.Name, held.Address
```

Held references follow onto the destination sheet and through later edits and
Undo. Worksheet-qualified local names keep the original definition even when
the destination has a same-named definition. The qualifier also works with
named LAMBDA calls and follows sheet renames.

A desktop Cut can be consumed by `Worksheet.Paste`; a VBA Cut is available to
the desktop when the macro returns. Successful paste consumes the pending Cut
once. Replacing the clipboard during a password prompt aborts the pending move
without deleting source cells or adding an Undo step. Copies continue to use
the rich/text/HTML clipboard.

Cross-workbook Cut, larger sparse transfers, grouped transaction preflight and
multi-area destination operations remain open. Cross-sheet moves that touch
scenario-changing cells or unsupported block metadata refuse explicitly.


### Nonadjacent rows and columns (D-144)

Insert Rows/Columns and Delete Rows/Columns apply to every selected area.
Overlapping or adjacent selected lines are handled once. Insert/Delete Cells
also offers entire-row/column operations for nonadjacent selections; when whole
lines are already selected, the shortcuts act directly on them. The resulting
selection follows the inserted/replacement lines. Grouped sheets are all checked
before any change and share one Undo/Redo step. A refusal on any sheet leaves
all sheets unchanged.

```vb
Union(Rows(2), Rows(5)).Insert CopyOrigin:=xlFormatFromRightOrBelow
Union(Columns(2), Columns(4)).Delete
Rows(8).Locked = False
Columns(3).NumberFormat = "0.00"
```

VBA whole-line formatting applies to future blank cells, with existing cell
formats preserved except for the changed property. `Cells.Locked = False` uses
sparse defaults over the entire worksheet. Protected line deletion checks every
cell, including blanks; permission to edit a locked range's values is distinct
from unlocking its cells. Multi-area partial-cell shifts still refuse explicitly.
The 4-million-cell bound applies to explicit format expansion, not the logical
size of a sparse whole-row/column format. Insertion refuses cumulative overflow
of values/formulas, explicit formats or annotations at the grid edge.

Mixed header/cell selection-kind fidelity, remaining multi-area transfers and
partial structural operations, grouped Cut/other grouped rollback and the rest
of the parity program remain open.


### Grouped content and formatting transactions (D-145)

Typing, batch cell input, Clear commands, style/border changes and row/column
resizing check all grouped sheets before changing any of them. Canceling a later
range password, encountering a protected sheet, or failing a Stop validation
leaves all target cells and Undo history unchanged. A successful command creates
one Undo/Redo step across every target sheet. The visible active sheet stays in
place while a different sheet's range is being authorized.

If a password dialog allows an intervening edit, a sheet switch or a group change,
the pending command is discarded and the newer user action is preserved. Earlier
successful range-password grants remain valid for the session. Formula
recalculation sees the completed grouped edit. Whole-row/column formatting keeps
its logical extent, including blank cells typed later; whole-sheet clearing uses
sparse storage.

Paste, Fill/Series/Justify, block shifts/moves and Fill Across Worksheets still
require migration from their older grouped replay/rollback paths. Grouped Cut,
remaining multi-area operations and the full Excel parity program remain open.


### Grouped Paste and Fill transactions (D-146)

Paste, AutoFill, directional Fill, Series, Justify and Fill Across Worksheets now
check every destination before changing any grouped sheet. A later permission,
merge/array boundary, invalid series source or text-extension refusal leaves the
whole operation unchanged. Canceling a later range password also preserves every
target and its Undo history; edits made while a prompt is open are retained and
the pending operation is abandoned.

A successful operation has one Undo/Redo step. Fill reads its source cells
without requiring permission to change those sources. Fill Formatting Only uses
the worksheet's formatting permission and keeps cell values. Copied comments
survive repeated tiles and a partial final tile, with fresh message identities.
Erasing cells during Paste or Justify respects manual calculation.

Grouped block Insert/Delete/Move and Cut still need their transaction migration.
Sparse/filtered transfers, remaining multi-area operations and the wider Excel
parity program remain open.


### Grouped block edits (D-147)

Block Insert/Delete, Insert Copied Cells and drag moves/copies now check every
grouped sheet before writing. An insertion followed by a move or paste is planned
without changing the live workbook. A later refusal or password cancellation
leaves every target unchanged. Successful operations update references and share
one Undo/Redo step and final recalculation.

Blank cells inserted down/right inherit formatting from above/left. Plain-text
clipboard data inserted into those cells keeps that inherited format. Insert
Copied Cells respects destination range access as well as insertion permission.
A Cut token is checked once immediately before its move and consumed only on
success. Cross-sheet Cut keeps its single-source contract; grouped clipboard Cut
and cross-workbook Cut are still open.

D-148 below closes the active-only Format Cells/number-adjustment, named-style
and tab-color routes found by the D-147 audit.
Sparse/filtered/whole-line transfers and the remaining Excel parity milestones
also remain open.

### Grouped formatting commands (D-148)

Format Cells applies its touched fields, borders and merge choice to every
selected area of every grouped sheet in one transaction. A permission or size
refusal leaves all targets unchanged. Increase/Decrease Decimal uses each
sheet's own cached values and format; font-size and other relative adjustments
apply once where selections overlap. Whole rows, columns and the entire sheet
retain sparse defaults for cells entered later.

Applying a named cell style and creating/applying a new style use the same
all-target checks. The definition is added only when application can succeed,
and Undo restores both the style list and all selected cells. Merge/Unmerge
commands cover the full selection and group; Unmerge also recognizes a selection
inside a merge. Tab colour changes affect the selected tab group, including
peers whose colours differ from an already-matching active tab. Workbook
structure protection prevents tab-colour changes.

This covers the formatting transaction gaps identified in D-147. Exact native
comparisons for mixed-value decimal adjustments and protected named-style
combinations, large sparse borders, complex mixed-line selections, merge
conflict/overwrite behavior and exact native comparisons stay open. D-149 below
closes Default Width grouping and the modeled Format Painter paths.

The whole-sheet formatting stress test also closed the sparse XLSX export
bottleneck recorded in D-078: the writer visits stored cells, comments and
formatted rows instead of every coordinate in their bounding rectangle. A1 and
XFD1048576 can share a sparse worksheet without a multi-billion-cell save scan.
The upstream submodule stays pristine; the build applies the tracked patch to a
local generated source (see `patches/README.md`).

### Grouped Format Painter and Default Width (D-149)

Format Painter now uses a detached sparse snapshot and an all-target preparation
step before writing. Whole lines keep formats outside the viewport, including
row/column default precedence and explicit Normal. Merges follow complete tiles;
conditional rules retain their formula anchors and shared scope. A refusal on
any grouped sheet leaves the workbook and Undo history unchanged. Protected
formatting cannot change the effective Locked or Hidden flags, even through
whole-line defaults.

Default Width applies to the selected sheet group, checks column-formatting
permissions, and leaves explicit widths intact. Its dialog reads the actual
sheet default even when a separately sized column happens to occupy the old
sample position. Invalid non-finite input is rejected.

Both commands retain one Undo/Redo step and file persistence. D-149 closes the
active-only paths identified in D-148; complex painter selections, opaque rules,
rich-run fonts, native comparison of validation/comment behavior and the broader
Excel parity plan remain open.


### Floating-picture fidelity (M109 in progress, D-150)

Imported pictures retain fractional offsets, cropping, rotation, flips,
move-with-cells / move-and-size-with-cells / absolute placement, aspect and
object locks, and print/hidden flags. Source media bytes, hyperlinks, effects
and unsupported styling survive XLSX saves through relationship-aware carry.
Cropped and rotated pictures now render at the sheet's zoom, and Print/PDF
continues pictures across page breaks with repeated-title clipping and
monochrome output. Recovery retains the new picture state. Two-cell pictures
follow both markers through line and block edits; a Cut carries the entire
picture with its first marker, subject to worksheet bounds.

The underlying column geometry also round-trips consistently: an implicit
model default is written explicitly, and source width overrides beyond used
cells are read without materializing defaults across all used columns.

D-151 below adds picture selection and editing controls. M109 is not
complete: general shapes, text boxes, WordArt, SmartArt, icons, equations,
Draw, in-cell objects and IMAGE remain. Advanced source effects and custom
picture shapes are preserved but not yet drawn; mixed-object stacking,
linked pictures, sheet-copy drawing support and exact font-dependent width
conversion also remain open. See [D-150](decisions.md#d-150-preserve-floating-picture-geometry-and-drawingml-details)
and [verification](verification.md#m109-picture-fidelity-gates-d-150).


### Picture editing (M109 in progress, D-151)

Click a floating picture to select it. Drag its body to move it, one of eight
handles to resize it, or the round handle to rotate it. Aspect lock or Shift
keeps proportions, Ctrl resizes around the centre, and Shift snaps a rotation
to 15-degree steps. Arrow keys nudge (Ctrl uses a larger step), Tab cycles
visible pictures, Escape deselects and Delete removes the selected picture.
Moving or deleting another object never retargets this selection.

Insert ▸ Picture Tools, the Picture Format ribbon and the picture context
menu share Format Picture, quarter-turn rotation, flips, Reset Crop and Delete.
Format Picture edits size/position in centimeters, inches or pixels, crop,
placement, locks, print/hidden flags, name and alt text. Its object selector
includes hidden pictures. Each accepted edit is one Undo step. Protected,
locked pictures refuse edits; unlocked pictures remain editable. A stale
dialog or drag refuses to overwrite a newer object or geometry change.

Multiple selection, arranging with other object
kinds, visual crop/Fit/Fill handles, advanced effects and other DrawingML locks
remain open. Copy/Cut now operates on the selected picture (D-152 below).
M109 remains in progress.
See [D-151](decisions.md#d-151-edit-pictures-through-stable-identities-and-one-document-command-path)
and [verification](verification.md#m109-picture-editing-gates-d-151).

### Picture clipboard (M109 in progress, D-152)

Copy a selected picture with Ctrl+C and paste it at the active cell with Ctrl+V,
within a worksheet, on another sheet or in another QindaCalc window. Pictures
retain their editable crop, rotation, flips, size, placement, alt text and
imported drawing details. The clipboard shares only the selected picture's
assets and also offers a rendered PNG for other applications. Pasting an image
from another application creates a floating picture.

Ctrl+X leaves the picture in place until Paste succeeds. Protected targets
and stale cuts leave both workbooks unchanged. Escape cancels Cut; a source
edit turns the captured clipboard picture into a copy. A same-workbook move
is one Undo step. Across windows, each document has its own Undo step.
Copying a locked picture is allowed; moving it on a protected worksheet is
refused. Cell-specific Paste Special choices do not apply to pictures.

Cell-range Paste Picture and Linked Picture are separate features and remain
open. See [D-152](decisions.md#d-152-transfer-editable-pictures-without-carrying-unrelated-workbook-data).

### Native shapes and text boxes (M109 in progress, D-153)

Insert Shape and Text Box create editable DrawingML objects. Select an object
to move, resize, rotate, nudge or delete it; double-click or choose Edit Shape
Text to edit its rich text in place. The draft keeps its own Undo/Redo, commits
as one workbook edit and is committed before Save. Native run formatting and
theme references survive text changes. Format Shape provides geometry, fill,
outline/arrows, text layout, placement, locking, printing and alt text.

Shapes follow sheet/cell structural edits, duplicate with fresh identities,
participate in recovery and accessibility, and render through the shared
DrawingML renderer for the grid and PDF. Native connector IDs follow retained
target identities across saves. See [native drawings](drawings.md) for the
storage/transaction contracts and remaining features. D-154 replaces the
partial preset table with all 187 native DrawingML definitions and layered
geometry. D-155 adds editable shape Copy/Cut/Paste, retaining source appearance
across workbook themes and preserving both documents' Undo on a move. Combined
geometry, native-file, app, print and shared-consumer gates pass. Multi-selection/arrange,
adjustment handles, advanced effects, WordArt/SmartArt and the other M109 tools
remain open.

D-156 gives native pictures, charts and shapes one stack for screen painting,
mouse picking and PDFs, including Page Layout. New objects go on top; source
identity and connector IDs remain independent of order. Recovery and native
XLSX preserve the stack, including carried charts and unsigned picture IDs.

## Worksheet views and status statistics (M113, D-130)

The View ribbon’s Worksheet Display group offers Gridlines, Headings, Formula Bar and Zero Values. The first,
second and fourth belong to the current worksheet and save with the workbook;
Formula Bar is an app preference shared by its open windows. Print settings
remain independent. Custom Views remember the worksheet display flags too.

Zoom to Selection fits the selected areas into the grid using visible line
sizes, within 10–400%. View ▸ Status Bar Statistics selects Average, Count,
Numerical Count, Minimum, Maximum and Sum. Count includes nonblank text,
booleans and errors; numeric statistics use only numeric values. Filtered-out
rows are excluded; overlapping selected areas are counted once. The calculation
walks populated cells, so even a full-column sparse selection has statistics.

View ▸ Page Layout keeps cells and floating objects editable on paper pages.
It uses the printer's paper size, orientation, margins, scale/Fit To, manual
breaks and repeated titles; headers and footers use the same native field,
formatting and picture renderer as printing. Click a header/footer margin to
open its editor. The rulers measure the active page in inches; drag the
horizontal margin markers to change page margins. White Space hides or shows
the top/bottom paper margins. Freeze/Split remain stored for Normal view and
are inactive while Page Layout is shown.

Each print area starts its own pages. The unused portion of a final page stays
editable; navigating outside all displayed areas opens an editing page labelled
Outside Print Area, without changing an explicit Print Area. Cells outside an
explicit area are shaded. Pagination stores independent row/column bands and
paints visible intersections, so a sparse sheet reaching the last worksheet
cell does not allocate a list of millions of page objects.

Normal, Page Break Preview and Page Layout remember separate zoom levels per
worksheet. The active mode, zoom levels, ruler and White Space settings save to
XLSX and recovery. Main-window mode/zoom changes do not add undo steps; changing
cell content with Undo keeps the user's current view. Custom Views can restore
their saved mode/ruler/zoom. Workbook Display controls horizontal/vertical
scrollbars and sheet tabs independently, with native file/recovery persistence.

Saving, Save as Template, Print/PDF and closing first flush pending cell,
formula-bar and native shape text through the normal edit/validation paths.
A refused cell entry remains in its editor and prevents the output operation.
Exporting a template then keeps the current document filename and history,
including the normal undo step for an accepted pending edit.

The remaining M113 features are tracked in [Excel parity](plans/excel-parity.md).

### M112 advanced PivotTables (in progress, D-129)

Insert ▸ Recommended PivotTables examines the chosen source, offers useful
category/value combinations and shows their actual summarized values before
insertion. It prefers concise category fields, excludes date columns from
numeric measures and suggests counts for text-only data. These are ordinary
editable PivotTables; choosing another source updates the recommendations.

PivotTable Analyze ▸ Show Report Filter Pages creates one worksheet per
visible report-filter item. Each page retains the layout, other filters and
style, shares the original cache and selects that item. Names are sanitized,
limited to Excel's 31 characters and made unique. All pages are prepared
before any is inserted; creation is one Undo step and respects workbook
structure protection. Refreshing the shared cache updates every report page.

PivotTable Analyze ▸ PivotChart creates a chart linked to the selected pivot.
It uses the existing chart editor for formatting, placement and chart-type
changes. The field list, filters and layouts remain available while its chart
is selected. Chart points exclude subtotal and grand-total lines, include
hierarchical item captions and follow pivot filtering, movement and refresh.
The chart’s modeled styles and formatting survive those updates. Existing
pivot-specific format rules still follow the earlier preservation contract:
untouched rules are carried, while rewriting a pivot can drop unmodeled rules
with a save warning. Scatter, stock, bubble and ChartEx
kinds are excluded. Select Data and Switch Row/Column are unavailable for a
PivotChart; change the pivot's fields to change what it plots. Native XLSX
saves retain `c:pivotSource` with the actual output workbook filename, so
Save As keeps the association. Imported PivotCharts can be edited or deleted.

Cache-wide edits (Refresh, grouping, ungrouping and calculated fields) check
every connected report's sheet protection before writing. A protected report
blocks its entire shared cache unless Use PivotTable reports is allowed.
Refresh All still updates independent permitted caches in one Undo step and
reports the refused caches after the permitted work completes. If no cache
refresh succeeds, it creates no Undo entry or dirty-document notification.
Reading protected source data is allowed. Layout, clear, move, source and
report-page commands check the actual pivot sheet; Move also checks its
destination, even when the active sheet is elsewhere.

PivotTable Analyze ▸ Fields, Items & Sets now includes Calculated Item,
Solve Order and List Formulas alongside Calculated Field. Choose an ungrouped
row or column field to add, rename, modify or delete one of its calculated
items. Formulas can use named members, qualified `Field[Item]` references,
item intersections and absolute or relative positions in the displayed order.
Named hidden operands remain available; positional references skip hidden or
filtered items and follow sorting. Formulas use the existing scalar function
engine and reject worksheet references, arrays and circular dependencies.

Selecting a calculated item's value cells enables cell-specific formulas in
the dialog. Entering a formula directly in such a cell uses the same command;
a multi-cell edit is one Undo step. Solve Order moves formulas up or down,
with later matching rules taking precedence at intersections. List Formulas
creates a worksheet with fields, item scopes, formulas and solve order.
Cache edits prepare all connected reports, refuse protected targets or
colliding future extents, and preserve Undo/Redo and crash recovery.

Calculated items retain separate Sum, Count, Count Numbers, Minimum, Maximum
and Product semantics; Count formulas can produce fractional values. Excel's
restrictions on Average, variance, standard deviation, custom subtotals,
grouped target fields and report-filter target fields are enforced. Native
XLSX writes cache calculated-item rules and the shared/table item flags,
including per-value-field and member-specific overrides. Refresh remaps
identities, retains missing named operands as zero and refuses a newly
introduced source member that collides with a calculated item's name.

Insert ▸ Slicer creates an on-sheet filter for an ordinary PivotTable or
Excel table. Insert ▸ Timeline offers date fields from an ordinary PivotTable.
The field chooser can insert several selectors together. Click an item to
filter; use Ctrl, Shift, dragging or Multi-select for multiple members. A
timeline selects calendar years, quarters, months or days, including a dragged
date interval. Clear Filter removes that selector's constraint. Settings edit
names, captions, styles, columns/button height, cross-filter display, retained
and new items, timeline labels/level, size, placement, protection and printing.
Report Connections connects ordinary reports that use a compatible source.

Selectors filter connected reports atomically, including fields absent from
the visible layout. Other report filters contribute to the no-data display.
Changing a report's manual filter updates its selectors; refreshing, grouping,
renaming calculated items, moving a report or copying its sheet retains the
corresponding identities and filters. A removed source field must be
disconnected from its selectors first. Table slicers use the table's real
AutoFilter; inserting or styling one preserves an existing custom filter.
Protected connected reports refuse the whole filter change.

The contextual Slicer/Timeline ribbon exposes Settings, Report Connections,
Clear Filter and Delete. Selecting a selector temporarily hides the PivotTable
Fields pane without changing its Field List preference, leaving room at narrow
window widths. Drag the frame to move it or use its resize handles;
Alt+arrows nudges it. Arrow/Tab keys move button focus, Space/Enter activates it,
F2 opens settings and Delete removes the object. Selectors share drawing order,
worksheet placement, page clipping and PDF printing with pictures, charts and
shapes. Object changes, filter changes, sheet copies, Undo/Redo and crash
recovery retain stable identities. Selector Copy/Cut and cell Paste Special
are unavailable while an object is selected; these commands cannot affect a
latent cell selection.

XLSX saves author native slicer/timeline definitions, their caches, worksheet
relationships and DrawingML references. Timelines use a separate native data
cache. Imported ordinary selectors are editable; unsupported OLAP/native
variants retain their original package data. Untouched native parts retain
unknown data, while edited known fields merge into their native definitions.

Ordinary-item captions and collapse state, scoped pivot formatting,
additional imported calculated-item area modes, group-scope conversion and
calculated-field deletion remain open beyond this installation cutoff.
Group changes that invalidate a calculated-item scope are refused until scope
conversion is implemented. Calculated-item expansion is
bounded to one million measure combinations and dependency depth 128; positional
formulas must stabilize with the current filter/sort order within 16 passes.
The full Excel parity program is not complete.

### Native chart-sheet saves (M112 follow-up)

A chart moved to a new chart sheet now saves correctly even when the workbook
was created in QindaCalc and has no original Excel package. The file writer
keeps pictures, shapes and their relationships already present in the drawing,
with the chart behind them. Chart-sheet object editing controls remain a
separate capability; this change prevents their file data from being dropped.


## M110 modern charts (D-127, in progress)

Insert Chart and Change Chart Type include native ChartEx Histogram, Pareto,
Box and Whisker, Waterfall, Funnel, Treemap and Sunburst. Recommended Charts
ranks candidates from the selected cells (numeric observations, dates,
category levels, signed changes and part-to-whole data); the choices remain
editable in the ordinary chart dialog and preview uses live cells.

The shared `office_chart` library reads and writes `cx:chartSpace`, resolves
formula-backed dimensions against the workbook, refreshes sparse caches on
save, and keeps formulas attached through structural edits. Histogram bins
use Scott's rule by default, with width/count/category and underflow/overflow
controls. Box plots distinguish inclusive and exclusive median halves, draw
1.5-IQR whiskers, and offer mean markers/lines and inner/outlier points.
A box series with categories computes one distribution per category path;
without categories each numeric column is one sample. Quartiles and marker
visibility belong to the selected series, so formatting one series cannot
change another series' statistical choices. Uneven-depth hierarchy rows end
at their last nonempty label; a parent with a direct value and child rows
retains both contributions.
Waterfalls keep a running total and expose connector lines and numbered total
columns. Funnel widths follow values; hierarchy charts use the category
columns before the final numeric column, preserving parents and children.
Treemap tiles preserve area and sunburst rings preserve each parent's angle.
All are painted by the same Core/Gui chart renderer used elsewhere in the
suite; there is no chart-specific Quick rendering engine.

Native XLSX chart parts use the ChartEx content type and relationship, and
can be created, reopened, edited, moved and saved. Imported untouched chart
parts retain their bytes. Change Chart Type across classic/ChartEx formats
updates the drawing reference together with its part type. On chart sheets,
it preserves the original frame and other drawing objects; a retained picture
survives native/classic conversion. Missing category dimensions get automatic
1-based labels. The Format pane
edits modern layout choices, series/point fills, titles, legend and labels.
The existing fourteen Chart Styles and eleven Quick Layout commands also
apply to native charts, using explicit DrawingML formatting and readable
text on dark backgrounds. A fill/line edit preserves imported layout choices
and extension markup; selecting the existing chart kind is a no-op.
Select Data retains live workbook references and stored literal values, even
when hidden or unrelated native series precede them. Renaming/reordering a
visible series keeps its caches and formatting; shared data is isolated before
changes. Pareto companions retain their style and owner relationship. Stored
values are identified in the dialog and can be replaced by a cell range.
Cache refresh preserves level names and imported metadata, and unchanged
numeric values retain their original spelling. Native dimensions without
cached levels still retain their formulas; hidden `_xlchart` names, scoped
names, dynamic/table ranges, array formulas and existing external-link caches
resolve through the workbook engine. Native label collections keep
per-point text/number formats, positions, explicit hides and extension markup.
Histogram/Pareto/waterfall labels use derived counts/amounts and their selected
inside/outside positions; hierarchy label visibility controls both leaf and
parent annotations. Funnel stage names are separate category labels, so
hiding value labels does not erase stage names. Point fills inherit the
series outline, and box whiskers/medians follow the series or point stroke.
Hiding native labels keeps their Format editor available, and restored
formatting refreshes the pane during undo/redo. Each UI change uses the
existing one-step chart undo command and chart sheet workflow.

Chart Format exposes move-with-cells, move-and-size-with-cells and fixed
worksheet placement, aspect ratio, worksheet protection and printing flags.
The grid, print renderer and structural edits use the shared drawing frame;
cell cuts move both markers exactly once. Absolute charts remain fixed when
the grid changes, and resizing keeps fractional positions. Selection follows
a chart UUID when earlier charts are removed. Recovery retains every placement
field and accepts older payloads with the original 480×320 chart defaults.
XLSX reads one-cell, two-cell (including `editAs`) and absolute anchors with
nonstandard namespace prefixes. Native charts in MC alternatives remain
editable without importing their fallback pictures as extra objects. Source
frame hyperlinks/extension relationships and unknown locks survive copying;
newly written worksheet and chart-sheet anchors retain protection, visibility
and print settings. Chart-sheet primary IDs are reserved before connectors
are mapped; copied source frame links and unknown locks survive the move.

This is an implementation checkpoint, not a declaration of complete M110
parity. Remaining checks and work include richer native ChartEx elements,
Excel-equivalent hierarchy packing/label placement and modern-chart editing through Show
and Write's table projections. The shared native reader/painter is available
there, but those apps' complete import/edit/export integration remains open.
XLSX saves include [real compatibility images](chart-compatibility.md) for
older readers while retaining editable native charts. Images refresh from the
saved data and current document theme, respect the frame and object flags, and
do not accumulate across repeated edits. The funnel legend uses the stage
colors, including explicit point overrides. Core-only library exports retain
existing images with a warning when no GUI font service exists; unknown native
feature versions retain their own compatibility image.
### Workbook appearance and properties

Page Layout ▸ Themes edits the document's 12 theme colors and heading/body
fonts, restores the Office theme, imports a theme from THMX/XML or an Office
document, and exports the current theme to THMX. Linked colors/fonts update
throughout the workbook; explicit colors and fonts remain unchanged. Imported
bitmap fills and other theme resources survive save and recovery. Existing
effects and non-Latin font schemes are retained when colors/fonts change.
Browse for Theme Effects imports only the selected theme's effects; Office Theme
Effects restores Office's style matrix while keeping current colors and fonts.
These choices do not change the application's desktop theme.

Page Layout ▸ Sheet Background tiles a local image behind worksheet cells.
Delete Background removes it, including from files that originally supplied
it. Backgrounds save with the worksheet and are excluded from Print/PDF.
Protected objects prevent changing a background; choose a single worksheet.

File ▸ Workbook Properties edits title, subject, author, keywords, category and
description. Properties, themes and backgrounds each support Undo/Redo and
crash recovery. Dialogs stage edits until Apply.


## Native workbook templates (M113, D-130)

File ▸ New from Template creates an independent unsaved workbook in a new
ordinary window. Browse accepts local `.xltx`, `.xltm`, `.xlsx` and `.xlsm`
sources, plus CSV/TSV text starters. The shipped Budget and Invoice commands
keep their existing identities and now create new windows. Opening a native
template through ordinary Open also creates an
untitled copy. Save asks for a new filename; it never silently overwrites the
template. Copy creation preserves existing unsaved windows and recovery uses
the new copy's untitled identity.

File ▸ Save as Template exports `.xltx` or `.xltm` without changing the open
workbook's filename, dirty state or undo history. Macro-bearing workbooks require
`.xltm` in this command. Projects remain disabled until the existing macro
security workflow enables them. Native template types and project bytes survive
save/reopen; ordinary Save As retains its explicit macro-loss consent.

The gallery lists user and installed templates under the XDG data directories'
`qindaoffice/templates/QindaCalc` folder. The save chooser starts in the user's
folder; saved entries appear immediately in the gallery and in new windows'
New dropdown. Local external-workbook and text-query source paths stay anchored
to the template's original folder without fetching data. Relative cell hyperlinks
keep their ordinary active-workbook meaning. Personal folder selection remains
part of the pending Options work.


## Quick Analysis (M113, D-130)

Select a rectangular data range and use the button below its lower-right corner,
Insert ▸ Quick Analysis, or Ctrl+Shift+Q. Formatting, Charts, Totals, Tables and
Sparklines provide native edits. Point to a choice or focus it with the keyboard
to preview it on the worksheet; leaving the popover restores the original look.
Previews use cached values and do not run workbook macros, refresh links or
change the workbook's history. Existing range permissions are respected; unlock
a protected destination before previewing an option that writes there.

Totals can be inserted below columns or beside rows: sum, average, numerical
and nonempty counts, percentage of the overall selected total and cumulative total. Percentage
formulas and their number formats are one undo step. Existing data, formulas,
spills, merges and sparklines are never silently replaced. The formatting choices follow text or numeric data, and chart suggestions use
the existing Recommended Charts analysis. The other choices use editable
conditional rules, charts, tables and sparkline groups; More Charts,
New Rule and Recommended PivotTables open the corresponding full tools.

## Calc Options, AutoCorrect and proofing (M113, D-130)

File ▸ Calc Options opens the staged dialog; the File ribbon exposes the same command.
Cancel leaves preferences unchanged. OK validates the complete draft and saves
one atomic per-app settings file; open Calc windows follow the changes together.
Window/font/recovery preferences remain available through the existing shared
Preferences command. Document themes continue to affect document content only.

Editing options control whether Enter moves the selection and its direction,
editing directly in cells, fill handles, cell drag and drop, mouse-wheel zoom,
and fixed decimal entry. Shift+Enter reverses the chosen direction and hidden
lines are skipped. Turning off in-cell editing routes typing/F2 to a visible
formula bar. Fixed decimal entry affects typed whole numbers only: with two
places, `123` enters `1.23`; an explicit decimal point or a leading text apostrophe
keeps the value as typed. Imports, clipboard transfers and VBA assignments are
not AutoCorrect or fixed-decimal input.

AutoCorrect edits whole tokens when cell/formula-bar entries are committed.
Its replacement list supports words, phrases and symbols, with capitalization
controls and separate word/abbreviation exceptions. Formula operators,
references and single-quoted identifiers stay exact; corrections can affect
only the formula's double-quoted text literals. File/internet addresses are
always protected from automatic replacement. Corrections share the normal
validated cell edit and its Undo step. The Spelling dialog's AutoCorrect command
remembers a replacement and corrects the current issue.

Proofing options select an installed dictionary, ignore uppercase words, words
with numbers and file/internet addresses, and flag repeated words. Repeated
words offer Delete/Delete All Repeats, including their extra whitespace. Each
language has an editable personal word list; Add to Dictionary and Options use
the same store, and changes reach other open windows. Previously saved Calc
spelling preferences are read compatibly. No dictionary is installed implicitly.

Workbook spelling now scans native DrawingML shape/text-box bodies. Corrections
retain native runs, paragraphs, body properties and assets; multiple corrections
preserve the formatting between them. Sheet object protection and native text
locks refuse corrections before any part changes. Native editor-draft Change All is also one rich-text Undo step, including
Ctrl+Z after closing Spelling. Editor-draft checking remains available, alongside cells, notes/comments, chart literals and headers/footers.

A personal templates folder supplements the shipped/default templates. Changing
it refreshes the gallery and its commands; a command identity is never reassigned
to a different file during a window's lifetime. Save as Template starts in that
folder. The Quick Analysis selection button can be hidden while its menu and
keyboard command remain available. Formula-bar visibility is also configurable.

Page Layout caches header/footer image assets per grid and source package, so
scrolling and zooming do not repeatedly parse the retained workbook archive.
Changing the package or worksheet source invalidates that cache; print jobs
continue to read their own assets once per job.

Advanced/custom document properties, ordinary Save As source rebasing across
Undo/Redo, and additional editor-time/AutoFormat/Math AutoCorrect behavior remain
open in the parity tracker. These implemented Options do not establish complete
Excel parity.
