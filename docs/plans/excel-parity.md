<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Excel parity: the features QindaCalc still lacks

**Owner request (2026-11-03):** "finish adding missing Excel features to
QindaCalc", after a survey of what Microsoft Excel has that QindaCalc does
not. This page is that program: the survey, how the work is verified, the
milestones that close it and what stays outside the suite, with the reason.
It continues [office-parity.md](office-parity.md) (M60–M98); decisions
D-115 onward.

## How it is verified (D-120)

The owner has no Microsoft Excel and works on Linux, so no milestone has a
"check in Excel" gate. Interchange is verified with what exists here:

- the ECMA-376 Transitional schema gate (`QQO_OOXML_SCHEMA_DIR`) on every
  package a test saves;
- hand-built packages written the way Excel writes them (ECMA-376,
  [MS-XLSX], [MS-OI29500]), read, edited, saved and read back;
- headless LibreOffice re-opening and rendering the outputs, and
  `tools/lo_oracle.py` evaluating function fixtures (Excel's documentation
  wins where LibreOffice differs; such cases are hand-worked in the test);
- Excel-made workbooks the owner already has, read in place as input only.

## The survey (2026-11-03, `main` at 12f2328)

Damaging on save: per-side border styles written back as thin lines;
indent, rotation, justify/distributed, shrink-to-fit, double underline,
super/subscript, pattern and gradient fills and rich text inside a cell not
modelled; embedded charts re-generated from a six-kind model (other kinds
became bar charts); 3-D references (`Sheet1:Sheet3!A1`) an error; external
workbook references refused; ~175 of Excel's ~500 functions `#NAME?`.

Missing tools: the Formulas tab (Name Manager, Insert Function, formula
auditing, Evaluate Formula, Watch Window, error checking, calculation
options); Paste Special, Format Painter, the Format Cells dialog, cell
styles; the fill handle and series; Custom Sort, Advanced Filter, Subtotal,
Forecast Sheet, the Analysis ToolPak; shapes, text boxes, WordArt, SmartArt,
icons, symbols, equations, checkboxes and pictures in cells; most chart
types and chart elements; spelling, threaded comments, accessibility
checker; Get & Transform; slicers, timelines and PivotCharts made here;
Page Layout view, themes, the status-bar statistics; macros.

## Milestones

### Current delivery scope (owner instruction, 2026-11-05)

Finish the four active lanes: M109 drawings, M110 modern charts, M112 advanced
PivotTables and M113 views/themes/workbook workflows. Start no additional lanes.
After those lanes and their combined verification are complete, build and
install the latest integrated QindaOffice through Portage. Other open milestone
work, including M115 connected data and M116 Get & Transform, stays deferred.

The execution cutoff stated in the session is the implementations already
underway: native drawings through shared stacking; modern-chart data, primary
frames and compatibility images; the current slicer/timeline component through
its controls and printing; Page Layout/native views and the implemented
Options/AutoCorrect/proofing/personal-template/cache component. Untouched
subfeatures remain in the rows below. This delivery does not close all four
milestone backlogs or claim complete Excel parity.

The cutoff components are now integrated. The combined source build and all
36 selected integration suites passed on 2026-11-05; the separate Portage
build/install and installed-executable verification form the delivery gate.

### Milestone catalogue

Each is one branch and one milestone commit (AGENTS.md). Lanes marked
*parallel* ran at the same time in separate worktrees.

