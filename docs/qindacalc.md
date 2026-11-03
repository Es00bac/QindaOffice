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

## Verification

Synthetic test files contain no owner records. Run the calc_engine,
calc_io and qindacalc ctests headlessly with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` to activate the
ECMA schema gate. See [verification.md](verification.md) for exact results,
reviewed grabs and manual checks. No live desktop application is launched
by these tests.
