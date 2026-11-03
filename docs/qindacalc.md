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

## Verification

Synthetic test files contain no owner records. Run the calc_engine,
calc_io and qindacalc ctests headlessly with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` to activate the
ECMA schema gate. See [verification.md](verification.md) for exact results,
reviewed grabs and manual checks. No live desktop application is launched
by these tests.