| Milestone | Scope | Depends on |
| --- | --- | --- |
| **M99** (D-115) Cell formatting fidelity | border styles, colours and diagonals; full alignment (indent, rotation, justify, distributed, centre across selection, shrink to fit); underline kinds, super/subscript, theme colours; pattern and gradient fills; rich text and phonetic runs (PHONETIC); sheet tab colours; the Home tab's border, indent and orientation commands | — (parallel) |
| **M100** (D-116) Financial, engineering and math functions | bond and coupon family, T-bills, VDB, AMOR*, DOLLARDE/FR; complex numbers (IM*), Bessel, ERF, CONVERT; ACOT, ACOTH, FACTDOUBLE, ISO.CEILING, MULTINOMIAL, ROMAN, SERIESSUM | — (parallel) |
| **M101** (D-117) Statistical functions | T/F/χ²/β/γ/log-normal/Weibull/hypergeometric/negative-binomial families and tests, LINEST, LOGEST, TREND, GROWTH, FORECAST.ETS*, MODE.MULT, STEYX, PROB, the 20 compatibility names | — (parallel) |
| **M102** (D-118) LAMBDA and the 365 formula language | LAMBDA, named LAMBDAs, MAP/REDUCE/SCAN/BYROW/BYCOL/MAKEARRAY, ISOMITTED; GROUPBY, PIVOTBY, PERCENTOF, TRIMRANGE and trim references; TEXTSPLIT, REGEX*, ARRAYTOTEXT, VALUETOTEXT, byte and width functions, BAHTTEXT, ENCODEURL; CELL, INFO, AREAS and the union operator; FILTERXML, EUROCONVERT | — (parallel) |
| **M103** (D-119) 3-D and external references | sheet spans in formulas and names through sheet edits; external workbook references evaluated from their caches; Data ▸ Edit Links (update, change source, open, break) | — (parallel) |
| **M104** (D-121) The Formulas tab | Name Manager, Create from Selection, Insert Function and Function Arguments, Trace Precedents/Dependents, Show Formulas, Error Checking, Evaluate Formula, Watch Window, calculation options (manual, iterative) | M102 |
| **M105** (D-122) Charts | charts on one DrawingML chart model shared with QindaShow and QindaWrite: every classic Excel chart type, combo and secondary axes, chart elements (titles, axis titles, labels, data table, error bars, trendlines, lines and bars), formatting, Chart Design and Format tabs, Select Data, Move Chart; untouched chart parts byte for byte | — |
| **M106** (D-123) Everyday editing | Paste Special and the Paste gallery, the fill handle with series and custom lists, Fill Series, Insert/Delete Cells, Go To and Go To Special, the Clear menu, Find and Replace options | M99 |
| **M107** (D-124) Format Cells and styles | the Format Cells dialog, Cell Styles gallery and named styles, Format Painter, number-format commands, Format as Table styles, the Format menu | M99 |
| **M108** (D-125) Data tools | Sort dialog, filter by colour and the filter menus, Advanced Filter, Subtotal, Auto Outline, Forecast Sheet, the Analysis ToolPak, text/CSV import with refreshable connections | M101 |
| **M109** (D-126) Drawing objects | shapes, text boxes, WordArt, SmartArt, icons, Symbol, equations, the Draw tab, checkboxes in cells, pictures in cells and IMAGE | M105 |
| **M110** (D-127) Statistical and hierarchical charts | histogram, Pareto, box and whisker, waterfall, funnel, treemap, sunburst (ChartEx), Recommended Charts | M105 |
| **M111** (D-128) Review | spelling, threaded comments with replies and resolve, notes to comments, accessibility checker, workbook statistics, Allow Edit Ranges | M99 |
| **M112** (D-129) PivotTable completion | calculated items, slicers and timelines made and edited here, PivotCharts, Recommended PivotTables, report filter pages | M105 |
| **M113** (D-130) Views, themes and workbook | Page Layout view, view toggles, Zoom to Selection, sheet background, document themes, status-bar statistics, Quick Analysis, properties, templates, Options | M105 |
| **M114** (D-131) Macros and the Developer tab — **done 2026-11-03** (Record Macro and form controls open, [office-parity.md](office-parity.md)) | VBA projects read and written, the Visual Basic editor, a bounded VBA runtime over the Excel object model with macro security, user-defined functions, Record Macro, form controls | — |
| **M115** (D-132) Connected data, bring your own key | WEBSERVICE, IMAGE from the web, STOCKHISTORY and stock/currency data types from a provider the owner chooses, COPILOT/TRANSLATE/DETECTLANGUAGE through the owner's own AI providers (D-052) | M102 |
| **M116** (D-133) Get & Transform | Power Query editor over a documented M subset, DataMashup read and written, queries loaded to tables and refreshed | M108 |

