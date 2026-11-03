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

## Verification

Synthetic test files contain no owner records. Run the calc_engine,
calc_io and qindacalc ctests headlessly with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` to activate the
ECMA schema gate. See [verification.md](verification.md) for exact results,
reviewed grabs and manual checks. No live desktop application is launched
by these tests.
