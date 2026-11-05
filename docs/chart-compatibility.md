# Native chart compatibility images

M110/D-127 keeps ChartEx charts editable and writes real PNG alternatives for
readers predating the native chart vocabulary. A final XLSX pass runs after
chart carry and theme-resource writing. It renders the saved caches through
`office_chart`, adds an `mc:Choice` containing the native graphic frame and an
`mc:Fallback` picture, and updates an existing outer or inner alternative at
its original boundary. The reader continues to expose one chart, not an extra
picture.

The native and picture branches use the same logical drawing ID, nonvisual
metadata and common locks. An older reader therefore follows the same
connector target. The anchor carries placement, printing and worksheet-lock
flags. Sparse saved worksheet dimensions determine the raster aspect for
one-cell, two-cell and absolute anchors; unrelated worksheet cell XML is not
materialized for this pass.

The native chart also gets `chartSpace@fallbackImg`. This is an **unqualified**
relationship ID in the current [Microsoft CT_ChartSpace definition](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-odrawxml/416e664f-c6f6-4ed9-914b-4eaaa20724dd).
Relationship copying and source-graph validation recognize it only on a
ChartEx chartSpace element; an unrelated attribute of the same name stays
ordinary data. Existing version and feature-list metadata remains intact.
Unknown visible layout kinds or native features keep their existing image and
report that it could not be faithfully refreshed.

`Chart::snapshotPng` is the shared Core/Gui raster boundary. It uses the normal
chart painter and number-format callback, with a two-pixel-per-logical-pixel
image bounded to 4096 by 4096. It requires an existing `QGuiApplication` for
font access. Calc, Show and Write already provide that application; a Core-only
library caller gets a save warning and retains existing compatibility images.
The helper never constructs another application or emits a blank placeholder
as a successful chart rendering.

Generated images use content-addressed names. Repeated edits replace their
references and prune obsolete generated image relationships/parts; source
images with other names are retained. The final diagram still contains the
native XML and formula caches, so older-reader compatibility does not flatten
the editable chart.

Verification uses all seven authored chart kinds, producer-shaped alternative
boundaries, repeated data/title saves, unsigned logical IDs, source-link
copying, native and ECMA schema preprocessing, and a separate Core-only process.
A headless LibreOffice gate renders the explicitly selected ECMA picture view
to PDF and verifies its colored pixels. This checks the older-reader branch;
it is not an assertion that LibreOffice's native ChartEx layout matches Excel.