## Status after the first build (2026-11-03)

Eleven milestones landed and were integrated on `int/excel-parity`, then
released as one snapshot. The owner initially paused the program there and resumed it on 2026-11-03.
M111 is **in progress** on `feat/xl-review`: native threaded comments, F7
proofing of modelled text, workbook statistics and the accessibility checker
with undoable fixes are implemented. Allow Edit Ranges includes persistent definitions,
a manager, password prompts, Windows permission editing and system-login access;
VBA protection/range/user collections and session unlocking are implemented.
Advanced Windows rules and mention/cloud notifications remain open; multi-area
VBA range destination-paste/Cut/structural integration follows M114. D-141 adds
nonadjacent Copy and shared Paste Special. D-142 adds live VBA range coordinates
through structural edits/Undo and rectangular Insert/Delete with CopyOrigin. D-143
adds cross-sheet Cut, shared desktop/VBA Cut and worksheet-qualified names. D-140 adds multi-area
selection, interior active cells and complete selection events. D-139 adds
multi-area references, Areas, scalar writes/formatting and whole-write preflight.
D-138 implements all Protect arguments and
session-only UserInterfaceOnly mode. D-145 adds atomic grouped content/format edits and stable range prompts. Proofing of opaque drawing text
follows M109; M113 implements entry AutoCorrect and the current proofing
settings, with additional editor-time/AutoFormat/Math behavior still open. M109 is **in progress**: D-150 adds floating-picture geometry,
source-detail preservation, crop/rotation/flip painting, zoom and page-break
printing. D-151 adds picture selection, mouse/keyboard editing and Format Picture. D-152 adds editable picture Copy/Cut/Paste, including cross-window moves. D-153 adds native shape/text-box authoring, rich inline text, structural edits, accessibility, recovery and printing. Advanced picture/shape operations and the other drawing tools remain open.
M113 is **in progress**: display flags, formula-bar visibility, Zoom to Selection, configurable status statistics, native document themes/resources, sheet backgrounds, workbook properties, native workbook templates, Quick Analysis, editable Page Layout with saved main-view settings, and the Options/proofing/personal-template component are implemented (D-130).
M112 is **in progress**: Recommended PivotTables, report filter pages, editable linked PivotCharts, shared-cache protection, calculated items and native slicer/timeline authoring are implemented (D-129).
M110 is **in progress**: native ChartEx creation, statistical/hierarchy layouts, live references, native labels/strokes, placement, XLSX interchange and compatibility images are implemented; richer ChartEx elements, exact layout/style fidelity and Show/Write editing integration remain open.
M115 and M116 remain **not started**. What each landed milestone still leaves open (each decision
entry has the detail):

