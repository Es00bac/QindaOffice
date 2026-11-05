<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Copying charts with sheets

`calc_engine/chart_copy.h` supplies `copySheetCharts` for the sheet-copy
command. The caller first inserts the destination with `insertSheetAt`,
copies its cells and modelled PivotTables, then passes the old-to-new pivot
name map. The helper appends independent chart XML trees, retains their
geometry and accessibility metadata, and rewrites references to the source
sheet to the destination. Quoted sheet names, unions and native ChartEx
dimension formulas use the same formula parser as the workbook. References
to other sheets or external workbooks retain their targets. A PivotChart
whose pivot was copied links to the new pivot; otherwise it retains its
original pivot and source cells. Pivot caches remain owned by the existing
pivot-copy operation, which shares them in the same workbook.

`ChartPart` source **anchor** ownership is cleared: the duplicate cannot
claim or overwrite the original drawing frame. `DrawingAnchor` provenance
retains the source owner/object for copying frame hyperlinks and extension
relationships, and for connector endpoint mapping. A fresh runtime UUID keeps
selection and undo identity distinct. Source **part** provenance remains,
because a chart can depend on image fills, style/color parts, embedded data
and further related resources. The XLSX post-pass records each generated
chart's source part, and the carry phase copies the complete relationship
graph before rewriting explicit relationship IDs. Implicit style/color
relationships are copied even when no XML attribute names them. This also
applies to an imported chart moved onto a newly created chart sheet. Missing
source assets refuse the save rather than produce dangling IDs or silently
strip formatting.

The helper operates on modelled charts. Copying unrelated opaque drawing
objects belongs to the drawing-copy path. Invalid or identical source and
destination indices leave the workbook unchanged. The caller owns the
single undo snapshot and any pivot refresh after copying. Generated worksheet
frames retain unknown source locks and related resources while taking the new
object ID and the model's placement/protection/visibility properties.

Verification lives in `tst_calc_chart_copy` (independent XML, formula targets,
provenance, PivotChart names) and `tst_calc_io_chart_copy` (classic/ChartEx,
worksheet/chart-sheet outputs, linked PNG bytes, implicit style bytes,
schema validation and reopened live values).

Verified with the engine copy suite, all four asset IO rows, structural-edit
regressions, native/classic chart IO and new chart-sheet gates. Native ChartEx
and ECMA package schemas were enabled, and the legacy chart IO suite also
passed its headless LibreOffice gate. Missing source assets leave an existing
output file unchanged when saving is refused.
