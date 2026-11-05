<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Native drawings

Calc's floating pictures, shapes and text boxes use `DrawingAnchor` for UUID,
placement, protection, print visibility and source identity. Charts use
the same boundary in M110. `drawingFrame` and `setDrawingFrame` use sparse sheet
geometry; only explicitly line-capable callers accept a zero-width or
zero-height object. Negative, nonfinite and out-of-grid frames are refused.

## Shared DrawingML

`office_drawing` is Qt Core/Gui only, above `office_ooxml`. It owns DrawingML
styles, text parsing/layout/writing and native shape edits. QindaShow's existing
public drawing interfaces adapt to it. Preset/custom guide geometry lives in
`office_ooxml`; neither library depends on an app or the desktop archives.

`Drawing::Part` retains an immutable `xdr:sp` or `xdr:cxnSp` tree and the assets
referenced by that object. `Drawing::Doc` clones before changing it. Edits retain
unmodified run properties, language, theme references and unknown XML. A shape
without a text body can acquire one; native connectors cannot acquire invalid
text. Arcs and braces remain ordinary shapes, not connectors.

HTML is an editor projection, not the stored document. Inline replacements and
range formatting update the native tree. Soft breaks remain `a:br`; paragraphs
remain `a:p`. A single native draft has local Undo/Redo and commits as one
workbook Undo step. Saving commits the active draft first. A concurrent edit,
replacement, protection change or stale geometry cannot silently overwrite
the current object. Shape AutoFit grows the frame in the same text transaction.

Theme resources have an explicit package owner. A picture/shape relationship
ID is never looked up in a different theme package merely because its spelling
matches. The current workbook's theme controls theme-linked colors and fonts.

### Preset and custom geometry (D-154)

The shared evaluator reads all 187 DrawingML preset definitions from a pinned,
unmodified Apache POI data resource. Its LICENSE and NOTICE accompany both
source and installed resources. No Java code or runtime is used. Presets and
custom paths share adjustment overrides, dependent guides, text bounds and
path layers. Explicit path dimensions establish that path's guide coordinates;
paths without dimensions use EMUs. Public painting and hit-test geometry use
points. Arc angles are resolved before anisotropic scaling.

Each layer retains its fill mode and stroke flag. Normal, lighten/darken and
their lesser variants share brush coordinates over the whole shape. All fills
precede all strokes, preserving markers and internal details that later filled
paths would otherwise cover. Geometry outside the nominal frame, including
callout tails, participates in paint bounds and previews. Unknown or nonfinite
guides fall back visibly rather than silently inventing coordinates. The
catalogue does not by itself implement interactive adjustment handles.

## Calc commands and interchange

### Shared stack (D-156)

Native pictures, charts and shapes use the same back-to-front inventory for
screen painting, mouse picking and PDF/printing. Their selection handles remain
above document surfaces. Explicit stacking order is independent of source
identity, so reordering cannot retarget connector endpoints. Legacy objects
fall back to source ordinal. New insertions and copies are placed on top;
whole-sheet copies retain relative order. Recovery stores the explicit order;
XLSX stores it as drawing child order. The combined Normal/Page Layout, native
file and print regressions pass. Arrange/multi-selection remain open.

Insert Shape and Text Box, Format Shape, Edit Shape Text and Delete Shape have
persistent window-scoped action IDs. Selection uses UUIDs. Mouse handles move,
resize and rotate; arrow keys nudge; Delete removes the object. Cell formatting
commands that apply to selected shapes change the shape and leave underlying
cells intact. The Format dialog covers native geometry, fill, outline, arrows,
text/font/layout, size, position, rotation, placement, locks, printing and alt
text. Shape drafts participate in the spelling dialog.

Printing uses the same point-based native renderer, including page clipping and
the object's print flag. Shapes follow structural row/column/cell edits and
sheet insert/move/delete. Duplicating a worksheet gives copied drawings fresh
UUIDs. Undo and recovery include native XML, owned assets and accessibility
metadata. The accessibility inventory counts each live drawing once and edits
the live model's alt text.

Native DrawingML lock flags and the text-box flag default to false when absent.
One explicit lock does not imply any other lock. Geometry mirrors independently
of native text, so horizontal/vertical flips keep text readable while ordinary
rotation still rotates it, matching
[Excel's documented flip behavior](https://support.microsoft.com/en-us/office/graphics-visuals/rotate-or-flip-a-text-box-shape-wordart-or-picture).

`calc_io` reads supported direct native shapes and connectors; unsupported
objects remain in the retained package. Save allocates drawing IDs across
shapes, pictures, charts and opaque retained objects, preserving source IDs
where possible. Connector references are remapped by source identity; missing
targets are disconnected instead of accidentally retargeting a new object.
Imported mixed drawing order is restored in the saved package.

### Native shape clipboard (D-155)

Copy offers a native single-object fragment, a PNG preview and plain text.
QindaCalc gives the native fragment precedence over its raster preview. The
fragment owns only referenced image/hyperlink assets; cells, workbook metadata
and unrelated retained parts are excluded. Source theme styles, text defaults,
fonts and colors become explicit so a different destination theme does not
change the copied appearance. Native runs, language, locks and unknown markup
remain editable. Isolated connectors detach their endpoint references.

Cut leaves the original in place until destination validation succeeds.
Same-workbook moves retain UUIDs; copies and cross-workbook transfers acquire
fresh UUIDs. Cross-window moves prepare both independent Undo histories before
notifying observers. Protected or invalid destinations leave the original
intact. Editing or closing the source cancels the pending move while retaining
the captured clipboard copy. Copy/Cut inside the text editor operate on its
selected text, and ribbon/menu focus retains the native draft selection.

QXlsx receives a private cell-only view of the input package. This avoids its
picture parser asserting on valid connector transforms. Native drawing readers
and package carry always read the original package; the original is never
rewritten to accommodate the cell library.

## Remaining M109 scope

This is a native-shape component, not completed Excel drawing parity.
Mixed-object selection/arrange, consistent mixed-object on-screen
stacking, grouped shapes, connector authoring and
adjustment handles, advanced effects/WordArt/SmartArt, icons, Symbol, equations,
Draw/ink, in-cell pictures/checkboxes and IMAGE remain open. Plain-text paste
into a shape works; rich clipboard formatting is still pending. Advanced text
layout, native text transforms and arbitrary imported effects need further
rendering/editor conformance work. Text hyperlinks still follow destination
hyperlink theme colors, and cross-theme complex-script font variants require
additional conformance work.

Verification is recorded in [verification.md](verification.md); D-153 documents
the shared boundary. No change here authorizes launching a live desktop window.