| Milestone | State | Still open |
| --- | --- | --- |
| M99 (D-115) | done | formatting characters inside a cell while typing (needs a rich inline text field in QindaTK); slantDashDot drawn without its slant |
| M100 (D-116) | done | ODDFPRICE/ODDFYIELD verified by Microsoft's examples and identities only (LibreOffice lacks them) |
| M101 (D-117) | done | FORECAST.ETS fits noisy data with its own optimiser (Microsoft publishes none), so values differ from Excel there; Excel's 30 % missing-data limit not enforced |
| M102 (D-118) | done | trim references on whole rows and function results; XPath variables, `id()` and namespace axes; PIVOTBY's column field names; the `_xlfn._TRO_*` file spelling is unconfirmed |
| M103 (D-119) | done | link sources other than `.xlsx`/`.xlsm`; DDE and OLE links kept but never updated; external references inside rules, validations and charts are not evaluated; [ordinary Save As source rebasing across Undo](#ordinary-save-as-and-undo-source-base-repro) remains active requested work |
| M104 (D-121) | done | R1C1 reference style, Apply Names, the error smart tag, per-argument help, stepping into LAMBDA bodies, Show Formulas widening columns; with iteration off a cycle shows `Err:522`, not Excel's 0 |
| M105 (D-122) | done | 3-D charts drawn flat; selecting an element by clicking inside a chart; per-point formatting in the UI. D-136 closes native chart printing, including chart sheets and page-break clipping |
| M106 (D-123) | done | Paste Picture / Linked Picture; Cut across workbooks and grouped sheets, scenario relocation and unsupported block metadata; sparse whole-line transfers and filtered-copy visibility; the remaining grouped command audit; exact native mixed-value/protected-style comparisons; exact native comparison for mixed-source/complex fills and protected insertion edge cases (D-144 closes whole-line edits; D-145 closes existing grouped content/format/geometry paths; D-146 closes Paste/Fill transaction boundaries; D-147 closes block Insert/Delete/Move transactions and removes replay; D-148 closes grouped formatting/style/tab-color transaction gaps; D-149 closes grouped Format Painter and Default Width). D-135 closes pending Cut/Paste within one worksheet. D-143 adds cross-sheet Cut and Insert Cut Cells within one workbook, shared desktop/VBA Cut, and reference/annotation movement |
| M107 (D-124) | done | the 60 built-in table styles are reconstructed from Excel's families (borders and stripes may differ); Move or Copy within one workbook; en-US separators; Format Painter nonadjacent sources/overlapping destinations and cross-window transfer, opaque conditional rules, rich-run fonts, width rounding/zero-width comparisons and exact native validation/comment behavior; large sparse borders and merge conflict/overwrite semantics. D-148 adds atomic multi-area/grouped Format Cells, adjustments, named styles, Merge/Unmerge and tab colours. D-149 adds grouped sparse Format Painter, merge/rule copying, stable held named styles and grouped Default Width; exact native mixed-value/protected-style and mixed-selection edge comparisons remain open |
| M108 (D-125) | done | ToolPak chart outputs and New Workbook output; fixed-width text files; a text import into a plain range is kept but not refreshable. D-137 closes Filter by Selected Cell (value, fill, font color and icon) through Data and Home menus; the sheet context menu is unchanged |
| M109 (D-126/D-150–D-156) | in progress | Floating-picture fidelity, object editing, native picture/shape clipboard, native shape/text-box rich text and printing, all 187 preset geometries, and shared native screen/picking/print/XLSX stacking are implemented. Omitted DrawingML lock flags and readable flipped text are corrected. Still open: multi-selection/arrange, visual crop/Fit/Fill, grouped objects, adjustment tools, advanced effect/custom/text rendering, WordArt, SmartArt, icons, Symbol, equations, Draw, in-cell pictures/checkboxes and IMAGE |
| M110 (D-127) | in progress | Native ChartEx kinds, grouped box samples, ragged hierarchies, selected-series settings, styles/layouts, native labels/strokes, live/literal/shared data, worksheet and chart-sheet frames, asset copying and real compatibility images are implemented. Richer native elements, exact hierarchy/label/palette/style/legend/orientation/Pareto fidelity and Show/Write projection/editing remain open |
| M111 (D-128) | in progress | native comments, F7 spelling, live sheet/workbook statistics and Check Accessibility implemented, including paged findings, worksheet text contrast, structure/name/format fixes and object alt-text editing with file/recovery persistence. Allow Edit Ranges manager, password prompts, session grants and edit guards implemented, with Windows SID/user/group permission editing and bounded Winbind system-login authorization. VBA protection/range/user collections and password/session access are implemented. Conditional/object-specific/generic-mapped/integrity rules and mention/cloud notifications remain open. D-138 implements Protect arguments/defaults, independent targets and session-only UserInterfaceOnly. D-139 implements multi-area references/value/format operations; D-140 adds selection/activation and complete selection events; D-141 adds nonadjacent Copy and shared Paste Special; destination-paste/Cut/structural integration follows M114. Drawing text/IRM permissions require manual accessibility review. Native shape-text proofing, entry AutoCorrect, file-address skipping, repeated words and shared personal dictionaries are implemented in M113; opaque graphic-text proofing remains with M109 |
| M112 (D-129) | in progress | source-aware Recommended PivotTables, report filter pages and editable PivotCharts with linked refresh, filtering, layout changes and XLSX round trips. Shared-cache protection, native calculated items/formula editing and native slicer/timeline controls, filtering, placement and printing are implemented. Ordinary captions/collapse, scoped formatting, additional native item areas/group-scope conversion and calculated-field deletion remain open beyond this installation cutoff |
| M113 (D-130) | in progress | display/statistics, workbook appearance, native templates, Quick Analysis, editable Page Layout/rulers and native main-view/workbook display settings implemented; Options for editing/proofing/entry AutoCorrect/personal templates and native shape-text proofing implemented; advanced/custom document properties, ordinary Save As/Undo source-base repair, additional editor-time/AutoFormat/Math AutoCorrect behavior and a bounded Page Break Preview overlay remain open |
| M114 (D-131) | done | D-139 adds multi-area references/value/format operations. D-140 adds selection/activation and complete selection events. D-141 adds nonadjacent Copy, shared Paste Special and same-sheet Cut reference tracking. D-142 adds live coordinates through structural edits/Undo and rectangular Insert/Delete with CopyOrigin. D-143 adds cross-sheet Cut, desktop/VBA Cut interchange, workbook-wide reference history and worksheet-qualified names. D-144 adds nonadjacent whole-line Insert/Delete, group-wide line preflight and whole-line format-property assignment. Open: multi-area destination paste, cross-workbook Cut, scenario relocation/unsupported block metadata, partial-cell multi-area structural operations and name authoring; exact complex-overlap topology/order, mixed formatting/Text/geometry getters and exact omitted-Shift inference; Record Macro, form controls, the Add-ins group, Step Into, `Class_Terminate` / `Implements` / `RaiseEvent` / `WithEvents` |

Integration (the merges of the eleven branches) also fixed what only showed
once the lanes met: VBA functions in cells reaching the host after named
LAMBDAs, a chart selection outliving its chart, two copies of the chart
writer in one archive, Precision as Displayed on the rewritten number
formats, Find Next on Excel's Shift+F4 (F3 is Paste Names), the Sort
dialog's custom lists and Forecast Sheet's chart on the shared models.

## Ordinary Save As and Undo source-base repro

Active requested work (M103/M113 integration), independent of the native
template-copy component. The current ordinary Save As path changes the document
folder while external-link targets and older undo snapshots can remain relative.
The source-level reproduction is:

1. Create `original/data.xlsx` with worksheet `Data`, A1 = 11, and
   `moved/data.xlsx` with the same worksheet/address but A1 = 99.
2. In `original/report.xlsx`, enter `=[data.xlsx]Data!A1` in A1 and update the
   link, so it shows 11. Its external relationship target is `data.xlsx`.
3. Edit B1, creating an undo snapshot while the report still lives in `original`.
4. Save As `moved/report.xlsx`, then undo the B1 edit.
5. Inspect Edit Links and update the link. With the current resolver and stored
   relative target, it resolves to `moved/data.xlsx` and can show 99. The required
   result is the original source (`original/data.xlsx`, value 11).

A repair confined to the current workbook is insufficient: undoing step 3 can
restore `data.xlsx` from an older snapshot and resolve it against the new folder.
The shared source-base contract must cover current native links/queries and undo
snapshots (including Redo and recovery), anchor sources without fetching them,
and preserve intended relative links when serialization can express them safely.
Template creation/export anchors its own detached native data-source targets;
that does not close this ordinary Save As backlog item. Automate the sequence
above against the real document/host when implementing the shared repair.

## Outside the suite, and why

- **Data Model, Power Pivot, OLAP and the CUBE functions**: they need the
  Analysis Services (VertiPaq) engine and DAX. Workbooks that hold them keep
  those parts byte for byte (D-075) and say so read-only.
- **RTD, CALL, REGISTER.ID and COM/XLL add-ins**: Windows COM servers and
  DLLs; they cannot exist on Linux.
- **PY (Python in Excel)**: runs workbook code in Microsoft's cloud
  container; running it locally would execute untrusted workbook code.
- **ActiveX controls**: Windows COM; form controls are covered by M114.
- **Microsoft 365 co-authoring and the OneDrive version history**:
  Microsoft's service; the suite's cloud path is Google Drive (D-114).
