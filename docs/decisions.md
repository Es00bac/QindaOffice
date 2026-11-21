<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Decisions (ADR-lite)

Durable cross-cutting choices, newest first. Each entry: context, decision,
consequences. For desktop-level architecture see
`container-wm/docs/wiki/adr/`.

## D-158: Sync Google Calendar over Google Calendar REST v3

**Date:** 2026-11-21 · **Status:** accepted · **Amends:** D-043, D-114

**Context.** Google accounts in QindaMail used raw CalDAV
(`apidata.googleusercontent.com/caldav/v2/%EMAILADDRESS%/events/`) through
`QindaTK::CalDavProvider`. In practice that failed in several ways: creating a
Google account from `AccountDialog` substituted an empty address into the URL
(`…/caldav/v2//events/`) unless autoconfig finished first (and custom Google
Workspace domains never matched); `CalDavProvider` synced the entire calendar
history with one TLS connection per event and no sync window; only the primary
calendar was reachable; HTTP 403 (disabled CalDAV API, rate limit, or unticked
Calendar scope) was classified as an authentication rejection that looped
`needsSignIn`; and users had to enable Google's separate CalDAV API instead of
the standard Google Calendar API. Separately, newly added OAuth accounts fired
a premature sync before browser sign-in completed, `AccountDialog` could
clobber Google Workspace domains or leave IMAP-entered `@gmail.com` addresses
mismatched, `taskRemoteOf()` prioritized CalDAV over `GoogleTasksProvider`, and
localized Gmail `\All` archive folders were not recognized.

**Decision.** Add `GoogleCalendarProvider` (`protocol: "gcal"`,
`libs/mail_google`) as a `HostedCalendarProvider` / `CalendarSync::Backend`
adapter over Google Calendar REST API v3 using the existing
`https://www.googleapis.com/auth/calendar` bearer scope. Make `gcal` the
default calendar protocol for the `gmail` preset while continuing to validate
`caldav` for custom CalDAV URLs (and repairing broken legacy `…/v2//events/`
URLs in `AccountStore::normalized`, upgrading Google CalDAV entries to `gcal`
when saved in Account settings). Auto-discover all user calendars via
`GET /users/me/calendarList` on sign-in and via `MailService::refreshCalendars`,
isolate unticked Calendar scope as a `consentRequired` notice without poisoning
Gmail status, suppress premature sync before initial OAuth sign-in, wire
`cancelSignIn`, fix `taskRemoteOf()` priority, and resolve localized Gmail
`\All` archive mailboxes.

**Consequences.** Google accounts sync Gmail (IMAP/SMTP XOAUTH2) and all
Google Calendars (primary, secondary, shared, read-only) with one OAuth
sign-in and only the standard **Google Calendar API** enabled in Google Cloud
Console. App-password Gmail accounts remain mail-only (D-112). Gates:
`tst_mail_google_calendar`, `tst_qindamail_google`, `tst_qindamail_accounts`,
`tst_qindamail_account_dialog`, `tst_mail_autoconfig`.

## D-157: Give people and agents the same Books service and accountant routes

**Date:** 2026-11-11 · **Status:** current-service control implemented; full QuickBooks parity remains in progress.

The user requires complete professional QuickBooks workflows for both humans
and any capable agent harness. Previous permanent exclusions of inventory,
multicurrency and other advanced features are superseded by the required
backlog in `docs/plans/books-parity.md`; exposing the existing app does not
establish that wider parity.

BooksAgent registers every public BooksService/PayrollService operation in an
explicit allowlist over QindaTK D-362's AgentServiceCatalog. CLI, MCP and local
JSON-RPC call the same functions as QML. The toolkit adds const-only semantic
Read bindings, named schemas/default arguments, and uncached read operations;
mutations retain native grants, revisions and idempotent receipts. Books names
its broad grant **Control This Company**, covering accounting, output and
connection operations rather than presenting them as a cell-only edit grant. Bounded
results carry explicit paging/omission metadata. Async bank/payment-link
operations expose session-local jobs with final controller outcomes.
The shared connection controller rechecks weak file identity after network
and keyring waits. A late callback cannot select a Save As copy or another
company as its posting/settings target; remote effects already accepted are
reported honestly.

Books commits immediately. Corrections use its audited void/replacement paths,
never a fabricated Undo or agent SQL. Synchronous agent calls temporarily set
the existing audit actor to `agent/local:<operation>` and restore it. This is
same-user provenance, not authentication of a model. Modal drafts block writes
until completed or explicitly discarded. Credentials stay in the native
keyring path; argument-file/stdin input avoids secrets in process arguments.

One destination catalog drives centers/lists, persistent menu/ribbon commands,
command search and agent navigation. Customer/vendor centers show name-linked
transaction histories. Existing engine refunds/credit applications, account
removal guards, terms, exact bank matching and integrity checks become public
service operations; credit/refund dialogs use that same seam. Existing action
IDs, window rules and posting invariants retain their identities.

## D-156: Use one native drawing stack for painting, picking and interchange

**Date:** 2026-11-05 · **Status:** shared-stack component verified; M109 remains in progress.

Separate picture, chart and shape paint loops produced a fixed type order that
could contradict both the imported drawing and mouse selection. `DrawingAnchor`
now separates explicit `zOrder` from source-object identity. Legacy anchors use
their original source ordinal; newly inserted/pasted objects receive an order
above existing objects. Copies of a sheet retain the objects' relative order.
Legacy objects without provenance use stable type ranks, so adding a picture
cannot move an old chart's fallback rank. The writer uses the same ranking.
Snapshots/recovery preserve that value, and XLSX represents it through native
drawing child order rather than a private file-format extension.

One borrowed object inventory orders native pictures, charts and shapes for
screen painting, mouse picking and printing. Selection handles paint above the
document surfaces. Paged editing excludes repeated-title panes, as printing
does. The native ID allocator retains identity/connector mappings independently
of output order, including carried charts and primary chart-sheet frames.
Picture IDs now retain the full unsigned DrawingML range as chart/shape IDs do.

This component does not yet provide multi-selection/Arrange/grouping controls.
Selector objects join this boundary when the verified M112 model is integrated.

## D-155: Transfer native shapes with owned assets and independent Undo

**Date:** 2026-11-05 · **Status:** native transfer component implemented and verified; M109 remains in progress.

Copying a shape as a bitmap loses editable text and geometry. Copying its whole
source workbook leaks unrelated content and couples pasted assets to an
unrelated package. The shape clipboard therefore owns one native drawing and
only its referenced assets. Shared drawing-fragment code expands the source
theme's style matrix and text defaults before transfer. The original native
tree remains immutable, and isolated connector endpoints are disconnected.

Cut is deferred until paste validation succeeds. Its token captures source
identity, geometry and payload; stale source edits demote the transfer to a
copy. Same-workbook moves preserve UUIDs. Cross-window moves snapshot both
histories before synchronous observers run, using the same helper as pictures.
Each ordinary document window retains independent Undo/Redo. Native shape data
takes precedence over its PNG preview in the receiving app. Text-editor
Copy/Cut use the selected text, and menu/ribbon focus does not commit the draft.

See [native drawings](drawings.md) for remaining scope and
[verification](verification.md) for transfer, schema and UI gates.

## D-154: Evaluate the complete DrawingML preset geometry catalogue

**Date:** 2026-11-05 · **Status:** geometry catalogue and combined consumers verified; M109 remains in progress.

A hand-written subset of preset paths cannot represent imported Office shapes
reliably. The shared geometry library embeds the 187 native preset definitions
from pinned Apache POI data, with its upstream license and notice. Our evaluator
uses the same guide/path interpreter for presets and custom geometry. Unknown
or invalid guides are refused and rendered through the visible fallback.

Path coordinates are either explicitly declared by the path or absolute EMUs;
the public geometry boundary remains points. Arc endpoints are evaluated in
the original coordinate space before stretching. Each path retains its fill
modifier and stroke flag; painting fills first and strokes second preserves
internal marker lines. Brush coordinates span the full shape, and bounds
include callout paths outside the nominal frame. Text layout and hit testing
use the same native text rectangle and point conversion.

All presets have finite-path and schema gates at several aspect ratios, plus
independent arc-coordinate, text-bound, hole, tint/shade and layered-paint
assertions. Interactive adjustment handles and broader native effect/text
rendering remain separate unfinished parts of M109.

## D-153: Share placement, native shapes and drawing text across the suite

**Date:** 2026-11-04 · **Status:** native shape/text-box component implemented and verified; full M109 remains in progress.

Pictures, shapes and charts must obey the same sparse worksheet geometry,
placement modes, object identity and protection/provenance rules. Rebuilding
absolute anchors as ordinary cell offsets would lose their behavior on later
row and column edits. `DrawingAnchor` holds those shared values; `drawingFrame`
and `setDrawingFrame` resolve them without scanning empty worksheet cells.
`ImageSpec` inherits the contract and retains its immutable encoded media and
crop. Existing picture geometry calls remain source-compatible adapters.

The general setter explicitly permits a horizontal or vertical line when
requested; picture calls continue to require positive width and height. Both
paths reject invalid/nonfinite/out-of-grid frames before changing any marker.
Native shape text/assets, editor transactions and chart adoption build on this
prerequisite; this checkpoint does not claim those UI capabilities complete.

Validation: the shared placement implementation passed the existing picture,
carry, native chart-sheet, PivotChart and ChartEx IO gates, plus native shape
connector/structural cases in the ongoing drawing branch. The combined drawing
and shared presentation regression run passed12/12 suites with schemas enabled.
No chrome changed in this prerequisite.

The following shape component extracts common text/style/paint code into
Qt Core/Gui-only `office_drawing`, preserving Show's public adapters, and places
geometry guides in `office_ooxml`. A Calc shape holds an immutable native tree
and its own assets rather than reconstructing imported rich text from a simple
caption. Inline text edits and placement changes have one document transaction;
stale draft/dialog/drag guards compare identity and the captured source.

Drawing IDs are reserved across generated and retained objects before writing,
and connector endpoints map through source identity. QXlsx sees a private
cell-only package while native drawing readers see the unmodified input. This
separation handles a valid connector transform that the cell library previously
asserted on. Theme assets retain their package owner. See
[native drawings](drawings.md) for module contracts and the still-open scope.

## D-152: Transfer editable pictures without carrying unrelated workbook data

**Date:** 2026-11-04 · **Status:** implemented picture clipboard component; M109 and full parity remain open.

**Context.** D-151 exposed picture editing but temporarily disabled Copy/Cut
while a picture was selected. A raster-only clipboard would flatten the edit
state. Copying a complete retained source archive would also disclose cells,
properties, macros, caches and other objects unrelated to the copied picture.

**Decision.** The native `application/x-qindacalc-picture` format is a small
OPC fragment containing the selected current drawing, its encoded media and
referenced picture assets/hyperlinks. The relationship traversal accepts
picture media and external hyperlinks only. A detached import merges those
assets into private source provenance in the destination; its existing
workbook properties and other drawings remain intact. Geometry, crop,
rotation, flips, placement, metadata and retained drawing details survive
subsequent edits, recovery and XLSX saves. Copies receive a new runtime UUID.
The clipboard also offers a bounded rendered image/PNG preview for other apps;
native media is not resampled. Source theme colors, inherited fill/line/effect
styles and theme-owned bitmap assets are resolved into the fragment before
it crosses workbooks. Foreign raster/image clipboard data can be
inserted as a floating picture.

Generic Cut/Copy dispatch to the selected picture before cell commands.
Paste inserts at the active cell and selects the result. Cell Paste Special
operations refuse a picture instead of modifying cells beneath it. Native
cell clips and foreign HTML tables retain priority over accompanying image previews.

Cut keeps the source intact until successful Paste. Deletion authority lives
in process-local document/UUID/sheet/token state and is tied to the captured
payload and picture frame. Serialized clipboard bytes alone cannot authorize
deletion. Edits, Undo, source destruction, Escape and clipboard replacement
cancel the pending move. Protected destinations and stale cuts refuse without
mutation. A same-workbook cut retains identity and creates one Undo step;
a cross-window cut prepares both document histories before publishing any
change notifications, with one independently undoable step per window.

**Consequences.** This supersedes D-151's temporary Copy/Cut restriction.
It does not implement cell-range Paste Picture/Linked Picture, multiple-object
selection, arranging/mixed-object stacking, visual crop/Fit/Fill, further
DrawingML locks, effects/custom-geometry editing, sheet-copy drawings or
chart-sheet picture authoring. Other M109 drawing and ink tools remain open.

## D-130: Keep worksheet display state separate from application options

**Date:** 2026-11-04 · **Status:** M113 in progress; display/statistics, workbook appearance, native templates, Quick Analysis, editable Page Layout and the Options/proofing component implemented.

**Decision.** Worksheet gridlines, row/column headings and zero-value visibility
belong to `Sheet::Display`, independently of print gridlines and print headings.
They travel through native undo/recovery, XLSX `sheetView`, and Custom Views.
The grid reads these flags for painting and hit geometry; hiding zero values
never changes cell data. Window zoom accepts Excel's 10–400% range; Zoom to
Selection measures visible geometry, including hidden lines and frozen/split
panes.

`CalcViewTools` owns persistent view and statistics actions. `CalcOptions`
shares atomic per-app preferences between document windows: formula-bar
visibility and enabled statistics. These preferences do not modify workbooks.
The six statistics scan populated selected cells once, ignore filtered-out
rows, and do not double-count overlapping areas. Selecting a huge sparse range
therefore still returns a result instead of suppressing statistics after an
arbitrary range-size cutoff.

Workbook themes are document state, never application chrome. `WorkbookSource.themeXml`
contains the definition and `themeResources` contains the relationship owner and
its resource graph. `IO::workbookThemeResources` returns that explicit owner,
falling back to a carried source only for older documents. Even an asset-free
replacement theme has an explicit resource package, so old bitmap relationship
ids cannot leak into a new theme. Theme XML and resources travel together through
undo/recovery, XLSX and THMX. Theme colors/fonts update only linked formatting,
including rich text, named/custom table styles, conditional formats and saved
color-filter/sort criteria. Changing a theme does not silently filter/sort rows.
Choosing an explicit font name clears its old theme-font link, including a
same-name choice through the ribbon, Format Cells or VBA. Explicit formatting
remains explicit; old recovery data rehydrates conditional
color identities from its source. Charts resolve the current theme at render time. Effects can be imported independently,
rebinding their own bitmap assets while retaining current colors and fonts.
The reader, engine and default writer now share the same fallback palette for
files without a theme; retained theme references therefore keep their appearance
when such a workbook is first saved.

`SheetBackground` owns original image bytes and MIME/extension information. It
tiles under worksheet cells, never prints, and is independent of floating
pictures. Native deletion prevents source carry from resurrecting a background;
older recovery payloads hydrate it from their carried worksheet. Unsupported
imported image formats remain saved and produce a visible load warning.
`CalcWorkbookTools` owns properties, backgrounds and theme commands; accepted
changes are single undo steps and chooser results target the captured worksheet
identity. Workbook properties edit document metadata without touching cells.

Templates use ordinary document windows. `CalcTemplates` requests a new host
through `DocumentHost::newTemplateWindowRequested`; `OfficeApplication` owns its
lifetime and reports creation/load errors to the requester. A loaded copy drops
its source path, remains dirty even after undoing its first edit, and journals
under an untitled identity. Ordinary Open of `.xltx`/`.xltm` also creates copies;
an in-flight asynchronous Open is never a pristine reusable window. Existing
`calcTemplate_*` identities remain stable, with path-derived suffixes only for
name collisions.

Native templates use their actual OPC workbook content types. `.xltm` keeps
VBA projects without enabling macros; `.xltx` is macro-free. Save as Template
exports a detached workbook without changing the current path or history and
requires `.xltm` when macros are present. Template detachment/export anchors
native local external-workbook and text-query sources against the original
folder without fetching them; unsupported URI schemes and opaque connection
kinds remain untouched. Cell hyperlinks retain their ordinary relative-to-active-
workbook meaning. The separate [ordinary Save As + Undo source-base repair](plans/excel-parity.md#ordinary-save-as-and-undo-source-base-repro)
remains active: it needs a shared contract spanning current state and snapshots.

`CalcQuickAnalysis` owns persistent actions for formatting, charts, totals,
tables and sparklines. The selection button and a QindaTK popover share those
actions with the ribbon/menu command. Its shortcut is Ctrl+Shift+Q; Ctrl+Q keeps
the mandated current-window close behavior. Calculated totals and percentage
formats commit together; destination occupancy, merges and permissions are
checked before every write and again after permission prompts. Sparkline output
uses the same transaction discipline.

Hover/focus previews use a detached copy's cached input values, with no live VBA
provider. The grid substitutes that document only during painting; its input
pointer, selection, source workbook, undo stack and recovery state stay intact.
Permission checks for previews read existing session grants without unlocking,
refreshing external data or querying Windows identity. Leaving the popover,
changing selection or editing the real workbook clears the preview. Native
results remain formulas, conditional rules, tables, charts and sparkline groups
when applied/saved. The font picker includes an unavailable current family by
name rather than falsely displaying the first installed font.

The editable Page Layout view reuses SpreadsheetItem's ordinary cell/object
painter, input routing and editor. Its geometry is the printer's separable
`PageAxesLayout`, with repeated title bands and final-page blank cells kept
separate from actual printed extents. It never materializes the Cartesian
product for a huge sparse worksheet. Multiple print areas stay separate;
unprinted editing pages are labelled and cannot silently enlarge a Print Area.
Document paper remains white; canvas/ruler chrome uses QindaTK roles. Native
header/footer fields and picture assets share the print renderer.

Main-view mode and per-mode zoom are native sheet state with a window cache
keyed by stable sheet identity. Undoing cell edits does not undo the current
view; loading a workbook or explicitly showing a Custom View resets that cache.
View-only edits invalidate the undo clean marker so undoing old content cannot
silently discard unsaved view changes. Ruler/White Space and workbook tabs/
scrollbars use ordinary document transactions. Generic preferences no longer
reset every open worksheet's zoom.

`CalcHost::prepareDocumentOutput` synchronously flushes QML/IME cell, formula and
shape editors before Save, template export and close. A default-true
`DocumentHost::preparePrintOutput` hook covers Print/PDF job creation without
side effects in the const renderer capability probe. Reentrant output requests
and validation/permission refusals fail before writing; refused cell drafts
remain editable. Accepted pending edits use their ordinary undo transactions.

Calc-specific Options use one validated `CalcOptions::apply` transaction over
per-app JSON settings. Failed writes restore the previous in-memory options;
windows update only after success. Spelling reads its previous language/word
settings compatibly, but all new edits use the shared Calc store. Options have
real consumers in grid entry/navigation/gestures, fixed-decimal entry, template
catalogues, Quick Analysis visibility and proofing. Template action identities
remain bound to their original paths even when the configured folder changes.

AutoCorrect is an entry transformation, before the ordinary cell validation/
transaction. It does not modify pasted/imported/programmatic values. Formula
syntax and file addresses stay intact; only formula string literals are text.
Repeated-word corrections carry original UTF-16 ranges and delete duplicate
spacing atomically. Native DrawingML proofing addresses immutable shape parts by
stable identity and applies disjoint replacements separately through the shared
native text editor, preserving intervening formatting and unknown properties.

Page Layout's header/footer asset cache is owned by each grid and keyed by
immutable carried-package bytes and worksheet source part. It keeps only header
pictures; note positions remain per-print-job data because they depend on
structural edits. Scrolling/zoom/cell edits do not repeatedly unzip the source,
and source replacement invalidates the cached assets.

The Page Layout mode has a dedicated grid notification, separate from page
geometry. Ruler visibility changes the grid's anchor margins; geometry updates
must not reenter that visibility binding while it is being evaluated.

**Sources.** Microsoft [SheetView attributes](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.linq.x.sheetview)
and [Custom Views](https://support.microsoft.com/en-us/excel/create-apply-or-delete-a-custom-view);
Microsoft's [worksheet backgrounds](https://support.microsoft.com/en-us/excel/add-or-remove-a-sheet-background),
[document themes](https://support.microsoft.com/en-us/office/foundations-experiences/change-a-theme-and-make-it-the-default-in-word-or-excel),
and [explicit versus theme formatting](https://support.microsoft.com/en-gb/excel/ways-to-format-a-worksheet).
The theme style-matrix structure follows ECMA-376 `dml-main.xsd`.
Microsoft [Save a workbook as a template](https://support.microsoft.com/en-us/excel/save-a-workbook-as-a-template)
and [workbook link storage](https://support.microsoft.com/en-us/excel/description-of-workbook-link-management-and-storage-in-excel)
define the copy workflow and path behavior. Microsoft
[Quick Analysis](https://support.microsoft.com/en-US/Excel/basic-tasks-in-excel)
and [conditional-format previews](https://support.microsoft.com/en-us/excel/use-conditional-formatting-to-highlight-information-in-excel)
define the selection workflow.
Microsoft [AutoCorrect](https://support.microsoft.com/en-us/excel/autocorrect-features-in-excel),
[advanced options](https://support.microsoft.com/en-us/excel/advanced-options)
and [worksheet spelling](https://support.microsoft.com/en-us/excel/check-spelling-in-a-worksheet)
describe the input and proofing controls.

**Remaining M113 scope.** Advanced/custom document properties; ordinary
Save As/Undo source-base repair; additional editor-time AutoCorrect feedback/Undo,
AutoFormat and Math AutoCorrect settings; replacing Page Break Preview's existing
Cartesian page-list overlay for enormous sparse worksheets. This
component does not close the whole milestone or establish Excel parity.
## D-127: Use native ChartEx data and shared statistical chart layouts (M110, in progress)

**Context.** Histogram, Pareto, box-and-whisker, waterfall, funnel, treemap and
sunburst do not use the classic `c:chartSpace` vocabulary. Representing them
as fixed classic bars would lose the observations, hierarchy and editing
choices needed to recalculate after cell edits.

**Decision.** Extend `office_chart`'s canonical XML and read model with native
Office 2016 ChartEx, retaining formula-backed numeric/string dimensions and
sparse caches. Keep statistics and hierarchy layout pure Core/Gui operations;
the shared painter consumes their derived bins, quartiles, cumulative steps,
rectangles and arcs. Calc's existing chart command path handles edits, undo,
Select Data and Change Chart Type. The XLSX writer changes content types,
relationships and graphic-frame namespaces together; imported native parts
use the existing provenance/carry path. Recommendations inspect the selected
data and offer ordinary chart kinds with explicit reasons.

**References.** [Microsoft MS-ODRAWXML §5.22](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-odrawxml/e2723b0a-9120-42a5-bd11-c252ccb13c1e)
and the [Open XML SDK ChartEx schema metadata](https://github.com/dotnet/Open-XML-SDK/blob/main/data/schemas/schemas_microsoft_com_office_drawing_2014_chartex.json)
define the native layout and package contracts. The primary
[Apache POI chartEx.xsd](https://github.com/apache/poi/blob/trunk/poi-ooxml-full/src/main/xmlschema/org/apache/poi/schemas/chartEx.xsd)
supplies an independent structural validation reference alongside the ECMA
schemas. [Microsoft's Histogram reference](https://support.microsoft.com/en-us/excel/create-a-histogram)
defines Scott binning, inclusive underflow and bin counts including the two
special bins. Local schema validation adds the two standard imports and removes a trailing
space from the schema's `CT_GeoHierarchyEntity` QName; no constraints change. Excel is not a verification prerequisite
(D-120). Formula/cache and algorithm examples, XLSX reopen/carry/conversion
checks and the real offscreen Calc window provide the local gates.

**Series options.** Native `layoutPr` is read into each series; the first
series also supplies the plot default for existing callers. Format changes
address that series and preserve producer-owned layout children/extensions.
The shared painter groups box observations by their category path and keeps
uneven-depth hierarchy leaves at their real depth. The existing style gallery
writes the same DrawingML fill/text vocabulary into both chart namespaces.
[Microsoft's statistical-chart introduction](https://www.microsoft.com/en-us/copilot/blog/2015/08/18/visualize-statistics-with-histogram-pareto-and-box-and-whisker-charts/)
provides the grouped-box and default exclusive-median behavior.

**Native labels.** Author explicit label defaults for hierarchy/funnel charts
instead of baking labels into the painter. Read per-point native formatting
and hidden-label records with inheritance from the collection. Hiding labels
changes their visibility while retaining imported formatting/extensions;
source number formats keep their source-link setting when unchanged. The
shared renderer uses the collection for annotation content and placement.
[MS-ODRAWXML CT_DataLabels](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-odrawxml/ab25525c-374c-46c9-997e-cee7cc73436e)
and [CT_DataLabel](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-odrawxml/b35bbd84-1663-401d-addf-b1cabe61a54f)
define the collection, individual overrides, hidden records and order.

**Native data edits.** Select Data addresses visible series independently of
their raw XML positions. Hidden/unmodelled series retain their datasets; an
edited series sharing data with them receives its own data identifier. Pareto
companions retain styling and follow the owning series through reorder/removal.
Unchanged formulas keep literal caches and dimension metadata. Refresh patches
owned cache values while preserving level names, extension attributes and
unchanged numeric spellings. New series receive independent identities.
Cacheless dimensions retain formulas independently of point caches. The chart
resolver uses workbook names, structured/dynamic references and array values;
its scoped overload preserves local-name context. Cached external sources are
read without opening another workbook.
The same [CT_Series contract](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-odrawxml/86df19ea-8e94-49fc-9160-377c1b40b985)
defines hidden layout entries, owner indices and unique series identifiers.

**Worksheet anchors.** `ChartSpec` shares the `DrawingAnchor` placement and
identity boundary introduced for pictures/native shapes (D-153). Cell-attached
and absolute placement have one geometry implementation for screen, printing,
structural edits, recovery and XLSX. Geometry remaps run once for each drawing;
chart formula remaps remain separate. Imports read direct namespace-qualified
anchor geometry, never a nested graphic-frame transform. MC alternatives
produce one editable native chart; fallback pictures and grouped children do
not become duplicate top-level objects. The source anchor's root-child index
remains its carry identity. [Microsoft's EditAsValues reference](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.drawing.spreadsheet.editasvalues)
and [ClientData reference](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.drawing.spreadsheet.clientdata)
define grid placement and worksheet protection/printing flags.

**Copy contract.** A duplicated chart clears only its `ChartPart` carry
ownership while retaining its source part as the origin of linked assets.
Its base drawing provenance remains available for source frame relationships
and connector identity mapping, and the duplicate receives a fresh runtime UUID.
New chart parts and new chart-sheet parts carry that graph through the
shared relationship copier, including implicit style/color relationships;
self-sheet references and copied PivotChart names are rewritten independently.
See [Copying charts with sheets](chart-copy.md).

**Status.** Native creation and editing for all seven families is implemented
as an M110 checkpoint; do not equate the presence of a catalogue entry with
complete Excel compatibility. The remaining scope is recorded in
[the M110 page](qindacalc.md#m110-modern-charts-d-127-in-progress). Existing public
action identities are unchanged.


Chart-expression evaluation uses a private read-only `EvalHost` facade. It
forwards cached values, names, tables and external-link caches, never an
enabled user-function provider. RAND-family expressions (including named and
lambda bodies) keep existing chart caches instead of advancing global random
state during paint, validation or save. A chart referring to a worksheet cell
with a UDF/RAND formula still reads that cell's ordinary calculated cache.

Chart-sheet primary frames use the same native anchor writer as floating
charts. The post-pass reserves the primary object ID before writing other
objects, then passes the ID and complete anchor through the carry manifest.
Source owners include charts whose original sheet no longer survives, so
copied connectors can still follow them. Source frame hyperlinks and unknown
locks travel through the same validated relationship-copy path. Imported
primary flags update in place without rewriting geometry or secondary objects.

Native compatibility snapshots use the shared chart painter and are written
after chart/theme carry, with a real MC picture fallback and contextual
`chartSpace@fallbackImg` relationship. Both branches share one logical object
ID. Generated image storage is bounded across repeated edits. Core-only hosts
retain existing images with a warning because font rendering requires their
own QGuiApplication; an unsupported native feature is never replaced with a
partial success image. See [the compatibility contract](chart-compatibility.md).

## D-151: Edit pictures through stable identities and one document command path

**Date:** 2026-11-04 · **Status:** implemented picture-editing component; M109 and full parity remain open.

**Context.** D-150 made floating-picture geometry and imported details survive
rendering, printing and file saves. The grid still could not select or edit a
picture. Index-based selection would also retarget a picture command after
another object was deleted, and a stale dialog or drag could overwrite a
newer edit.

**Decision.** `CalcPictures` owns persistent picture ActionEntries, the menu,
contextual ribbon and Format Picture dialog. `SpreadsheetDocument` resolves
runtime UUIDs and performs detached validation before one snapshot mutation.
Delete and all format/geometry changes are undoable; a locked picture refuses
edits when the worksheet protects objects. Unlocked pictures remain editable.
Bad geometry, nonfinite values and crops leaving no source area refuse before
any mutation; no-ops do not create Undo entries.

`SpreadsheetItem` selects pictures by UUID, shows eight size handles and a
rotation handle, and previews mouse edits without mutating the workbook.
Resize follows rotated axes; aspect lock/Shift preserves proportions, Ctrl
resizes about the centre, and Shift snaps rotation to 15-degree increments.
Arrow keys nudge, Ctrl+arrows nudge farther, Tab cycles visible pictures,
Escape deselects, and Delete/Backspace delete the object through the same
persistent action. These keys cannot clear or replace the cells underneath.
A changed picture, sheet identity or coordinate projection abandons a drag.
The dialog pins both its object and frame, and rejects stale drafts instead
of replacing later changes. Rendering only decodes visible pictures; deleted
pictures release decoded-cache entries and can be decoded again on Undo.

Format Picture offers exact size/position with cm, inch and pixel units;
rotation and flips; percentage crop; cell-placement mode; aspect lock,
worksheet lock, print and hidden flags; object name and alt text. It applies
only touched fields as one command. The selector also reaches hidden pictures.
Quick rotation, flip, Reset Crop and Delete actions share the menu, ribbon and
context menu. The repeated numeric controls use `pragma ComponentBehavior: Bound` to retain
the owning popup context, with tests asserting displayed values as well as
document edits.

**Sources.** Microsoft's [size and aspect controls](https://support.microsoft.com/en-au/office/graphics-visuals/change-the-size-of-a-picture-shape-text-box-or-wordart)
and [picture rotation](https://support.microsoft.com/en-us/word/training/rotate-a-picture-or-shape)
provide the interaction reference; file semantics use D-150's ECMA-backed model.
[Qt's bound component contexts](https://doc.qt.io/qt-6/qtqml-documents-structure.html#componentbehavior)
provide the delegate-binding contract.

**Consequences and remaining work.** D-150's imported styling and encoded
bytes survive these edits. D-152 supersedes the temporary selected-picture
Copy/Cut restriction with native picture clipboard transport. Multiple-object selection, arrange /
mixed-object stacking, visual crop/Fit/Fill handles, additional DrawingML
locks, effects/custom-geometry editing, drawing sheet copies and picture
authoring on chart sheets remain open,
as do M109's other drawing, ink and in-cell features. See the
[D-151 gates](verification.md#m109-picture-editing-gates-d-151).

## D-150: Preserve floating-picture geometry and DrawingML details

**Date:** 2026-11-04 · **Status:** picture fidelity foundation implemented; M109 remains in progress.

**Context.** The picture importer discarded cell offsets, cropping, rotation,
flips and placement mode. Saving rebuilt a plain one-cell picture, losing
source effects and hyperlinks. The screen ignored zoom for picture extents;
printing omitted portions on pages that did not contain the anchor cell.
Tests also exposed different default column widths before and after saving.

**Decision.** `ImageSpec` owns fractional worksheet geometry, move/resize/free
placement, crop, rotation, flips, aspect lock, object lock, print and hidden
flags. Two-cell placement retains both markers. A runtime UUID and these fields
ride snapshots and recovery; old recovery payloads retain the prior defaults.
`image_geometry` resolves sparse dimensions and hidden lines without scanning
empty worksheet cells. Whole-line edits and block shifts update the relevant
markers, while Cut translates both corners of a picture moved as a whole.
Preflight refuses a two-cell endpoint pushed beyond the worksheet.

`xlsx_picture` reads only direct top-level pictures using namespace-aware XML.
Groups, AlternateContent, linked-only pictures and malformed anchors remain
carried objects. One-cell, two-cell (including each `editAs`) and absolute
anchors become their equivalent placement modes. The writer emits canonical
anchors and retains the original encoded bytes. A carry phase replaces each
generated picture subtree in place with the source subtree, overlays modeled
properties, remaps its relationships and keeps effects, geometry, hyperlinks
and extensions. Its main media relation points to newly written bytes; shared
source media is never modified. Unchanged source transforms survive; changed
geometry receives the current frame. Imported and new pictures retain their
relative picture order, including after cross-sheet moves and deletion.

One `paintImage` implementation serves the grid and print/PDF, with crop,
transparent source extension, rotation and flips. The grid scales position
and size with zoom. Printing clips each picture to every intersecting page
body, protects repeated-title strips, and honors hidden, print, draft and
monochrome flags. Grayscale conversion keeps alpha for floating and
header/footer pictures, and the printer's default ink/grid/heading colors are
neutral rather than tinted. Print used-range includes rotated picture bounds.

Worksheet default width is written even when it was implicit in the model.
The reader applies source defaults sheet-wide and stores only explicit width
spans, including columns beyond the used-cell rectangle. The existing
character-to-pixel approximation is unchanged.

**Sources.** Microsoft documents the three [anchor editing modes](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.drawing.spreadsheet.editasvalues)
and [source-rectangle percentage offsets](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.drawing.sourcerectangle).
Verification uses ECMA schemas, handcrafted source packages and headless pixel
and PDF checks under D-120; native Excel is not a prerequisite.

**Consequences and remaining work.** This fixes preservation and rendering of
floating pictures, not M109 as a whole. Selection, move/resize/delete commands,
the picture-format UI, shape/text-box authoring, WordArt, SmartArt, icons,
equations, Draw, in-cell pictures and checkboxes, and IMAGE remain open.
Advanced retained effects, custom picture-shape clipping and tiling are not
yet rendered; interleaved stacking with charts/opaque objects, drawing copies
with sheets, linked pictures and exact font-dependent width metrics remain
follow-ups. Verification evidence is recorded in
[the D-150 gates](verification.md#m109-picture-fidelity-gates-d-150).

## D-149: Prepare sparse Format Painter strokes and grouped default widths

**Date:** 2026-11-04 · **Status:** implemented painter/default-width component; full parity remains open.

**Context.** Format Painter and Default Width still bypassed grouped edits.
The painter captured only the used-cell rectangle, lost distant own formats
when painting whole lines, treated explicit Normal as no default, left old line
sizes when the source used defaults, and skipped clipped formula rules. Default
Width sampled an arbitrary column when no explicit sheet default existed, so a
width override on that column changed the dialog's reported default.

**Decision.** `calc_transfer::FormatBrush` captures detached sparse cell, row and
column formats, line geometry, named-style parent definitions, merges and modeled
conditional rules. It keeps no contents, validation or annotations. Capture no
longer expands whole rows/columns into a dense block bounded by used cells or
uses the old 200,000-cell capture cutoff. `PreparedFormatPaint` computes each target's
style maps and metadata without changing the workbook or evaluating formulas.
The document checks every grouped target before committing one workbook edit.
Bounds, partial merges, overlapping destinations, unsupported conditional rules
and excessive explicit-format expansion refuse before any writes.

Whole-row/column application removes superseded own formats, preserves explicit
Normal, restores source defaults for row heights/column widths, and materializes
only necessary crossings and sparse exceptions. A source column must override
target row defaults at their crossings; a row default masks target columns.
Uniform whole-sheet painting and whole-sheet sparse captures have sparse paths.
Cost is checked before allocating an excessive crossing expansion. Named-style
parents are resolved from captured definitions rather than stale numeric indices,
so a locked brush survives Undo and index reuse. Colours resolve against the
current workbook theme when applied.

Conditional rules are clipped/re-anchored at capture, copy-translated at paint,
and remain grouped as one rule per source rule. Data bars and colour scales then
measure the complete painted selection, not individual repeated cells. Target
rules retain their outside pieces with corrected anchors. Relative references,
absolute references and formula thresholds use the same pure copy translation as
Paste Special (`copy_formula`). Complete merge tiles follow the brush; a partial
last merge refuses. The existing destination contents, validations and comments
remain unchanged.

Formatting and applicable line-size permissions are checked on every sheet.
Locked/Hidden changes on a protected sheet are refused by comparing sparse
old/new defaults and explicit overrides: 25 paired classes per axis replace a
full-grid scan. An explicit override covering an entire class intersection can
make the operation valid; it must not be rejected because a hidden default
would differ. Range value grants do not authorize changes to those flags.

Default Width uses the same group transaction discipline and column-formatting
permission. It rejects non-finite input, preserves explicitly-sized columns,
avoids an Undo step when every stored default already matches, and reads the effective default
through `Sheet::standardColumnWidth` rather than sampling a column.

Sources: Microsoft's [Format Painter](https://support.microsoft.com/en-us/word/use-the-format-painter),
[conditional formatting](https://support.microsoft.com/en-us/excel/use-conditional-formatting-to-highlight-information-in-excel),
[grouped worksheets](https://support.microsoft.com/en-us/excel/group-worksheets) and
[default-width instructions](https://support.microsoft.com/en-us/excel/change-the-column-width-and-row-height).
These support the broad command contracts; the tests establish QindaCalc's
specific transaction, sparse-copy and file behavior. They are not a native Excel
oracle for every mixed source/selection or protection combination.

**Consequences.** Grouped Format Painter and Default Width, distant line formats,
clipped formula rules and merge copying are implemented. Nonadjacent source
patterns, overlapping destinations, cross-window brush transfer, opaque conditional
rules, rich-run font propagation, exact mixed-kind/grouped-source behavior, default-
width rounding/zero-width comparisons and native comparisons of
validation/comment treatment remain follow-ups. Large dense format expansions
still have the explicit four-million-cell bound. The other Excel parity
milestones remain required work.

## D-148: Commit grouped formatting and style creation as one edit

**Date:** 2026-11-04 · **Status:** implemented formatting component; full parity remains open.

**Context.** The replay audit found Format Cells, number/font adjustments and
named-style application still writing only the active sheet. Format Cells used
separate Undo children for fields, borders and merging, allowing earlier parts
to commit before a later refusal. Decimal adjustments captured the active sheet
when reading General-formatted numbers. New Cell Style could add its definition
before discovering that its destination could not be formatted.

**Decision.** `CellFormatEdit` describes the touched style fields, optional
borders and optional merge choice. `appendFormatEdit` expands line selections,
checks every target's formatting/protection permission and materialization cost,
and contributes only infallible writes to `WorkbookEditPlan`. Dialog application,
number/font adjustments, ribbon patches, borders and Merge/Unmerge use this
boundary. One workbook snapshot, one Undo step and one notification cover every
selected area on every grouped sheet. Unmerge tests rectangle intersection,
including a selection wholly inside an existing merge. Workbook structure
protection does not prohibit cell formatting/merging.

Style changes normalize overlaps so relative adjustments happen once per cell.
Larger areas take precedence to retain sparse whole-line/sheet defaults. Ordinary
style edits are independent of cell position. Value-dependent edits read each
target sheet's cached cells without evaluating formulas: their effective formats
are captured before defaults change, then applied once over the new defaults.
This makes General decimal adjustment work on populated cells without own
formats and keeps future blank cells covered. Large explicit-format expansion,
including borders, refuses before any field or merge changes.

Named-style application resolves its definition without writing. Adding a built-in
or a new custom style happens only after all target checks, in the same Undo step
as application. Included Protection fields retain the explicit protection guard;
Font-only styles can use permitted formatting without cell-value access. Editing,
duplicating, deleting and merging existing style definitions remain workbook-wide
operations. Tab colour applies to all selected tabs when the requested index is
in the group; an unselected explicit index affects only that sheet. A matching
active-tab colour does not skip differently coloured peers. Workbook structure
protection refuses tab-colour changes, as shown by Microsoft's protected-menu
[screenshot](https://support.microsoft.com/en-us/excel/media/protect-workbook-menu-unavailable-windows.png).

The group and style contracts follow Microsoft's
[grouping](https://support.microsoft.com/en-us/excel/group-worksheets),
[cell styles](https://support.microsoft.com/en-us/excel/apply-create-or-remove-a-cell-style)
and [workbook protection](https://support.microsoft.com/en-us/excel/protect-a-workbook)
documentation. The regression tests prove QindaCalc's transaction and persistence
behavior; exact native comparison of mixed-value grouped decimal adjustments and
protected named-style combinations remains open.

**Sparse export found by the stress gate.** A whole-sheet format with a distant
occupied cell exposed D-078's known QXlsx bounding-rectangle scan in
`WorksheetPrivate::calculateSpans`. A parent-run debugger located it in the
existing writer, before package output. The D-148 build applies a tracked
patch to a build-tree copy of that one MIT-licensed upstream source; the pinned submodule
remains pristine. Configuration fails if the patch no longer matches. Row spans
now derive from stored cell/comment coordinates in consistent sixteen-row
blocks, and sheet data enumerates sorted stored/formatted/commented rows and
stored columns. This closes the old sparse-edge save bottleneck. The native
`calc_io` gate saves A1 and XFD1048576 twice, checks span boundaries/order,
blank-cell and row defaults, validates both packages and reopens them under a
30-second timeout. See [patch maintenance](../patches/README.md).

**Consequences.** The last identified active-only formatting entry points from
D-147 now use group transactions. Complex mixed row/column selection semantics,
large sparse borders, merge overwrite/conflict behavior and Format Painter's
remaining coverage still require work. These changes do not close the broader
Excel parity milestones or grouped clipboard Cut.

## D-147: Retire grouped block replay and plan insert/move operations offline

**Date:** 2026-11-04 · **Status:** implemented transaction component; full parity remains open.

**Context.** Block Insert/Delete, Insert Copied Cells and border drag moves/copies
were the last users of `replayOnGroup`. Insert-then-paste/move also modified the
live workbook before its final check and restored a snapshot on refusal. That
could run formulas or leave earlier grouped sheets changed. D-143's detached
planning restore still recalculated built-ins and could lose cached spill state.

**Decision.** `restoreSnapshotForPlanning` produces a disposable cached workbook
with no UDF provider, dependency rebuild or calculation. It retains a suppressed
bulk scope and must never become the live document. `calc_block_plan` uses it to
check the post-insertion state before any mutation. Displayed spill footprints
are frozen for planning; an explicitly moved source anchor is exempt after the
live source check, so valid anchor moves remain allowed and independent spill
child overwrites refuse. A source inside the inserted stripe follows its original
cells before the move is planned. References and copied comment metadata are
prepared against the same sequence that will be committed.

Every grouped target passes engine checks and applicable range/action permissions
before a structural `WorkbookEditPlan` runs. Insert Copied Cells now requires
access to the selected destination as well as insertion permission. A late range
password cancellation, changed workbook/group or rejected Cut capability leaves
all targets and history unchanged. The Cut token is confirmed once, after every
check and authorization, before any write. Single-source cross-sheet Cut uses
this path too; a pending Cut is still a one-sheet capability and grouped clipboard
Cut remains explicitly unsupported rather than expanding its deletion authority.

A structural plan uses an outer bulk scope: shifts and cross-sheet moves join it,
then one dependency rebuild/calculation observes the completed edit. All formerly
replayed operations now have one workbook snapshot/Undo step. `replayOnGroup`,
its temporary active-sheet changes and its parent/child Undo machinery are
removed. Blank-cell insertion uses the shared left/above format inheritance;
inserted plain text retains that inherited format, while a rich source supplies
its own formatting. Copy drags continue to capture each grouped sheet's source.

The source behavior is based on the shared structural engine and Microsoft's
[Move or copy cells](https://support.microsoft.com/en-gb/excel/move-or-copy-cells-rows-and-columns?nochrome=true)
and [Insert CopyOrigin](https://learn.microsoft.com/en-us/office/vba/api/excel.range.insert)
contracts. Protected-insertion corner cases beyond the selected target/action
checks still need native comparison; this is not proof of every Excel protection
combination or whole-line clipboard behavior.

**Consequences.** Tests cover late-sheet refusals for all block variants,
post-shift author conflicts without UDF calls, retained built-in caches during
planning, one final grouped calculation, reference/Undo/Redo behavior, per-sheet
copy sources, inheritance for blank/text insertion, source relocation through
insertion, spill anchors/children and Cut consumption/save/reopen.

Retiring replay is not proof that every Excel command supports grouped sheets.
The audit found active-sheet-only formatting paths in `editFormats` (Format Cells
and number adjustments), named-style application in `calc_cell_styles.cpp`, and
tab-color actions. Those require a separate propagation/permission audit. Grouped
and cross-workbook Cut, sparse/filtered/whole-line transfers, complex selection
fidelity and all other tracked parity milestones remain required work.

## D-146: Prepare grouped Paste and Fill before any write

**Date:** 2026-11-04 · **Status:** implemented transaction component; full parity remains open.

**Context.** Grouped Paste and Fill still replayed one sheet at a time. Their
first result could report success even when a later sheet refused. Fill Across
Worksheets rolled back a partially written workbook; AutoFill could fail on a
later tile. Both approaches allowed calculations to observe intermediate edits.

**Decision.** `calc_transfer` exposes an opaque immutable `PreparedPaste`.
Preparation checks geometry, array/report/merge boundaries and comment metadata
without changing the workbook or evaluating formulas. Application is a
non-refusing write into the same fresh worksheet. `pasteClipInto` is the combined
prepare/apply wrapper used by existing native callers. The caller still owns
cell authorization and freshness. Disjoint preparations from compatible source
authors compose through comment deltas: removed IDs and newly copied messages
are applied to the current graph, preserving comments from preceding tiles and
all outside threads. Arbitrary overlapping/stale plans are outside that API
contract; the grouped and AutoFill callers construct disjoint targets.

The document appends prepared pastes to D-145's checked transaction. Grouped
Paste, AutoFill/directional Fill, Series, Justify and Fill Across Worksheets now
preflight every target and permission before one calculation batch, Undo step
and content notification. Failure returns the actual whole-operation refusal.
A password prompt can still grant session access, but cancellation/staleness
writes no target cells and never restores over an intervening user edit.

Fill preparation captures each sheet's existing source values/formulas and
formats before prompts. Repeated AutoFill tiles use bounded repeated-paste
chunks; a final partial tile uses a detached source subset. Numeric/date/custom
series are computed before mutation. Justify prepares its complete text and
checks extension collisions before writing. Source cells that are only read do
not need destination write grants; format-only fills use formatting permission
without requiring value access. Erased paste cells and Justify join the outer
calculation batch and respect manual calculation.

Microsoft documents [grouped edits](https://support.microsoft.com/en-us/excel/group-worksheets),
[AutoFill](https://support.microsoft.com/en-us/excel/get-started/fill-data-automatically-in-worksheet-cells)
and [Fill Across Worksheets](https://support.microsoft.com/en-gb/excel/enter-data-in-multiple-worksheets-at-the-same-time).
The tests prove transaction boundaries and preserve the existing per-sheet fill
source behavior; they are not a new native-Excel oracle for every mixed-source
or complex-selection fill edge case.

**Consequences.** A new Core/Gui-only `calc_transfer` test target verifies
preparation, disjoint comment composition, UDF batching and manual calculation.
Grouped UI tests cover late refusals, cancellation/stale prompts, source and
format permissions, separate sheet series, partial-tile conversations and two
schema-validated saves with identity-preserving Undo. Block Insert/Delete/Move
still uses legacy group replay. Grouped/cross-workbook Cut, sparse transfers,
filtered-copy visibility, remaining multi-area operations and all other parity
milestones remain required work.

## D-145: Preflight grouped content and format edits before committing

**Date:** 2026-11-04 · **Status:** implemented component; grouped transfer/fill and full parity remain open.

**Context.** M106 replayed edits on the active sheet and then each grouped sheet,
collecting child Undo commands. A later protection, array or validation refusal
left earlier sheets changed. The replay also temporarily changed the document's
active sheet while password dialogs were open. Formatting replay lost the
selection's row/column kind, and separate area macros could leave empty or partial
history entries.

**Decision.** `WorkbookEditPlan` captures checks, target cell-access requirements,
and non-refusing writes by sheet index. `commitEditPlan` checks every target,
authorizes every required range without switching the visible sheet, then checks
all permissions/guards again. It verifies the document/access revision, workbook
structural revision, sheet UUIDs, active sheet and group after prompts. A stale
plan is discarded; an intervening user edit is never rolled back. Password grants
already obtained remain session state. Static checks do not evaluate UDFs; input
validation that evaluates a formula runs after static checks and authorization,
before the first write. A Stop validation on any sheet prevents the whole input.
Warning/information validation emits one question after the complete commit.

Typing, batch input, all Clear modes, multi-area style/border commands and row/
column resizing now use this seam. The writes share a calculation batch, one
snapshot Undo command and its single content notification. PivotTable removal
participates in an outer calculation batch instead of forcing an intermediate
recalculation. Whole-line style patches retain their logical extent and affect
future blank cells. Clear Contents and notes iterate stored cells; clearing the
whole grid removes sparse formats without enumerating its billions of blanks.
Legacy array removal also records a change when clearing its anchor already
removed all children, so the operation still has an Undo step.

The user-facing behavior follows [grouped worksheet edits](https://support.microsoft.com/en-us/excel/group-worksheets)
and the distinct [Clear operations](https://support.microsoft.com/en-US/Excel/clear-cells-of-contents-or-formats).
The transaction guarantee is enforced by the shared document boundary, including
headless callers, rather than depending on a toolbar's enabled state.

**Consequences.** New grouped commands should prepare through this seam. Legacy
`replayOnGroup` remains only for Paste, Fill/Series/Justify and block Insert/Delete/
Move paths, which still need their prepared operations migrated. Fill Across
Worksheets still has its separate rollback path. Grouped Cut, other missing
selection operations and the remaining milestones are not closed by this change.
Formatting that requires over four million explicit cells/intersections remains
bounded and refuses before mutation; this is distinct from sparse whole-line or
whole-sheet formatting. Rich inline text editing and other M99 follow-ups remain.

## D-144: Shared nonadjacent whole-line edits and default formatting (M106/M114 follow-up)

**Date:** 2026-11-04 · **Status:** implemented component; full parity remains open.

**Context.** Desktop row/column commands used only the primary selection and
mutated grouped sheets before discovering a later refusal. VBA refused all
multi-area Insert/Delete and formatted only already-used cells in large ranges.
Consequently, unlocking a whole row could leave its blank cells locked.

**Decision.** A pure `LineEditPlan` projects selected rectangles onto one axis,
coalesces overlapping/adjacent bands, and captures descending structural edits
and CopyOrigin formats in original coordinates. Every band's array/Pivot/data-table
boundaries, cumulative edge overflow and explicit-format expansion are checked
before any write. Explicit cell/line formats and annotations count at the grid
edge. Formula spans are clipped to the fixed grid; references entirely pushed
outside it become #REF!. The detached plan does not call UDFs. Nesting workbook
bulk operations defers reindex/recalculation until all edits and copied formats
are complete, including a whole group of worksheets.

Desktop row/column actions and the whole-line choices in Insert/Delete Cells
consume every selected area. All grouped sheets pass engine and protection
preflight before one snapshot/Undo step. VBA accepts homogeneous whole-row or
whole-column areas and raises one change event with all original affected areas.
Partial nonrectangular shifts still refuse before mutation. Held references use
the existing workbook lineage. CopyOrigin supports the documented
[left/above default or right/below source](https://learn.microsoft.com/en-us/office/vba/api/excel.range.insert).
Protected deletion requires every cell of each line to be unlocked, as specified
by [Worksheet.Protect](https://learn.microsoft.com/en-us/office/vba/api/excel.worksheet.protect);
Allow Edit Ranges value-access grants do not turn a locked cell into an unlocked
one. Session-only UserInterfaceOnly continues to exempt native macros.

Native formatting writes use the engine's row/column defaults and preserve
explicit cell/intersection overrides, including future blank cells. A whole-sheet
uniform edit patches each stored format layer and uses column defaults for the
remainder. Large partial/crossing expansions refuse before Undo instead of
silently formatting only used cells. Explicit Normal line defaults remain stored
(they override the opposite axis); XLSX must preserve that distinction. The
coordinate-aware style callback receives the known row or column and -1 for the
other coordinate, matching its public contract.

**Consequences.** `tst_calc_line_edits`, native VBA structural tests, grouped UI
commands and XLSX default-style round trips cover this component. This does not
close partial multi-area shifts, grouped Cut/other grouped transaction rollback,
sparse transfers, name authoring, mixed-area selection-kind fidelity, mixed style
getters, exact omitted-Shift inference, or the remaining Excel parity milestones.

## D-143: Cross-sheet Cut and workbook-wide range history (M106/M114 follow-up)

**Date:** 2026-11-04 · **Status:** implemented component; full parity remains open.

**Context.** VBA's cross-sheet Cut used a value/formula copy followed by clearing
source cells. It lost annotations and dependent references. The desktop refused
cross-sheet Cut. D-142's sheet-owned revision chains could not follow a reference
to another sheet and then back through Undo.

**Decision.** The workbook owns one runtime structural lineage. Each step stores
stable source/destination sheet UUIDs; row/column edits affect only that sheet,
while a cross-sheet move changes both the range's coordinates and its sheet.
Undo snapshots retain the shared revision. File/recovery loading creates a new
root. Held Range, Areas/Font handles, pending native Cut and FindNext scopes
use the same resolver. A moved range remains valid after deleting its original
sheet. A disjoint object whose areas end up on different sheets refuses rather
than inventing a cross-sheet Excel Range; exact complex-area behavior remains
part of the multi-area follow-up.

`CellMove` accepts a destination sheet. The engine preflights before mutation,
rewrites formulas and names in their original context, then moves cells and
styles, notes/conversations, merges, tables, links, validation/conditional rules,
editable-range definitions, watches and ignored errors. It updates chart/image
anchors and modeled chart, sparkline and PivotCache sources. Kept rules outside
the moved cells have their formula XML rewritten; unparseable affected formulas
remain marked stale for the existing save warning. A move preserves conversation
message identities. Author conflicts, malformed/read-only metadata, partial
arrays/merges/tables, protected annotations and other existing block restrictions
refuse before the mutation. Destination object protection also guards incoming
annotations, with explicit per-sheet UserInterfaceOnly exemptions for VBA.

[Moving a formula preserves its referenced cells](https://support.microsoft.com/en-us/excel/move-or-copy-a-formula-in-excel).
References left on the source sheet gain its qualifier in a moved formula,
matching [this reported native example](https://techcommunity.microsoft.com/t5/excel/how-to-avoid-linking-back-to-original-sheet-when-cutting-and/m-p/2232007).
Sheet-local names likewise retain their original scope using
[worksheet-qualified names](https://support.microsoft.com/en-us/excel/names-in-formulas).
The parser/evaluator now understands those names, including named LAMBDA calls,
and tracks their dependencies and sheet rename/delete behavior. LET/LAMBDA
bindings are preserved during qualification.

The window and VBA share the engine operation. A cross-sheet move is one
workbook Undo step; Insert Cut Cells plans the destination shift on a detached
workbook without macro providers before mutating the live book. Cached target
spill footprints are retained for this plan; moving a spill anchor is permitted,
while moving or overwriting a child independently refuses. Native change
events cover the original source and destination. Desktop Cut still requires
a live process-local capability: serialized MIME alone cannot delete cells.
Both desktop and VBA recheck that capability after authorization prompts and
consume only the original token, preserving any newer clipboard contents.
VBA's pending Cut is published after committing its macro Undo step, so the
macro's own batched contentChanged cannot cancel it. CutCopyMode=False cancels
host Cut too; UDFs cannot change it.

The prompt-cancellation fixture also exposed a pre-existing teardown defect:
Review's edit-range controller cleared its prompt after DocumentHost had already
destroyed the document. The prompt now holds a weak controller reference, so
either destruction order is safe and a replacement callback is not cleared by
an older controller's destructor.

**Remaining scope.** Cut across workbooks/windows, sparse transfers beyond the
four-million-cell bound, grouped transaction preflight, multi-area destination
paste/structural operations, workbook-name qualification and the other tracked
milestones remain required. Scenario-changing cells are currently refused on
cross-sheet moves; native scenario relocation and unsupported block metadata
remain explicit follow-ups. This does not close the Excel parity program.

**Verification.** Engine and VBA tests cover reference scope, lexical bindings,
held handles, source-sheet deletion, object protection and metadata movement.
The real window exercises desktop ↔ VBA Cut, both-sheet Undo/Redo, one-time
consumption, prompt-time clipboard replacement and repeated XLSX round-trips
with notes, threaded identities and tables. See
[the gates](verification.md#m106m114-cross-sheet-cut-gates-d-143).

## D-142: Live VBA range coordinates and native cell shifts (M114 follow-up)

**Date:** 2026-11-04 · **Status:** implemented component; full parity remains open.

**Context.** A held VBA Range kept literal coordinates after structural edits,
so later writes could silently target different cells. The imported-sheet source
journal cannot solve this: native sheets have no source part, and Undo replaces
sheet instances. Native Insert/Delete also refused partial rows and columns.

**Decision.** Each engine Sheet initially had an opaque in-memory range revision.
D-143 moves ownership to the workbook and tags edits with sheet UUIDs to support
cross-sheet movement. Whole
row/column edits, cell shifts and same-sheet moves append immutable typed steps
before recalculation, using the same reference arithmetic as formula rewriting.
The revision contains no workbook/sheet pointers. VBA Range objects retain their
original areas and revision, then cache coordinates resolved for the current
revision. Areas and Font/Interior handles use this same resolution. A reference
that loses every cell raises error 1004 instead of addressing replacement cells;
a deleted worksheet still raises 424. Whole-line references keep fixed grid
bounds. Pending native VBA Cut and FindNext/FindPrevious search scopes also pin their
original revisions.

Undo snapshots retain the revision alongside the sheet UUID. Resolution walks
to the common ancestor and applies inverse/forward edits, allowing deleted
references to revive on Undo/Redo and references created later to follow a new
Undo branch. Always resolving from the original anchor preserves information
lost by deletions. Recovery/file loading creates a fresh lineage; revision
history is never serialized, and an old handle cannot retarget the same UUID in
an unrelated lineage. History ownership is shared by sheets, held references and
snapshots; releasing a long history is iterative to avoid recursive destruction.

Native rectangular [Insert](https://learn.microsoft.com/en-us/office/vba/api/excel.range.insert)
and [Delete](https://learn.microsoft.com/en-us/office/vba/api/excel.range.delete)
accept positional/named Shift. Insert also supports both CopyOrigin constants,
copying adjacent formats and retaining sparse whole-line defaults and explicit
cell overrides. Invalid arguments, chart sheets, split arrays, occupied grid
edges, block-engine restrictions and protection are checked before the macro's
Undo snapshot. Change events use the pre-edit affected coordinates, even when
the receiver itself was deleted. The implementation's omitted-Shift heuristic
uses vertical shifts for squares/wider ranges and horizontal shifts for taller
ranges; Microsoft specifies shape-based inference without documenting its full
native decision tree. Exact edge-case equivalence remains to be established.

**Remaining scope.** Multi-area structural operations and destination paste,
cross-sheet/workbook Cut, system-cut consumption from VBA, multi-area name
authoring, mixed getters, general whole-line style assignment, sparse large
transfers and the other tracked milestones remain required. Insert CopyOrigin
materialization is bounded to four million explicit style entries; no claim of
unbounded sparse formatting or complete Excel parity is made.

**Verification.** Native VBA tests cover engine edits on new sheets, retained
Areas/Font handles, deletion, moves, pending Cut, UDF recalculation, formatting,
preflight refusals, Undo branches, grid bounds and long-history release. The
real window test exercises held references through document Undo/Redo and a
new branch. See [the gates](verification.md#m114-live-range-and-insertdelete-gates-d-142).

## D-141: Shared cell transfer and nonadjacent Copy (M106/M114 follow-up)

**Date:** 2026-11-04 · **Status:** implemented component; full parity remains open.

**Context.** The desktop had a rich detached clipboard while VBA reread live
source cells and copied only values/formulas and style IDs. VBA Paste Special
omitted modes and operations, and both paths refused separated Copy selections.

**Decision.** `calc_transfer` owns the detached ClipBlock, capture, projection,
preflight and Paste Special operations over calc_engine. It has no application,
Quick or desktop dependency. The application owns document identity, system
clipboard/HTML/JSON, authorization and Undo. VBA owns macro consent, UDF guards,
worksheet authorization and events. Both use the same transfer engine; UI-only
protection is passed explicitly from an authorized VBA session.

Copy collapses the selected row and column bands only if their Cartesian
product is entirely selected, following
[Microsoft's multiple-selection rule](https://learn.microsoft.com/en-us/troubleshoot/microsoft-365-apps/excel/command-cannot-be-used-on-selections).
Thus A1,C1,A3,C3 produces a 2-by-2 block, while adding B2 refuses before replacing
the clipboard. Original row/column maps remain alongside the compacted cells,
so relative formulas, legacy arrays, conditional-format/validation formulas
and Paste Link use each actual source address. Styles, rich text, notes,
conversation identities, links, rules, merges and dimensions travel through the
existing rich model. JSON version 5 carries validated increasing source maps
and still reads versions 3/4; text and HTML remain available to other programs.

VBA Copy without Destination stores a detached snapshot and publishes the same
system clipboard formats as the UI. Paste reads the current system clipboard
in an application session, or the detached snapshot in a headless session.
All twelve [Paste types](https://learn.microsoft.com/en-us/office/vba/api/excel.xlpastetype),
the five [arithmetic choices](https://learn.microsoft.com/en-us/office/vba/api/excel.xlpastespecialoperation),
SkipBlanks and Transpose are accepted. UDFs cannot mutate the clipboard.
Array/data-table/PivotTable/merge/comment refusals and caller authorization
precede the mutation snapshot; formatting-only pastes do not fire cell-change
events. Valid source and destination geometry are bounded before indexing.

Same-sheet VBA Cut now uses the block-move engine, preserving dependent
references and annotations and checking source authorization. Cut still
requires adjacent cells, as specified by
[Range.Cut](https://learn.microsoft.com/en-us/office/vba/api/excel.range.cut).
Cross-sheet/workbook Cut and consuming a pending system-clipboard cut from VBA
remain required integration work. Multi-area destination paste, structural
edits, name authoring and the other D-139 follow-ups remain open. The detached
model remains bounded to four million cells; whole-line sparse transfer and
filtered-copy visibility need further parity work.

The broader comment regression also corrected a stale protection test: object
protection remains active when only Contents is disabled. A reply-delete
callback now captures root-owned objects before removing its delegate, avoiding
invalid QML id lookup after synchronous deletion.

**Verification.** Real VBA, system-clipboard and existing paste/fill/group/
comment/macro/window tests exercise the shared implementation. See
[the gates](verification.md#m106m114-shared-transfer-gates-d-141).

## D-140: VBA selections with an independent active cell (M114 follow-up)

**Date:** 2026-11-04 · **Status:** implemented; the full parity program remains open.

**Context.** The grid derived its primary rectangle from anchor and cursor.
VBA could not select multiple areas, and activating an interior cell shrank a
rectangle when the macro's view was copied into the window.

**Decision.** An imported selection stores explicit ordered rectangles beside
its active cell. The active area is whichever contains that cell. Painting,
status, command guards and edits use the exact areas; Ctrl+click adds an area,
ordinary navigation returns to a cursor selection, and Delete clears every
selected area while keeping the gaps. A zero-sized grid defers scrolling to
its active cell until layout supplies a viewport.

VBA Select accepts multiple areas on the active worksheet. Activate requires
one included cell and preserves the selection, following
[Range.Activate](https://learn.microsoft.com/en-us/office/vba/api/excel.range.activate).
Selection imports every area from the grid and returns every area to it,
including when ScreenUpdating is disabled during a run. Worksheet view memory
uses stable sheet UUIDs and retains the areas and active cell across sheet
switches; deleting the active sheet restores the surviving sheet's view.
Selection-only operations do not dirty the workbook or add Undo entries.

Worksheet_SelectionChange and Workbook_SheetSelectionChange receive the complete
new Target for both macro and user changes, following the
[SelectionChange contract](https://learn.microsoft.com/en-us/office/vba/api/excel.worksheet.selectionchange).
Changing only the active cell does not fire a selection event. Both handlers
share one mutation snapshot and honor EnableEvents, errors, Stop and the
existing recursion bound. Copy/paste and structural multi-area operations,
name authoring, complex overlap topology and the other D-139 follow-ups remain
required work; this does not close M114.

**Verification.** Real VBA and window tests cover events, sheet switches and
deletion, active-cell validation, view round trips, Ctrl+click, Delete/Undo and
navigation. Headless grabs cover 1280/520 in sloom-dark/light, with explicit
checks that the active cell is visible after layout. See
[the gates](verification.md#m114-multi-area-selection-gates-d-140).

## D-139: VBA multi-area references and preflighted writes (M114 follow-up, in progress)

**Date:** 2026-11-04 · **Status:** component implemented; remaining range work below is required.

**Context.** Native editable-range definitions and formula references could
contain multiple areas, but the VBA bridge refused them or reduced a Union
to one rectangle. A held Range could not inspect or edit separated inputs.

**Decision.** RangeObject holds a nonempty ordered set of rectangles on one
stable sheet identity. Address strings, unions, intersections and reference
names resolve without reading cell values. Overlaps are removed and exact
neighboring rectangles may coalesce; a gap is never included. Application
Union/Intersect accept the thirty native argument positions/names. A
single-rectangle consumer must explicitly request one and refuse multiple
areas before mutation, preventing silent edits to only the first area.

Areas supports Count, Item/Index, its default member and For Each. A single
area returns the original Range object. Cell enumeration visits every area;
Rows/Columns and relative Item/Cells indexing use the first area, following
[Rows](https://learn.microsoft.com/en-us/office/vba/api/excel.range.rows)
and [Item](https://learn.microsoft.com/en-us/office/vba/api/excel.range.item).
Value/Value2 reads use the first area as documented by
[Microsoft](https://learn.microsoft.com/en-gb/office/vba/api/excel.range.value).
Scalar values, A1/R1C1 formulas, formatting and clears affect all areas;
array assignment to multiple areas refuses with instructions to assign each
Area. Offset/Resize and EntireRow/EntireColumn retain their areas. Find searches
the represented cells; geometry writes and comment clearing cover all areas.
HasFormula reports all/none/mixed and Count preserves native overflow behavior
while CountLarge can represent the entire worksheet.

WorksheetFunction, Evaluate and UDF reference conversion retain all areas.
Functions not accepting area references refuse them instead of reading only
the first. AllowEditRanges.Add and AllowEditRange.Range retain every area.
Authorization and array boundaries are checked across the full destination
before taking a mutation snapshot or writing. A canceled later password
prompt cannot leave an earlier area changed or create an empty macro Undo.
Small writes retain direct array lookup; large clears inspect sparse array
anchors rather than skipping checks by size. One complete change event follows
the batch, with a multi-area Target.

**Verification.** Real VBA tests and offscreen application tests cover the
represented cells, events, protected/array refusals, actual password
cancellation without Undo, and successful batch Undo/Redo. See
[the gates](verification.md#m114-multi-area-reference-and-write-gates-d-139).

**Required follow-ups.** D-140 adds multi-area Select and an independent active
cell in the grid. Copy/Cut/Paste,
Insert/Delete, Merge and multi-area name authoring also refuse instead of
partially executing. Native topology/order for complex overlapping unions,
mixed formatting/Text/geometry getters, persistent whole-row/column formatting,
and held coordinates following structural edits still require work. These
limits do not close M114 or the full parity program.

## D-138: Independent protection targets and VBA interface-only mode (M114 follow-up)

**Date:** 2026-11-04 · **Status:** implemented; the Excel parity program remains open.

**Context.** Worksheet protection was treated as a single cell-content bit.
VBA accepted only Password, replacing an existing verifier without checking it;
held sheet/range objects also relied on addresses invalidated by snapshot Undo.

**Decision.** Cell contents, drawing objects and scenarios retain independent
SpreadsheetML protection bits. `isProtected()` asks whether any target is on;
cell guards continue to use Contents. Scenario hiding and individual definition
locks follow Scenarios, allowing unlocked definitions to be edited. Global
formatting permissions apply to unlocked as well as locked cells. Sorting also
requires cell authorization, including legitimate Allow Edit Range access.
This follows the clarification of “unprotected” in
[Worksheet.Protect](https://learn.microsoft.com/en-gb/office/vba/api/Excel.Worksheet.Protect)
and the worksheet-wide
[AllowFormattingCells permission](https://learn.microsoft.com/en-us/office/vba/api/excel.protection.allowformattingcells).

All sixteen Worksheet.Protect arguments accept positional or named values with
Excel's defaults. UserInterfaceOnly exempts macro operations while ordinary UI
edits stay protected; ProtectionMode reports this session state. Reapplying
Protect verifies the current password before changing options. Mode-only
reapplication creates no workbook Undo step. A window's session retains the
mode across code reload and ordinary cell Undo, and drops it on an observed
protection change, sheet deletion, recovery or session replacement. The mode
is never written into a workbook or recovery journal. Omitted Unprotect
passwords use a masked QindaTK prompt with the existing macro Stop/cancel path.

Workbook.Protect implements Password, Structure and Windows, with both target
defaults false as specified by
[Microsoft](https://learn.microsoft.com/en-us/office/vba/api/excel.workbook.protect).
ProtectWindows is exposed. Existing target passwords must be verified; removing
structure/window protection retains independent revision/sharing metadata.

Internal sheet UUIDs survive snapshots and recovery, and are fresh on sheet
duplication. Recovery rejects duplicate identities. Held VBA Worksheet, Range,
AllowEditRange and user objects resolve their current sheet by UUID rather than
retaining a dangling pointer. Range authorization keys use this identity so
rename/Save does not expire legitimate access and copies cannot inherit it.
These UUIDs are not OOXML data and confer no recovered authorization.

Password checks reject partial strong metadata, malformed encodings and
unsupported algorithms/counters rather than falling back to legacy or no
password. XML base64 whitespace is accepted; valid unsigned 32-bit spin counts
are retained without narrowing, with verification bounded to ten million
iterations. Partial/unsupported metadata survives native Save and recovery.

**Verification.** Engine, schema-enabled native-package, real VBA and offscreen
application tests cover the targets, arguments/defaults, password refusals,
session lifetime, stable handles, copying, recovery and command permissions.
Password dialogs were inspected at 1280/520 in sloom-dark/light. See
[the gates](verification.md#m114-protect-options-and-session-mode-gates-d-138).
D-139 adds multi-area reference/value/format operations; its remaining range
integration and the other M114 follow-ups remain required work.

## D-128: Native comment conversations and Review tools (M111, in progress)

**Date:** 2026-11-04 · **Status:** in progress.

**Context.** Imported threaded comments previously survived only while their
legacy note proxy remained unchanged. There was no author/reply/resolve model
or conversation editor, so editing a note downgraded the thread.

**Decision.** `calc_engine::CommentThreads` owns messages, stable GUIDs,
parent links, people, original UTC timestamps and resolved state separately
from legacy `CellComment` notes. All messages in a thread share its cell.
Graph validation rejects duplicate IDs, missing authors, cycles, mismatched
anchors and multiple roots at one cell. Structural edits and sorting move the
whole conversation; copies assign fresh message IDs and retain people. Undo
and recovery include both the interpreted state and preserved source XML.
Older recovery journals hydrate unclaimed threads from the carried package,
map their structural journal once, and honor earlier note edits/deletions.

`calc_io` writes native worksheet threaded-comment and workbook person parts,
following [MS-XLSX threaded-comment relationships](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-xlsx/66e1875d-c60a-48eb-bf88-41066d45fea8)
and [CT_ThreadedComment](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-xlsx/42f9b03d-9662-4204-9783-dbeb324a691c).
Untouched thread XML stays byte for byte. Edited messages patch preserved XML;
unknown extensions survive, while a text edit removes stale mention offsets.
Malformed native metadata stays read-only and is carried intact alongside new
native threads and their authors. Its unmodelled cell anchors remain original;
a full-row/column structural journal produces a visible save warning. Duplicating
a sheet with an unmodelled thread graph is refused before any change, since
fresh message identities cannot safely be assigned.

A window-owned `CalcReview` exposes New/Show/Previous/Next Comment,
Resolve/Reopen/Delete Thread and workbook-wide Convert Notes to Comments.
The existing note action IDs remain unchanged. The conversation dialog pins
a stable thread ID through sheet switches and undo, preserves unsent drafts,
and supports editing and deleting individual replies. Named authors are local
workbook identities; this does not implement Microsoft cloud co-authoring or
mention notifications. Sheet object protection applies to review edits,
comment pastes and Clear Comments and Notes.

The rich clipboard's version 4 payload reads version 3 too. Conversations
have relative anchors, travel independently of values, receive new IDs per
pasted tile and transpose, and replace destination annotations consistently
with Paste Special. Identity/protection checks happen before any cell write.
End-of-sheet printing includes the current root and replies once, superseding
legacy compatibility placeholders. As-displayed printing remains for notes,
following [Microsoft's print modes](https://support.microsoft.com/en-us/excel/print-comments-and-notes-in-excel).

**Verification.** Engine graph/lifecycle/movement tests, native-part I/O and
extension schema tests, hand-built Excel packages, recovery compatibility,
real-window review/clipboard tests, PDF text checks and 1280/520 dark/light
grabs cover this component. See [verification](verification.md#m111-comment-thread-component-gates-d-128).
The complete milestone remains open; later checkpoints below track Allow Edit Ranges. Native mention authoring and cloud notifications
are not implemented.

**Spelling component.** F7 uses Sonnet Core, without its QWidget UI. Detached
`ProofText` descriptors address literal cells, notes, threaded messages, raw
header/footer codes and chart XML paragraphs/literals. Formula results and
spilled values are excluded. A multiple-cell selection limits the scope to
those cells; a single-cell check includes modelled annotations and page/chart
text, following [Excel's spelling scope](https://support.microsoft.com/en-us/excel/check-spelling-in-a-worksheet).
The dialog also offers selected-sheet and workbook scopes, dictionary
languages, uppercase/number options, Ignore Once/All, local dictionary additions,
Change/Change All and Undo Last. Selected formula text and cell-editor drafts
are corrected without committing the editor.

A correction batch checks every source, protection and validation before any
write, preserves run formatting and unrelated phonetic guides, and installs
literal strings through table-aware input. Chart parts are cloned, preserving
published trees; header syntax and fields are masked with original offsets.
Document changes outside the checker invalidate its detached pass. Per-language
personal additions live in Calc's user settings: the
[Sonnet Hunspell backend](https://raw.githubusercontent.com/KDE/sonnet/master/src/plugins/hunspell/hunspelldict.cpp)
hard-codes a home-directory personal file, so Calc does not call its personal
write API. The tests use the runner's application/organization identity within
temporary XDG directories, exercising actual settings persistence.

Proofing of opaque graphics remains coupled to M109. AutoCorrect, file-address
skipping and the remaining advanced proofing options remain with M113's Options
work; these are explicit remaining parity work, not claims of completion.

**Workbook Statistics component.** Review ▸ Workbook Statistics and
`Ctrl+Shift+G` expose sheet/workbook counts, following
[Microsoft's statistics fields](https://support.microsoft.com/en-us/excel/check-workbook-statistics).
The read-only `calc_io::workbookInventory` combines current sparse cells,
formatting, tables, PivotTables and annotations with current native charts and
pictures and referenced retained drawing parts. It follows OPC relationships,
selects one Markup Compatibility representation, joins worksheet/VML/DrawingML
control identities and maps retained anchors through the structural journal.
A group counts once as an object; its chart/picture members count in their
respective categories. Header/footer VML and comment note shapes are excluded.
The image reader leaves whole groups opaque rather than treating a nested
picture as the group and losing its other children on save.

Counts include hidden and chart sheets. Comments count root conversations,
excluding replies and their legacy note proxies. Last cell is the bounding
corner of live data/formulas, nondefault cell/row/column formatting, merges,
tables and PivotTable extents; drawings and notes do not extend it. This follows
the [data-or-formatting last-cell rule](https://support.microsoft.com/en-us/excel/locate-and-reset-the-last-cell-on-a-worksheet).
Connections combine retained non-owned connection IDs with current text-query
IDs, excluding removed owned connections and external workbook links.
Macros use the Macros dialog's public-Sub eligibility and parse without an
application host or execution. Unreadable/unsupported metadata produces a
lower bound or Unknown plus an explanation. Picking a statistics sheet does
not change the workbook, active sheet, undo stack or macro-consent state.

The inventory is revision-scoped, read-only and Qt Core/Gui-only. Its retained
object descriptors also provide the boundary for the accessibility
checker and alt-text editor described below.
The [Statistics gates](verification.md#m111-workbook-statistics-component-gates-d-128)
cover inventory, save/reopen preservation, live UI, macro parsing and the
1280/520 dark/light layouts.

**Accessibility metadata foundation.** `DrawingInfo` value-owns an object's
name, alternate title/description and decorative flag separately from chart
content and picture bytes. The fields follow
[SpreadsheetML nonvisual drawing properties](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.drawing.spreadsheet.nonvisualdrawingproperties?view=openxml-3.0.1)
and the [Office decorative extension](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.office2019.drawing.decorative?view=openxml-3.0.1).
Native pictures retain these properties when rewritten. Carried chart anchors
patch only their accessibility fields after an explicit metadata edit, keeping
unrelated properties/extensions; chart content stays separate. Generated and
carried chart sheets use the same metadata contract, as do charts moved
between worksheets and chart sheets. PivotChart data remains carried.

Undo and new recovery payloads own these fields, including explicit blank
descriptions and decorative edits. Earlier recovery payloads hydrate missing
metadata from retained chart identities and unambiguous image byte/anchor
matches after the structural journal is mapped once. Known recovered edits
always win. An ambiguous match remains unknown and produces a recovery warning,
rather than assigning another object's description. These fields back the
checker/editor below. Full opaque drawing authoring remains M109.
See the [metadata gates](verification.md#m111-drawing-accessibility-metadata-gates-d-128)
for file, schema, undo and recovery evidence.

**Accessibility checker/editor.** Review ▸ Check Accessibility exposes a
window-owned controller over detached, revision-scoped findings. It checks
object descriptions, table headers, merged/overlapping cells, default sheet
names, empty sheets, number formats that identify negatives only with red, and
worksheet text contrast, following
[Microsoft's checker rules](https://support.microsoft.com/en-us/accessibility/office-accessibility/rules-for-the-accessibility-checker).
All findings contribute to counts; bounded pages of 2,000 remain fully
reachable. Hidden sheets contribute without being unhidden by inspection.
Navigation converts engine indices to visible-tab indices, including comment
navigation past hidden tabs. Hidden conversations stay pinned in their editor.

Contrast follows the grid's document colors, rich runs, table/PivotTable looks,
number-format colors and conditional-format precedence. It uses unrounded
[WCAG AA contrast thresholds](https://www.w3.org/WAI/WCAG22/Understanding/contrast-minimum.html),
including large text. Pattern colors and continuous gradient luminance are
checked conservatively. A cached-value EvalHost blocks every macro-provider
call during rule inspection, with a coverage notice for unavailable functions.
The scanner neither changes document state nor calls macro providers.

The dialog follows [findings and recommended actions](https://support.microsoft.com/en-us/accessibility/office-accessibility/improve-accessibility-with-the-accessibility-checker),
with navigation and one-undo-step edits for descriptions/decorative status,
headers, sheet names, unmerging, signed number formats and cell contrast.
An All Drawing Objects view also edits existing descriptions. Retained drawing
edits change only the relevant source part; other part bytes, relationships
and content types remain identical. AlternateContent edits preflight and patch
every representation together. Legacy VML retains its prefixes/layout and
supports title/description; an unavailable decorative flag is refused before
any change. Save carries whole legacy groups and self-closing primitives using
XML-token boundaries instead of prefix-specific regular expressions. Inherited
namespace declarations are materialized on each lexical fragment. Group-member
IDs and media relationships are remapped when merging with notes; descriptions,
opaque attribute values, prefixes and layout are preserved. Protection and
stale revisions refuse without writing.

Black-on-white fixes retain text and other cell properties, update rich run
colors and, where needed, add a cell-specific rule that suppresses lower
conditional formats in that cell. Other cells retain their rule order and
behavior. This exposed a rich-text setter bypassing the cell map's copy-on-write
boundary: `Workbook::setRichText` now mutates through `ensureCell`, preserving
shared undo snapshots for all callers. The engine and real-window gates check
exact restoration, including rich colors.

Checks refresh after edits while the dialog is open. Applying a fix first
checks the revision, so an index from a deleted object cannot edit its successor.
The checker describes its scope and retained-part/function gaps; it does not
certify accessibility. Drawing text, text embedded in images, IRM permissions
and color-only meaning require manual review. Remaining drawing authoring and
proofing dependencies stay with M109; Allow Edit Ranges remains open in M111.

**Allow Edit Ranges persistence (in progress).** A sheet now owns persistent
range definitions separately from cell Locked formatting and sheet protection.
Definitions retain multiple areas, password verifiers, Windows security
descriptor attributes/children and unmodelled XML. No plaintext password or
successful authentication belongs in a workbook, undo snapshot or recovery
payload. Authentication grants are document-session state; the manager and
password/edit-guard implementation are described below. Windows user
permission authoring/authentication is described in the subsequent checkpoint below.

The reader accepts standard SpreadsheetML and
[Excel 2010 protected ranges](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-xlsx/85f5567f-2599-41ad-ae26-8cfab23ce754).
Both are written in the equivalent standard `protectedRanges` representation,
which supports the same strong hash attributes. Definitions survive disabling
sheet protection, row/column insertion/deletion and split block moves. Explicit
deletions stay deleted after save/recovery. Unreadable reference lists remain
opaque and cannot identify an editable cell.

New range passwords use the suite's SHA-512/salt/iteration writer. Verification
accepts supported ISO hashes, legacy XOR verifiers and the ISO-hashed legacy
verifier variant required by MS-XLSX; malformed or unsupported strong hashes
cannot fall through to passwordless access. The iteration order and bounds
follow [MS-OFFCRYPTO](https://learn.microsoft.com/en-us/openspecs/office_file_formats/ms-offcrypto/1357ea58-646e-4483-92ef-95d718079d6f).
A zero legacy verifier means no password. Passwordless access and session
grants must not change the underlying cell-format Locked flag or hide
the fact that Windows domain permissions need an authenticated identity.

Old journals without these fields hydrate from their retained source package,
mapping the structural journal once. Known recovered definitions, including
an explicitly empty list, win over source data. If an old record's source is
unreadable, recovery stays visible with a warning and native save refuses
before touching its destination. Later structural edits must not accidentally
mark that missing state known. The persistence gates below record that
foundation separately from its subsequent UI and session-access gates.

**Allow Edit Ranges manager and password access.** Review exposes New, Modify,
Delete, current selection, password keep/set/remove, Protect Sheet, Unlock and
Lock Password Ranges Again through persistent window actions. The manager
pins its sheet and revision, validates unique titles and local reference
unions/intersections/names without formula execution, and saves each definition
change in one undo step. Protected sheets expose inspection/unlocking; editing
definitions requires unprotecting the sheet.

`CalcEditAccess` belongs to the document, not its workbook snapshots. It grants
passwordless ranges according to ISO semantics and caches verified passwords
against the sheet, source, protection and exact range definition. Copies,
reloads/recovery, definition edits/deletions and protection cycles cannot carry
or resurrect grants. Revocation invalidates pending edits. The subsequent
checkpoint adds Windows identity and permission editing separately from these
password grants.

Cell-content guards can suspend for a modal range-password prompt and resume
the original edit after successful authorization. Input, Replace and spelling
batches preflight their cells before writing; a canceled or stale prompt refuses
that pending edit. Password
checks run on detached definitions in a worker. Their completion must match the
current prompt generation, document revision, sheet and verifier key before a
GUI-thread grant is recorded. Canceling or changing the document prevents a
late worker result from authorizing anything. Password fields clear after each
attempt and closing a dialog.

The same session policy covers typed input, ordinary guarded paste/fill/clear,
Replace and spelling, VBA content writes and the assistant's existing-grant
checks. The physical cell-format Locked flag stays intact. Formatting-only
commands retain their worksheet-wide permission restriction; sorting requires
both its permission and cell access, including range grants (D-138). VBA
Protect/Unprotect explicitly invalidates grants even
when both happen inside a single run before its content notification. This
also corrects an inverted VBA `formatCells` guard. Clear Formats now detaches
rich-text state through the workbook setter before clearing it, preserving Undo.

The sparse protection query respects cell > row > column formatting for empty
and filled cells and exact whole-row/column/sheet requests, with no arbitrary
large-range refusal or rectangular cell walk. Single-cell checks retain direct
lookup cost. Overlapping exceptions are combined; unreadable references and
ambiguous duplicate titles cannot grant access. The tests compare mixed sparse
formats against individual physical-cell checks and exercise the real dialogs
at both window widths/themes. The full parity program remains open.

**Windows range permissions.** The range editor now drafts ordinary explicit
Windows SID allow/deny lists, resolves account names through the system's
Winbind service, and commits permissions with the range in one undo step.
Canceling either the permission draft or the range edit cannot write metadata.
Owner/group/SACL and DACL flags are preserved; unsupported edits refuse the
specific operation and retain the original descriptor.

The Qt Core permission evaluator checks edit bit 1 in source ACE order, not
an unconditional deny-wins approximation. It supports numeric/CC rights,
absolute well-known aliases, ordinary allow/deny ACEs, empty-GUID object ACEs,
inherit-only flags, deny-only identities and restricting SID sets. Empty and
null DACLs remain distinct. The CC edit bit is evidenced by the A/D descriptors
in the vendor [enhanced-protection fixture](https://raw.githubusercontent.com/LibreOffice/core/master/sc/qa/unit/data/xlsx/enhanced-protection.xlsx).
Order and token behavior follow [Windows DACL access checks](https://learn.microsoft.com/en-us/windows/win32/secauthz/how-dacls-control-access-to-an-object)
and [SDDL ACE syntax](https://learn.microsoft.com/en-us/windows/win32/secauthz/ace-strings).
Conditional/object-specific ACEs, unresolved domain-relative aliases, generic
right mappings and SACL integrity/attribute restrictions cannot grant an
exemption. Their full Windows semantics remain required follow-up work.
[Office ignores securityDescriptor children](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-oi29500/d162cec2-0b0d-4de4-8edc-e1641a455d05);
they stay opaque preserved XML, not an alternate identity authority.

`CalcWindowsIdentity` resolves the real system UID (never a workbook name or
USER environment variable), verifies the reverse UID mapping, and requests the
full user/group token with local-alias expansion. This is the Unix system
login's domain identity, not Windows UAC token impersonation. The protocol
follows [wbinfo](https://www.samba.org/samba/docs/current/man-html/wbinfo.1.html)
and Samba's [GETUSERSIDS implementation](https://raw.githubusercontent.com/samba-team/samba/master/source3/winbindd/winbindd_getusersids.c).
Fixed system executable paths, argument arrays, bounded output/time and detached
workers keep account lookup out of document code and the GUI thread. No domain
credentials are collected. Missing/failed identity integration falls back to
password access with a visible explanation. Literal SID authoring needs no
domain connection.

Account results, including failures, expire after 30 seconds; explicit refresh
rechecks them. Grants are computed from the current descriptor and current
verified identity, not added to the password cache. Password relock does not
revoke legitimate account permissions. Load/recovery clears both caches; reset
invalidates late identity completions; canceling a name check discards its late
result. A workbook revision or sheet switch during an awaited lookup refuses
the pending edit. A changed group token during a password prompt also refuses
the pending batch, including cells preflighted with the earlier identity. Unknown rules
cannot silently become grants, and a denied account can still use a valid range
password. The subsequent checkpoint adds the VBA API. Advanced Windows rules,
mentions/notifications and drawing/proofing dependencies remain open.

**VBA editable ranges and user lists.** The Qt Core-only object model now
exposes Worksheet.Protection, AllowEditRanges, AllowEditRange, UserAccessList
and UserAccess. Collections support positional/named Add, one-based and named
Item, Count and enumeration. A definition supports read/write Title,
read-only Range and Users, ChangePassword, Delete and Unprotect; user entries
support read/write Name and AllowEdit, plus Delete and DeleteAll. The public
contracts follow [AllowEditRanges.Add](https://learn.microsoft.com/en-us/office/vba/api/excel.alloweditranges.add),
[AllowEditRange](https://learn.microsoft.com/en-us/office/vba/api/excel.alloweditrange),
[UserAccessList](https://learn.microsoft.com/en-us/office/vba/api/excel.useraccesslist)
and [UserAccess.Name](https://learn.microsoft.com/en-us/office/vba/api/excel.useraccess.name).
Mutation requires an unprotected worksheet outside a worksheet function. A
foreign-sheet Range, duplicate/invalid title, unavailable definition, unknown
account or unsupported ACL refuses without rewriting the retained definition.

`ProtectedRange` has an internal UUID, preserved through structural operations,
copies and native Undo/recovery, but never emitted as an OOXML attribute. Old
journals mint an identity when none was stored. Live VBA objects resolve by
sheet/code-name and UUID, so title changes and collection-index changes cannot
retarget them. The access key includes this identity: a replacement with the
same visible metadata cannot inherit the old object's grant. User-entry aliases
share a live principal handle; rename updates aliases and delete invalidates
them rather than binding them to a later same-name user.

Explicit Unprotect delegates to the document-owned access service, not workbook
metadata. A supplied password runs against a detached definition on a worker;
an omitted password uses verified account access, an existing grant, or the
normal modal prompt. No unlock marks the workbook dirty or adds Undo/recovery
state. The standalone Qt Core session has a separate in-memory grant cache,
keyed to the definition and sheet-protection state; protection cycles, edits
and project reload invalidate it. Document hosts retain sole ownership of
their session grants.

The macro input filter recognizes the actual pending range dialog, so its
buttons and Escape work while the grid stays behind its modal scrim. Stop
cancels that prompt or invalidates an explicit password check's generation.
Interrupted host calls report a stopped macro rather than a spurious password
error. A late worker cannot grant after Stop, a document revision or a sheet
switch. Principal name/SID queries use bounded workers and revalidate the
definition before applying a resolved name. Protection option getters invert
the file's locked-action flags and remain read-only.

The later D-139 checkpoint exposes multi-area native definitions through VBA
Range objects; its selection/copy/structural integration remains required M114
work. Advanced Windows rules, mentions/notifications,
drawing/proofing dependencies and the full Excel parity program remain open.

## D-137: Filter using the selected cell (M108 follow-up)

**Date:** 2026-11-04 · **Status:** accepted · **Amends:** D-125.

**Decision.** Data ▸ Filter by Selection and Home ▸ Sort & Filter expose four
window-scoped actions: selected value, cell fill, font color and conditional
format icon. Resolve the containing filter/table from the current cell, rather
than reusing the last dropdown's header. Without an existing filter, use the
current region and create its AutoFilter in the same undo step as filtering.
Keep other columns' criteria and evaluate colors/icons from the cell's painted
conditional formatting. Respect protection and refuse to create a worksheet
filter over a table with hidden filter buttons or outside an existing filter.

**File contract.** The model uses icon index -1 for an omitted `iconId`, meaning
No Cell Icon. The reader preserves it, the evaluator matches cells without an
icon, and the writer omits the attribute. This follows the
[SpreadsheetML IconFilter contract](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.spreadsheet.iconfilter)
without writing the unsupported Transitional enum `NoIcons` or an out-of-range
icon index. Existing index-at-or-beyond-set-size evaluation remains for older
internal state; new commands use the specified absent-attribute spelling.

**Verification.** Real-window tests cover creating a filter with one-step Undo,
conditional fill, No Fill, font color, No Cell Icon, the containing table and
protected-sheet refusal. Saved value/color/font/icon filters are schema checked,
read back and compared for criteria and hidden rows. Existing filter, I/O and
panel-export tests cover the shared path. The sheet's right-click context menu
is not extended; the commands are available through the two menus above.

## D-136: Print charts through the shared painter (M105 follow-up)

**Date:** 2026-11-03 · **Status:** accepted · **Amends:** D-122.

**Context.** Worksheet pagination counted floating charts, but Calc's native
Print/Preview/PDF renderer omitted them. Chart sheets produced no printed page.
The shared chart painter also replaced the caller's clip, which let charts and
some chart elements paint across page and frozen-pane boundaries.

**Decision.** Resolve chart series from live workbook cells and call the same
DrawingML painter for screen and print. Embedded charts retain their size,
anchor offsets and print scale. Each printed page clips its slice to its body,
excluding repeated titles; an anchor on a previous page still contributes to
later pages. Hidden and custom-sized lines affect this positioning. Chart sheets
print one chart on one page inside their margins, with the sheet's headers and
footers. Color PDF output stays vector; explicit Black and White uses a bounded
grayscale surface. Draft worksheet printing omits floating charts as it omits
pictures. Chart painting intersects every nested clip with the caller's clip.

**Consequences.** Used-range pagination includes chart offsets and hidden lines.
The shared painter's clip contract is checked for every supported chart kind;
Calc's PDF gate checks a chart spanning four pages, repeated titles, a chart
sheet, grayscale output and refreshed live data. Show's chart consumers remain
covered by their existing regression suites. Unsupported chart rendering types
remain the limits of D-122; this does not implement ChartEx or 3-D rendering.

## D-135: Cut is a pending, single-use move (M106 follow-up)

**Date:** 2026-11-03 · **Status:** accepted · **Amends:** D-123.

**Context.** Cut previously cleared its source immediately and pasted a detached
copy. Cancelling Cut lost the cells until Undo, and dependent formulas did not
follow a later paste. Microsoft's [move/copy contract](https://support.microsoft.com/en-gb/excel/move-or-copy-cells-rows-and-columns)
keeps the move distinct from a copy.

**Decision.** Cut publishes a detached clipboard representation beside a random,
process-local capability referencing a live document and source range. Cut itself
creates no undo step. Plain Paste and Insert Cut Cells consume that capability
only after a successful structural move, through the same engine as a border
drag. References, names, formats, notes, links and rules follow; the DrawingML
chart source now follows too. One Undo restores both source and destination.
The source has an animated dashed outline independent of the current selection.
Escape, clipboard replacement, source destruction, or another source-document
edit invalidates the capability. Cancelling preserves a detached copy for other
applications and cannot subsequently delete the live source.

**Limits.** Moves currently stay in one worksheet. Cross-worksheet/workbook
Cut, grouped-sheet Cut/Paste and Paste Special of cut cells are refused before
mutation; use Copy for those transfers. This is recorded as open parity work,
not silently implemented as a copy. A detached/foreign cut marker cannot grant
permission to remove cells. Refused pastes retain the pending cut for retry.

## D-134: The file-size limit is a guideline, not a gate

**Date:** 2026-11-03 · **Status:** accepted (owner: "500 line limit is stupid"
… "soften the rule and drop the split") · **Amends:** the source-discipline
rule taken over from `container-wm/AGENTS.md` (≤ 500 non-blank lines per
hand-written file, over 600 only with an ADR).

**Context.** Eleven Excel-parity lanes each kept their files under 500 lines,
but their merged union pushed nine shared files over it — the host's wiring
(`calc_host.*`), the ribbon layout, the window, the grid's input, the action
ids. Splitting them by count would have produced fragments without a seam of
their own; the growth is the product registering features in the places
built for that.

**Decision.** Small, cohesive files stay the preference — they keep
agent-written code readable within one context and keep parallel lanes off
each other's files — but about 500 non-blank lines is a prompt to look for a
real seam, not a limit. Files every feature registers into are expected to
grow; the remedy there is structural (features owning and registering their
own pieces), not a split. The planned split of the nine files is dropped.

**Consequences.** `AGENTS.md` (QML rules, source discipline, milestone
workflow) and the working rules in `docs/plans/office-parity.md` say so.
Older plan pages and decision entries keep the rule as it stood when they
were written. `container-wm/AGENTS.md` keeps its own copy of the rule.

## D-121: The Formulas tab in QindaCalc (M104)

**Date:** 2026-11-03 · **Status:** accepted (owner request: "finish adding the
missing Microsoft Excel features to QindaCalc"; lane `xl-formulas`) ·
**Amends:** D-069 (defined names: the comment and the name list), D-075
(`<ignoredErrors>` is modelled, no longer carried), D-118 (formula bar
completion's sibling: the Function Library)

**Context.** QindaCalc had no Formulas tab: no Insert Function, no Name
Manager, no way to see what a formula reads or to step through it, no
calculation options. Excel's tab is the place a spreadsheet user looks for all
of them, and the engine had the pieces (a dependency index, a full evaluator,
named LAMBDAs) without a surface or a contract for them.

**Decision.**
1. **Calculation is a workbook setting** (`CalcSettings`, `<calcPr>`): the
   three modes, iteration, precision as displayed and calculation on save are
   read and written as Excel does, undone, recovered and carried by snapshots.
   `recalc` / `recalcAll` / `reindexAll` always calculate; only edits obey the
   mode (a manual edit calculates the formula it wrote and records the
   dependents' closure as stale — `needsCalculation()` — until
   `calculateNow` / `calculateSheet`). The cycle handling moved out of the
   recalculation loop into `calc_iterate.cpp`: with iteration off a cycle and
   its readers are `Err::Circular` (unchanged since M12; Excel's 0 would hide
   it), with it on a cycle is its strongly connected component, swept in sheet,
   row, column order (Gauss-Seidel) until the largest change is within Maximum
   Change or the sweep count is spent; the cycle's cells are calculated by every
   calculation, as Excel's circular cells are. Precision as displayed rounds
   (half away from zero, on 15 significant digits) in `NumberFormat::
   roundedToDisplay` when a cell is written or calculated.
2. **One catalogue** (`function_catalogue.txt`) gives every function its
   Excel category and description; the registry and the catalogue are held in
   step by a test, so a new function cannot ship undescribed.
3. **Evaluate Formula reuses the real evaluator.** `EvalSteps` never
   re-implements an operator: each step's value is `evalNode` / `evalArg` of
   that part in its scope (LET names, array mode), and the step that finishes
   the formula evaluates the whole tree as a recalculation does, so the last
   step equals the cell's value — the gate is a corpus test. Lazy functions
   work out only the branch they return; `nodeText` gained a print observer
   (`PrintObserverScope`) to substitute worked-out parts and mark the next.
4. **Names are one list over two stores.** `defined_names.h` lists, validates,
   adds, edits, deletes and creates names over the plain range table and the
   `DefinedName` list, always writing `DefinedName`s (a plain name becomes one
   when edited); a rename rewrites cells, names, conditional formats and
   validations; relative references are counted from the active cell and
   stored as Excel stores them.
5. **Auditing is queries plus an overlay.** `audit.h` answers precedents,
   dependents, depth and the error chain from `collectTargets` and the
   dependency index; the grid paints arrows and Excel's green indicators in
   `spreadsheet_item_audit.cpp`, in new files, over the cells. The error rules
   (`error_check.h`) are nine, each a pure function of the workbook; the
   ignored errors and watches are sheet state moved by structural edits.
6. **Range picking is a session**, not a control: a dialog that takes a
   reference hides, a non-modal pick bar shows the grid's selection, Done
   returns it (`CalcFormulas::beginPick` / `endPick`).
7. **Commands.** F3 is Paste Names (Excel's), so QindaCalc's Find Next is
   Shift+F4 / Ctrl+Shift+F4; every function is a persistent action
   `calcFunction_<NAME>`, listed by the ribbon's category drop-downs and
   Insert Function but not by the panel's menu (nor Search Commands, which is
   built from it) — the desktop's validator
   (`menu_validation.cpp`) takes 1,024 items and each id once in a tree, so the
   panel has Formulas ▸ Function Library (twelve `calcFunctionCategory_*`
   entries that open Insert Function on a category) instead; the tab's dynamic
   drop-downs (Recently Used, Use in Formula) are slots over live lists;
   Circular References is a menu of the cells.

**Consequences.** `<ignoredErrors>` is read and written (it was carried
verbatim and dropped after a structural edit); `<cellWatches>` and
`sheetView@showFormulas` are new in the file; `<calcPr>` is written whole.
R1C1 reference style, Apply Names and Excel's smart tag are not part of this
decision (named in `docs/qindacalc.md`). The Excel-parity plan's M104 row is
done; M105 and later are unaffected. Two hazards the work met and the code now
guards: every edit is announced as a structure change (the undo command's first
redo calls `noteSnapshotApplied`), so a listener cannot take `structureChanged`
to mean that cells moved (the trace arrows compare their root cell's formula
instead); and `Sheet::cellAt()` hands out a pointer cast from a `constFind`, so
writing a *constant* through it changes the hash an undo snapshot still shares
(implicit sharing) — Undo then kept the rounded number — which is why precision
as displayed writes through `ensureCell()`. The desktop's menu validator takes
1,024 items and each id once in a whole tree, so a later lane that adds menu
items shares that budget with the Formulas menu.

## D-129: Pivot workflows share the pivot engine and chart model (M112, in progress)

**Context.** The pivot engine already models caches, fields, filtering,
grouping, calculated fields and layout. Recommendations, report filter pages
and PivotChart authoring were missing; imported PivotCharts were carried
without permitting model edits.

**Decision.** `pivot_workflows` produces data-derived recommendations and
prepares every report page before adding worksheets. Report pages share the
cache, keep the normal pivot settings and use unique Excel-valid sheet names.
The document layer owns protection and one-step Undo.

`pivot_chart` binds the shared `office_chart` document to its PivotTable via
`c:pivotSource`. Series come from the pivot's data lines, excluding subtotals
and grand totals. Value formulas are live worksheet references (unions when
subtotal rows intervene); category literals retain complete member paths.
Refresh replaces series data through the public chart API and preserves its
formatting. Pivot-specific format rules remain under M74’s existing
preservation/drop-warning contract when a pivot definition is rewritten.
The chart writer handles PivotCharts through the same edited/tree
path as other classic charts and writes `[filename]sheet!pivot` using the
actual destination filename, as required by MS-OI29500 2.1.1503. Save As
updates this association; an untouched imported chart retains its exact part
when its destination filename is unchanged. Stable actions in the menu and ribbon expose
all three workflows through QindaTK dialogs.

**Consequences.** Recommendations need no model service and report pages
refresh together. Editing a selected PivotChart uses its source pivot's field
list; chart data-range editing and unsupported chart kinds are refused.
Cache-wide edits preflight every dependent report's sheet protection.
Refresh All treats each cache as a transaction, refreshes independent allowed
caches in one Undo step, and emits combined refusals only after the permitted
work is complete. No successful cache refresh means no Undo/dirty/content
notification. Local edits authorize the actual report sheet rather than the
active sheet; Move checks its destination too. The same protection query
guards refresh, grouping and calculated fields.
Calculated items are cache-owned ordered rules with explicit member scopes
and optional value-field scope. Their formulas compile through a pivot-name
resolver into the existing scalar evaluator; no worksheet dependency is
introduced. A leaf-coordinate cube supplies six independent aggregation
statistics, then synthetic members enter the existing filter/sort/layout
pipeline. Named operands read the unhidden source cube; positional operands
use the displayed member domain. Every cache mutation prepares all connected
reports and their future extents before committing. Renaming rewrites only
symbolic item operands, and deleting an operand leaves an explicit `#NAME?`.
The document command path owns shared-cache authorization, one-step Undo and
recovery for both dialogs and formula-bar entry. Native calculated-item rules
are modeled instead of replaced by opaque carry-through.

Selectors separate shared filter caches from placed views. A PivotTable UUID
survives moves, renames, Undo and recovery; copies receive new UUIDs. Slicers
connect to reports sharing one cache, whereas timelines use a distinct native
data cache and constrain raw source dates even when the report groups them.
Typed source predicates sit before aggregation for unplotted fields; visible
axis filters retain named calculated-item operands. Shared transactions prepare
all affected reports and future extents before committing. Manual filters,
source refresh, group/item remapping and table AutoFilters synchronize through
the same engine boundary. A view's settings cannot silently replace a table's
existing custom filter.

`selector_paint` produces detached, bounded presentations and hit regions using
workbook styles. The app rebuilds them outside paint/input movement, owns
protection and one-step Undo, and inserts selector views into the shared
DrawingAnchor/drawing-order screen, picking and print dispatchers. Native
selector IO owns its known cache/view definitions, merges unknown native
children and relationships, and borrows the common anchor reader/writer shell.
This ownership prevents deleted definitions from reappearing through opaque
carry. Recovery uses the common anchor JSON contract. Object selection blocks
latent cell transfers; selector clipboard is not part of this component.

Ordinary-item captions/collapse, scoped formatting, broader native calculated-
item areas/group-scope conversion and calculated-field deletion remain open
beyond the current installation cutoff. This decision does not assert complete Excel parity. Verification remains headless under
[D-120](#d-120-office-interchange-is-verified-without-microsoft-office).

Native selector contracts: [slicer cache definitions](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-xlsx/808f571c-eac4-4091-9b4f-c8882d43de49),
[same-cache slicer connections](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-xlsx/08ea5e04-4cef-4f75-9ea4-d2d99050f2d1),
[distinct timeline caches](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-xlsx/d49705e6-4e25-4573-9b14-6b666a6e0bb1),
[timeline selection state](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-xlsx/aa9bf132-1afa-4ce9-b3d2-e6dc00e48fde)
and [timeline views](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-xlsx/0d578770-103b-4d74-8920-6636997b6424).

Semantics: [Microsoft's PivotTable/PivotChart overview](https://support.microsoft.com/en-us/excel/overview-of-pivottables-and-pivotcharts)
and [the OOXML PivotSource definition](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.drawing.charts.pivotsource), with [Office’s required source-name format](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-oi29500/3a82b89e-7264-40c1-a09f-d569374fe6a9). Calculated-item names, intersections and positional references follow [MS-OI29500 calculated item formulas](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-oi29500/4f7eca6a-309a-4694-aad9-18b5e4e30124); summary restrictions follow [Microsoft’s PivotTable calculation guidance](https://learn.microsoft.com/en-gb/excel/calculate-values-in-a-pivottable?nochrome=true).

## D-131: Workbook macros run in a bounded VBA runtime, only with the owner's consent

**Date:** 2026-11-03 · **Status:** accepted · **Milestone:** M114
([qindacalc.md](qindacalc.md#m114-macros-and-the-developer-tab))

**Context.** Excel keeps a workbook's VBA project in `xl/vbaProject.bin`,
an MS-CFB compound file holding MS-OVBA streams. Since M66 (D-075)
QindaCalc carried it byte for byte without showing or running it. Running
a workbook's code is the riskiest thing a spreadsheet does — macros are a
classic way to deliver malware — and QindaCalc had no script runtime.

**Decision.**

- *Files.* `office_cfb` is the compound-file reader that came out of
  `office_mail` (the `.msg` reader still uses it), plus a writer.
  `vba_project` reads and writes the project. It handles MS-OVBA 2.4.1
  compression (Office's matcher, which reproduces the spec's 3.2 vectors
  exactly), the `dir` stream, module streams, `PROJECT`/`PROJECTwm` and
  the 2.4.3 data encryption of CMG/DPB/GC. An edited project is written by
  MS-OVBA's rules for writers: `_VBA_PROJECT` version 0xFFFF and no
  performance cache, so Office recompiles; compressed module source; a dir
  stream consistent with the modules. A project nobody changed is carried
  byte for byte, signature included. When an edited project is rewritten,
  its signature is dropped because it no longer matches, and so are the
  modules of deleted sheets. Saving a workbook that has a project as
  `.xlsx` asks Excel's question: Yes drops the project, No goes back to
  Save As.
- *Runtime.* `vba_runtime` (Qt Core, no UI) is a tree-walking interpreter
  for the language and library documented in qindacalc.md. `calc_vba` is
  the Excel object model over calc_engine, and its edits go through the
  same engine operations the window uses. A run is bounded by a statement
  count and a time budget. It happens on the GUI thread, as Excel's do: a
  checkpoint about every 40 ms keeps the window painting so the running
  dialog's Stop (or Ctrl+Break or Esc) can end it, and MsgBox and InputBox
  wait in a nested event loop. While code runs, an application event
  filter swallows every shortcut and all input except to the run's own
  dialogs, so nothing but the run changes the workbook. That matters
  because the interpreter's Range objects point at sheets that an undo
  would replace. Anything that would reach outside the workbook is
  refused with a run-time error that names it and says it is not
  available: `Declare`, CreateObject/GetObject, Shell, SendKeys, Environ,
  file I/O, the registry (GetSetting/SaveSetting), Application.OnTime,
  Workbooks.Open, SaveAs and UserForms.
- *Consent (non-negotiable).* A workbook's code never runs until the owner
  enables it. That covers macros, event handlers, and user-defined
  functions in cells, which stay `#NAME?` until then. A workbook with a
  project opens with the message bar ("Macros have been disabled.").
  *Enable Content* enables this document for this session. *Trust this
  file* also adds it to the trusted documents: at most 32 per user, kept
  in QindaCalc's own settings file, and each entry holds the path with a
  SHA-256 of the project's code. A file replaced at a trusted path, or
  changed elsewhere, is asked about again. Code the owner writes in the
  editor counts as consent for that document. Opening, reopening or
  recovering a document withdraws consent unless the document is trusted.
  Macro Security offers "with notification" (the bar) or "without", and
  has no "enable all".
- *Undo.* A whole run is ONE undo step, named after the macro. An event
  raised by an edit in the window is its own step after that edit.
  Excel instead clears the undo stack when a macro changes the workbook.
- *Functions in cells.* A Public Function in a standard module answers
  names the engine does not know, through `EvalHost`'s user-function hook.
  Application.Volatile marks the cell volatile. Outside a run each call
  has a 2-second budget, and a failure or overrun is `#VALUE!` with the
  reason in the status bar.
- *Not done.* There is no debugger, so the Macros dialog omits Step Into
  (an absent command beats a broken one). UserForms are listed read-only
  and kept as they are.

**Consequences.** `.xlsm` workbooks open, show, edit, run and save their
macros. Nothing in them runs before the owner agrees. A runaway macro can
always be stopped, and the document stays as the run left it, one undo
away from before the run. The independent checks are python `olefile`
reading the compound files, and LibreOffice importing the projects
QindaCalc writes (`tst_calc_io_vba`). Excel itself is not available
(D-120). Not landed in M114: the remaining Developer controls, form
controls and Record Macro; the parity row lists them.

## D-122: Charts are one DrawingML model shared by Calc, Show and Write

**Date:** 2026-11-03 · **Status:** accepted · **Milestone:** M105
([qindacalc.md](qindacalc.md#m105-charts)).

**Context.** QindaCalc drew and wrote charts from a six-kind model (every
other kind an imported file held became a bar chart on save), while QindaShow
and QindaWrite each carried a chart reader and painter in `show_model`.
Excel's chart tools — twenty-odd types, combo charts with a secondary axis,
the Chart Design and Format tabs — need a model that holds everything a
chart part can say, and `calc_io` must not depend on `show_model`.

**Decision.** `libs/office_chart` (Qt Core/Gui over `office_ooxml`) is the one
DrawingML chart library. The `c:chartSpace` tree is the chart; `Chart::Model`
is a view read from it (`readModel`), `Chart::paint` draws a model, and
`Chart::Doc` edits a copy of the tree — each operation inserts only what it
names, through the dml-chart.xsd sequence tables, so extensions and
formatting it did not touch survive and the part stays schema-valid. A
catalogue (`chartKinds()`) names the 49 kinds of Excel's dialogs and a
generator writes a new part the way Excel writes one. Series are formulas:
`refreshCaches` and `applyData` take a `Resolver` the host supplies, so the
library never reads cells. QindaShow and QindaWrite keep `ChartData` as their
editing projection and read and paint through the library; `chart_workbook`
and Show's data patcher stay in `show_model`. In Calc, `ChartSpec` holds a
shared immutable `ChartPart` (the tree, its source part and anchor) beside the
older fields it mirrors; `SpreadsheetDocument::editChart` clones, edits and
stores a new part, so undo snapshots share parts; structural edits rewrite the
tree's formulas (`#REF!` prunes a series). On save, an untouched chart part,
its style and colour parts, its anchor and relationships are written byte for
byte, an edited one is a patched copy, a new one is generated; caches are
refreshed only where they exist, so an untouched chart stays identical. The
window draws charts on the grid (no floating windows), selection and
geometry go through the document, the contextual tabs and the Insert ▸ Chart Tools
menu are views of persistent `ActionEntry`s, and the Format pane is driven by an
element id (`CalcCharts::formatState` / `applyFormat`). The exported menu tree
is capped at 1,024 items with each id once (`menu_limits.h`) and QindaCalc's
is close to it, so the Chart Tools menu has one entry per dialog or pane (plus the
nine "More … Options" in one submenu) and the per-option commands and the
Quick Layout / Change Colors / Chart Styles galleries are ribbon-only.

**Consequences.** One reader, painter and edit vocabulary for three apps (a
fix to a painter is a fix everywhere; the Show and Write chart suites stay
the guard). New stable action ids: `calcChart…Action` plus the families
`calcChartLayout_*`, `calcChartColors_*`, `calcChartStyle_*`; `insertChartAction`
keeps its id and now opens the all-kinds dialog. Honest limits: 3-D kinds
read, round-trip and draw flat; a surface draws as its contour; picture fills
draw as a colour; Pie of Pie / Bar of Pie auto-split is approximate; styles,
palettes and layouts are the suite's own presets; elements are picked by
Current Selection rather than by clicking inside the chart; the ribbon-only
commands are not in the command palette (it lists the menu tree); ChartEx (M110)
and PivotChart creation (M112) are out of this lane — their parts are
carried byte for byte.

**Native chart-sheet follow-up (M112).** Chart-sheet generation also runs for
a workbook created here, with no retained input package. The conversion
reuses any drawing already generated for the worksheet placeholder, keeps
all its picture/shape children and relationships, and inserts the primary
chart behind them with an unused object ID. This is a file-format contract;
it does not by itself enable picture/shape editing on chart sheets.

## D-123: QindaCalc's everyday editing: Paste Special, AutoFill, cell shifts, selections, Find and Replace, groups (M106)

**Date:** 2026-11-03 · **Status:** accepted (owner request: "finish adding the
missing Microsoft Excel features to QindaCalc"; lane `xl-editing`) ·
**Amends:** D-083 (Cut/Copy/Paste), D-087 (Fill ▸ Down/Right), D-091 (the Edit
menu), D-115 (what the clipboard carries)

**Context.** QindaCalc pasted values or everything, filled only down and right,
inserted and deleted whole rows and columns, selected one rectangle, searched
with a find bar and cleared with one Delete that took the formats too. The
gestures that fill most of a spreadsheet user's day — Paste Special and the
paste gallery, the fill handle, Insert/Delete Cells, Ctrl+click selections, Go
To, Find and Replace's options, Clear and grouped sheets — were missing.

**Decision.**

- **Clipboard.** A copy puts three things on the clipboard: a private JSON
  block (`application/x-qindacalc-cells` v3: values, formulas, formats, notes,
  validation, conditional formats, merges, links, widths, heights), an
  `text/html` table (inline CSS, `x:num` and `x:fmla` as Excel writes them)
  and quoted tab-separated text. A paste prefers the private block, then HTML,
  then text; the HTML reader accepts the shapes LibreOffice, Excel, browsers
  and QindaWrite produce (`<style>` rules, classes, `display:none` rows,
  conditional comments). Paste Special's twelve parts, five operations, Skip
  blanks, Transpose and Paste Link (same document only) are one engine
  (`calc_paste.cpp`) behind the dialog, the Home gallery and the floating Paste
  Options button, which takes the paste back and makes it again another way
  while it is the last undo step. Paste Picture and Linked Picture are left
  out: the drawing layer cannot hold a picture of cells.
- **Fill.** `calc_engine/fill_series.h` is the single source of what a fill
  does: numbers (one number copies, Ctrl makes a series; two or more fit the
  least-squares line), Growth, dates by day / weekday / month / year (the unit
  is read from the format or the gap), times, text with a number, leading
  zeros, ordinals, day and month names and custom lists (matching case),
  formulas with relative references. The fill handle, AutoFill Options, Fill
  Down/Right/Up/Left, the Series dialog (Rows/Columns, Linear/Growth/Date/
  AutoFill, unit, Trend, step, stop) and Justify call it; double-click fills to
  the end of the data beside. Custom lists are per user (`Core::JsonSettings`)
  with the built-in day and month lists, importable from cells.
- **Cell shifts.** Insert and Delete Cells (shift right/down/left/up, or entire
  row/column), Insert Copied Cells, and drag-and-drop by the selection border
  (move, Ctrl copies, Shift inserts) run one block shift/move engine
  (`structure_cells.h`) with Excel's reference rule — a range follows a shift
  only when it lies wholly inside the shifted stripe, otherwise it is cut into
  pieces — and carry conditional formats, validation, merges, hyperlinks, notes,
  names and chart references. Where Excel refuses it refuses with its words
  (merged cells of different sizes, part of a table or an array, nonblank cells
  off the sheet, PivotTables, data tables, sparklines, filters).
- **Selection.** `SpreadsheetItem` keeps the active rectangle plus up to 2000
  more areas (Ctrl+click, Ctrl+drag, Shift+F8 add mode, Go To's
  "A1:B2,D4"). The name box and status bar list and total every area;
  formatting, borders, Clear and Delete act on all of them as one undo step;
  Copy and Cut refuse with "This action won't work on multiple selections."
  Go To (F5, Ctrl+G) takes references, names and previous references; Go To
  Special selects by all fifteen of Excel's kinds (`goto_special.h`).
- **Find and Replace** is Excel's dialog (`find.h`): Within Sheet/Workbook, By
  Rows/Columns, Look in Formulas/Values/Notes, Match case, Match entire cell,
  the wildcards `?` `*` `~`, Format… and Replace Format… through M99's cell
  format model, Find All with Book/Sheet/Name/Cell/Value/Formula, and Replace
  All as one undo step that says how many it made. It replaces the shell's find
  bar in QindaCalc; F3 and Shift+F3 repeat the last search.
- **Clear** is six commands (All, Formats, Contents, Comments and Notes, Clear
  Hyperlinks, Remove Hyperlinks). **Delete now clears contents only** and keeps
  the cell's format, as Excel's does; Clear All removes everything.
- **Sheet groups.** Ctrl+click adds a sheet to the group and shows it (on a
  grouped sheet it takes it out), Shift+click selects the run from the active
  sheet, a plain click on an outside sheet ends the group. While grouped, the
  title says "[Group]" and typing, formatting, clearing, paste, fills, row and
  column inserts/deletes and widths/heights run on every grouped sheet inside
  ONE undo step (`replayOnGroup`); Fill ▸ Across Worksheets copies a range to
  the same cells of the others. The state is `Sheet::tabSelected`, which the
  worksheet part stores as `sheetView@tabSelected` (written only for a group of
  two or more — a lone selected tab is every workbook's ordinary state — and
  kept by undo and recovery).

**Remaining group transaction work.** `replayOnGroup` currently visits sheets
sequentially. A later refusal or password cancellation can follow an earlier
successful visit; group-wide rollback/preflight remains required. It must also
preserve a genuinely intervening edit rather than restoring an old whole-book
snapshot over it. M111's input/Replace/spelling batch guarantees do not close
this M106 follow-up.

**Shortcuts that moved.** Excel's keys for Insert and Delete are for cells, so
Insert Rows/Delete Rows give up Ctrl+Shift+= and Ctrl+-, Zoom Out in QindaCalc
moves to Ctrl+Shift+-, Find Next and Previous take Excel's Shift+F4 and
Ctrl+Shift+F4 (Ctrl+G is Go To; F3 and Shift+F3 are Paste Names and Insert
Function, D-121 — settled when M104 and M106 were merged), and the F5
key is a second entry of Go To. An ambiguous shortcut fires neither, so each is
held by one command.

**Menu budget.** The exported menu tree is limited (the desktop validator
allows 1024 items per tree, each id once, and the tree is close to it), so the
menus carry only the commands that open a dialog — Edit ▸ Paste Special…, Go
To…, Go To Special…; Data ▸ Fill ▸ Series… and Across Worksheets…; Insert ▸
Insert / Delete / Insert Copied / Insert Cut Cells…; Settings ▸ Edit Custom
Lists…. The Paste gallery, AutoFill Options, the quick selects, Add to
Selection, Clear, Fill Up / Left / Justify, Select All Sheets and Ungroup Sheets
are ribbon-only (the sheet tab's menu also lists the last two), and
`tst_calc_menu_export` pins that.

**Consequences.** Cut stays an immediate clear (a pending "marching ants" cut
is not modelled), so Insert Cut Cells and cut-then-paste do not make formulas
elsewhere follow the moved cells; a drag-move does. A cell shift refuses
sparklines and scenarios it would have to rewrite rather than carry them wrongly.
AutoFill Options' Flash Fill reuses the existing Flash Fill. Tests: engine
(fill kinds, series maths, custom lists, block shifts and refusals, Go To
Special predicates, find options and wildcards), the clipboard in every mode
and its HTML both ways, the real window with synthetic mouse gestures and
undo, and the xlsx round trip of the group.

## D-125: The Data-tab tools QindaCalc lacked (M108)

**Date:** 2026-11-03 · **Status:** accepted

**Context.** QindaCalc had a one-key sort, a value-list AutoFilter and none of
Excel's Sort dialog, filter menus, Advanced Filter, Subtotal, Auto Outline,
Forecast Sheet, Analysis ToolPak or text import with refresh. The Excel parity
program ([excel-parity.md](plans/excel-parity.md)) names them as M108.

**Decision.**

1. **Filtering is materialized.** A filter marks rows (`LineOutline::filtered`)
   when it is applied or reapplied, as Excel does; rows are not re-evaluated
   per paint or per edit. Reapply is a command, a typed value does not hide a
   row, an inserted row is visible, and a filter's rows and rows hidden by
   hand are different marks. This replaces the previous dynamic evaluation of
   the legacy value list (kept as a shim: `applyFilterValues`). Tests that
   relied on the dynamic behaviour were updated (`tst_calc_rules`,
   `tst_calc_aggregate_visibility`).
2. **One criteria model.** `FilterColumn` (`filter_model.h`) holds every kind
   Excel's `<filterColumn>` holds, for sheets and tables; `sortState` rides
   with it. Colour and icon criteria name dxf colours, written through the
   save's dxf table so untouched colours keep their `dxfId`.
3. **Sort moves everything a row owns** (`sort_move.cpp`) and has one door for
   custom lists (`sortOrderLists()`), where M106's store plugs in; no second
   store is made here.
4. **The ToolPak writes static values**, as Excel's does, from the worksheet
   functions' kernels; Forecast Sheet writes `FORECAST.ETS` formulas over its
   own history. Menu budget: 14 commands joined the Data menu (Sort…, Clear,
   Reapply, Advanced…, Subtotal…, Auto Outline, Clear Outline, Outline
   Settings, Forecast Sheet…, Data Analysis…, From Text/CSV…, Refresh, Refresh
   All, Connections…); every option lives in a dialog and the ribbon.
5. **Text imports are legacy text queries** — a connection with a `textPr` and
   a `queryTable` part, tied to a TABLE — because the model can state them
   exactly and Refresh needs nothing else; Power Query is M116. The model
   (`Workbook::textQueries`, `TableSpec::queryId`) is the only source of truth:
   a save drops the text connections the model took over from the carried
   `connections.xml` (`WorkbookSource::textConnections`) and writes its own, and
   leaves every other connection byte for byte.
6. **Consent.** A file is read only by the owner's action. Queries that refresh
   on open or every N minutes wait for the notice bar's Enable (as the links to
   other workbooks do, D-119).

**Consequences.** `sheet_rules.h` gained `AutoFilter::columns`/`sortState` and
`TableSpec::filter`/`queryId`; `Workbook` gained `textQueries`; `LineOutline`
gained `filtered`. Charts: Forecast Sheet appends a `ChartSpec` and nothing
more, so M105's chart model replaces it in one place. Open: ToolPak chart
outputs, fixed-width text, Selected-Cell-Value filter commands.

## D-120: Office interchange is verified without Microsoft Office

**Date:** 2026-11-03 · **Status:** accepted (owner: "Verifying against Excel
is not an option, I don't have Excel, and this is Linux") · **Supersedes:**
the "owner's check in Excel / Word / PowerPoint / Project / Access / Visio"
manual gates named in D-079 to D-096 and their parity rows.

**Context.** Every parity milestone since M70 listed a check in the
Microsoft application itself as open work. The owner has no Microsoft
Office and works on Linux, so those items could never close and kept
reading as unfinished verification.

**Decision.** No gate or open item asks for a Microsoft Office check.
Interchange is verified with the ECMA-376 schema gate, hand-built packages
written the way Office writes them, headless LibreOffice re-opening and
rendering the outputs (and `tools/lo_oracle.py` for function values, with
Excel's documentation winning where LibreOffice differs), and Office-made
files the owner already has, read in place as input only.

**Consequences.** The open lists in `docs/plans/office-parity.md` and the
Word page-count note in `docs/verification.md` no longer name an Office
check. The Excel parity program ([excel-parity.md](plans/excel-parity.md),
M99–M116) is planned on these gates from the start.

## D-116: Excel's bond, engineering and maths worksheet functions (M100)

**Date:** 2026-11-03 · **Status:** accepted (owner request: "finish adding the
missing Microsoft Excel features to QindaCalc"; lane `xl-fin-eng`) ·
**Amends:** D-069 (the `_xlfn.` function list)

**Context.** A formula using ACCRINT, PRICE, CONVERT, IMSUM, BESSELJ, ROMAN
and 68 more of Excel's worksheet functions evaluated to `#NAME?` because the
registry had no entry. There is no Microsoft Excel on the owner's machines, so
behaviour comes from Microsoft's function pages and their examples, from
ISO/IEC 29500 and `[MS-XLSX]`, and from LibreOffice as an oracle
(`tools/lo_oracle.py`) wherever it agrees with them. Where it does not, the
documentation wins and the case is asserted by hand.

**Decision.**

1. **One day-count module.** `functions/day_count.{h,cpp}` holds Excel's five
   conventions (`days`, `yearFrac`), the coupon schedule (`coupon`) and the
   quasi-coupon grid (`Grid`). `YEARFRAC` calls it, so a bond function and
   `YEARFRAC` cannot disagree about two dates; this fixes `YEARFRAC`'s
   30/360 handling of a start on the last day of February and its
   actual/actual year over more than a year (6/1/2011 to 6/1/2012 was 1.0016,
   it is 1).
2. **Coupons.** Dates run back from maturity in steps of 12/frequency months,
   all on month ends when the maturity is one. A, E, DSC and N follow the
   basis: E is the actual days of the period on basis 1 and 360/f or 365/f
   otherwise; on the 30/360 bases DSC is E - A. Frequency and basis are
   truncated; a date is the whole-day part; text dates go through `DATEVALUE`.
3. **PRICE and YIELD.** Microsoft's formula; with one coupon left the last
   period accrues simple interest (the closed form the YIELD page gives for
   "one coupon period or less"; LibreOffice compounds it). YIELD and ODDFYIELD
   solve the price equation (bracketed Newton, full precision) and answer
   `#NUM!` when no yield produces the price.
4. **DURATION and MDURATION** discount the cash flows at (k - 1 + DSC/E)
   periods, which reproduces Microsoft's 5.993775 (LibreOffice: 5.99195).
5. **Discount securities** (DISC, PRICEDISC, YIELDDISC, INTRATE, RECEIVED,
   ACCRINTM, PRICEMAT, YIELDMAT) use `yearFrac`. **T-bills** count actual
   days and refuse a maturity more than a calendar year out (LibreOffice
   counts 30/360 days plus one).
6. **ACCRINT, ODDF*, ODDL*** sum over quasi-coupon periods as Microsoft's
   formulas do (A_i/NL_i); the sum is the days between the two dates over the
   normal length for bases 0, 2, 3, 4 and period by period on basis 1, so
   30/360 counts stay additive. `calc_method` FALSE counts from
   first_interest. ACCRINT on basis 1 is therefore 61/184 of a coupon in
   Microsoft's own example, not 61/366 of a year.
7. **Depreciation.** AMORDEGRC rounds each charge to a whole number at 15
   digits and steps its coefficient with the asset's life; AMORLINC and
   AMORDEGRC refuse basis 2 (Microsoft's basis table omits it). VDB charges
   every period it touches its share (VDB(...,1.13,4.06) is 0.87 of period 2,
   periods 3 and 4, 0.06 of period 5), with the straight-line switch or none;
   400 random calls agree with LibreOffice. ISPMT over 0 periods is `#DIV/0!`;
   DOLLARDE/DOLLARFR split fraction < 0 (`#NUM!`) from 0 (`#DIV/0!`).
8. **Bessel functions are Excel's own, inexact, values.** Microsoft prints
   BESSELJ(1.9,2) = 0.329925829 (exact 0.329925728), BESSELI(1.5,1) =
   0.981666428 and BESSELK(1.5,1) = 0.277387804; those are what the
   Abramowitz & Stegun polynomials (orders 0 and 1) with Miller's downward
   recurrence (J, I) and the upward one (Y, K) give, and the implementation
   reproduces them digit for digit. Exact values differ in the 7th-9th digit;
   BESSELI of order 2 and up strays further as x grows (1e-7 at x = 30,
   1e-5 at 50, 5e-4 at 100 against the exact function), as the published
   starting index for the recurrence does. **ERF/ERFC** accept negative limits
   (Excel 2010 and later), `ERF.PRECISE`/`ERFC.PRECISE` are one-argument.
9. **Complex numbers** are Excel's text (`3+4i`, `j` kept, 15 significant
   digits, `E` notation, zero parts left out). A logical is `#VALUE!`, text
   that is no complex number `#NUM!`, `i` mixed with `j` `#VALUE!`,
   `IMARGUMENT(0)` `#DIV/0!`; overflow, ln 0, 0^(n <= 0) and division by zero
   are `#NUM!`. Whole powers are exact products ((2+3i)^3 is -46+9i as on
   Microsoft's page), other powers and functions go through polar form and
   keep their 1e-16 noise.
10. **CONVERT** has the unit table of Microsoft's page (13 groups,
    case-sensitive), metric prefixes (`da` and `e` both deka), squared and
    cubed prefixes on area and volume units, binary prefixes on bit and byte,
    temperature through Celsius. Microsoft publishes no constants, so the
    sizes are the reference engine's to 15 digits, quirks included (1 lbm =
    453.592309748811 g, 1 atm = 101324.996583 Pa). An unknown unit or a mix of
    groups is `#N/A`.
11. **Maths.** ROMAN has all five forms (`TRUE` classic, `FALSE` simplified,
    out-of-range `#VALUE!`); MULTINOMIAL is exact until it leaves a double;
    SERIESSUM is `#VALUE!` for a text coefficient and for x = n = 0 (the
    reference engine's answer); ACOT uses atan(1/x); ISO.CEILING is
    CEILING.PRECISE.
12. **Arguments** are read left to right: the first error value or text that
    is no number stops the read; only then do range checks answer `#NUM!`.
13. **File spelling.** ISO.CEILING is **not** written `_xlfn.`: it is the
    name ISO/IEC 29500 gives the function Excel 2010 also calls
    CEILING.PRECISE (Microsoft's own name, which keeps the prefix), and
    LibreOffice's export writes it bare (checked headless). No Excel-made file
    was at hand to confirm it, so a file with `_xlfn.ISO.CEILING` still reads
    and is written bare. ACOT, ACOTH, ERF.PRECISE, ERFC.PRECISE and the eight
    2013 complex functions (IMCOSH, IMCOT, IMCSC, IMCSCH, IMSEC, IMSECH,
    IMSINH, IMTAN) keep the prefix; the other Analysis ToolPak names are bare.

**Consequences.**
- `tst_calc_functions` reads `functions_m100.tsv` (1,117 oracle rows; complex
  results compare as numbers to 1e-12 of the modulus, an empty oracle cell
  matches empty text); `tst_calc_functions_m100` and `_m100_eng` assert
  Microsoft's examples to their printed digits, the identities (PRICE and
  YIELD invert, MDURATION is the price's slope, an odd first coupon of one
  period equals PRICE, ARABIC reads ROMAN's five forms), every error kind the
  pages specify and the cases LibreOffice answers differently;
  `tst_calc_io_m100` loads an Excel-shaped package with the 74 formulas,
  saves it schema-valid with Excel's `<f>` spelling and reads it back equal.
- Rows LibreOffice gets differently are out of the oracle fixture and listed
  in its header: the last coupon period, DURATION, ACCRINT's first_interest
  and calc_method, T-bills, AMOR basis 2, error kinds, mixed units and
  BESSELI above 3.75. LibreOffice has no ODDFPRICE/ODDFYIELD at all.
- Open: STOCKHISTORY (needs a data provider); the odd-coupon functions are
  checked against Microsoft's examples and identities, not another
  implementation; the CONVERT constants and the Bessel values are as faithful
  as the documentation and the reference engine allow; MULTINOMIAL past a
  sum of 170, which Excel's factorials may refuse, is computed here.

## D-117: QindaCalc: the missing statistical functions, regression and FORECAST.ETS (M101)

**Date:** 2026-11-03 · **Status:** accepted (owner request: finish adding the
missing Microsoft Excel features to QindaCalc; M101, the statistics lane of
that program; behaviour in [qindacalc.md](qindacalc.md#m101-statistics),
gates in [verification.md](verification.md#m101-statistics-gates-d-117))

**Context.** Sixty-four Excel statistical functions evaluated to `#NAME?`:
the 2010 distributions and their inverses, the significance tests,
`LINEST`/`LOGEST`/`TREND`/`GROWTH`, `FORECAST.ETS` and its companions, and the
twenty pre-2010 spellings. There is no Excel here. LibreOffice 25.2 is the
numerical oracle, but it lacks `BINOM.DIST.RANGE` and `FORECAST.ETS.CONFINT`,
returns `#VALUE!` for collinear regressors, and departs from Microsoft's
help in a few dozen degenerate cases. Microsoft documents the arguments,
statistics and errors of `FORECAST.ETS` but not its optimiser or starting
states. Two M61/M69 functions the new ones had to sit beside were wrong:
`BINOM.DIST` returned `nan` from 1000 trials, and `STDEVA`/`VARA` read only a
range in their first argument.

**Decision.**

1. **One numerical kernel, two tails.** `functions/stats_math.h` holds the
   regularized incomplete gamma and beta functions (series and Lentz
   continued fractions, the beta one in `long double`), Loader's
   saddle-point prefactors, the normal functions (moved out of
   `stats_more.cpp`), the continuous and discrete distributions, and one
   safeguarded-Newton quantile search on the logarithm of the smaller tail.
   Every distribution returns both tails; nobody subtracts from 1. Results
   were compared with 60-digit references (to 10^10 degrees of freedom) and
   with LibreOffice on 508 random arguments (one difference, where
   LibreOffice answers `#NUM!`).
2. **Microsoft's help is the specification; LibreOffice is the oracle only
   where they agree.** `functions_m101.tsv` has 587 LibreOffice rows. The
   rows where LibreOffice differs from the help are asserted by hand in
   `tst_calc_stats`: the legacy `BETADIST(1.5, …)`, `CHIDIST(-1, …)`,
   `GAMMADIST`, `LOGNORMDIST`, `NEGBINOMDIST` at arguments the help calls
   `#NUM!`; `HYPGEOM.DIST` outside its support; degenerate samples
   (`F.TEST`, `T.TEST`, `STEYX`: `#DIV/0!`); mismatched sizes (`#N/A`);
   `CHISQ.TEST` of a 1x1 table (`#N/A`); the round trip
   `BINOM.INV(BINOM.DIST(k))`; a typed number-text in `VARPA`.
3. **Regression** is least squares by modified Gram-Schmidt with a second
   pass, in the order [intercept, x1 … xk]. A column whose part outside the
   earlier ones is below 1e-10 of its length is dropped as Excel does
   (coefficient 0, standard error 0, df counting the columns kept), so the
   later of two dependent columns goes and a constant x gives way to the
   intercept. Without residual degrees of freedom the standard errors, se_y
   and F are `#NUM!`; `const` FALSE uses uncentred sums of squares.
4. **`FORECAST.ETS`** is Holt-Winters additive smoothing (the AAA form), with
   the engine's own starting states and optimiser (one least-squares solve
   for the states at fixed parameters, alternated twice with coordinate
   descent on α, β, γ). Its guarantee is the one that does not depend on
   them: a series the model fits exactly is continued exactly, whatever the
   parameters; this agrees with Excel's documented behaviour and with
   LibreOffice 25.2 on every exact series tried. Season detection is a
   statistical test (centred moving-average detrending, then an F test of the
   phase means, Bonferroni at 1 %), not the unpublished Excel one. A target
   before the end of the timeline is `#NUM!` as Microsoft's help says
   (LibreOffice returns a fitted value). Dates on one day of the month are a
   monthly grid. Fits are cached per thread.
5. **Files and registration.** New files only, under 500 lines each, behind
   one `registerStatisticalM101Functions`; the `_xlfn.` table already listed
   every 2010 name, and `tst_calc_io_stats` proves each round-trips.
   `BINOM.DIST` moved to the new kernel; `STDEVA`/`VARA` moved beside
   `STDEVPA`/`VARPA`.

**Consequences.** Every function is implemented and tested or not declared
(D-012). On noisy data the `FORECAST.ETS` parameters and forecasts are not
Excel's to the last digits (honest limit, stated in qindacalc.md); if Excel
results for a shared series become available they belong in
`tst_calc_forecast` as pinned values. The incomplete-beta accuracy is about
1e-9 relative at 10^10 degrees of freedom. `PROB` accepts a zero probability
although the help lists `<= 0` as `#NUM!`, the safer side of an unverifiable
rule.

## D-118: LAMBDA and the Excel 365 formula language in QindaCalc (M102)

**Date:** 2026-11-03 · **Status:** accepted (owner request: finish the
missing Excel features in QindaCalc; lane xl-lambda). See
[QindaCalc](qindacalc.md#m102-lambda-and-the-365-formula-language).

**Context.** QindaCalc had LET and dynamic arrays but no function-valued
formulas, none of the 365 text and aggregation functions after TEXTBEFORE,
no union or intersection operator (the union summed its operands' bounding
box), and CELL, INFO, AREAS, FILTERXML and EUROCONVERT were missing. Excel
files using them showed `#NAME?`.

**Decision.**

1. **A function is an `Arg`, not a `Value`.** `LambdaValue` is a fourth
   alternative of the evaluator's `Arg` beside a value, a range and an array
   (`eval_lambda.h`): a closure over the LET names in scope, an eta-reduced
   worksheet function name, or a list of them (`HSTACK(SUM,COUNT)`, for
   GROUPBY). It never reaches a cell: every place that turns an `Arg` into a
   value answers a function with `lambdaAsValue` — `#CALC!` for a LAMBDA,
   `#NAME?` for a bare function name — so an uncalled LAMBDA shows `#CALC!`
   as in Excel. Application is `applyLambda`; wrong arity is `#VALUE!`.
2. **One call node for every application.** `callee(args)` parses to the
   call `(CALL)` whose first argument is the callee (a name the lexer cannot
   make), so structural edits, sheet renames, the printer and the dependency
   walk, which rebuild calls generically, needed no new node kind. A call of
   an unknown function name is looked up as a LET name holding a function,
   then as a defined name (a Name Manager LAMBDA); `makeCall` keeps the
   spelling of such a name.
3. **Recursion is bounded twice.** A named LAMBDA may call itself; the
   application depth stops at 1,024 with `#NUM!`, and so does the stack the
   applications have used passing 4 MB (a debug frame costs a few KB and a
   body with LET and MAP several times that). IF, IFS, IFERROR, IFNA, CHOOSE
   and SWITCH became lazy for a one-value deciding argument (`eval_lazy.cpp`)
   — a recursive IF evaluated its recursive branch unconditionally, and
   FIB(n-1)+FIB(n-2) never ended; array-valued deciders keep the lifting
   path of D-078. Dependency collection walks a name's body once per
   formula (a recursive name made the old depth cap visit 2^32 paths).
4. **Reference operators.** `RangeView::more` carries the further areas of
   a union; `buildCallArgs` gives `#VALUE!` for one to every function that
   does not declare `FunctionSpec::acceptsAreas` (the aggregations, AREAS
   and INDEX, each tested against the same cells as one range). A space is
   `Op::Intersect` (lexed only between two operands). The trim operators
   parse to the internal calls `_TRO_TRAILING/_LEADING/_ALL` of the range
   and print back as dots.
5. **File spelling.** LAMBDA, ISOMITTED, MAP … MAKEARRAY, GROUPBY, PIVOTBY,
   PERCENTOF, TRIMRANGE, TEXTSPLIT, REGEX*, ARRAYTOTEXT, VALUETOTEXT,
   ENCODEURL, FILTERXML, DBCS as `_xlfn.NAME`; every parameter `_xlpm.name`,
   an optional one `[_xlpm.name]`; a named LAMBDA a `definedName` with the
   same text; a worksheet function named as a helper's argument gets its
   prefix; the trim operators are `_xlfn._TRO_ALL/_LEADING/_TRAILING(range)`.
   The last is the one spelling reconstructed from convention rather than a
   file: it round-trips with itself, and a different spelling in an Excel
   file survives as the call it is.
6. **Where Excel's documentation is silent the engine chose, and says so.**
   GROUPBY/PIVOTBY layout (outer labels once per group, `Sum of Sales`
   headers, one label row per column field), REGEXEXTRACT modes 1 and 2 as a
   row, TEXTSPLIT's longest-delimiter rule, byte functions counting two
   only under a Japanese, Chinese or Korean application locale, ASC/JIS in
   every locale, EUROCONVERT's triangulation digits as significant digits
   (LibreOffice reads decimals) and GRD/PTE with two decimals (LibreOffice's
   table), BAHTTEXT's เอ็ด after any higher digit (LibreOffice differs),
   FILTERXML finding nothing as `#VALUE!` (LibreOffice `#N/A`), ENCODEURL
   keeping `.` and `~` (LibreOffice encodes both). Each is a hand-worked
   expectation in the tests, not an oracle row.

**Consequences.** `Arg` grew an alternative: any new code that unpacks an
`Arg` must answer a `LambdaValue`. CELL needed two host hooks
(`EvalHost::cellFacts`, `documentPath`; `Workbook::setDocumentPath`, set by
`SpreadsheetDocument` on load, save, recovery and undo). Not done: WEBSERVICE
(needs the network in the app layer), PHONETIC (another lane), the trim
operators on whole rows or function results, XPath variables, `id()` and
namespace axes, editing the parameter descriptions Excel keeps in a named
LAMBDA's `comment` attribute (kept as read). Manual Excel
comparison is not an open item: the evidence is the hand-built packages and
LibreOffice rows in [verification](verification.md#m102-gates-d-118).

## D-124: QindaCalc formats cells through Excel's dialogs, styles and table styles

**Date:** 2026-11-03 · **Status:** accepted (owner request: "finish adding the
missing Microsoft Excel features to QindaCalc"; milestone M107) · **Amends:**
D-115

**Context.** D-115 made the model keep and show what Excel stores about a
cell, but the only ways to reach it were commands; Excel's Format Cells
dialog, its Cell Styles, Format Painter, table styles, the Number group and
the default formats of whole rows and columns were open, and a save still
dropped `<row s>` and `<col style>`. The number-format parser was a
subset (no conditions, colours inside sections, fractions, `*x` repeat-fill,
elapsed time or engineering notation), so the dialog's Custom tab could not
tell a good code from a bad one.

**Decision.**

1. **One number-format engine.** `number_format*.cpp` reads and renders
   Excel's grammar — up to four sections with conditions, colours,
   `[$sym-LCID]`, fractions of every width, scientific and engineering,
   elapsed time, `_x` spacing, `*x` fill, 15 significant digits —
   and `problem()` names what is wrong with a code. `number_format_catalog`
   is the other direction: category and options to the code Excel writes and
   back (`codeFor`/`choiceFor`), so Format Cells, the combo and the commands
   cannot disagree.
2. **Cell styles are model state** (`named_styles.h`, `Workbook::formats`).
   An entry's index is the `xfId` of the cell formats that follow it; the
   groups it includes come from the `apply*` flags of `cellStyleXfs`.
   Applying copies the included groups and links the cell; modifying carries
   the change, group by group, into every cell still following the style;
   deleting sends cells to Normal; merging brings styles by name. The 47
   built-in gallery styles are definitions resolved against the workbook's
   theme.
3. **Table styles are definitions** (`table_styles.h`): the 60 built-ins as
   structure per family (Light, Medium, Dark) and colour, custom ones in
   `Workbook::formats.tableStyles` with the default table style, resolved
   per cell by layering Excel's elements. The grid and the printer ask one
   object (`TableLook`), so paper and screen agree; the style is the lowest
   layer. Written as `tableStyles` + `dxfs`, built-ins by name only.
4. **Whole-line formats** are `Sheet::rowStyleId/columnStyleId`; `styleIdAt`
   is the effective format, so painting, printing, the clipboard and
   recovery needed no change; `style_edit.h` edits the formats of a range or
   of whole lines in one function, materializing the crossing cells.
5. **Format Cells is a draft over the selection** (`CalcFormatCells` state
   and apply, QML tabs): it opens on the selection's values and mixed
   fields, and OK applies only the touched fields — formats, lines and merge —
   as one undo step. The same controller edits a cell style's own format for
   New / Modify Cell Style.
6. **Undo, recovery and the clipboard** carry the new state: the snapshots
   hold the whole-line formats, the default width and the style books.
7. **The post-pass reader is robust to indented XML.** An offset read after
   whitespace between tags was one character late, which cut the `<` off
   every slice of an indented styles part (found by the M107 fixture); node
   starts are corrected against the text.

**Consequences, and limits said plainly.** The built-in table-style
definitions are reconstructed from the structure of Excel's families, not
copied from preset files (none are available in this environment); the 60
names and the layering are exact, a border or stripe detail may differ from
Excel's, and files keep whatever definition they carry. Modify on Normal
changes cells that have a format of their own. Number formatting is
en-US; a locale tag chooses names and symbols. Move or Copy Sheet works
within one workbook. The Format Painter does not copy merged cells, data
validation or comments. The galleries open as dialogs, not inline ribbon
strips. An xf equal to xf 0 reads as the default format (a cell the file lists
with such an xf loses its explicit style id, nothing else).

## D-115: QindaCalc keeps and shows every cell format Excel stores

**Date:** 2026-11-03 · **Status:** accepted (owner request: "finish adding
the missing Microsoft Excel features to QindaCalc") · **Amends:** D-033,
D-069, D-075, D-087, D-091

**Context.** A save damaged Excel files. `CellStyle` knew bold, italic and a
single underline, two colours, four alignments and a four-bit border
*presence* mask; `xlsx_style.cpp` read any border as "present" and wrote it
back thin and black, and dropped indent, rotation, justify, distributed,
shrink to fit, double underline, scripts, pattern and gradient fills, theme
references and the runs inside a cell. QXlsx's `Format` could not say most of
it (a font size is an int, no gradients, no theme colour), so the loss was
in the library QindaCalc went through, not only in the model.

**Decision.**

1. **The model is the file's vocabulary** (`libs/calc_engine/src/cell_style.h`).
   A colour (`StyleColor`) keeps the theme slot and tint, the indexed entry or
   `auto`, and the RGB it paints as. A border is one of Excel's 13 styles with
   a colour per side and a diagonal (up, down, both). A fill is a solid
   colour, one of the 18 patterns over a paper colour, or a linear or path
   gradient with stops. Alignment holds all eight horizontal and five
   vertical placements, indent, Excel's rotation encoding (0–180, 255
   stacked), shrink to fit, reading order. A font has the four underline
   kinds, super/subscript and the traits that have no screen effect but must
   come back (family class, charset, scheme). A cell's text keeps its runs
   (`RichText`, `Cell::rich`) and phonetic guides; `Sheet::tabColor` is the
   tab's colour. `CellStyle` is compared and hashed as a whole; the older
   `bool underline`, `int borders` mask and `std::optional<Rgb>` colours keep
   working for callers that predate the kinds (`Underline`, `CellBorders`,
   `StyleColor` convert).
2. **`Workbook::addStyle` deduplicates**: equal styles share an id, a style
   equal to the default is id 0. The undo snapshot and recovery journal
   restore the exact table (`replaceStyles`).
3. **calc_io reads and writes `xl/styles.xml` itself.** QXlsx only numbers the
   formats (each cell gets a discriminated `Format`, the xf order is read
   back) and writes the cells; the post-pass writes the styles part
   (`xlsx_styles_write`) and swaps rich strings into
   `xl/sharedStrings.xml` (`xlsx_strings_write`; a cell with runs holds a
   marker text until then). The source's font, fill and border tables, named
   cell styles, table-style defaults, custom palette and extensions are kept
   as written (`StylesKept`): their rows keep their index (the named styles
   name them), a format needing a font, fill or border the source has uses
   that row, and only what an edit adds is appended. Numbers (a theme tint,
   a half-point size) are written as the shortest text that reads back equal.
   The `QXlsx::Document` entry points (`readXlsx`, `writeXlsx`) nobody used
   are gone.
4. **One painter for screen and paper** (`calc_cell_paint`, `calc_cell_text`):
   fills with the 18 patterns as 8×8 tiles and gradients, borders with the
   winner of a shared edge (the heavier line wins, the later cell — below or
   to the right — wins a tie, as Excel draws it) and the diagonals, and the
   text through one `QTextLayout` per cell: aligned, justified, distributed,
   indented, wrapped, shrunk, turned or stacked, runs in their own fonts,
   Excel's four underlines drawn by the layout. Center Across Selection
   spans the empty, alike-formatted cells to its right (`calc_text_overflow`).
5. **Commands** on the Home tab and the Format menu: Excel's Borders list
   (shared edges set on both cells, one undo step) with the Line Style and
   Line Color the next command draws, Increase / Decrease Indent,
   Orientation, Top / Middle / Bottom Align and the other placements, Shrink
   to Fit, Double Underline; Tab Color on the Sheet tab and the sheet-tab
   menu. PHONETIC(ref) answers the guide text, or the cell's own text.
6. **Clipboard v2** carries each cell's format and runs (shared codec with
   the recovery journal, `calc_style_json`); retyping a cell replaces its
   runs, committing an unchanged text keeps them.

**Consequences.** What the file says survives a round trip and shows on
screen, in print and in LibreOffice. The Format Cells dialog, Cell Styles
gallery and Format Painter (M107, D-124) sit on this model. Limits, said
plainly: the in-cell editor is a `Tk.TextField` (plain text), so a character
selection cannot be formatted while editing — runs come from files, the
clipboard and undo, and the toolkit's `RichTextEditor` (a paragraph and page
document with its own undo) is a different editing surface that would need its
own bridge; the default formats of whole rows and columns (`<row s>`,
`<col style>`) were not modelled by M99 and are since M107 (D-124);
LibreOffice has no cell gradients or
patterns, so its own rendering shows them as the blend of their colours;
`slantDashDot` is drawn as the medium dash-dot it is without the slant.

## D-119: 3-D references and links to other workbooks in QindaCalc (M103)

**Date:** 2026-11-03 · **Status:** accepted (owner request: finish adding the
missing Excel features to QindaCalc). See
[QindaCalc](qindacalc.md#m103-3-d-and-external-references).

**Context.** `=SUM(Sheet1:Sheet3!A1)` was an error: the lexer had no
sheet-span reference and the evaluator refused a range whose ends were on
different sheets. `[1]Sheet1!A1` did not parse either; a workbook's
`externalLink` parts were carried verbatim, so a formula that used one kept
its saved value as `#NAME?` and could not be edited, refreshed or broken.

**Decision.**

1. **A span is part of the reference.** `RangeRef::sheetEnd` names the last
   sheet (`sheet` the first; both plain names). Nothing stores the sheets
   in between: a span reaches the sheets from its first end to its last in
   the workbook's order *now*. An insert, copy or move needs no rewrite; a
   rename rewrites an end's name; deleting an end moves it one sheet inward
   (a span left on one sheet is an ordinary reference); a move that carries
   an end past the other writes the first sheet first. Row and column edits
   never touch a span. Excel's text is the engine's text: one pair of quotes
   round both names when either needs them.
2. **A span is expanded where arguments are made.** `buildCallArgs` turns it
   into one ordinary `RangeView` per sheet, which is what the functions Excel
   allows it in compute over: SUM, AVERAGE(A), COUNT(A), MAX(A), MIN(A),
   PRODUCT, STDEV, STDEVP, STDEV.S/.P, STDEVA/PA, VAR, VARP, VAR.S/.P, VARA/PA.
   Every other function, a bare span and a span in an operator are `#VALUE!`
   (INDIRECT: `#REF!`); a call of a function outside the list is refused
   whole, so COUNTIF cannot swallow the error. AVERAGEA, MAXA, MINA, STDEVA
   and VARA read every argument (they read only the first before) and
   STDEVPA and VARPA were added. Dependencies are collected for every sheet
   of the span.
3. **Another workbook is a sheet number the host answers.** `RangeRef::book`
   is the link's number as a file spells it (`[1]`), `bookFile` the file as
   typed until `Workbook::installFormula` (and `defineName`) resolves it,
   making a link when none names the file. Sheet numbers from
   `kExternalSheetBase` up are the cached sheets of the links, so every
   function reads `[1]Sheet1!A1:B9` through the ordinary `RangeView`,
   `cellValue` and `nonBlankCellsIn`. A sheet without a cache is `#REF!`
   (the host does not number it); a cell a cached sheet lacks is blank.
   External formulas carry no dependency edges: an update recalculates them.
   An external name is a `Name` node `[1]!Total`; `refersTo` that is a
   reference evaluates, anything else is `#NAME?`. The formula text is the
   file's (`[1]…`); the formula bar, the clipboard and FORMULATEXT show the
   file by name. Row and column edits and sheet renames never touch an
   external reference.
4. **The model is the file's order.** `Workbook::externalLinks` (document
   state in undo and recovery) is `externalReferences` in order; Break Link
   renumbers in the same call. calc_io reads each part into it
   (`xlsx_read_extlinks.cpp`) and writes it last in the carry stage
   (`xlsx_write_extlinks.cpp`): an untouched link's part and relationships
   byte for byte from the carried package, a refreshed, re-pointed or new
   one from the model in Excel's shape. The carry stage no longer copies the
   link parts itself.
5. **The sheet edits the app offers put a sheet between the ends.** Insert
   Sheet adds the new sheet after the active one (Excel's new-sheet button;
   with the last sheet active, the end), Duplicate Sheet puts the copy after
   its source and Move Sheet moves one; a sheet name cannot hold `: \ / ? *
   [ ]` (Excel's rule — a ':' would read as a span in every formula that
   names the sheet).
6. **No file is read without the user.** The cache is what a workbook shows
   when it opens; the notice bar asks Update / Don't Update. Update Values,
   Change Source and Break Link (Data ▸ Queries & Connections ▸ Edit Links,
   `calcEditLinksAction`) are one undo step each. calc_io reads the source
   (`.xlsx`/`.xlsm`); the engine's `refreshExternalLink` takes a workbook,
   so the engine stays Qt Core only.

**Consequences.** Updating caches only the cells the workbook's formulas use,
as Excel does; a reference typed to another cell of a linked sheet is blank
until the next update. DDE and OLE links are kept and listed, never
updated. `.xls`, `.ods` and web sources are not read. A name that points
into a broken link becomes `#REF!` (the link goes with it). Moving an end
sheet follows Microsoft's description of 3-D references ("Excel adjusts the
calculation to accommodate the new range of sheets between them"); a row or
column edit on one sheet leaves a span alone because it names the same cells
on every sheet it reaches and has no single place to move to. Gates:
`tst_calc_3d`, `tst_calc_extlinks`, `tst_calc_io_extlinks` (schema) and
`_libre` (LibreOffice), `tst_calc_3d_ui`, `tst_calc_links_ui`, and the oracle
rows `functions_m103.tsv`.

## D-114: One Google sign-in covers mail, calendar, contacts, tasks and Drive

**Date:** 2026-10-20 · **Status:** accepted (owner request: "make the
calendar, and anything else that ought to integrate with google work …
anywhere in office") · **Amends:** D-043, D-112

**Context.** Gmail could sign in only with an app password, which reaches
IMAP and SMTP and nothing else. Google Calendar and Contacts were already
built over CalDAV and CardDAV with a bearer token (D-043, M76), but the
suite ships no client ID and the owner had none. Google Tasks has no CalDAV
form, and no Office app could open or save a file anywhere but on disk.

**Decision.**

1. **One consent per Google account.** `MailAccount::google {tasks, drive}`
   adds `…/auth/tasks` and `…/auth/drive` to the account's single Google
   consent, beside mail, calendar and carddav. Both default on for a new
   Google account; the account dialog shows a switch for each. An
   app-password Gmail account turns neither on (`usesGoogleSignIn()`,
   D-112).
2. **The user's own client, imported from Google's file.** "Use Google
   client file…" copies Google Cloud Console's Desktop-app download
   (`{"installed": …}`) into the user's `oauth-clients.json` (0600),
   keeping every other entry. It refuses Web clients and IDs that are not
   Google's. `docs/google.md` walks through the console steps. The app
   ships no client still (D-043).
3. **Consent gaps per resource.** Google lets the user untick any box. Each
   Google resource has one required scope (`OAuthProfile::requiredScopes`).
   A token without it answers `consentRequired` for that resource only,
   keeps the refresh token, and never becomes the account's `lastError`,
   so mail goes on when Drive was unticked.
4. **Google Tasks** syncs QindaMail's Tasks board through the new
   `libs/mail_google`. It is a duck-typed provider with CalDAV's surface,
   run as service `gtasks` with `affectsStatus=false`. Rules:
   - "Doing" is `needsAction` on the wire, and the change check hashes only
     the wire status.
   - `due` is date-only.
   - Google's version wins a conflict. The local edit survives as a
     "Sync conflict" task, and a notice says so.
   - New tasks stay local unless the board's target picker names a Google
     account.
5. **Google Drive in every document app** through the new
   `libs/office_cloud` (Qt Core/Network over `office_mail`; only
   `office_quick` links it). Commands: `fileOpenFromDriveAction` and
   `fileSaveToDriveAction`. Rules:
   - The Drive accounts are read from QindaMail's `accounts.json`, which
     no other app writes.
   - An opened file is a cache file plus a `binding.json` sidecar.
   - Save is the local save, then a version check, then the upload. A
     changed remote asks Overwrite / Save a copy / Cancel.
   - A failed upload keeps the document unsynced and offers Retry.
     Auto-save never uploads.
   - Google Docs, Sheets and Slides open as OOXML exports. Save asks Drive
     to convert back, and offers a new OOXML file when Drive refuses.

**Consequences.** Every Google feature now waits only on the user's one-time
client setup and one sign-in. Turning a service on later asks for sign-in
again. The Tasks markers are kept in memory, so a new QindaMail process
reads every list once. Not yet built: shared-drive browsing, folder
creation and renaming, resuming an interrupted resumable upload, and
per-task lists and subtasks. A conversion of a native Google file on update
is unverified against the real service until the live check in
`docs/drive.md`. Gates: `tst_mail_google_services`,
`tst_mail_google_tasks`, `tst_qindamail_gtasks`,
`tst_cloud_{client,session,cache}`, `tst_drive_flow`,
`tst_drive_dialog_ui`.

## D-113: A dialog that stays up after accept reopens on the next turn

**Date:** 2026-10-19 · **Status:** accepted (owner report: Gmail never signs
in, not even with an app password) · **Amends:** D-112

**Context.** D-112 made a Gmail app-password account work once saved, but
none could be saved. In Account settings, *Test and save* moves the dialog to
its test step and calls `open()` so it "stays up while the test runs". Qt
6.11's `QQuickDialog::done()` emits `accepted()` before it calls `close()`.
The `open()` inside `onAccepted` therefore does nothing, and the close that
follows takes the dialog away. The test ran unseen, *Save* was never
reachable, and neither `accounts.json` nor the keyring changed. The owner's
Gmail account stayed on browser sign-in, which cannot work without an OAuth
client (D-043). The dialog's own error and sign-in paths already deferred
`open()` with `Qt.callLater`. The gates drove the dialog through
`invokeMethod("accept")` and never checked that it was still visible.

**Decision.** A dialog that must stay up after its own accept or reject
calls `Qt.callLater(<rootId>.open)`. The same applies when the handler calls
a function that does the reopening. Bare `open()` is never used there. This
covers every such dialog in the suite. In Mail: Account settings (Test and
save), Automatic Replies (waiting for the server) and Run Rules Now (showing
the outcome). In Write: Find Recipient and Insert Merge Field. In Plan: the
task, resource, project, recurring, split, level, filter, find, update and
custom-field dialogs. In Base: Form Events. In Books: 29 dialogs and
editors, whose reopen keeps a save error visible or moves to the next step.
That is 48 calls in 45 files. The reopen runs after T.Dialog's close and
interrupts its exit transition. QindaTK's Dialog is unchanged. A nested
object's handler is out of scope, for example a FileDialog's `onRejected`
reopening its parent after the picker closed, because nothing is closing
the parent then.

**Consequences.** An app password can be tested and saved again. Dialogs
that meant to show a save error, or to stay on screen for the next step,
now actually do. Before this they closed and the error was lost. Gates:
`tst_qindamail_account_dialog` (real clicks, 1280 and 520: switch, Test and
save, the dialog still open, Save, `plain` saved, keyring secret, a sync
accepted), the Automatic Replies reshow in `tst_qindamail_organizer_ui`,
and `tst_dialog_reopen_lint`. The lint scans every dialog's root-level
`onAccepted`/`onRejected`, and the functions they call, for a bare
`open()`. It also checks itself against a probe dialog.

## D-112: A Gmail app-password account is mail only

**Date:** 2026-10-15 · **Status:** accepted (owner report: Gmail does not
sync; QindaOffice ships no Google OAuth client, D-043)

**Context.** The account dialog's Gmail switch reads "Use an app password
instead of signing in (mail only)". It changes only the incoming and
outgoing mechanism and keeps the preset's Google CalDAV calendar (`bearer`),
so switching back restores browser sign-in. The runtime still built that
calendar and configured OAuth for it. With no client ID the configure error
marked the account `needsSignIn` at start. Each sync then folded the
calendar's sign-in refusal over the mail result. Mail worked, yet the
account asked to sign in again forever, and Sign in reopened the password.
With a client ID it asked for a browser sign-in the user had chosen not to
use.

**Decision.** `AccountRuntime::isGmailAppPassword()` is a Gmail account
whose IMAP does not use OAuth. Such an account builds no calendar provider
and no CardDAV provider whose mechanism is `bearer`, and does not configure
OAuth for them. Google's CalDAV and CardDAV accept OAuth tokens only, so
nothing usable is lost. `accounts.json` is untouched; the settings take
effect again when the account switches to browser sign-in.

**Consequences.** An app-password Gmail account reports its mail state
only: `idle`, `offline` or a real sign-in failure of the app password. Its
Google calendar is absent from the Calendar workspace until browser sign-in
is chosen. No other kind changes. Gate:
`tst_qindamail_accounts::gmailAppPasswordIsMailOnly`.

## D-111: Imported Mail Passwords are read in KWallet 6's UTF-8 form too

**Date:** 2026-10-15 · **Status:** accepted (owner report: Hostinger
accounts stopped syncing after the native keyring import) · **Amends:** D-067

**Context.** D-067 decoded an imported KWallet Password only as a
QDataStream QString, which is how KWallet's on-disk `Entry` stores one. But
the desktop's importer copies what KWallet's D-Bus `readEntry` returns
(container-wm `src/services/keyring/import/legacy_kwallet.cpp`). Current
KWallet (6.27 on both hosts) answers `readEntry` for a Password with
`readString(…).toUtf8()`, and its `writePassword` stores `value.toUtf8()`.
The owner's three imported IMAP passwords are therefore plain UTF-8 text. The
bridge rejected each one as malformed, the account went to `error`, and Mail
never opened a connection: no sync, and no source downloads for HTML reading.
The synthetic gates could not see this because they built their records with
QDataStream.

**Decision.** The codec accepts either exact form: strict UTF-8 text (a
stateless decoder that keeps a leading BOM as a character; invalid,
truncated, overlong or surrogate sequences are errors; the text must
re-encode to the same bytes), or the older QDataStream QString with the
D-067 checks unchanged. A QDataStream length within the 1 MiB bound begins
with a zero byte, and UTF-8 without NUL never does, so the first byte picks
the form and no record decodes two ways. Everything else in D-067 stands:
NotFound-only fallback, pinned owner, exact attributes, prompt flow,
content type `application/vnd.kde.kwallet-entry`, bounds, NUL and
empty-value refusal, no migration.

**Consequences.** Imports from either KWallet generation work; Stream and
Map entries are still never read as passwords. The keyring and importer
needed no change: they preserved KWallet's bytes as documented. The live
gate D-067 left open now has a record (verification.md, M43 gates).

## D-110: Print only the selected queue and document pages

**Date:** 2026-10-12 · **Status:** accepted.

The desktop owns CUPS/driver setup while Office owns selecting and rendering
the user's job. Qt can retain a default when asked for an unavailable queue;
the old service also reported success before ending the painter. Require an
explicit exact queue and successful backend completion, retain errors in a
dialog, and offer setup guidance plus a refresh action in the shared QindaTK
print dialog. A queued job is not proof of physical output.

QindaWrite's renderer now observes the inclusive original page range without
renumbering headers/footers. To avoid printing a selected landscape section
on the first document page's portrait paper, DocumentHost/PrintJob have an
optional GUI-thread page-layout callback, capturing the same document as the
renderer. It resolves the first selected page before painting and rejects a
range beyond the document. Existing fixed-paper app interfaces remain valid.
Unchanged orientation follows that first page; a changed orientation remains
an explicit override. Preview and PDF apply the same configured range.

See [Printing](printing.md) for ownership, completion semantics, headless
regression gates and the explicit one-page hardware opt-in.

## D-107: Shared equation drafts with native document objects

**Date:** 2026-10-10 · **Status:** accepted · **Milestone:** M92b.

Write and Show share one `office_quick` equation dialog and painted editor,
backed by `office_math::EquationEditor`. Window-scoped stable actions expose
Insert/Edit and all 23 structure templates. Draft history is independent of
the document; Apply commits once and Cancel leaves the document unchanged.
OMML is the preservation format. Switching input spelling does not mutate it;
explicit linear conversion is undoable and warns of representational limits.

Write uses an inline QTextDocument object and a small Qt GuiPrivate layout
subclass to supply exact equation ascent/descent. Register the layout before
attaching geometry observers, including cloned stories and merge output.
Suspend layout throughout DOCX story import and the final metric/list passes,
then restore caller policy, so bulk table construction does not trigger
repeated whole-table reflow.
Show uses an appended shape kind, a14 native math with a compatibility picture,
and the shared vector layout for every output. Neither format library gains
a Qt Quick dependency. Existing compound PowerPoint text/math boxes remain
whole preserved objects, preventing destructive text-only edits.

Qt raw fonts remain in thread-local caches, following the
[QRawFont thread-affinity contract](https://doc.qt.io/qt-6/qrawfont.html).
Equation layouts freeze glyph outlines instead of retaining font engines.
They can cross render threads and paint under arbitrary transforms; the
actual enlarged Show canvas caught glyph loss missed by unscaled image tests.
The font-size/slot metrics and the vector outlines come from the same font.
Joined extender outlines use winding fill: OpenType's intentional overlap
must remain solid instead of cancelling at every bracket assembly seam.

Narrow Show windows select a separately persisted compact dock workspace,
with one top inspector tab group, preserving the wide workspace's arrangement.
See [equations.md](equations.md) for the editor and interchange contract.
Double-click editing selects only the object at the reported character;
menu/keyboard editing may also inspect the character before the caret.
This keeps adjacent graphic clicks from opening the equation editor.
The text control uses Qt's exact hit before WordUnderCursor, which otherwise
groups adjacent object replacements into one selection. Fuzzy caret hits can
name the next object when the click lands in a glyph's right half, even when
the glyph is ordinary text; object dispatch only uses exact hits.
Equation insertion uses the surrounding typing format; replacing a graphic
must not carry its drawing identity into the math object or DOCX writer.

## D-106: Import QuickBooks employee and time rows without inventing billing links

**Date:** 2026-10-10 · **Status:** accepted · **Milestone:** M98.

QindaBooks already imported IIF lists, ledger transactions and purchase
orders, but its parser treated employee and time-activity rows as unrecognized
lists. A time row marked billed cannot safely become ordinary unbilled time:
QindaBooks derives that state from a live invoice line, and an IIF time row
does not carry the invoice link. The same problem applies to time transferred
to payroll. Importing either as unbilled could charge or pay it twice.

The existing single-transaction preview/import reads `EMP` into the minimal
employee list and `TIMEACT` time into `TimeTracking`. The reader accepts the
`!TIMEACCT` header with `TIMEACT` rows shown in [Intuit's Pro Timer IIF
instructions](https://quickbooks.intuit.com/learn-support/en-us/help-article/cash-flow/features-discontinued-quickbooks-desktop-2022-22/L5otYyqZk_US_en_US),
as well as `!TIMEACT`. Status 0 is not billable; 1 is billable and needs a
customer:job and service item. Status 2, an unknown status, invalid time, and
time transferred to payroll are refused with source line numbers. The user
can leave refused records out explicitly; otherwise the whole batch rolls
back. Employee payroll identity and pay setup stay out of this import. A
counted semantic signature preserves repeated identical activities in one
file but skips them when the file is imported again.

The preview and result name employee and time counts separately from ledger
postings. Narrow dialogs stack the list and transaction tables so names and
counts remain readable. The company-file schema does not change. The still
open Books work—job costing, billable expenses, rate levels and blank-stock
checks—remains explicit in [books.md](books.md#out-of-scope--plainly).

## D-109: Paint long Word documents in a bounded viewport tile

**Date:** 2026-10-10 · **Status:** accepted (QindaWrite large-document
display repair)

**Context.** The QindaWrite page item was also the full document's scroll
surface. A long contractor packet exceeded 16,384 logical pixels, but
`QQuickPaintedItem` rendered that entire height into one framebuffer object.
The desktop GPU reports a 16,384-pixel maximum image dimension; the document
opened to a dark, empty canvas although its Word package was valid.

**Decision.** `WritePage.qml` keeps a full-height document surface for
`Tk.Viewport` and moves a bounded `PageTextItem` over the visible region as
the viewport scrolls. Its paint height is at most 8,192 logical pixels and
12,000 physical pixels according to the window's device pixel ratio, with
the minimum zoom high enough to cover the whole viewport. Page geometry,
scroll extent and caret requests remain in full-document coordinates;
painting, hit testing, input methods and accessibility map through the
tile's vertical offset. Screen changes recalculate the safe paint height.

**Consequences.** A long document can scroll through every page without a
single oversized GPU image. The real-window offscreen gate exercises both
widths, a 35-page synthetic file, the affected private file, later-page
caret scrolling and pixel grabs. The GPU path still needs an on-desktop
reopen after the updated package is installed; the headless backend is
software.

## D-105: Form events and bounded macro control flow in QindaBase (M97)

**Date:** 2026-10-10 · **Status:** accepted.

Form and control event bindings belong to the form's saved design, so the
form designer's Undo and Save own them. A named macro can handle Open,
Current, Before Update, After Update, Close, control change and button click.
Before Update completes or cancels before the engine writes the record.
Event recursion and macro execution are bounded and fail visibly.

Macro expressions use the existing Access expression compiler over one
bound draft record plus window-local typed TempVars. SetValue changes a
draft field; it does not write SQL. Currency temporaries retain their type
and integer minor units. If/Else/EndIf are structurally validated; nested
named macros retain depth and run limits. No arbitrary SQL or VBA bridge
is introduced. UI and service gates prove cancellation prevents a write,
restored design Undo does not replay events, and bindings survive save/reopen.
Distinct nested events may run (a button can close its form); repeating the
same event is refused. A bounded pool keeps asynchronous callbacks attached
to a valid runner after the event completes.

OfficeWindow exposes an optional asynchronous beforeClose callback. Base
uses it for the active form's Close event before the ordinary document
Save/Discard/Cancel flow. A pending callback suppresses repeated close
requests, and veto leaves the window visible. Apps without a callback keep
the existing close behavior.

## D-104: Retain bounded QindaNote page versions (M96)

**Date:** 2026-10-10 · **Status:** accepted.

Before replacing a changed saved page, keep its previous envelope in the
notebook's `sections/<section>/versions/<page>/` directory. Timed captures
coalesce to five-minute intervals, retain at most 32 versions and 256 MiB
per page, and reject any single version above 64 MiB. Manual captures
bypass the interval and unchanged snapshots deduplicate. Independent atomic
JSON files carry timestamps, the entire page and a SHA-256 integrity check.
This history travels with the notebook; it is separate from crash recovery.

Page Versions previews the first sheet with the print renderer. Restore
captures current content first and applies title, paper, blocks and ink as
one command on the page's existing Undo stack. Save As copies assets and
versions, refuses unreadable source pages, and also handles sibling target
directories. Automatic retention can be disabled per notebook without
removing retained versions. Deleting a version requires explicit UI
confirmation. Errors remain visible and never silently replace a failed
snapshot or apply a damaged retained page.

## D-103: QindaMail keeps everyday actions and calendar invitations with their mailbox

**Date:** 2026-10-10 · **Status:** accepted · **Milestone:** M95.

QindaMail had rules for arriving mail, but no reusable sequence of actions
for mail already selected. A recurring event could be edited as an occurrence
yet its invitation could lose that occurrence identity. The app also carried
parallel notification, ManageSieve and calendar-message implementations after
QindaTK acquired those providers.

Quick Steps belong to an account identity (or the local mailbox), persist in
`quicksteps.json` with a versioned schema, and run at most 16 ordered actions
over at most 1,000 selected messages. A move is last; every provider result is
checked before the next action. Cancellation stops after the current operation
returns. Completed operations remain applied, and reply/forward actions save a
draft for review rather than sending mail. The service reports one final result
for each request, including partial completion. At most 32 steps per mailbox
and 256 overall are stored; an unknown newer schema is read-only.

Occurrence edits retain the master's recurrence rule and store a keyed
override. An invitation for that occurrence has the original local start as
`RECURRENCE-ID`, omits the series rule, and retains the meeting UID and
sequence. Meeting mail uses QindaTK's calendar MIME writer/parser, with a
`text/calendar` alternative under RFC 6047. Calendar event/task categories
travel through the toolkit's CalDAV records. Desktop notifications and
ManageSieve use toolkit providers while the app keeps its user-facing policy.

This leaves provider-specific limits visible: a server can reject a step after
earlier actions have succeeded; POP3 and local mail cannot promise IMAP folder
operations. Quick Steps do not send messages, and this milestone does not add
an editor for arbitrary server-side mail rules or separate Sieve replies by
audience. See [mail.md](mail.md#everyday-mail-and-calendar-workflows-m95).
## D-102: Word reference identity stays in native document structures

**Date:** 2026-10-10 · **Status:** accepted · **Milestone:** M94.

Document-local sources use Word's bibliography custom XML. Citations,
bibliographies, sequence captions, cross-references and tables of contents use
native Word fields with cached display results. Occurrence IDs, nested field
stacks and bookmark ranges live in text formats, so formatting, Undo/Redo,
recovery and save/reopen share one model. Sources are an owned `WordParts`
value with a matching text-undo item. Unknown source fields/styles, unknown
field codes and locked results remain preserved; only explicitly supported
local renderers refresh results. No online lookup or global CSL dependency.

The run writer is a separate cohesive module and emits field boundaries across
paragraphs. Reference pages refresh only on explicit commands after pagination.
Native caption-number references use a bookmark around the `SEQ` result;
`REF \n` denotes paragraph numbering and is not used for new caption numbers.
The screen, print and PDF share the existing paragraph tab-leader painter.
See [Word references](word-references.md) for scope and contracts.

## D-101: Native Word graphics reuse the shared DrawingML model

**Date:** 2026-10-10 · **Status:** accepted · **Milestone:** M93.

Word charts and SmartArt need the same cached-data renderer, chart edits,
and embedded spreadsheet writer already used by Show. Expose a cohesive
Core/Gui `chart_interchange` and `drawing_interchange` boundary in
`show_model`; `office_docx` consumes those public APIs. The existing Show
writer delegates to the shared chart writer. This introduces no application
dependency or cycle: `show_model` depends on `office_ooxml` and `calc_io`,
which depends on `calc_engine`. Extracting these internals into another
library can be done later without changing Word's public boundary.

A Word graphic remains one text-document object. Immutable format data and
an imported snapshot record its content; images use content-derived URLs,
so Undo cannot display the pixels of a later edit. The document's normal
Undo, clone, recovery and print paths remain responsible for object lifetime.
Unchanged DrawingML runs and related parts use the preservation copier.
Edited chart caches/formulas and the embedded xlsx are updated together;
SmartArt edits patch both node data and its cached drawing, carrying the
producer's layout/style/colour parts. An edited reference gets independent
parts, so it cannot change an untouched second reference to the same chart.
A failed chart save fails the document save instead of dropping its workbook.

New SmartArt is a simple native vertical list with data, layout, style,
colours and cached DrawingML. Imported layouts retain their structure;
this milestone edits node text, not diagram topology. Basic Wordprocessing
DrawingML shapes patch only edited properties. Unknown drawing content
stays on the existing preserved-object path. Limits and gates are in
[word-graphics.md](word-graphics.md) and [verification.md](verification.md).
## D-100: Office equations through a shared OMML model and OpenType MATH layout

**Date:** 2026-10-10 · **Status:** accepted · **Milestone:** M92.

Keep Office equation content in a Qt Core/Gui library, `office_math`, over
`office_ooxml`. Its node/argument model retains unknown XML, and its layout
uses installed fonts' OpenType MATH tables. A shared model lets the writer,
accessible linear representation, caret geometry and editor refer to the
same slots. It avoids a separate third-party renderer's conversion model
and lets both document applications preserve Office extensions.

Plain tree copies share nodes; mutation uses a deep clone. EquationEditor
owns clones and records one history step per accepted edit. Its positions
count Unicode code points and structure atoms, and invalid/cross-slot
selections fail without changing the draft. Read-only library calls do not
invoke an application, network service or external typesetter.

The library provides OMML interchange, UnicodeMath/LaTeX subsets, structured
insertion, navigation, undo/redo, painting and high-DPI image output. Missing
MATH fonts are reported through layout validity. App adapters are separate:
this milestone alone does not make existing Write/Show equation placeholders
editable. See [equations.md](equations.md) for API and format limits.
## D-096: QindaWrite: Word sections — page layout, orientation, headers and numbering per section

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart, "nothing missing that somebody would need";
M88, builds on D-068, D-079 and D-086)

**Context.** QindaWrite had one page layout and one header and footer set
for the whole document. A multi-section `.docx` kept its sections'
`w:sectPr` on save but was shown with the first section's layout: a
landscape page inside a portrait document was drawn portrait, a later
section's own headers, first-page header and page-number restart were not
shown, and the reader turned a paragraph's own `w:type` into a page break
after it — but Word's `w:type` says how the section *starts*, so every
continuous section break after a section without a type became a page
break: multi-section documents laid out about 30 % long. Qt's
`QTextDocumentLayout` paginates a document with one page size.

**Decision.**
1. **The section model is office_docx's** (`docx_sections.h`): every
   `w:sectPr` read as `SectionSettings` — page size and orientation, the
   four margins, gutter, header and footer distances, `w:titlePg`,
   `w:pgNumType` (start, format, chapter style and separator), `w:cols`
   (count, space, separator), `w:type`, `w:vAlign`; `w:lnNumType`,
   `w:docGrid`, page borders and the rest stay in its markup. A section
   other than the last ends at a paragraph whose block format carries its
   settings, the settings the reader mapped, its key and its markup
   (`kSectionSettings` 140, `kSectionSnapshot` 141, `kSectionId` 142,
   `kSectionXml`); the closing section is `WordParts`' own (`layout`,
   `differentFirstPage`, `closingFlow`). Of consecutive paragraphs with
   one key only the last ends the section: Enter copies the break into
   the new paragraph, and Word keeps it on the paragraph mark that carries
   it. A section's own headers and footers are `WordParts::sectionStories`
   under its key; a slot it does not define links to the previous
   section's (Word's Link to Previous), so the old cover-page workaround
   goes.
2. **Written from the markup where unchanged** (D-068 rule 3): a section's
   `w:sectPr` is its markup — byte for byte apart from relationship ids,
   its header and footer references kept in their order and their parts
   copied while its stories are as read — patched element by element
   where its settings changed, and made from its settings when it has no
   markup. References are written again from the stories when a story or
   a link changed; an empty story with Link to Previous off is an empty
   part. A paragraph that no longer ends a section is written without the
   `w:sectPr` its preserved `w:pPr` had.
3. **Laid out on one canvas** (`write_sections.h`). The probe
   (`tst_write_probe_sections`) showed child `QTextFrame`s honour their
   own width, paginate and map, but a selection from one frame into the
   next takes both whole frames (and paged layout lays every child frame
   out again on each pass), so sections stay in the root frame: the
   canvas's text column is the widest section's, its text area the
   tallest's, its margins the closing section's (a one-section document
   lays out exactly as before, and a section elsewhere only changes the
   canvas page size, which Qt records no undo item for). A narrower
   section's paragraphs and tables carry a display-only right-margin pad
   (`kSectionPad` 143; `ownRightMargin()` is what the writer, the
   snapshot, the ruler and the Paragraph dialog read). In a shorter
   section the pagination pass (`write_pagination`) breaks the page where
   its own text area ends — before a paragraph, or between two table rows
   by a break after the last paragraph of a cell of the row before (a
   break before the row's own cells moves it two pages) — and a section
   that starts on a new page gets a break, with a blank page before an
   odd or even page start that would land wrong. Display only, joined to
   the user's undo step, ignored by the writers, like M60's keep rules.
4. **Every page is its section's**: canvas page *i* is page *i*, shown at
   its section's size with its text area laid over the canvas's
   (`PageFrame`: size, canvas origin, margins, header, footer, number).
   `PageGeometry` stacks pages of different sizes centred; painting,
   hit-testing, the caret, ensure-visible and the in-place header editor
   map through the page's own frame; print and PDF set each page's size
   before `newPage()`; the body is clipped to a shorter section's text
   area. Page numbers per section: restart and format; PAGE in the
   section's format (a field's own `\*` switch wins), NUMPAGES the
   document's pages, SECTIONPAGES the section's.
5. **Word's commands** (`SectionsController`, `write_section_commands`):
   Section Break (Next Page / Continuous / Even Page / Odd Page) — the part
   before the caret becomes a section with the section's markup and its
   headers, the part after links to them; Orientation per section; Page
   Setup with "Apply to" (this section / this point forward / whole
   document) and "Section start"; Link to Previous, Different First Page
   (per section) and Different Odd & Even Pages (the document's, as in
   Word); Format Page Numbers…; Backspace / Delete across a break as in
   Word. Each is a persistent action in the menus and on the ribbon (the
   Header & Footer contextual tab) and one undo step — block formats, and
   undo items for the closing section's settings, a story swap and odd /
   even.
6. **Columns are kept, not laid out**: `w:cols` is modelled, read and
   written; Qt's frames have no columns, so a section is laid out in one.

**Consequences.** A landscape section in a portrait document is drawn,
printed and exported landscape with its own header, numbers and margins,
and a continuous section break no longer starts a page. Page Setup is now
one undo step (it was not undoable). Shown approximately: a paragraph
that runs past a shorter section's page moves whole (Word splits it); a
row or paragraph taller than such a page is clipped at its foot; a
continuous break with other left or right margins on the same page shows
the page's left margin; columns in one column; chapter numbers kept, not
shown; floating pictures relative to the page or margin use the canvas's
page; the blank page of an odd / even start is shown (Word's Print Layout
hides it). QindaTK gaps: none — the dialogs and the contextual tab use
existing controls.

## D-099: Actions, custom shows, rehearsed timings and video export in QindaShow (M91)

**Date:** 2026-10-10 · **Status:** accepted. Details: [QindaShow](qindashow.md).

**Context.** PowerPoint navigation, custom shows and presentation setup had no
editable equivalents; slide timings, media edits and effect directions needed
native round trips and the slide show needed to honour them.

**Decision.** Keep action/settings/media data in `show_model` and PowerPoint's
own package structures. Window-owned controllers expose persistent action ids
shared by menus, ribbon and panel. The player follows explicit playlists and a
return stack for nested custom shows. Rehearsal uses a monotonic, injectable
clock and commits timings as one undo step. Programs/macros are preserved but
never executed; external file actions ask before dispatch through the desktop.
Narration markers (`p:audio/@isNarration`, `p15:isNarration`) govern playback
and movie audio independently of ordinary sounds. Comment pins expose slide
positions in the editor, with one-step undo and native comment coordinates.
Video export uses a deck snapshot on a worker and the shared slide renderer,
feeding Portage's system ffmpeg. Cancellation removes partial output; successful
replacement uses QSaveFile to preserve the prior export on failure.

**Consequences.** Settings and new content round-trip through native PowerPoint
markup, with schema and package tests. Video substitutes cross-fades for other
transitions and paints embedded video's poster; embedded slide audio is mixed.
No new toolkit controls or installation paths are introduced. Headless UI gates
exercise the real dialogs and narrow ribbon; desktop playback, URL handlers and
a PowerPoint desktop round trip remain manual gates.

## D-097: Adopt QindaTK's M85 controls; QindaOffice builds against QindaTK 8e402c7 (dev prefix until r18 is released)

**Date:** 2026-10-09 · **Status:** accepted (owner request: remove the
workarounds earlier milestones built around missing toolkit controls; M89,
builds on D-089, D-090, D-082, D-085, D-088, D-091, D-092 and D-093;
QindaTK decisions D-311…D-327)

**Context.** M70–M84 reported toolkit gaps and worked around them in the
apps: QindaBase drew lookups, subforms and buttons beside QindaTK's
FormDesigner (D-089 §6); QindaPlan had no group rows and drew slack,
deadlines, split bars, progress lines and a second baseline only on paper
(D-088, D-092); QindaCalc's formula bar had no completion (D-078); QindaMail
expanded contact groups by their label, could not show a category's icon in
a checkable menu item, wrote a 10,000-message `.pst` one record at a time
and set its address-book section's `collapsed` imperatively (D-085, D-090);
QindaWrite put "Automatic" and "No Color" beside its colour buttons and had
no character map (D-079, D-082); QindaShow and QindaNote put the ribbon's
tab back themselves (D-091, D-093), and QindaNote filtered its typing keys
back to the editor, applied its own table deletion and computed the
highlight it showed (D-093). QindaTK's M85 batch (commit 8e402c7) added the
controls. It changed C++ class layouts, so it is not installed system-wide
until the coordinated r18 release: it lives in a development prefix.

**Decision.**

1. **Build against the dev prefix.** Configure with
   `-DCMAKE_PREFIX_PATH=<prefix>` (on qinda
   `/home/cabewse/scratch/qtk-dev/install`, QindaTK 8e402c7); the tests
   find its QML through `QQO_QINDATK_QML_ROOT`, the binaries its library
   through the rpath. The configure cache must name the prefix's
   `QindaTK_DIR`, never `/usr`'s. Nothing in the tree pins the commit; the
   ebuild moves to r18 with the release.
2. **QindaBase forms are positioned controls** (`base_form_layout.h`,
   `base_service_form_layout.cpp`, `FormDesignBridge.qml`,
   `FormSubform.qml`). A form is QindaTK's FormDesigner with
   `form.controls`: labels, text boxes (bound, or calculated — the
   designer's `expressionEvaluator` is the engine's Access expression over
   the record, `evaluateControlExpression`), combo and list boxes (on a
   lookup field their items are the related records' labels, a duplicated
   name followed by its key, and the record saves the key), check boxes,
   subforms by form name (the form's table — or a table named so — as the
   linked datasheet of M80, child to master field), command buttons whose
   action id is one of M80's macro actions with its `arguments`
   (`runMacro` runs a saved macro), tab controls, images, lines and
   rectangles. The designer runs on its **host-owned path**: the window
   fills what is not design data (a lookup box's items) and turns each
   change it asks for into ONE design-document command (`addFormControl`,
   `setFormControl`, `removeFormControl`, else `setFormControls`), so a
   gesture is one undo step and today's related records are never saved
   into the form. The form mirror holds lookup fields again, as TEXT. A
   form saved before M89 (its fields and M80's subforms, buttons and
   combo/list choices) is laid out once as it opens, in Access's stacked
   layout; saving the layout marks the definition `positioned` and drops
   M80's `controls` list, so nothing is laid out again. Add Subform and
   Add Button add designer controls. `FormLookups.qml`, `FormControls.qml`,
   `formControls()` and `saveFormControls()` are gone.
3. **QindaPlan: Group By, Highlight and the planning bars**
   (`plan_groups.h`, `plan_service_groups.cpp`, `plan_host_groups.cpp`).
   View ▸ Group By — Complete and Incomplete Tasks, Constraint Type,
   Critical, Duration, Milestones, Priority, Resource Names, Status, Auto
   v. Manually Scheduled, Active v. Inactive and Custom Field… — bands the
   view's tasks (summary tasks left out) as QindaTK group header rows
   (D-312) the sheet and the Gantt share, each with its rollups (start,
   finish, duration, work, cost, % complete) and a chevron that hides its
   tasks in both views. A band's row id is a name-based UUID (the Gantt's
   ids are UUIDs), and a bar preview keeps the committed bands.
   View ▸ Highlight marks the filter's tasks in the sheet with a theme tint
   and hides nothing. The Gantt draws what the printout did (D-313): total
   and free slack, deadlines (always), the progress point and the progress
   line (at the status date, else today — the printout draws it only with a
   status date), a split task's pieces and a second baseline lane
   (Gantt Chart Format ▸ Second Baseline, Baseline 1 by default).
4. **QindaCalc's formula bar completes** (`formula_completion.h`,
   `data/function_signatures.txt`): through QindaTK's TextField suggestions
   (D-314), the functions, names and tables that begin with the name at the
   cursor — functions with Excel's argument names, inserted with "(" — and
   inside a structured reference the table's columns and special items
   (`Table1[`, `[@`, `[@[`), closing the reference. Nothing is offered in a
   string, a quoted sheet name or after a sheet qualifier; Escape closes
   the list before it cancels the edit.
5. **QindaMail**: the composer's fields use the two-argument validator
   (D-314), so a picked group becomes the token `group:<contactId>` and is
   expanded by that id (`RecipientCompleter::expandGroup`) — never by its
   label; a typed group name still expands. The `.pst` and mbox importers
   collect each ~40 ms slice and write it with ONE
   `LocalProductivityStore::upsertMany` per collection (D-324,
   `MailService::rawMessageRecord`/`storeMessages`); the organizer finds a
   record by the store's id index and renames a category on every item in
   one change. The address book section binds `collapsed` and answers
   `FormGroup.toggled` (D-317). The Categorize menu keeps its tags visible
   and framed when assigned (D-323).
6. **QindaWrite's dialogs**: Font's colours and Borders and Shading's border
   take "Automatic" from ColorButton's own entry, the fill "No Color"
   (D-318; a border colour can be made automatic again);
   Insert ▸ Special Character is a CharacterMap with recent characters and
   stays open for the next one; Define New Bullet's Symbol… opens one in
   the bullet's font (D-327).
7. **Workarounds removed where M85 fixed the cause**: QindaShow's ribbon
   tab bookkeeping (`idsAboutToChange`, the kept tab, the tab before Slide
   Master — D-317); QindaNote's typing-key filter (D-320), its own table
   deletion (`deleteTable`, D-322) and highlight reading (the format
   state's `highlight`, D-322); its editor's Undo and Redo reach the page
   history (`undoRequested`, D-321).
8. **The local menu bar overflows into "»"** at narrow widths (D-315);
   the panel export is built from the MenuTree and lists every menu
   whatever the bar shows (`tst_office_window`).
9. **Commands** (rule 5): 35 new QindaPlan ids — `planGroup{None,
   Complete, Constraint, Critical, Duration, Milestones, Priority,
   Resource, Status, Mode, Active, Custom}Action`, `planHighlight{None,
   Critical, Incomplete, Completed, Late, Slipping, Milestones, Summary,
   Deadlines}Action`, `planShowBaseline2Action`,
   `planBaseline2Shown0…10Action` — each in the menu tree (View ▸ Group By,
   Highlight, Second Baseline Shown) and on the ribbon (View ▸ Data, Gantt
   Chart Format ▸ Bar styles). QindaBase's Add Subform and Add Button keep
   their ids with their new meaning; no id was renamed or reused.

**Consequences.** QindaOffice needs QindaTK 8e402c7 or later; until r18 is
in Portage the suite builds only against the dev prefix. Forms open laid out
like Access's; a form saved by M89 opens unchanged in M89 and is laid out
again only if its definition loses the `positioned` mark. A grouped Plan
view leaves summary tasks out and prints its tasks band by band without the
bands. The structural fixtures moved with the toolkit (named parts it
added: TreeRow drop areas, ColorButton's marks, the planning lanes). Not
done, with the reason: the Categorize menu shows no colour swatch
(Tk.MenuItem draws its icon in theme colours only — a QindaTK gap); a Write
style gallery (it is the ribbon's Styles group, and QindaWrite's ribbon was
left to its sections milestone); dragging sections in Write's Navigation
pane (TreeRow drag, D-326 — the same reason); QindaNote's tags stay beside
the rich text by paragraph id (moving them into D-325's paragraph data
changes the page format); QindaNote's HTML sanitizer stays (it does more
than D-319: scripts, handlers, CSS URLs, links, picture sizes); CardDAV
sync writes the address book's JSON store, not LocalProductivityStore, so
`upsertMany` has nothing to batch there. QindaBooks is unchanged.

## D-098: Solver, sparklines and Excel's remaining everyday features in QindaCalc (M90)

**Date:** 2026-10-10 · **Status:** accepted. See [QindaCalc](qindacalc.md).

Solver runs against a private workbook on a worker thread. The GUI applies
an offered solution only to its originating revision; Keep, the model's
hidden sheet-scoped `solver_*` defined names, and an optional Answer Report
form one undo step. Simplex checks sampled linearity, integer models use
branch and bound, and the nonlinear method uses a bounded augmented
Lagrangian with projected BFGS. The optional evolutionary method uses
seeded differential evolution. These are QindaCalc implementations, not
Microsoft's licensed Solver engines; nonlinear answers are local solutions.

Sparklines are document state, including theme colours, group axes, dates,
empty-cell policy and hidden data. The grid and printer use the same
renderer; `x14:sparklineGroups`, structural edits, undo and recovery carry
the same model. Table renaming rewrites structured references and names;
resizing validates the destination before mutating it. Kept rule XML has
its formula references rewritten; unsupported formulas stay intact and
produce the existing honest save warning.

Row visibility is an evaluator input. SUBTOTAL and AGGREGATE omit filtered
rows, optionally omit hidden rows, and recognize nested calls through the
AST. Visibility edits recalculate formulas before their undo snapshot.
Sparse reference enumeration keeps whole-column totals bounded.

Calculated PivotTable fields evaluate over source-field sums at each
output cell, including totals. A change updates every pivot sharing its
cache atomically. Their formulas use `cacheField@formula`; unsupported
references and cycles are refused. Date filters retain Excel's filter
type and calendar semantics. Retained VML supplies header/footer images
and visible legacy notes for printing; no external image is fetched.
End-of-sheet notes wrap and paginate without truncation.

Manual Excel comparison and the remaining print-position limitations are
listed in [QindaCalc](qindacalc.md); headless evidence is recorded in
[verification](verification.md).

## D-095: QindaDiagram: Visio's everyday drawing tools

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart; M87, builds on D-050 and D-073; details in
[diagram.md](diagram.md#visios-everyday-tools-m87) and
[visio-interchange.md](visio-interchange.md#what-m87-carries), the survey
in [plans/office-parity.md](plans/office-parity.md#qindadiagram-against-microsoft-visio-survey-of-2026-10-09-m87))

**Context.** QindaDiagram (D-050) draws Visio's kinds of drawings and since
M65 (D-073) opens and saves Visio's files, keeping what it does not model.
Measured against what Visio users do every day, the gaps were behaviour
more than shapes: containers and swimlanes that neither grew round their
contents nor stayed stacked, no layers, two of Visio's Re-Layout styles, no
external data, no AutoConnect, hyperlinks and comments kept from Visio but
neither shown nor made, background pages shown as ordinary pages, every
page printed on one sheet, and right-angle routes that crossed a shape when
none of the quick candidates was clear. Visio keeps all of it in the
ShapeSheet and the package, so each piece had to travel through `.vsdx` as
Visio writes it. QindaTK, installed through Portage, was not this
milestone's to change.

**Decision.**

1. **Membership stays geometric; Visio's container behaviour is a settle
   pass.** D-050's rule (a shape wholly inside a container and above it is
   a member) stays, so nothing can go stale. `Ops::settle(page, before)`
   runs inside every page edit of the service, in the same undo step,
   against the page as it was: containers expand round (or fit) the
   members they had and the shapes newly dropped in them — Visio's Expand
   as needed / Always fit / No automatic resize, with a margin (phases
   never resize); a **pool** — lanes of one orientation and length stacked
   edge to edge, found, never stored — stays stacked and equally long when
   a lane is resized, dragged or made longer, and its phases keep spanning
   it. A pool still whole after an edit (moved as one, a lane inserted or
   deleted) is left alone. Delete takes a container's members and closes a
   pool's gap; Disband removes the container only; Insert ▸ Container wraps
   the selection; Swimlane and Swimlane Before insert into the pool.
2. **Layers are per page, Visio's rules in one place.** `Page::layers`
   (name, visible, print, lock, active, snap, glue, colour) and an item's
   `layers` (indexes). `layers.h` alone says what shows, prints, edits and
   takes glue: an item on layers is hidden only when every one is hidden,
   off paper when none prints, locked when any is locked, glued to when one
   takes glue; the first coloured layer colours it. New items join the
   active layers. Snap is kept for Visio, not honoured (below).
3. **Hyperlinks and comments are item data.** Several links per shape or
   connector (address, a page of the drawing as sub-address, description),
   opened with Open Link or Ctrl+click — a page link goes to the page,
   anything else through `QDesktopServices` (the portal in a QindaQt
   session). Comments live on the page — on an item or the page, replies by
   `parentId`, Done for a thread — with markers on the canvas and a
   Comments pane; the author is named as in Write and Show (D-084).
4. **Background pages, Auto Size and printing are page properties.**
   `backgroundPage` / `backPageId` (chains drawn farthest first, cycles
   refused), Borders & Titles on the background page; Auto Size grows or
   shrinks the page by whole sheets of its print paper; `PrintSetup`
   (paper, a print zoom or fit to N × M sheets, centring) drives the paged
   painter (`print_tiles.h`) and the page breaks on the canvas. The default
   prints exactly as M50 did (one sheet, turned to fit).
5. **More Re-Layout styles** (`layout.h`): flowcharts bottom to top and
   right to left (the layered layout mirrored), Compact Tree, Radial and
   Circular, with Visio's two spacings (Layout Options). Each keeps the
   top-left of what it arranges, as the M50 styles do.
6. **Right-angle routes go round shapes.** When every L/Z/U candidate
   crosses a shape, a cheapest-path search on the orthogonal visibility grid
   (length plus bends) finds the route round them (`routing_search.cpp`).
   Line jumps take Visio's styles (arc, gap, square) and its rule for which
   line jumps (the last routed, the horizontal or the vertical one), per
   page.
7. **External data is a drawing-level recordset.** Link Data to Shapes
   reads an `.xlsx`/`.xlsm` through calc_io (cached values, numbers as
   Excel shows them; `.xls` refused with the way round) or a CSV — at most
   64 MB, 256 columns, 20 000 rows — into a `DataRecordset` kept in the
   drawing, so the drawing travels with its data. Rows link by a key column
   (or their position) and write one shape-data field per column; Refresh
   rewrites exactly those fields and counts the rows that went; Unlink
   keeps the values. Shapes from rows place the quick shape per row.
8. **AutoConnect as Visio's.** Arrows round the hovered shape (View ▸
   AutoConnect) and Add and Connect commands: connect to the nearest shape
   in line, else add the quick shape (the stencil last chosen) beyond the
   source, clear of the others, and connect to it.
9. **Visio carries all of it.** PageSheet: the Layer section (IX rows, all
   eleven cells), `LineJumpCode` / `LineJumpStyle`, `OnPage`, `ScaleX/Y`,
   `PagesX/Y`, `CenterX/Y`, `PaperKind`, `PrintPageOrientation`,
   `DrawingResizeType`; the page's `Background` / `BackPage`; shapes'
   `LayerMember`, the Hyperlink section (named rows), Visio's container
   cells (`User.msvStructureType`, `msvShapeCategories`,
   `msvSDContainerResize`, `msvSDContainerMargin`) and `Relationships`
   (`DEPENDSON(1, …)` on a container, `DEPENDSON(4, …)` on a member); the
   comments part (`visio/comments.xml`); DataRecordSets, a rowset per
   recordset and the `_VisDM_` shape-data rows with `DataLinked`. Each is
   read back as the same model value; an item whose M87 values are as read
   is still written verbatim (D-073), and untouched parts travel byte for
   byte.
10. **Commands**: 40 new ids — `diagramInsertSwimlaneBeforeAction`,
    `diagramInsertBackgroundPageAction`, `diagramFollowLinkAction`,
    `diagramBordersTitlesAction`, `diagramContainer{Fit,Disband,Select,
    ResizeNone,ResizeExpand,ResizeFit}Action`,
    `diagramConnect{Up,Right,Down,Left}Action`,
    `diagramLayout{BottomUp,RightLeft,CompactTree,Radial,Circular,
    Options}Action`, `diagramLayerPropertiesAction`,
    `diagramAssignLayerAction`, `diagram{LinkData,ExternalData,
    RefreshData,UnlinkData}Action`, `diagram{New,Delete,Previous,
    Next}CommentAction`, `diagramJump{Arc,Gap,Square,LastRouted,
    Horizontal,Vertical}Action` and the toggles
    `diagramShowPageBreaksAction`, `diagramAutoConnectAction`,
    `diagramShowCommentsAction`, `diagramAutoSizeAction` — plus the suite's
    `insertHyperlinkAction` (Ctrl+K) for Insert ▸ Link. New Comment is
    Ctrl+Alt+M. New Data and Review menus and ribbon tabs, a contextual
    Container tab, Edit ▸ Layers, Arrange ▸ Container and AutoConnect.

**Consequences.** QindaDiagram draws cross-functional flowcharts,
layered drawings and data-linked diagrams the way Visio users make them,
and the files go back to Visio with what was done. Not done, ranked in
office-parity.md: floor plans and drawing scale, database and UML
diagrams, data graphics, several text formats per shape, connector routes
the user adjusts, custom and Visio stencils, guides, theme variants and
effects, Org Chart tools, printing headers and footers. `.vsd` stays
refused: `media-libs/libvisio` (::gentoo) could give a read-only visual
import (what Visio draws, not glue, masters or data), a milestone of its
own. Risks: RowMap rows follow [MS-VSDX] only (no public sample has one);
a recordset written here has no DataConnection, so Visio shows its rows and
links but refreshes them only after it is linked to its file again; Visio
365's threaded comments become comments on the same shape; nothing here
was opened in Visio itself — LibreOffice is the outside reader the gates
use. QindaTK gaps, reported and not worked round in the toolkit:
`Tk.LayerTree` needs a `Tk.CanvasDocument`, which QindaDiagram's adapter
canvas (D-050) is not, so Layer Properties is a dialog of plain controls;
the canvas has no per-object snap, so a layer's Snap is not honoured;
`Tk.Toast`'s implicit width leaves out its title and message, so a toast
anchored to a corner without a width spills past the window's edge
(QindaDiagram sets one; Base, Books, Mail and Plan anchor theirs the same
way); `Tk.NumberField` reports a binding loop on `clampedValue` when `from`
and `to` are both bindings, `decimals` is above 0 and `value` is not 0
(`from: f ? 0.2 : 0.1; to: f ? 25 : 10; decimals: 2; value: 0.58` shows
it). Qt's PDF engine writes no link annotations, so links are not
clickable in an exported PDF.

## D-094: QindaBase: calculated fields, wizards, union queries, report intervals, data macros, links

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart; M86, builds on D-049, D-074 and D-089; the
re-ranked list is in
[office-parity.md](plans/office-parity.md#qindabase-against-microsoft-access-survey-of-2026-10-09-m80);
details in [qindabase.md](qindabase.md))

**Context.** After M80 the Access user's next gaps outside the form
designer were items 3–8 of the ranked list: calculated fields and Value
List lookups; the query wizards and union queries; report grouping on
intervals, running sums, more than three levels, Keep Together and Force
New Page; data macros and AutoExec; XML import and linked tables; the
Indexes dialog, Allow Zero Length, the Hyperlink and Large Number types.
A `.qbase` must stay a plain SQLite file that other tools read and write
safely, undo stays SQLite session changesets (data) and whole-file images
(schema), and QindaTK — installed through Portage, not this milestone's to
change — designs and lays out reports with at most three group levels.

**Decision.**

1. **Calculated fields are generated columns.** A Calculated field's Access
   expression compiles (the query compiler: literals by the type they meet,
   money in minor units) to `GENERATED ALWAYS AS (…) VIRTUAL`, with the
   result type worked out or chosen; it is read-only everywhere and keeps
   no key, default, rule, mask or lookup. `qb_fields.expression` keeps the
   Access text; a foreign file's own generated SQL is kept as it is.
   Date(), totals, parameters and the field itself are refused (a stored
   value must not change by itself).
2. **Rules other writers meet are triggers.** Value lists (`lookup_values`,
   `limit_to_list`) answer with the list's own spelling and, with Limit To
   List, are enforced like M80's rules (`qbv:<table>:<field>:li|lu`); Allow
   Zero Length No (`allow_zero_length`) refuses `""` (`…:zi|zu`). A plan
   that adds one is refused, with the count, while records break it.
3. **Hyperlink** (`HYPERLINK TEXT`) stores Access's
   `display#address#subaddress#screentip`; cells show the display text,
   Edit Hyperlink edits the four parts, Open Hyperlink opens only web,
   e-mail, FTP and file addresses. **Large Number** (`BIGINT`) is exact to
   64 bits (an `.xlsx` export writes values past 2^53 as text).
4. **Indexes dialog**: indexes over up to ten fields, each ascending or
   descending, Unique, Ignore Nulls (a partial index), named
   `qbi:<table>:<name>`; a plain one-field index stays the field's Indexed
   property, a foreign file's index names are kept, a unique index is
   refused while values repeat.
5. **Wizards write ordinary designs** (`base_query_wizards.h`): Simple
   (related tables through their relationships, detail or totals, dates by
   month, quarter or year), Crosstab ("Total Of …", dates by interval),
   Find Duplicates ("NumberOfDups", or `In (SELECT …)` with other fields)
   and Find Unmatched; saved and opened like any query.
6. **Union is a query kind**: select parts joined by UNION or UNION ALL,
   sorted only at the end, compiled, printed and read back as Access SQL;
   the designer lists the parts and opens each in the grid. Subqueries in
   criteria (`In`, `Exists`, a scalar) compile.
7. **The engine owns report grouping.** Up to ten levels with Access's
   Group On intervals (first characters; year, quarter, month, week, day,
   hour, minute; numeric ranges), descending groups, running sums over the
   group or all, Keep Together and Force New Page per section. The report
   map keeps the levels in `accessGroups` beside the toolkit's `groups`,
   the levels it can hold; when the toolkit's own designer changes its
   groups, those win. The bands carry the page flags; the app puts them on
   QindaTK's report document and keeps whole groups on a page by
   paginating it with QindaTK's own layout (`base_report_layout.h`).
8. **Data macros are SQLite triggers** (`qbm:<table>:bi|bu|bd|ai|au|ad`):
   Before Change / Before Delete / After Insert / After Update / After
   Delete with SetField, RaiseError, LogEvent (`qb_application_log`, shown
   read-only) and StopMacro, each with a condition (`[Old]`, `IsInsert`),
   so every writer meets them. Window actions are refused. Undo and redo
   replay a changeset with the `qb.quiet` row set (SQLite fires triggers
   while it applies one), and SetField runs under `qb.busy:<table>`, so
   nothing runs twice. **AutoExec** runs when a database file is opened
   (not a new one, not Save As), unless Shift is held.
9. **XML import reverses M80's export**: the schema inline or beside the
   file (Access's annotations, QindaBase's own `qb:type` and `qb:expression`)
   or, without one, types read from the values; one undo step with M65's
   import report.
10. **Linked tables are guarded local copies** of a `.qbase`/SQLite table,
    a CSV file or an Excel sheet: read-only (`qbk:<table>:i|u|d` triggers),
    read again as the database opens and on Refresh (one undo step), the
    path kept relative to the database's folder first; a source that cannot
    be read leaves the last copy with the reason. The Linked Table Manager
    refreshes, relinks and converts to a local table.
11. Eighteen commands (`base_host_actions_access.cpp`), each in the menu
    tree and on the ribbon, answered by `AccessToolsCommands.qml`.

**Consequences.** Other SQLite tools meet the same lists, empty-text rules,
data macros and link guards; QindaBase's triggers are named `qbv:`, `qbm:`,
`qbk:` and its indexes `qbi:`. Older files gain the M86 `qb_fields` columns
in their first plan that needs them. Linked tables are not editable (Access
edits linked tables; a copy kept in step is what QindaBase can promise).
QindaTK gaps reported, not worked around inside QindaTK: `LocalReport` and
`ReportDesigner` hold three group levels and refuse a field twice (its
designer shows the first levels it can hold); `documentJson` breaks pages
only before group headers and has no Keep Together, so the app edits its
JSON, checked against the toolkit's block walk; `EditableGrid` has no
drop-down cell for value lists (typing matches the list, case-blind).

## D-093: QindaNote: formatted typing, tags, search, import

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart; M84, builds on D-022, D-027, D-057, D-063 and
D-068; details in [qindanote.md](qindanote.md))

**Context.** QindaNote had OneNote's notebooks, ink and live notes but none
of what OneNote users do every day with typed text: a text block was plain
(D-022), there were no tags, Find searched one notebook's titles and text,
nothing imported, and a new page was always blank. QindaTK, installed
through Portage and not this milestone's to change, already ships a
structured rich-text engine — `RichTextDocument` (transactions, lists,
tables, links, named styles), `RichTextLayout` (continuous flow, a
QPainter path), `Tk.RichTextEditor` and an HTML importer — and office_docx
maps `QTextDocument` to and from Word (D-068). Notebooks written before M84
must open unchanged, and the page file must stay one readable JSON file per
page.

**Decision.**

1. **A text block is QindaTK rich text.** The block keeps `text` (the
   plain mirror every older reader, search, the assistant and the agent
   use) and gains `rich`, the `qindatk.richtext` codec object, only when
   the text carries formatting or tags. The blocks object gains the page
   format `version` (2; absent = 1) and `pageColor`. A page that is only
   read is never rewritten; a block whose `rich` no longer matches its
   `text` (an older QindaNote edited it) shows its text. Plain blocks are
   painted exactly as before; formatted ones through `RichTextLayout` in
   continuous mode — the screen, print and PDF share it (`note_rich_render`),
   and the editor lays out the same document at the same width, so nothing
   moves when a block opens or closes.
2. **One history.** The editor's document runs with `externalUndo`: each
   transaction it commits is written into the block and pushed as one
   `RichEditCommand` on the page's QUndoStack, replayed on the live
   document while its editor is open (the caret survives), else restored
   from the block snapshot. Typing and deleting runs merge; a host command
   made of several transactions is one step. Ctrl+Z reaches Edit ▸ Undo.
3. **OneNote's names and shortcuts, the suite's ids.** Formatting, lists,
   alignment, links, tables and Cut/Copy/Paste/Select All use the shared
   rich-text ids of `standard_actions.h`; the rest are new app ids —
   `noteStyle_<id>`, `noteTag_<id>`, `noteTagMoreAction`,
   `noteTagCustomizeAction`, `noteTagRemoveAction`, `noteFindTagsAction`,
   `noteTagSummaryPageAction`, `noteSearchAction` (Ctrl+E),
   `noteImportAction`, `noteLinkFileAction`, `notePageTemplate_<id>`,
   `notePageColor_<id>`, `notePageColorAction`, `noteMakeSubpageAction`,
   `notePromoteSubpageAction`, `noteTableDeleteAction` and four new rule
   lines (`notePageBackground_ruledNarrow`, `_ruledWide`, `_gridSmall`,
   `_gridLarge`). Each is in the menu tree (new Insert, Format and Tags
   menus) and on the ribbon (new Text and Insert tabs, the contextual Table
   tab). Center has no Ctrl+E: that is Search, as in OneNote. OneNote's
   Ctrl+- (strikethrough), Ctrl+= / Ctrl+Shift+= (sub/superscript) and
   Ctrl+0 (remove tag) are the suite's zoom keys, so those commands have
   none; a test keeps every shortcut in the window unique. It found F9 on
   both Show Navigator and live notes' This Matters (D-061) — ambiguous, so
   F9 did nothing while a session listened; Show Navigator moves to
   Ctrl+Shift+G (OneNote's page-list key).
4. **Tags belong to paragraphs**, by the rich paragraphs' stable ids; a
   whole checklist, Markdown or picture block takes a block tag. They are
   painted in the margin from QindaTK's icon paths (Remember for later and
   Definition highlight the line, as OneNote's do), listed by Find Tags,
   searchable by name and carried by every export. A custom tag's look is
   saved with each use, so notebooks travel.
5. **Paste and import are sanitised HTML** (`note_rich_import`): scripts,
   styles, frames, objects, forms, handlers, `javascript:` links, remote and
   local pictures and CSS `url()`s go before QTextDocument parses anything.
   Word comes in through office_docx (one page per Heading 1), Markdown and
   HTML as a page each. OneNote `.one` files are refused with the way round
   (export to Word or PDF from OneNote): MS-ONESTORE has no open
   implementation the suite can use.
6. **Search spans notebooks** without opening them: the current window's,
   the other QindaNote windows' and the recent ones on disk; every word on
   the page, grouped by section and page. No OCR exists in the suite, so
   ink and pictures are not searched.

**Consequences.** QindaNote types, tags, finds and imports like OneNote,
and its pages still open in older QindaNote releases as plain text. Not
done: page versions, Dock to Desktop, floating or resizable pictures inside
formatted text, page colour in Word. QindaTK gaps, reported and not worked
around in the toolkit: `RichTextArea` does not claim the ShortcutOverride
of the keys it types with, so a window's one-letter shortcuts (the ink
tools) stole them — QindaNote filters them back to the editor; under
`externalUndo` the area's own `edit.undo` is inert, so undo depends on the
window shortcut; `RichTextFormatState` has no highlight state; there is no
operation that deletes a whole table (QindaNote applies a `StepBlocks`);
`RichTextHtml::toFragment` keeps any picture source as it is (no
sanitising); the editor's colours are theme roles only, so a paper
document needs bindings over them; `Tk.Ribbon` returns to its first tab when
a contextual tab goes away; the rich-text model has no per-paragraph user
data, so tags live beside it.

## D-092: QindaPlan: task types, custom fields, actuals, splits, recurring tasks

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart; M83, builds on D-051, D-071 and D-088; details
in [plan.md](plan.md#task-types-and-effort-driven-scheduling-task_typesh-m83);
what remains is ranked in docs/plans/office-parity.md)

**Context.** After M79 the gaps ranked first in QindaPlan were Project's
work formula and what hangs on it. Every assignment worked its units for
the whole duration, so Work could not be typed, adding a resource could not
shorten a task, and a Project file's assignment Work that was not duration
× units was recomputed on reading. Custom fields (Text1–30 …) travelled
blind in Microsoft Project XML (D-071) and were never shown. Elapsed
durations and lags were read as working time with a warning; a split task
came back unsplit and a recurring task as a plain summary; actual work and
cost could not be typed; there was no progress line and no Reschedule
Uncompleted Work; tasks could not be imported from Excel or CSV; and Change
Working Time listed recurring exceptions and work weeks read-only. Two
constraints held: MSPDI stays the interchange and stays byte-faithful while
unchanged (D-071, D-088), and QindaTK is installed through Portage and not
this milestone's to change — its GanttView draws neither split bars nor
progress lines.

**Decision.**

1. **Project's work formula, with its task types** (`task_types.h`). Per
   assignment Work = Duration × Units, and what a change recalculates is
   Project's table: Fixed Units — units → duration, duration → work, work
   → duration; Fixed Work — units → duration, duration → units, work →
   duration; Fixed Duration — units → work, duration → work, work → units
   (`Task::type`, MSPDI `Type` 0/1/2; a summary is written Fixed
   Duration). **Effort driven** (`Task::effortDriven`, always on for Fixed
   Work, MSPDI `EffortDriven`): resources added to or removed from a task
   that already has work assignments share its work by units — a Fixed
   Units or Fixed Work task gets shorter or longer, a Fixed Duration
   task's units change; the first resources assigned take the work typed
   on the task (`Task::unassignedWork`) or duration × units. An
   assignment's work is an input (`Assignment::workInput`) or follows the
   duration (`kWorkFollowsDuration`, what every assignment did before M83
   and keeps until a rule sets its work, so old plans schedule as before);
   one whose units or work is typed apart on a Fixed Units or Fixed Work
   task works a shorter span (`workSpan`) and the task's duration is its
   longest assignment. Units stay whole percents; on Fixed Duration and
   Fixed Work tasks the work is the truth (units its rounded share), and
   usage, leveling and costs spread the exact work. Project Information
   holds Project's defaults for new tasks (`DefaultTaskType`,
   `NewTasksEffortDriven`; Fixed Units, not effort driven, as Project
   2010+). Material and cost resources take no part.
2. **Custom fields are Project's** (`custom_fields.h`,
   `custom_formula.cpp`). The 120 task fields Text1–30, Number1–20,
   Date1–10, Flag1–20, Cost1–10, Duration1–10, Start1–10 and Finish1–10
   under Project 2019's FieldIDs; values per task (`Task::custom`, in
   MSPDI's spelling); definitions (`Project::customFields`): a new name
   (alias), a lookup table (value, description; optionally the only values
   allowed) and a formula in Project's language — `[Field]` references
   (`[Duration]` in minutes, dates as days since 30 Dec 1899, other custom
   fields by name or alias), VBA operators and precedence, `IIf`,
   `Switch`, `Choose`, text, math and date functions, `ProjDateDiff`,
   `ProjDateAdd`, `ProjDateSub`, `ProjDurConv`, `ProjDateValue`,
   `ProjDurValue`, the `pj…` constants; a formula that fails shows
   `#ERROR` and circular references stop at depth 8. As in Project an
   unset number, cost, flag or duration is 0 (a typed 0 is stored as
   unset), text is empty and a date NA. The fields are columns (the
   Custom Fields table shows the fields in use under their new names),
   edited in the sheet and in Task Information's Custom Fields page,
   filtered (equals, not equals, greater, less, contains, is set, is not
   set) and sorted (keeping the outline). **In MSPDI every definition and
   value is read into the model and kept as written**
   (`mspdiExtendedAttributes`, `mspdiCustom`): replayed byte for byte
   while the model still says it, written from the model once changed (a
   definition keeps Project's Guid, SecondaryPID and the rest in the
   schema's order), dropped once cleared, added after the kept ones when
   new; a resource's custom field and a FieldID QindaPlan does not know
   travel untouched; a formula QindaPlan cannot evaluate keeps Project's
   value.
3. **Elapsed durations and lags run on the wall clock**
   (`Task::durationElapsed`, `Link::lagElapsed`; typed `3ed`, `2eh`, `1ew`,
   `1emo`; MSPDI `DurationFormat` and `LagFormat` 4, 6, 8, 10, 12, +32
   when estimated). An elapsed task's start is not moved to working time
   and its work runs around the clock at its units.
4. **Split tasks** (`Task::splits`; `tracking.h` Split Task, Remove
   Splits): after `at` working minutes the work stops for `gap` working
   minutes of the task's calendar, so a split moves with its task; the
   scheduler's length is duration + gaps; usage, overallocation, costs and
   the printed Gantt leave the gaps out. MSPDI has no split element: the
   reader derives the splits from the stretches with no work but with
   working time between an assignment's TimephasedData periods with work —
   actual (Type 2) and remaining (Type 1), so Project's Stop/Resume reads
   as a split — or a placeholder assignment's (ResourceUID −65535) for a
   task without resources; the writer replays Project's own periods while
   the assignment's stamp holds and they still split its work where the
   task does, and otherwise writes one Type 1 period per segment with its
   share of the work and an empty one per gap (a placeholder assignment
   for a task without resources).
5. **Recurring tasks are Project's recurring summary tasks**
   (`recurring_tasks.h`). Insert ▸ Recurring Task makes a summary flagged
   recurring (MSPDI `Recurring`) whose subtasks are the occurrences, each
   Start No Earlier Than its date at the pattern's time: daily (every N
   days or working days), weekly on days, monthly or yearly by day or by
   position, through a date or for N occurrences (at most 999). The
   pattern is kept in the `.qplan` so Recurring Task Information can make
   the occurrences again (refused once one has progress); Project's XML
   carries no pattern, so a recurring task read from it keeps its
   occurrences and its flag.
6. **Actuals typed, the progress line, Reschedule Uncompleted Work**
   (`tracking.h`, `plan_field_work.cpp`). Act. Work is typed (it sets %
   complete) and Act. Cost too when the project's actual costs are not
   always calculated (`EditableActualCosts`, MSPDI, Project Information):
   the cost is then the actual typed plus the remaining calculated. The
   **progress line** (View ▸ Progress Lines; on the printed Gantt) joins
   at the status date each in-progress or should-have-started task's
   progress point — its start plus its actual duration — so it bends left
   where work is behind. **Reschedule Uncompleted Work** to start after a
   date (Project ▸ Update Project) splits an in-progress task where its
   actual duration ends and resumes it at the date (Project's Stop and
   Resume) and gives a task that should have started and has not Start No
   Earlier Than the date.
7. **Excel and CSV task import** (`plan_import.h`, `plan_import_xlsx.h`):
   Project's Import Wizard for tasks. The first sheet of an `.xlsx`
   (through calc_io; a date-formatted cell reads as an ISO date-time) or a
   CSV (RFC 4180; the separator sniffed; UTF-8, else Latin-1); each column
   mapped onto a task field — guessed from Project's and QindaPlan's column
   names, the field ids and the custom fields' new names, changed per
   column in the dialog; the rows appended as one undo step, every cell
   read exactly as if typed (a refused cell is a warning naming the row
   and the field, and the import goes on); the outline from an Outline
   Level or WBS column; predecessors by the source's IDs, translated. The
   sheet exports (CSV, Excel) title custom fields by their new names, so a
   sheet exported here imports back.
8. **Change Working Time makes recurring exceptions and work weeks**
   (`calendar_edit.h`): add, change and remove. The MSPDI elements stay
   the truth (D-088): an edit writes Project's own `<Exception>` /
   `<WorkWeek>` element and derives the model again, so a `.qplan` and an
   MSPDI export carry it with no new key, and a kind QindaPlan cannot
   expand still travels untouched.
9. **Commands and file.** New persistent ids, never renamed or reused,
   each in the menu tree and on the ribbon (rule 5):
   `planTaskType{FixedUnits,FixedDuration,FixedWork}Action` (a radio
   group), `planEffortDrivenAction`, `planSplitTaskAction`,
   `planRemoveSplitsAction`, `planInsertRecurringAction`,
   `planRecurringInfoAction`, `planCustomFieldsAction`,
   `planRescheduleWorkAction`, `planTableCustomAction`,
   `planFilterCustomAction`, `planSortCustomAction`,
   `planShowProgressLinesAction`, `planImportTasksAction`. Task
   Information grows Resources (units and work per assignment), Advanced
   (task type, effort driven) and Custom Fields pages. The `.qplan` stays
   version 1 with new keys (task `type`, `effortDriven`, `unassignedWork`,
   `durationElapsed`, `splits`, `recurring`, `recurrence`, `custom`,
   `actualCost`; link `lagElapsed`; assignment `work`, `workSpan`; project
   `defaultTaskType`, `newTasksEffortDriven`, `editableActualCosts`,
   `customFields`); what an M63–M82 file kept verbatim of these (task
   Type, EffortDriven, Recurring, custom values and definitions, the
   project's defaults) joins the model on load (`adoptM83Elements`), each
   element written once.

**Consequences.** Typing work, units or duration, and adding or removing
resources, change a task as they do in Project, and a Project file's
assignment work, task types, custom fields, elapsed durations, splits and
recurring tasks read, schedule and go back as Project wrote them. Behaviour
changed by design: Work is typed (a task without resources keeps it); an
elapsed duration is scheduled instead of warned about; the filter list has
Custom Field…; an assignment whose work is exactly its units over its task
keeps following the duration. Not done, ranked in office-parity.md: groups
and highlight filters (no group-header rows in QindaTK's GanttView and
EditableGrid), earned value and interim plans, editing assignments in Task
Usage, custom fields of resources (kept, not shown), fractional units below
1 %, contours (kept), the nth weekday or weekend day of a month in
recurring exceptions. QindaTK gaps, reported and not worked around in the
toolkit: GanttView draws no split bars (the window shows a split task as one
bar; the printout and PDF draw the gaps) and no progress lines (printout
only), besides D-088's slack bars, deadline markers, bar styles and second
baseline lane. Microsoft Project is not available here: the fixtures are
hand-built in Project's shape, the output is checked structurally (no MSPDI
XSD ships through Portage), and the owner's check in Project is the manual
gate (`docs/verification.md`).

## D-091: QindaCalc and QindaShow everyday polish

**Date:** 2026-10-09 · **Status:** accepted (owner request: the everyday
parts of Excel and PowerPoint that QindaCalc and QindaShow still lacked;
M82, closes what D-076, D-084 and D-087 left open in these areas)

**Context.** Text in QindaCalc stopped at its cell's edge where Excel lets
it run on over empty neighbours, on screen and on paper; View had Freeze
Panes but no Split, New Window or Custom Views (D-087). In a PowerPoint deck
QindaShow's New Slide made a slide with no layout, Browse for Themes took a
template's theme but not its masters and layouts, and Reset Slide and Reuse
Slides were missing (D-084). A combo chart's Edit Data reached its first
plot only, multi-level categories became one level and a kind change lost
per-point colours and data labels (D-076).

**Decision.**

1. **Excel's text overflow, one set of rules for screen and paper**
   (`apps/qindacalc/src/calc_text_overflow.h`). Left-aligned and General
   text runs on to the right over empty cells, right-aligned text to the
   left, centred text both ways; it stops at the first cell holding a value
   or a formula (one showing nothing too) and at a merged range, and passes
   hidden columns; a neighbour's background fill does not stop it. Wrapped
   text, Excel's Fill alignment (now read and written as
   `horizontal="fill"`), a merged cell's text, numbers, booleans and errors
   never spill; a number too wide shows `####`, a General number first gives
   up decimals, then turns scientific. No grid line is drawn under text that
   runs on. The grid paints it per pane (`spreadsheet_item_cells.cpp`; text
   in frozen lines is cut at the freeze, a scrolled pane's text comes from
   its own cells) and the printer per page segment (`calc_print_cells.cpp`;
   print titles apart, sources inside the print area).
2. **View ▸ Split** (`spreadsheet_item_panes.cpp`): four panes at the active
   cell's corner (the middle of the view at A1), each pair scrolling on its
   own with its own scroll bars, the bars dragged, a double click or a drop
   at the edge taking one away. Split is the window's view state kept per
   sheet, never an undo step; Split and Freeze Panes take each other's
   place, as in Excel.
3. **View ▸ New Window** opens a second window on the workbook, Excel's
   "Book:2" (`CalcViewWindows.qml`): any visible worksheet, its own
   selection, scroll, zoom and Split, repainting with every change made in
   the document window, closed with it. AGENTS.md rule 1 (ADR-0110) gives a
   document one document window, so this one **views**: it has no menus,
   no editor and changes nothing (`SpreadsheetItem::readOnly`, `viewSheet`).
   It is sized once before it is shown (ADR-0117). **Arrange All is not
   offered**: where windows go is the desktop's — QindaQt's containers
   arrange them; an app cannot place windows on Wayland.
4. **View ▸ Custom Views** (`libs/calc_engine/src/custom_view.h`,
   `libs/calc_io/src/xlsx_views.h`, `CustomViewsDialog.qml`): Add names the
   workbook as it is — on every sheet the zoom, frozen panes or Split, the
   first cell shown in each pane, the selection and whether the sheet is
   hidden, and as chosen its hidden rows and columns with the filter and
   its print settings — replacing a view of the same name; Show puts it back
   and goes to its sheet; Delete removes it. Each is one undo step and the
   views ride the recovery payload. They are written where Excel keeps them:
   `<customWorkbookViews>` after `calcPr` (before `pivotCaches`), each
   worksheet's `<customSheetViews>` before `mergeCells`, and the hidden
   `Z_<GUID>_.wvu.Rows/.Cols/.PrintArea/.PrintTitles/.FilterData` names —
   read into the model, not left among the workbook's names. Rows and
   columns inserted or deleted move a view's hidden lines, print area,
   titles, breaks and cells. As in Excel, Custom Views is off in a workbook
   with a table. Before M82 the sheet reader also took a custom view's pane
   for the sheet's own freeze; it now reads only `<sheetViews>`.
5. **New Slide on the deck's own layouts** (`libs/show_model/src/pptx_slides.h`,
   `ShowSlideLayouts`, `LayoutGallery.qml`, `ReuseSlidesDialog.qml`). New
   Slide offers the deck's masters and layouts by name (the ribbon's split
   button, Home ▸ Layout, the Slide menu) and as thumbnails in the Slide
   panel's gallery, and picks PowerPoint's default (Title and Content after
   a title slide, else the current slide's layout). The new slide's
   placeholders are the layout's, empty, without a position or look of
   their own — they inherit, and follow later changes to the layout — and
   show PowerPoint's prompts ("Click to add title") until typed into, in
   the layout's look; the date, footer and slide number come along when the
   slide before shows them. Layout moves the current slide onto another
   layout (placeholders matched by index, then type), Reset Slide puts its
   placeholders back to the layout's place and format, keeping their text,
   Duplicate Slide copies it with its own part and creation id, and Reuse
   Slides inserts slides of another `.pptx`, keeping their master, layouts
   and theme ("Keep source formatting") or taking this deck's layout of the
   same name, else type. Each is one undo step, made the way D-084's design
   changes are: in the written package (`p:sldLayout` relationships,
   `sldMasterId`/`sldLayoutId`/`sldId` values PowerPoint accepts), then read
   back. A deck without layouts keeps QindaShow's six slide kinds.
6. **Browse for Themes takes a template's masters and layouts**
   (`withTemplateDesign`): a `.potx`/`.pptx` brings its masters, layouts and
   themes; Apply to All or to the selected slides moves them onto the
   template's layout of the same name, else type, else its first content
   layout; masters no slide uses any more go, unless preserved. A `.thmx`
   still brings its theme only.
7. **Charts as PowerPoint makes them** (`show_chart.h`, `chart_edit.h`,
   `pptx_write_chart_series.cpp`). Every plot of a chart is read (a combo
   chart's columns and line), each series with its `c:idx` and plot, and
   multi-level categories with their outer levels. Edit Data reaches every
   plot: series are matched to the file's by `c:idx`, an added series joins
   the plot of the series before it, and a combo chart offers a kind per
   plot (the kinds with axes). Multi-level categories keep their groups —
   written as `c:multiLvlStrRef` and as the workbook's outer columns — and
   a point's own colour and data label follow its category through inserts
   and deletes. A kind change keeps per-point colours (`c:dPt`) and data
   labels (`c:dLbls`, `c:dLbl`), dropping only a label position the new
   kind cannot take (PowerPoint repairs a deck that keeps one). The
   renderer draws a combo's plots together on one value axis.
8. **Commands.** New stable ids, each on its menu and the ribbon
   (`standard_actions.h` and app-scoped): `calcViewSplitAction`,
   `calcViewNewWindowAction`, `calcCustomViewsAction`;
   `showResetSlideAction`, `showReuseSlidesAction`, and the layout entries
   `showNewSlideLayout_<n>` / `showSlideLayout_<n>`, ids by position in the
   deck's layout list, re-labelled when the layouts change (as Open Recent's
   are), entries past the end hidden and disabled.
9. **QindaTK gaps, reported and not worked around in the toolkit**:
   `Tk.Ribbon` goes back to its first tab whenever its `tabs` list changes
   (its `ensureCurrent` compares the new tabs with a stale `visibleTabs`;
   QindaShow puts the tab back itself, `ShowWindow.qml`, and changes the
   layout menus' id lists only when their length does); toolkit menus show
   icons but no pictures, so the layout thumbnails live in the Slide panel's
   gallery and the ribbon and menus list the layouts by name.

**Consequences.** A workbook's text looks as it does in Excel, on paper
too, and its Custom Views survive QindaCalc; a PowerPoint deck grows with
its own layouts, takes a template's masters, and its combo and grouped
charts survive an edit. Behaviour changes: booleans and errors are centred
under General alignment (Excel's default); text in frozen lines no longer
runs past the freeze; a chart model compares by content (where a series or
category came from is the writer's bookkeeping, not part of it). Limits:
the second window views and does not edit; Arrange All, View Side by Side
and Synchronous Scrolling are not offered; a view's split position is kept
in twips at 96 dpi from the cell area's edge, as LibreOffice reads Excel's
(Excel itself was not available to confirm it); a view's printer-settings
part is not kept (its paper, orientation and scale are); Show puts back the
sheet's state without regard to sheet protection; the grid zooms 50–300 %
while views keep Excel's 10–400 %; a combo's secondary axis is drawn on the
primary one; Edit Data shows the leaf level of multi-level categories (the
outer levels follow their rows but are not edited there). Microsoft Excel
and PowerPoint are not available here: written packages are checked
against the ECMA-376 schemas and LibreOffice; the owner's checks are in
`docs/verification.md`.

## D-090: QindaMail: rules, categories, flags, search folders, automatic replies

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart; M81, builds on D-042, D-044, D-072 and D-085;
details in [mail.md](mail.md#organizing-mail-m81))

**Context.** QindaMail read, wrote and filed mail but lacked what Outlook
users do with it every day: Rules and Alerts, color categories, follow-up
flags with dates, search folders and automatic replies. Four facts shaped
the answer. QindaMail reads every account's mail over IMAP or POP3 —
Microsoft 365 and Exchange too — so a rule, a category or a flag starts
from an IMAP record, and the Exchange side has to find the same message by
its Internet message id. QindaTK's `ImapMailProvider` tracks only `\Seen`
and `\Flagged`, has no keywords, no header fetch and no `UID COPY`, its
`SmtpMailProvider` cannot send prepared bytes, and there is no ManageSieve
client — and QindaTK is installed through Portage and not this milestone's
to change. Rules that forward or delete must never fire on old mail. And
the user's own Sieve script, server category list and server rules belong
to them.

**Decision.**

1. **Rules are client-side, Outlook's, and pure.** `office_mail` holds the
   conditions (`mail_criteria.h`: from, sent to, sent only to me, my name
   in To / To or Cc, subject, body, subject or body, header, attachment,
   importance, size, received dates, account, category) and the rules
   (`mail_rules.h`): ordered, on or off, conditions all matching and no
   exception (the same conditions) matching, actions move, copy, delete,
   delete permanently, mark read, flag, clear flag, assign / clear
   categories, set importance, forward, redirect, desktop alert, stop. The
   engine returns a `RulePlan` with Outlook's precedence (the first move
   wins and later moves become copies; delete beats a move; deleting
   permanently beats both; stop ends the list); the app's `MailOrganizer`
   carries it out in a fixed order (tags, read, forwards, redirects,
   alerts, copies, then the move or delete) through the paths a user's own
   action takes. Rules run **on arrival** for what an INBOX sync or a
   POP3 download added — only once that mailbox has a baseline, so the
   first download and a UIDVALIDITY reset never trigger them — and on
   demand (**Run Rules Now**: chosen rules, turned-off ones too, a folder
   and its subfolders, all / read / unread). **Create Rule** starts from
   the selected message. Rules import and export as JSON
   (`qindaoffice.mail.rules/1`; imported rules get new ids and come in
   off when they name an unknown folder or have a problem). Exchange and
   Microsoft 365 server rules are listed read-only with a note.
2. **What the toolkit lacks is done app-side, over the toolkit's own
   protocol pieces.** `ImapExtras` (keywords, `UID STORE ±FLAGS`,
   `BODY.PEEK[HEADER]`, `UID COPY`) runs on QindaTK's exported
   `Protocol::Channel` / `Imap::Session` on a worker; `SmtpRedirector`
   sends a redirect's prepared bytes — the original message with a
   `Resent-*` block (RFC 5322 §3.6.6) — and a redirect waits in the Outbox
   like any message; forwards go through `MailService.send` with the
   composer's address checks; a desktop alert is a freedesktop
   notification with `suppress-sound`. All run through
   `AccountRuntime::run` (keyring or OAuth, one retry); everything but a
   redirect's send passes `affectsStatus = false`, so an optional feature
   a server lacks never marks the account broken.
3. **Categories are named, coloured and per mailbox.** The master list is
   the server's for Microsoft 365 (Graph `masterCategories`, new names
   added there) and Exchange (EWS `CategoryList`, read-only), and one local
   list (Outlook's six to start) for every other account and this
   computer; Outlook's 25 preset colours map both ways. Messages, events,
   tasks and contacts take categories; the list filters by one, search
   takes `category:`. IMAP keeps them as keywords with an exact,
   reversible encoding (spaces as `_`, everything an RFC 3501 atom cannot
   hold in modified-UTF-7 `&…-` runs, `$`-keywords never categories) when
   PERMANENTFLAGS allow new keywords, else they stay local and the user is
   told once. Exchange and Microsoft 365 messages and their Graph / EWS
   events get them through `ExchangeMailbox` (`mail_exchange`), found by
   Internet message id or event id, with `tagsPending` / `categoriesPending`
   holding a change until the server has it and a sync not overwriting it.
4. **Follow-up flags keep Outlook's dates.** Today, Tomorrow, This Week,
   Next Week, No Date, Custom, Mark Complete, Clear Flag with Outlook's
   start and due dates (`follow_up.h`); IMAP carries the state as
   `\Flagged`, Graph and EWS the dates and the completion too. Flagged
   mail is on the task board (`mailflag:` cards; Done completes the flag,
   deleting the card clears it).
5. **Search folders are saved criteria evaluated live** over the store
   (`search_folders.h`): Outlook's presets and a custom folder from the rule
   conditions plus flagged, unread and older-than, over all accounts or one,
   under Search Folders in the folder tree; never Trash, Junk, Drafts or
   the Outbox.
6. **Automatic replies use what the server has, or say plainly that it
   cannot.** Microsoft 365: Graph `mailboxSettings` (a new OAuth resource
   `mailbox`, `MailboxSettings.ReadWrite Mail.ReadWrite`; an
   `AADSTS65001` consent gap on a secondary resource keeps the refresh
   token and asks for a new sign-in only for that feature). Exchange:
   EWS `Get/SetUserOofSettings`. IMAP: a Sieve `vacation` over ManageSieve
   (RFC 5804, `office_mail`'s own client; PLAIN, LOGIN, XOAUTH2,
   OAUTHBEARER; CHECKSCRIPT before PUTSCRIPT) in a marked block that is
   QindaMail's alone — the user's script is restored byte for byte when
   the reply goes off, a vacation another program wrote is left alone,
   and a script QindaMail had to create is removed again. POP3 and the
   rest: not available, with the reason.
7. **Conversations** (time remained): Clean Up Conversation (quoted, read,
   unflagged, uncategorised messages to Trash) and Ignore Conversation
   (now and on arrival).
8. **Twenty new command ids, none renamed or reused**, in the menu tree
   (Message ▸ Categorize / Follow Up / Rules, Clean Up, Ignore; a Folder
   menu) and on the ribbon (Home ▸ Tags, Delete and Move; a Folder tab;
   Accounts ▸ Out of office; People ▸ Manage). Outlook's Ctrl+Shift+G and
   Ctrl+Delete are kept; its Ctrl+Shift+P is the suite's Print Preview, so
   New Search Folder has no shortcut. State lives in `organizer.json`
   beside `view.json` (schema `qindaoffice.mail.organizer/1`, unknown keys
   kept, bounded: 512 rules, 256 categories per list, 100 search folders,
   1000 ignored conversations).

**Consequences.** The everyday Outlook habits work in QindaMail against
the user's own servers, tested only against local fakes (IMAP, SMTP,
ManageSieve, Graph, EWS). Not done: Quick Steps; editing server rules;
categories on CalDAV events and tasks (QindaTK's VEVENT/VTODO mapping has
no `CATEGORIES`) and on POP3 mail (local only); one Sieve reply for
everyone (no inside/outside split, no contacts-only audience); EWS's
category list is read-only here; Graph and EWS tags come back for the last
30 days of the inbox, IMAP keywords for at most 5 000 records per mailbox;
a message found twice by Internet message id gets the first match. A
Microsoft 365 account signed in before M81 needs one new sign-in for
automatic replies and Outlook-side tags. QindaTK gaps, reported and not
worked around in the toolkit: `ImapMailProvider` has no keywords, header
fetch or `UID COPY`; `SmtpMailProvider` cannot send prepared bytes (nor
Reply-To or Importance); no ManageSieve client; no `CATEGORIES` in the
VEVENT/VTODO mapping; `ImapFolders::validFlag` is narrower than RFC 3501's
atom; `decodeMailboxName` refuses runs that encode ASCII; no freedesktop
notification helper; `Tk.TaskBoard` cards have no categories or extra
fields; a checkable `Tk.MenuItem` hides its icon (no colour swatch in the
Categorize menu); `LocalProductivityStore::upsert` has no bulk call.

## D-089: QindaBase: Access's queries, forms and reports

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart, with nothing missing "that somebody would need";
M80, builds on D-049 and D-074; the survey and ranked list are in
[office-parity.md](plans/office-parity.md#qindabase-against-microsoft-access-survey-of-2026-10-09-m80))

**Context.** QindaBase had Access's tables, relationships, select / update /
delete / append queries, single-record forms, grouped reports and the Access
import, but not the everyday parts an Access user reaches for next: field
and record validation rules, input masks, crosstab and make-table queries,
declared parameters, an SQL view in Access's own dialect, combo boxes for
lookups, subforms, command buttons, macros, reports with more than one group
level, mailing labels — and its report totals were double-precision sums in
QindaTK. Writing `.accdb` is not possible with open-source tools.

**Decision.**

1. **Rules are the database's, not the window's** (`base_rules.h`). A
   field's Validation Rule is Access criteria with the field as its implicit
   left side ("> 0", "Between 1 And 5", "<= Date()"), compiled by the query
   compiler (literals converted by the field, quoted); the record's rule is
   an expression over the record's fields ("[ends] >= [starts]"). Both are
   enforced by SQLite triggers QindaBase derives from the design (`BEFORE
   INSERT` / `BEFORE UPDATE OF` the field, `RAISE(ABORT, <validation
   text>)`) — triggers, not CHECK constraints, because a rule may call
   Date() — so every writer of the file meets them. A Null passes, as in
   Access. The triggers (named `qbv:<table>:<field>:i|u`) are listed apart
   from the table's own triggers and recreated by every plan that rebuilds
   or renames the table; a plan adding or changing a rule is refused while
   records break it, with the count (`SchemaPlan::refusals`); Table Design ▸
   Test Validation Rules counts the saved table's records against every
   rule. Rules, texts and masks live in three new `qb_fields` columns an
   older file gains by `ALTER TABLE … ADD COLUMN` in its first such plan; the
   row with an empty field name holds the record rule.
2. **Input masks shape what people type** (`base_input_mask.h`): Access's
   three-section syntax (the mask; `0` stores the literals; the
   placeholder), its slot characters, `>`/`<`, `!`, `\x`, "text" and
   Password, with the Input Mask Wizard's presets. They apply where people
   type — datasheet cells, forms, paste — never to imports or action
   queries, and accept the text with or without its literals; a value
   stored without them is shown through the mask.
3. **New query kinds.** A crosstab (`base_query_crosstab.cpp`) is plain
   SQLite: one column per heading value, each `CASE WHEN max(heading = v)
   THEN total(CASE WHEN heading = v THEN value END) END` (an empty cell
   stays empty, Count too); headings are the distinct values of the rows
   the criteria (and the parameter values) select, or the fixed Column
   Headings. A make-table query (`base_query_maketable.cpp`) is a schema
   plan — previewed, backed up when it replaces a table, one undo step —
   whose new table takes the query's output types, so money stays
   Currency; it may not replace a table it reads or one on the one side of
   a relationship. Query Parameters declares prompts with their types,
   asked first and in order (a declared type is never re-derived). Top n
   percent and Unique Values join the header.
4. **The SQL view speaks Access SQL both ways** (`base_access_sql.h`). A
   design prints as the statement Access shows (PARAMETERS, TRANSFORM …
   PIVOT … IN, SELECT … INTO, INSERT INTO … SELECT, UPDATE … SET, DELETE,
   TOP n PERCENT, bracketed names); edited text parses back into the grid
   when the grid can hold it — WHERE and HAVING split into per-column
   criteria rows (a row ANDs its cells, rows are ORed), sorts onto their
   columns or hidden ones. What the grid cannot hold (UNION, subqueries,
   joins over several fields, INSERT … VALUES, an OR inside an AND) is
   refused with the reason, and Keep as SQLite SQL stores the text as a
   hand-written query. Text is never evaluated in the parser; the compiler
   quotes every literal as before.
5. **Macros without VBA** (`base_macro.h`): a macro is a saved object (kind
   `macro`) of Access's everyday actions — OpenForm (with a where condition
   and add mode), OpenReport (preview or print), OpenQuery, OpenTable,
   ApplyFilter, ShowAllRecords, GoToRecord, SaveRecord, Requery,
   FindRecord, CloseWindow, MessageBox, RunMacro, StopMacro. The engine
   checks a macro against the database (objects exist, where conditions
   compile); the window runs it (`MacroRunner.qml`) through its own
   commands, so an action query still shows its count first and a report
   still asks for its parameters; a failing step stops the macro and says
   which. Where conditions are Access expressions compiled with the table's
   fields; an unknown `[name]` is an error, never a prompt. RunSQL, SetValue
   and the VBA bridge actions are left out on purpose: data changes go
   through saved queries, which preview and undo.
6. **Forms: lookups, subforms and buttons beside QindaTK's FormDesigner**
   (`base_form_controls.h`). The toolkit designer draws text fields and
   check boxes only, so lookup fields leave its mirror and show above it as
   combo boxes (or list boxes) of the related records — a choice on a saved
   record is one undo step, on a new one it is saved with the record; saved
   designs drop those fields when they open. A subform is one relationship
   whose parent is the form's table, shown under the record as an editable
   datasheet (`DatasheetModel::openLinked`: the link column hidden and set
   on new records). A command button runs a named macro or one embedded
   action. Controls are kept in the form's definition and saved as one undo
   step.
7. **Reports are evaluated by the engine** (`base_report.h`). The engine
   reads the report's records once (a table, or a saved select or crosstab
   query with its parameters), then filters, sorts and groups them and
   totals every group with exact money — currency sums and extremes in
   integer minor units, averages rounded half away from zero — into bands
   mapped one for one onto QindaTK's `LocalReport::Band`s and laid out by
   the toolkit's own `documentJson`, so pages, page bands, preview, print
   and PDF are unchanged while every printed total is the engine's (QindaTK
   asks hosts needing exact money for their own backend). Group, Sort and
   Total edits the design document directly: three group levels (the
   toolkit design's limit) with their totals, four sort keys, the report's
   totals — one design step each. The report's paper and orientation are
   set before printing starts (the first page used to come out on the
   printer's default paper).
8. **Mailing labels** (`base_labels.h`, `label_sheet.h`): a label report is
   a report object with `"type": "labels"`: the source, an Avery product
   (21 US Letter and A4 sheets with Word's published geometry), lines as
   Access expressions (the Label Wizard writes them as `{field}` prototype
   lines), sort, labels already used and copies. Empty lines close up.
   One painter draws the sheets for the window, the printer and PDF, in
   full-page mode from the paper's edge.
9. **Access interchange is export plus import.** `.accdb` cannot be written
   with open-source tools (mdb-tools reads only; Jackcess needs Java), so
   records go to Access as Excel, CSV and — new — Access's own XML
   (`base_xml_export.h`: the `<dataroot>` data file and its schema with
   Access's `od:` annotations — jet types, required fields, AutoNumber, the
   primary key and indexes), which Access's External Data ▸ XML File
   imports with structure; Access databases come in through the mdb-tools
   import (D-074).
10. **Commands** (rule 5): fifteen new ids — `baseNewMacroAction`,
    `baseLabelsWizardAction`, `baseExportXmlAction`,
    `baseDesignTestRulesAction`, `baseQueryParametersAction`,
    `baseQueryTypeCrosstabAction`, `baseQueryTypeMakeTableAction`,
    `baseFormAddSubformAction`, `baseFormAddButtonAction`,
    `baseReportGroupSortAction` and five Macro Design commands
    (`baseMacroRunAction`, `baseMacroAddActionAction`,
    `baseMacroDeleteActionAction`, `baseMacroMoveUpAction`,
    `baseMacroMoveDownAction`), each in the menu tree and on the ribbon,
    with a contextual Macro Design tab.

**Consequences.** A `.qbase` holds Access's rules for every SQLite tool that
opens it; the triggers are part of the file. Report totals are exact to the
cent for any amount; the ReportDesigner and the snapshot still feed the
design, the engine the pages. Forms show lookups above the toolkit
designer's own header (its title and mode buttons), because the designer
cannot host other controls — a QindaTK gap (combo, list, subform, button and
tab-page controls in `FormDesigner`), as are group intervals and more than
three group levels in the report design. Macros have no conditions, events
or data macros yet; the ranked list in office-parity.md orders what is left.

## D-087: QindaCalc: what-if, data tools, sheet printing, kept rules

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart, with real interchange; M78, builds on D-034,
D-037, D-069 and D-075)

**Context.** Opening the owner's workbooks reported "skipped N unmappable
rule(s)": the reader turned every conditional format it could not model —
colour scales, icon sets, Top 10, above average, duplicates, the text and
date rules, a cellIs rule whose operand was text or a cell, and Excel
2010's x14 rules — into nothing, and a save then lost them; validations
with an operator other than between, a date, time or custom type, or a
Warning / Information alert went the same way. A multi-range rule was
cloned per range, so its formulas and statistics were wrong. Printing was
the used range scaled to the page width, ignoring margins, paper, scaling,
breaks, titles, headers and footers; only orientation and fit-to survived a
save (print options, margins, header/footer and breaks were carried from
the source, never editable). QindaCalc had no Goal Seek, scenarios, data
tables, Text to Columns, Remove Duplicates, Flash Fill or Consolidate.

**Decision.**

1. **No rule is lost** (`sheet_rules.h` `KeptRule`, `xlsx_rules.h`). Every
   kind of conditional format Excel writes is modelled
   (`CondFormatRule::Op`: cellIs with number or formula operands, the four
   text rules, blanks, errors, Top 10 / bottom / percent, above or below
   average with standard deviations, duplicates and uniques, dates
   occurring, formulas, two- and three-colour scales, Excel 2007 and 2010
   data bars — the x14 twin merged by its {GUID} —, every icon set
   including x14's), over its whole sqref (statistics over every range,
   formulas anchored at the first range's top-left). Every validation type
   and operator is modelled, with formula operands, Warning and
   Information alerts, input messages, Ignore blank, the in-cell dropdown
   and x14 validations. What the model still cannot hold — a custom icon
   per threshold, an x14 rule with a cross-sheet formula or an inline dxf,
   a `pivot="1"` block, a formula the parser cannot read, an attribute the
   model lacks — is kept as the exact text Excel wrote (sliced from the
   decoded part), moved with its sqref, written back byte for byte, and
   listed read-only in the Rules Manager with the reason; the open
   warnings say how many each sheet keeps. Priorities and dxfIds stay as
   read while they still describe the rules; the source's dxf table is
   written first, unchanged (which also keeps carried PivotTable formats
   pointing at their dxfs), new formats after it. Rule formulas follow
   inserted and deleted rows and columns like cell formulas.
2. **The rules are edited as Excel edits them.** Home ▸ Conditional
   Formatting: Data Bars, Color Scales and Icon Sets applied at once with
   Excel's first gallery choice; Top 10 Items, Above Average and Duplicate
   Values into New Formatting Rule (`CondFormatRuleDialog.qml`: the six
   rule types with every threshold, colour, bar and icon setting and the
   format); Clear Rules from the selection (rules re-anchored, formulas
   shifted) or the sheet; the Rules Manager (move, edit, delete — one undo
   step each). The grid and the printer draw Excel's bars (negative values
   from the axis, solid or gradient, borders) and icons as vector shapes in
   Excel's colours (`calc_cell_look.cpp`: document content, D-004). Data ▸
   Data Validation has Excel's three tabs; a Stop alert refuses, Warning
   and Information let the value in and ask (No / Cancel takes it back);
   Circle Invalid Data rings up to 255 invalid cells and follows edits.
3. **Printing is Excel's** (`page_layout.h`, `header_footer.h`,
   `calc_print.cpp`). `Sheet::PageSetup` holds all of Page Setup — paper,
   orientation, Adjust to / Fit to, first page number, page order, margins,
   centring, gridlines, headings, black and white, draft, errors as,
   odd / even / first headers and footers, Scale with document, Align with
   margins, manual breaks, several print areas — and the print titles and
   areas stay the `_xlnm` names. One pagination serves Print, Print
   Preview, Export PDF and View ▸ Page Break Preview (print area outlined,
   the rest greyed, manual breaks solid and automatic ones dashed, "Page N"
   over each page): print titles repeated, Fit to as the largest whole
   percent that fits, manual breaks ignored under Fit to as in Excel,
   hidden rows and columns skipped. The renderer draws the cells' look,
   conditional formats, pictures, headings, gridlines and the header and
   footer codes (&P, &N, &D, &T, &F, &Z, &A, fonts, sizes, colours) on the
   sheet's paper (office_quick's print job takes the document's page
   layout before painting starts). Read and written as Excel writes
   `pageSetup`, `pageMargins`, `printOptions`, `headerFooter`,
   `rowBreaks`/`colBreaks` and sheetPr `fitToPage`; only the printer
   settings link, DPI and copies come from the source. The Page Layout tab
   and Page Setup dialog (four tabs) edit it, one undo step each.
4. **What-if analysis** (`goal_seek.h`, `scenario.h`, `data_table.h`). Goal
   Seek with Excel's 100 iterations and 0.001 (secant steps, bracketing and
   bisection, the closest value kept; Excel's refusals); its status dialog
   keeps the value as one undo step or puts the workbook back. Scenario
   Manager: add, edit, delete, show, and the Scenario Summary sheet
   (Excel's layout, the changing cells' own content given back), written
   as `<scenarios>`. Data tables, one- and two-variable, worked out after
   every recalculation by substituting each input (the input cell's own
   content restored exactly), shown as `{=TABLE(r,c)}`, edited only as a
   whole (Excel's refusals, structural edits through one refused), read and
   written as `<f t="dataTable" ref dt2D dtr r1 r2>` with every result's
   value.
5. **Data tools** (`text_to_columns.h`, `flash_fill.h`, `data_tools.h`):
   Text to Columns (delimited or fixed width with Excel's guessed breaks,
   qualifiers, consecutive delimiters, column formats General / Text / six
   date orders / skip, Advanced separators; Excel's overwrite question);
   Remove Duplicates by chosen columns (values compared as Excel does, the
   kept rows moving up inside the range, Excel's report); Flash Fill
   (Ctrl+E) by programme synthesis over the examples — words, letter and
   digit runs, fields, cuts before and after delimiters, prefixes and
   suffixes, case changes, literals —, ranked by simplicity, refusing an
   ambiguous fill and saying plainly what it cannot infer (arithmetic,
   dates, lookups, optional parts); Consolidate by position or by labels
   with the eleven functions. Also View ▸ Freeze Top Row / First Column.
6. **Every command is an ActionEntry** with a new stable id (43 in
   `standard_actions.h` plus `calcPaperSize_<Excel code>`), in the menu
   tree once and on the ribbon (Home ▸ Styles, Insert ▸ Text, the Page
   Layout tab with its Scale to Fit slots, Data ▸ Data Tools and Forecast,
   View ▸ Workbook Views); undo snapshots and the recovery payload carry
   every new piece of state.

**Consequences.** A workbook's conditional formats and validations survive
QindaCalc whole: modelled ones shown and editable, the rest kept as Excel
wrote them and said so. Behaviour changes: a blank cell now matches a
"less than" rule as in Excel (blank compares as 0); Excel 2007 bars run
10–90 % of the cell; Validity… is Data Validation…, Conditional
Formatting… is Manage Rules…; printing follows Page Setup instead of
fitting the used range to the page width. Limits: formulas inside kept
rules do not follow structural edits (the save warns); a renumbered
priority can cut a kept PivotTable format block from its pivot; modelled
colours are written as RGB, not theme colours; header and footer pictures
(&G) are kept but not drawn; comments are not printed; a dynamic print area
(`OFFSET(…)`) is kept but not evaluated; Page Break Preview's breaks are not
dragged; scenarios' `deleted`/`undone` input flags are not written;
"Automatic except for data tables" is not offered; Solver, Split and Custom
Views are not done (Split and Custom Views closed by M82, D-091). Microsoft
Excel itself is not available here: written
packages are checked against the ECMA-376 schemas and LibreOffice; the
owner's check in Excel is in verification.md.
## D-086: QindaWrite: mail merge, envelopes and labels, endnotes, floating pictures

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart, "nothing missing that somebody would need";
M77, builds on D-068, D-079, D-080 and D-082)

**Context.** Word's Mailings tab did not exist in QindaWrite: no merge, no
envelopes, no labels. The reader kept MERGEFIELD results but read IF,
SKIPIF and NEXT as plain text (a nested field's code was lost), and the
writer turned every field into `w:fldSimple`. Endnotes were only carried
(the endnotes part copied whole, each reference an opaque "†"), and a
floating picture was shown in line with its wp:anchor kept but not
editable.

**Decision.**
1. **The merge is office_docx's** (`docx_mailmerge.h`, `docx_merge_data.h`,
   `docx_merge_fields.h`, `docx_merge.h`): Word's `w:mailMerge` as
   `MailMergeSettings` (type, data source, the query's WHERE / ORDER BY as
   filters and sorts, e-mail field and subject, Match Fields as
   `w:odso/w:fieldMapData`); the recipients as one table (CSV / text read as
   Word's text data source; a workbook sheet through calc_io and
   QindaMail's People — everyone, a contact group or a category — in
   QindaWrite); fields evaluated as Word does
   (MERGEFIELD with `\b \f \* \@ \#`, ADDRESSBLOCK and GREETINGLINE with
   Word's `\f` formats and country rule, IF with numbers, case-sensitive
   text and wildcards, SKIPIF, NEXT, NEXTIF, MERGEREC, MERGESEQ); the merge
   copies the main document per recipient (per sheet for labels, one run
   for a directory), each copy after the first a section of its own, a
   SKIPIF dropping its copy, lines left empty by empty fields removed.
2. **A merge field is a run whose code is Word's field-code view**:
   nested fields as `{ … }` inside `kFieldInstruction`, line breaks as
   `\n`; the text is the result («First_Name», «AddressBlock», Word's
   «Next Record» / «Skip Record If…» labels for the rules without a result).
   The reader joins a nested field's code into its parent's; the writer
   writes such codes (and NEXT, NEXTIF, SKIPIF) as complex fields — nested
   fields, `w:br` for breaks, no result for the three rules — and the rest
   as `w:fldSimple`. A simple field's code is now stored trimmed (it grew by
   two spaces per save). An IF without a merge field is still read as text.
   QindaWrite's spell checker passes field results by («AddressBlock» is
   not a misspelling; Word does not check fields either).
3. **Saved as Word saves a merge**: an unchanged `w:mailMerge` is written
   back as read; a new or changed one is rebuilt (`w:dataType` textFile,
   `SELECT * FROM <path>` with Word's WHERE / ORDER BY, `w:dataSource` an
   external relationship to the CSV; a sheet as Word's ACE connection and
   `` `Sheet$` `` query), keeping what the model does not cover (`w:odso`,
   `w:checkErrors`, …). Recipients left out and a People source are
   QindaWrite's `w:docVar`s (Word keeps them; it does not apply them).
4. **Envelopes and labels as Word writes them** (`docx_envelopes.h`): an
   envelope is a section of its own (`w:pgSz` landscape with Word's paper
   code, the return address in Envelope Return, the delivery address in
   Envelope Address placed by its indent and space before); a label sheet
   is a fixed-layout table (label columns with spacer columns, exact
   `w:trHeight` rows that cannot split, nil borders, the sheet's margins,
   no bottom margin). Qt has no row heights: a row's first cell is padded
   to the height, split top and bottom when it is centred
   (`kRowPadTop` 123 beside M70's `kRowPad`), and every row is padded again
   after a merge or Update Labels, so a printed sheet lines up with the
   labels. The writer leaves a paragraph-level section's own
   page alone when it is not the document's (an envelope before a letter);
   the reader takes the page layout from the first section that is not an
   envelope.
5. **Endnotes are notes** (`docx_notes.h`, `kEndnoteIdProperty` 120):
   reference marks numbered in the endnote format (i, ii, iii), texts in
   `WordParts::endnotes`; while the referenced notes are the ones read,
   unchanged, `endnotes.xml` is copied byte for byte; otherwise it is
   written with each unchanged note's own markup. The Footnote and Endnote
   options (format, start, restart, place) go to settings.xml and the
   closing section. In QindaWrite the notes are laid out after the body's
   last line in a document of their own paginated like the body, drawn on
   screen, paper and PDF (`write_endnotes.h`), and note texts, options and
   conversions are undo items of their edit blocks. Text typed after a
   footnote or endnote mark is plain text: it used to take the mark's
   identity and superscript, and the next renumbering replaced it with the
   number (`page_text_control.cpp` typing format).
6. **Floating pictures are modelled** (`docx_float.h`, `kPictureFloat` 121
   with its import snapshot 122): Word's wrap, position, relative-to,
   distances and flags. Square, Tight, Through and Top and Bottom are Qt's
   floating frames (`QTextCursor::insertImage` with FloatLeft / FloatRight)
   whose box holds the picture at its offset; Behind and In Front take no
   room and are drawn by `drawFloatingPictures` before or after the text.
   A picture handler replaces Qt's image handler on documents that float a
   picture (inline images sized exactly as Qt sizes them); it also drops
   the layout data of a floating frame whose picture character went (Qt
   6.11 keeps a detached frame in the float list, so its old box would push
   the text aside). An unchanged floating picture keeps its drawing byte
   for byte; a changed one is rewritten as Word writes `wp:anchor` (or back
   to `wp:inline`).
7. **QindaWrite's commands are Word's** (`write_mailmerge*`,
   `write_envelopes`, `write_notes`, `write_float`), each a persistent
   action in the Mailings, References and Picture Format ribbon tabs and in
   the menus, one undo step where it edits the document; a merged document,
   an envelope or a label sheet opens in a window of its own (the next
   WriteHost adopts the package) or prints through the shell's print path.
   E-mail messages are handed to QindaMail's composer one recipient at a
   time (`qindamail mailto:…`, `--attach` for the merged document) and are
   never sent from QindaWrite.

**Consequences.** A merge document made in QindaWrite opens in Word as a
merge document: Word first asks "Opening this document will run the
following SQL command: SELECT * FROM … Data from your database will be
placed in the document. Do you want to continue?", and asks for the data
source when its path does not exist on that machine (a Linux path on
Windows). Preview Results shows a merged copy read-only (Word lets the user
edit while previewing). Not done: Word's Ask / Fill-in / Set Bookmark
rules, merge fields in headers and footers, Word's recipient data part
(left-out recipients are QindaWrite's docVar), HTML e-mail (QindaMail's
hand-off carries a plain-text body or the merged document attached),
endnotes at the end of each section (written, shown at the document's end),
footnotes restarting each page (written, numbered on), a float in the
middle of a column with text on both sides, above its anchor line, or at a
fixed place on the page with text flowing around it (Qt floats at the
anchor line, left or right), Tight and Through around the picture's
outline (they wrap its box), dragging an inline picture to move it in the
text. QindaTK gaps, reported and worked around in the app: `Tk.DataTable`
has no declarative dynamic columns (the recipient list creates
`Tk.TableColumn`s from a Component), and there is no editable grid control
for a dialog (Type a New List edits the selected entry in a form under the
table).

## D-088: QindaPlan: Project's scheduling, tracking and views

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart, "nothing missing that somebody would need";
M79, builds on D-051 and D-071; the survey and what remains are in
docs/plans/office-parity.md)

**Context.** QindaPlan scheduled, leveled and tracked a plan (D-051) and kept
what Microsoft Project XML holds beyond its model (D-071), but against
Project's everyday features it fell short where planners live: a deadline
was only a flag, not a late finish; there was no critical slack limit or
multiple critical paths; leveling stored an absolute floor that Project
never saw — a plan leveled here came back unleveled from Project, and a
plan Project had leveled was unleveled here; only three baselines existed
(Project has eleven, kept blind since M63); Project's recurring calendar
exceptions and alternative work weeks were kept but not scheduled, so a
Project file with yearly holidays got other dates here — and a baseline set
here disagreed with Project's on reopening; cost resources came in as
material and went back so, losing their amounts; there was no Tracking
Gantt, no Leveling Gantt, no Network Diagram ("a project of its own",
D-051), no Task Usage, no filters or sorts, no Update Tasks or Mark on
Track, no leveling options, and the printout knew one style.

**Decision.**

1. **The critical path is Project's.** A deadline caps the late finish of
   its task (a summary's caps its subtasks) — dates never move, slack goes
   negative, the task and its drivers turn critical. A task is critical
   when its total slack is at most the critical slack limit (days; MSPDI
   `CriticalSlackLimit`). With multiple critical paths (MSPDI
   `MultipleCriticalPaths`) a task that drives nothing — no successor of its
   own or of a summary above it — has its early finish as its late finish.
   Both options are project fields (Project Information).
2. **Leveling writes Project's Leveling Delay.** `Task::levelingDelay` is
   elapsed time (or working time when the file says so) from the task's
   unleveled early start, applied in the forward pass — relative, so a task
   keeps its delay when its predecessors move, exactly as Project does.
   Leveling measures the delay it needs from that start, writes it as
   elapsed days (`LevelingDelayFormat` 8) and records every task's
   pre-leveled dates (`PreLeveledStart/Finish`); a file's delays and format
   are read and written back. The leveling options are Project's: order
   (ID Only; Standard; Priority, Standard), level only within available
   slack, clear leveling values first (project fields, .qplan only — MSPDI
   has no place for them), the leveling range and Level Selection (per
   run); priority 1000 never moves. An M51–M78 floor converts on load to
   the delay that gives the same dates (schedule once with the floors, take
   floor − unleveled start). The heuristic itself stays D-051's.
3. **Eleven baselines, as Project writes them.** Baseline … Baseline 10 per
   task and per assignment (Set Baseline saves the assignments' work and
   cost); Set and Clear for the project or the selection. In MSPDI every
   Baseline element — task, assignment, project summary task — is read
   into the model and kept as written; the writer replays an element while
   the model still holds what it says (Project's Interim,
   EstimatedDuration, BCWS, BCWP travel untouched), writes one from the
   model once the baseline was set here, drops it once cleared; the summary
   task's baseline of a number is replayed while no task's of that number
   changed and rolled up from the top-level tasks once one has. Baselines
   3–10 a .qplan of M63–M78 kept blind join the model on load.
4. **Views over one row set.** PlanService's visible rows — the outline
   sorted (siblings under their summary), collapsed summaries' subtasks
   left out, filtered with related summary rows — are the rows of the task
   sheet, the Gantt views, the Network Diagram, Task Usage and the printout;
   the Calendar takes the filter. Filters (`plan_views.h`: eleven of
   Project's built-ins) and sorts (five) are view state. The Tracking Gantt
   and Leveling Gantt are styles of the one Gantt (the Gantt model's
   baseline lane carries the chosen baseline or the pre-leveled dates; the
   bar text % complete or the delay), each with its own table as in
   Project (Tracking; Delay), remembered per view.
5. **The Network Diagram is laid out by the engine and painted once**
   (superseding D-051's "the network diagram is not built").
   `network_layout.h` (Qt Core): columns by the longest chain of links,
   rows by the mean row of what leads to a box, links routed through the
   gaps so none crosses a box — deterministic and testable; `plan_output`
   paints it for the window (a viewport-sized painted item over a canvas of
   the diagram's size, so a large plan never needs a large texture), paper
   and PDF (fitted across the page setup's pages, 55 %–100 %). The window's
   canvas is paper (D-004).
6. **Printing follows the view.** The printed Gantt takes the view's rows
   and style (Tracking, Leveling), draws Detail Gantt slack bars and
   deadline arrows, and lists in its legend exactly what it drew; the
   Network Diagram view prints the diagram. QindaTK's GanttView draws no
   slack bars or deadline markers, so the window writes the slack after the
   bar instead (a toolkit gap, not worked around in QindaTK).
7. **Tracking commands are Project's.** Update Tasks (% complete, actual
   and remaining duration, actual dates on the selection), Mark on Track
   (complete through the status date), editable Act. Dur. / Rem. Dur. /
   Leveling Delay cells; Project's Work, Baseline and Delay tables; Cost
   Overview and Work Overview reports. % complete stays the stored truth
   (an integer, as MSPDI's `PercentComplete`); the derived actual duration
   is shown as the roundest value that rounds to it (whole days, half days,
   tenths of a day, whole hours), else the exact share.
8. **Calendars schedule as Project's do.** A calendar's recurring
   exceptions (yearly or monthly on a day or a position, weekly on days,
   every N days, within their range — 7-day blocks from the first day for
   "every N weeks", as Project and MPXJ count them) and alternative work
   weeks are DERIVED from the MSPDI elements kept in its extra (D-071) — on
   every read of Project XML and every `.qplan` load — never stored twice,
   so the file's elements stay the truth and go back as written. Resolution
   for a date: dated, then recurring exceptions (own, then the bases'),
   then a work week covering it (own, then the bases'; a day it leaves
   unset falls through), then the week. A kind QindaPlan cannot expand (the
   nth weekday or weekend day of a month; by weekday count) is reported.
   Change Working Time lists them, read-only.
9. **Cost resources are Project's.** `ResourceType::Cost` (MSPDI Type 2,
   `IsCostResource`): no rate, units or work, never overallocated; each
   assignment carries the amount it costs (`Assignment::costInput`, MSPDI
   the assignment's `Cost`), typed as `Airfare[$450]` in Resource Names or
   in Assign Resources, in the task's and the resource's cost.
10. **The commands** are persistent `ActionEntry`s with new ids, in the menu
   tree and on the ribbon (rule 5; never renamed, never reused):
   `planView{TrackingGantt,LevelingGantt,Network,TaskUsage}Action`,
   `planTable{Work,Baseline,Delay}Action`,
   `planFilter{All,Critical,Incomplete,Completed,Late,Slipping,Milestones,Summary,Deadlines,Resource,DateRange}Action`,
   `planFilterRelatedSummariesAction`,
   `planSort{Id,Start,Finish,Priority,Cost}Action`,
   `planBaselineShown0Action` … `planBaselineShown10Action`,
   `planShowSlackAction`, `planLevelingOptionsAction`,
   `planLevelSelectionAction`, `planClearLevelingSelectedAction`,
   `planUpdateTasksAction`, `planMarkOnTrackAction`,
   `planReport{Cost,Work}Action`, `planAddCostResourceAction`. Menus: View ▸ Filter, Sort, Baseline
   Shown; Task ▸ Progress; Resource and Report grow. Ribbon: Task ▸ Mark on
   Track; Resource ▸ Insert and Level; Report; View ▸ Views and Data (Tables,
   Filter, Sort); Gantt Chart Format ▸ Slack and the Baseline split.

**Consequences.** A plan leveled in QindaPlan opens leveled in Project and
the other way round; deadlines, the slack limit and multiple critical paths
mean what they mean in Project; baselines 0–10 survive both ways with
Project's own extras; a Project file's recurring holidays and work weeks
move tasks here as they do in Project, and its cost resources keep their
amounts; planners get Project's Gantt views, the Network Diagram, Task
Usage, filters and sorts, on screen and on paper. Two hand-built fixtures
changed with the semantics: the 2016 sample's weekly "Monday stand-up"
(Mondays 09–17) now starts Proofing at 09:00, and the M63 keep sample's
"Monday review" was moved after its tasks so the dates it was written with
still hold. The `.qplan` stays version 1 (new keys; older files convert on
load). Not done, ranked in office-parity.md: task types and effort-driven
scheduling (next — a model change: assignment work as an input,
fractional units), groups and highlight filters (QindaTK's GanttView and
EditableGrid have no group-header rows), custom fields shown and edited,
earned value and interim plans, actual work/cost entry and progress lines,
elapsed durations, splits and recurring tasks, Excel/CSV import, making
recurring calendar exceptions and work weeks here (they are read, shown and
scheduled), richer page setup, overtime and rate tables, Resource Graph and
Team Planner; `.mpp` stays out of reach without Java (MPXJ). QindaTK gaps, reported and
not worked around in the toolkit: GanttView has no slack bars, per-row
deadline markers, progress lines, split bars or custom bar styles (Project's
Bar Styles), and no second baseline lane; there is no network-diagram or
PERT control (QindaPlan paints its own canvas through plan_output); the
ResourceTable has no per-cell conflict for rows without a capacity (Task
Usage shows hours only). Microsoft Project is not available here: the
MSPDI output is checked against Project's element order and the schema's
Baseline sequences structurally (no MSPDI XSD ships through Portage); the
owner's check in Project is the manual gate (`docs/verification.md`).

## D-085: QindaMail: Outlook data files, contact groups, CardDAV

**Date:** 2026-10-09 · **Status:** accepted (M76, the gaps D-072 left open
under the owner's "match Office" request; plan
[office-parity.md](plans/office-parity.md), details
[mail-interchange.md](mail-interchange.md#outlook-data-files-pst-ost))

**Context.** After M64 an Outlook user still could not bring a mailbox
across (`.pst`), had no distribution lists, and kept an address book on
one computer only (no CardDAV). Four facts shaped the answer. Portage has
no PST library (no libpff, no libpst) and this milestone adds no overlay
ebuild, so the reader is ours. A `.pst` is untrusted input of any size —
gigabytes are common — and an import must neither block the window nor
duplicate on a second run. M64's `.msg` reader already maps MAPI
properties to RFC 5322; a PST holds the same property bags in another
container. And QindaTK's `LocalProductivityStore` and `Tk.TokenField` are
the toolkit's to change, not this milestone's.

**Decision.**

1. **A native, bounded MS-PST reader** in `office_mail`: `pst_ndb` (the
   header with both CRCs, the node and block B-trees, blocks with their
   trailers and the permute and cyclic encodings, XBLOCK/XXBLOCK data trees,
   SLBLOCK/SIBLOCK subnode trees; Unicode 64-bit and ANSI 32-bit files, and
   an `.ost` in the same format), `pst_ltp` (heap-on-node, BTH, property and
   table contexts), `pst_reader`/`pst_objects` (the message store, folders,
   messages, recipients, attachments, embedded messages, named properties).
   Every offset, size, count, index and chain is checked against the file
   and its B-tree entry; tree walks detect cycles and stop at a depth; the
   page cache and every read are bounded; a corrupt or truncated file fails
   with an error and never crashes; an unreadable item is skipped and
   counted. Outlook 2013's 4 KiB-page `.ost` and Information Protection
   encryption are refused by name.
2. **One MAPI mapping for `.msg` and `.pst`.** The MS-OXMSG mapping now
   reads a `Mapi::Message` (`mapi_object.h`) that MSG storages and PST
   contexts both implement, so a PST message becomes RFC 5322 exactly as a
   `.msg` does (`mapi_mail`), and Outlook's other items have one reader
   (`outlook_items.h`): contacts, distribution lists (`IPM.DistList`, one-off
   and wrapped entry ids), appointments (time zone from the Windows key
   name, recurrence through `mail_exchange`'s pattern code, deleted
   occurrences) and tasks — also when one is opened as a `.msg`.
3. **Import is a streamed, idempotent job** (`PstImporter`, File ▸ Import ▸
   Outlook Data File): the folder tree first, then the items in ~40 ms
   slices with progress, counts and Cancel (what is in stays). Mail lands in
   a local folder tree named after the file and mirroring it; contacts and
   groups in People (merged once, one write); appointments in the local
   calendar; tasks on the board; notes and journal entries are counted as
   skipped. Ids derive from the file's record key and node ids (UUIDv5 for
   contacts and groups, content ids for mail), and the record key remembers
   its folder (`view.json` "outlookImports"), so importing the same file
   again replaces what it brought instead of duplicating it. Message sources
   are written without an fsync each and synced once, before the store — the
   commit point — is saved; the views refresh once at the end.
4. **A contact group is a contact of kind "group"** (`Contact::kind`,
   `members` [{uri, name}]: `urn:uuid:<uid>` for a card, `mailto:` for an
   address) — vCard 4.0's model, written as `KIND:group` + `MEMBER` in 4.0
   and as Apple's `X-ADDRESSBOOKSERVER-KIND` / `-MEMBER` in 3.0, read from
   both and from `IPM.DistList`. Expansion follows nested groups with a
   cycle and depth guard (8). People edits groups (`ContactGroupEditor`);
   the composer replaces a picked or typed group by its members
   (`RecipientCompleter::expand`).
5. **CardDAV belongs to an account** (`contacts` in `accounts.json`,
   protocol `carddav`): an add-on of IMAP, POP3, Gmail and CalDAV accounts,
   or a contacts-only `carddav` kind (People ▸ Connect Address Book).
   `CardDavProvider` has the toolkit providers' surface (`setSecret`, a
   request id answered once by a `…Finished` signal), so `AccountRuntime`
   applies the keyring secret (service `carddav`, else the account's mail or
   CalDAV password) or Google's token (OAuth resource `contacts`, the
   `carddav` scope) and retries once after a refusal, as for every other
   protocol. The protocol: RFC 6764 discovery (`/.well-known/carddav`,
   `current-user-principal`, `addressbook-home-set`), RFC 6578
   `sync-collection` with a ctag + ETag listing fallback and a fresh start
   when a token expires, `addressbook-multiget` (GET as fallback),
   conditional writes (`If-Match`, `If-None-Match: *`), XML with DTDs
   refused, https (or loopback http) only, same-site redirects only, the
   secret never in a result, a transcript or a log. **The server wins a
   conflict**: the local version is kept as a copy in the category
   "Sync conflict" and the user is told; a deletion the server refuses
   (412) brings the card back. The sync state — href, ETag and digest per
   card, token and ctag per book, tombstones — lives in `contacts.json`.
6. **Three new commands, no renamed ones**: `mailImportPstAction` (File ▸
   Import, the ribbon's File tab), `contactNewGroupAction` (Ctrl+Shift+L,
   File ▸ New, People) and `contactAddressBookAction` (People ▸ Connect
   Address Book…, the People ribbon's Address Books group with Sync All).

**Consequences.** An Outlook mailbox, its address book with groups, its
calendar and its tasks come across in one import that can be repeated, and
contacts follow the user between devices. The reader is written from the
specification alone: no independent PST implementation exists here to
compare with, so the tests' file builder (written from MS-PST separately,
with the encodings checked algebraically) and the owner's own `.pst` on the
desktop are the checks. Not done: 4 KiB-page `.ost` and Information
Protection; a changed occurrence of a recurring Outlook appointment keeps
the series' time (deleted occurrences are honoured); a group's members
come from `PidLidDistributionListMembers`/`…OneOffMembers` only (not the
newer `PidLidDistributionListStream`); PST folders without mail are not
created locally; CardDAV writes vCard 3.0 (Apple's group form); a Google
account needs one new sign-in to grant the `carddav` scope. QindaTK gaps,
reported and not worked around in the toolkit: `LocalProductivityStore::
upsert` scans its list for every write and has no bulk call — about 70 % of
a 10,000-message import (46 s on qinda; reading the same file takes 1.2 s)
— `Tk.TokenField`'s validator discards a suggestion's value, so a group is
expanded by its label, and `Tk.FormGroup`'s header writes `collapsed` back,
which drops a binding on it (the address-book section sets it instead).

## D-084: QindaShow: PowerPoint's design, masters, sections, comments and media

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart, "nothing missing that somebody would need";
M75, builds on D-070 and D-076)

**Context.** QindaShow opened and edited what PowerPoint decks hold (D-070,
D-076) but not PowerPoint's design layer: no Design tab (themes, variants,
slide size, Format Background), masters only through a dialog of values, no
Slide Master view; sections and comments were carried blind or dropped;
audio and video were preserved as unknown frames and never played. The
model holds EFFECTIVE values, so a change to what slides inherit cannot be
pushed into the slides one value at a time without guessing what was
inherited.

**Decision.**
1. **A design change is made where PowerPoint keeps it, and the deck is
   re-resolved** (`pptx_design.h`): the theme part, a master or a layout is
   changed in the model, the deck is written by the pptx writer and read
   back by the same reader that opens a file — through
   `Ooxml::Package::fromEntries()` / `PackageWriter::entries()`, no zip in
   between, media bytes shared — so every slide inherits exactly as
   PowerPoint will show it. QindaShow's own grouping and extension payloads
   come back by position; ids of what QindaShow made since the last save
   are renewed (selections are cleared). Each change is ONE undo step
   (`DeckStateCommand`, the whole deck before and after); shape commands
   locate their slide by id (`SlideRef`), so a renewed deck never leaves a
   command pointing at a dead slide.
2. **Themes** (`show_theme.h`, `show_theme_xml.h`): a `ThemeSpec` (name,
   the twelve colour slots, heading and body fonts, effects, the source
   part). Built in: Office Theme and six themes of QindaShow's own; eight
   colour sets, eight font sets, three effect sets (Office, Flat, Soft
   Shadow). A new theme part is written as PowerPoint writes one (colour
   scheme, font scheme with Office's script fonts, three-level format
   scheme, object defaults, `thm15:themeFamily`); Colors / Fonts / Effects
   patch the deck's own theme part; Browse for Themes takes the theme of a
   `.thmx`, `.potx` or `.pptx`. A theme-only change rewrites the theme part
   and leaves the master's part as it was.
3. **Slide size** (`pptx_resize.h`): a package transform — top-level
   `xfrm`s of slides, layouts and masters (not a group's child space), text
   sizes, spacing, indents, insets and table grids scaled by PowerPoint's
   factor (Ensure Fit the smaller ratio, Maximize the larger), the content
   centred; a placeholder without its own position keeps following its
   layout. PowerPoint's question (Maximize / Ensure Fit) is asked exactly
   when content would shrink (`resizeAsks`).
4. **Format Background**: solid, gradient (linear or radial, stops, angle),
   picture (a file, or one of six tiles QindaShow draws, written as tiled
   pictures) and pattern, with transparency (`a:alphaModFix` for pictures);
   this slide, or Apply to All (every master takes it, layouts and slides
   let go of their own); Reset Background; Hide Background Graphics. In the
   Slide Master view it edits the master or layout on the canvas.
5. **Slide Master view** (`master_edit.h`, `show_master_view.h`): masters
   and layouts as effective values — placeholders, the title / body /
   other text styles (nine levels; a layout placeholder's look lives in its
   `a:lstStyle`), backgrounds, decorations, z order. The canvas edits a
   template slide made of the master or layout; the view puts it back
   (`applyTemplateSlide`) queued after the canvas's gesture (an
   AGENT-GUARD) and re-resolves. Insert, Duplicate, Delete (only a layout
   no slide uses), Rename and Preserve layouts; a layout's Title and
   Footers; Insert Placeholder (content, text, picture); Text Styles (Title
   and levels 1–5: font with the theme fonts first, size, bold, italic,
   underline, colour, bullet, alignment, indent). Writing
   (`pptx_write_masters.h`): an unedited master with its layouts is copied
   byte for byte; an edited one is patched — background, `p:txStyles`
   level by level, the shape tree in model order, `p:sldLayoutIdLst`
   rebuilt — and a new layout is `slideLayoutN.xml`. A deck QindaShow made
   gets PowerPoint's structure (master, theme, layouts) when the view
   first opens.
6. **Sections** (`sections.h`): `SlideSection{id, name, slides}`, every
   slide in exactly one once a deck has any (`normalizeSections` after
   every slide-list change; a moved slide joins the section it lands in).
   Add Section (PowerPoint's "Default Section" for the slides before it, a
   name asked for), Rename, Remove (its slides join the section before),
   Remove All, Move Up / Down (with their slides), Collapse / Expand (a
   view state). Written as `p14:sectionLst` in `presentation.xml`.
7. **Comments** (`pptx_review.h`): PowerPoint's modern comments
   (`authors.xml`, `modernComment_<slide>_<creation id>.xml`,
   `p188:commentRel`, anchors `ac:deMkLst` on a shape or `pc:sldMkLst` on
   the slide, replies, resolved status) and legacy ones (`commentAuthors.xml`,
   `commentN.xml`, `p:pos`, `p15:threadingInfo` replies) are read and
   written; a deck keeps its kind until a comment is resolved (legacy
   comments cannot say so) and then becomes modern; unchanged comment parts
   are written byte for byte. The Comments pane (`CommentsPane.qml`)
   adds on the selected shape or the slide, replies, edits, resolves,
   reopens and deletes a thread; Previous / Next walk the deck; the canvas
   shows numbered marks.
8. **Audio and video** (`show_media.h`): Insert ▸ Video / Audio embeds the
   file as PowerPoint does — a `p:pic` with `a:videoFile` / `a:audioFile`
   (`r:link`) and `p14:media` (`r:embed`), the media and video / audio
   relationships, `ppaction://media`, a poster frame (QindaShow's own: a
   play mark and the file name; or Poster Frame from File) — and its
   playback in `p:timing`: `mediacall playFrom(0.0)` at its click (Start
   On Click, the click sequence) or with the slide (Start Automatically),
   `p:video` / `p:audio` with volume, `showWhenStopped="0"` (Hide While Not
   Playing) and `repeatCount="indefinite"` (Loop until Stopped). A deck's
   own media is read (MP4/MOV/M4A, WAV, AVI, ASF, MP3, FLAC, Ogg, WebM and
   MPEG probed for kind and length) and written verbatim while unchanged.
   Playback goes through Qt Multimedia **loaded at run time**
   (`apps/qindashow/media/MediaSurface.qml`, a plain resource, not a module
   file), so QindaShow builds and runs without it: the show plays automatic
   media with the slide and On Click media at their click, a click on a
   video pauses or resumes it, the next slide stops everything; Playback ▸
   Play plays the selected medium in place. Without Qt Multimedia (or with
   `QQO_SHOW_MEDIA=off`, which every test sets) the poster frame is shown
   and the status bar says why; `QQO_SHOW_MEDIA_SURFACE` (tests only)
   names a silent stand-in.
9. **The commands** are persistent `ActionEntry`s with new ids, in the menu
   tree and on the ribbon (AGENTS.md rule 5; never renamed, never reused):
   `showSlideSize{Widescreen,Standard,Custom}Action`,
   `showFormatBackgroundAction`, `showHideBackgroundGraphicsAction`,
   `showBackgroundApplyToAllAction`, `showBackgroundResetAction`,
   `showThemeBrowseAction`, `showTheme_<Name>`, `showThemeColors_<Name>`,
   `showThemeFonts_<Name>`, `showThemeEffects_<Name>` (one per built-in
   set; the lists only grow); `showSlideMasterViewAction`,
   `showCloseMasterViewAction`, `show{Insert,Duplicate,Delete,Rename}LayoutAction`,
   `showPreserveLayoutAction`, `showLayoutTitleAction`,
   `showLayoutFootersAction`,
   `showInsert{Content,Text,Picture}PlaceholderAction`,
   `showMasterTextStylesAction`; `showAddSectionAction`,
   `showRenameSectionAction`, `showRemoveSectionAction`,
   `showRemoveAllSectionsAction`, `showMoveSection{Up,Down}Action`,
   `show{Collapse,Expand}SectionsAction`; `showNewCommentAction`,
   `showDeleteCommentAction`, `show{Previous,Next}CommentAction`,
   `showCommentsPaneAction`; `showInsert{Video,Audio}Action`,
   `showMediaPlayAction`, `showMediaStart{OnClick,Automatically}Action`,
   `showMediaLoopAction`, `showMediaHideAction`, `showMediaPosterAction`.
   Menus: Design and Review; Slide ▸ Section; Insert ▸ Video / Audio;
   Shape ▸ Playback; View ▸ Slide Master and Master Tools. Ribbon: the
   Design tab (Themes, Customize), Review, Home ▸ Section, Insert ▸ Comments
   and Media, View ▸ Master Views, and the contextual Slide Master (while
   the view is open; it is shown on entering) and Playback (while a medium
   is selected) tabs.

**Consequences.** A PowerPoint deck's design can be changed in QindaShow and
saved as PowerPoint's own markup: themes, masters and layouts where
PowerPoint keeps them (untouched ones byte for byte), sections, comments of
the kind the deck had, embedded media with PowerPoint's timing. Not done:
Browse for Themes takes a file's theme, not its masters and layouts (closed
by M82, D-091); the
theme and variant galleries are menus of names, without live previews;
modern comments are written without `p188:pos` (PowerPoint places them by
their anchor), with no mentions or reactions, under the login name; media
trimming, fades, bookmarks, captions, Play Across Slides, Rewind after
Playing and a volume control are not offered, a trigger on a shape ("When
Clicked On") becomes On Click once its playback is edited, and the poster
is not grabbed from the video; textures are QindaShow's six, not Office's;
New Slide in a PowerPoint deck still makes QindaShow's layout-less slide
(closed by M82, D-091); M67's chart limits (combo charts, multi-level
categories) remain (closed by M82, D-091). QindaTK gaps,
reported and not worked around in the toolkit: `SlideMasterEditor` edits
placeholder values, not a master or layout visually (the view is the app's
canvas and `MasterPane.qml`); `SlideSorter` shows a section caption but has
no collapsible section headers or section commands (QindaShow keeps its
sorter); there is no media player control (QindaShow loads its own
`MediaSurface.qml` over Qt Multimedia); `FillStyleEditor` has no picture or
texture fill (Format Background composes Segmented, ColorField,
GradientEditor, ComboBox and Slider itself); no gallery with live previews;
`Tk.MenuBar` has no overflow, so with the Design and Review menus the local
menu bar clips Help at 520 px (the command search and the panel reach it).
QindaWrite's and QindaShow's comment panes are two copies (the apps' QML
modules are separate); a shared one belongs in `office_quick`. PowerPoint
itself is not available here: the markup follows PowerPoint's spelling and
is checked by the ECMA-376 schemas (the parts they cover) and LibreOffice;
the owner's check in PowerPoint is the manual gate (`docs/verification.md`).

## D-083: QindaCalc: PivotTables read, made, refreshed and written as Excel's

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart, with real interchange; M74, builds on D-075's
carry stage and D-078)

**Context.** Since M66 a workbook's PivotTables survived a save only as
carried parts — `refreshOnLoad` set when their sheets were edited — and
QindaCalc could not make one, show its fields, refresh it or change it.
Excel users build summaries with PivotTables daily; a workbook from them
must open with its pivots working, and a pivot made here must open in
Excel as a real PivotTable, not as pasted values.

**Decision.**

1. **The model is Excel's** (`calc_engine/pivot.h`). A `PivotCache` per
   workbook (`Workbook::pivotCaches`: the source — a range, a table or a
   defined name —, fields with their shared items, the records, groups) and
   a `PivotTable` per sheet (`Sheet::pivots`: row, column and filter fields,
   Σ Values as field −2, data fields with function, Show Values As, base
   field and item — Excel's previous/next codes —, number format; per-field
   captions, subtotals, sort, filters, layout flags; options and style).
   What it shows — `PivotResult`, `PivotRender` — is derived, never stored:
   loads, undo and recovery lay it out again. OOXML's `rowGrandTotals` is
   the bottom Grand Total *row* and `colGrandTotals` the right *column*
   (checked by LibreOffice's import); Excel's ribbon "On for Rows Only" is
   therefore `colGrandTotals`.
2. **Excel's numbers** (`pivot_compute.cpp`, `pivot_filters.cpp`,
   `pivot_showas.cpp`). Filter fields, hidden items and label filters drop
   records first; value and Top 10 filters are evaluated once each, outer
   row field first, on the totals left, and drop the records of what they
   remove, so subtotals and grand totals show only what is visible (Excel's
   default); sorting comes last. The eleven functions give Excel's results
   on empty and text cells; Show Values As covers % of Grand / Column / Row
   Total, % Of, % of Parent Row / Column / Total, Difference From,
   % Difference From, Running Total In, % Running Total In, Rank both ways
   and Index, with Excel's blanks above the base level, the base item's own
   cell and `#N/A` for a missing base item.
3. **Grouping as Excel writes it** (`pivot_group.cpp`, `pivot_remap.cpp`):
   number ranges (`0-9`, `<0`, `>100`), date parts Seconds … Years (the
   finest part in place, coarser ones as made fields named `Years`,
   `Quarters` …), chosen items (`Group1`); a refresh re-applies the groups
   and moves every setting to the fresh cache by field name and item value,
   new items joining at the end.
4. **The output is ordinary cells** (`pivot_layout.cpp`, `pivot_edit.cpp`):
   compact, outline and tabular forms, repeated labels, subtotals at the top
   or bottom or off (custom subtotals replace the automatic one), blank
   rows, grand totals, the empty-cell caption, filter fields above with
   `(All)` / `(Multiple Items)`, Excel's captions; values written into the
   sheet, columns widened to fit as Excel's update does. The PivotTable
   style is painted, not stored (`pivot_style.h`: PivotStyleLight15–21, the
   Medium 1–7 and 8–14 families after Medium 2 and Medium 9, None, through
   the workbook's theme) — as Excel draws it. Excel's placeholder covers an
   empty pivot. A write into the output, or a structural edit that would
   split it, is refused with Excel's message; GETPIVOTDATA reads the model.
5. **Every change is one undo step** (`pivot_edit.h`: prepare, then commit).
   Insert ▸ PivotTable puts it on a new sheet before the active one at A3,
   or where asked; Refresh, Refresh All, Change Data Source, Clear All, Move
   PivotTable, Group / Ungroup and Show Details (a value's records on a new
   sheet, also by double click) are Excel's. Sheet renames, moves and
   structural edits keep sources and locations right.
6. **Read only what we reproduce** (`xlsx_read_pivot*.cpp`). A cache and its
   pivots are modelled when every part reads into the model *and* our
   layout reproduces each cell Excel saved; a cache Excel marked
   `refreshOnLoad` is refreshed on open, as Excel does. Otherwise — calculated
   fields or items, OLAP / Data Model, consolidation or external sources,
   renamed or collapsed items, date filters, a layout we do not reproduce —
   the pivot is kept exactly as read, read-only, with a note in the status
   line, the open warnings and the PivotTable Fields pane, and its parts are
   carried as before (D-075).
7. **Write untouched pivots byte for byte, the rest as Excel writes them**
   (`xlsx_write_pivot*.cpp`, `xlsx_carry_book.cpp`). A cache and the pivots
   on it travel together: equal to their fingerprints from the open, they
   are carried verbatim, `refreshOnLoad` added only when the source data no
   longer matches the cache; anything else writes the group from the model
   — cache definition with Excel's `sharedItems` attributes, `fieldGroup`,
   records, the source's cacheId and cache `extLst` (so slicers stay), and
   the pivot table definition with location, items, row and column items,
   filter and data fields, `x14` extensions and style — so Excel opens it as
   it is, with no refresh needed. Deleted pivots leave the package. A
   PivotChart (`c:pivotSource`) is shown but never written from the model:
   its anchor and chart part are carried (`ChartSpec::pivotSource`).
8. **The UI is Excel's** (`calc_host_pivot*.cpp`, `calc_pivot_ops.cpp`,
   `PivotFieldsPane.qml` and the dialogs): Insert ▸ PivotTable; the
   PivotTable Fields pane (checkboxes, search, four areas fields are dragged
   into, between and out of, each entry's menu); Value Field Settings, Field
   Settings, the item / label / value / Top 10 filter, Grouping, PivotTable
   Options; the contextual PivotTable Analyze and Design tabs and Data ▸
   PivotTable — 35 new stable action ids plus ten `calcPivotStyle_<name>` —;
   the grid's PivotTable context menu. Undo snapshots and the recovery
   payload carry caches and pivots.

**Consequences.** A workbook's ordinary PivotTables open live and editable
and save as real PivotTables; one made here opens in Excel without a
refresh. Limits: the pivots of item 6 stay read-only and carried; a pivot's
own `formats`, `conditionalFormats` and `chartFormats` are kept while it is
untouched and left out, with a save warning, once it is written from the
model (their pivot areas name items a rewrite may have moved); a PivotChart
is shown (its series read) but carried as Excel wrote it, `c:pivotSource`
and all — until M74 a save turned it into a plain chart — so its own look
is not edited here; slicers are carried and stay while the pivots they
filter keep their names and their cache keeps its items, else they are left
out with a save warning; slicers and PivotCharts cannot be made here.
QindaTK has no field-well (drag-and-drop list) control and no style
gallery: the pane composes Tk.CheckBox / Tk.ListRow / Tk.Box with QtQuick's
DragHandler and DropArea, and the styles are a ribbon dropdown. Microsoft
Excel itself is not available here: written pivots are checked against the
ECMA-376 schemas and LibreOffice's import; the owner's check in Excel is in
verification.md.

**M112 follow-up (D-129).** Editable PivotCharts, Recommended PivotTables and
report filter pages supersede the original PivotChart creation/read-only
restriction. Native chart parts retain their pivot-source association and format
ID when rewritten. Calculated items now have a modeled engine/editor/native path; native slicer/timeline authoring now shares the selector engine and drawing stack; remaining ordinary-pivot gaps stay open.

## D-082: QindaWrite: Word's lists, numbering and styles

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart, "nothing missing that somebody would need";
M73, builds on D-068 and D-079)

**Context.** 41 % of the owner's 590 Word documents have lists and nearly
all lean on their template's styles. QindaWrite read Word's numbering and
styles (D-068) but edited lists with two Qt toggles (a disc bullet and
1. 2. 3.) and styles with a ten-entry gallery of Write's own: no bullet,
numbering or multilevel library, no Define New…, no restart or continue,
Tab did not change a level, a multi-level number was fixed when the file
was read and went wrong after an edit, and a document's styles could be
applied but not made, changed or deleted. Character styles were not
written, and Clear Formatting dropped the paragraph's style.

**Decision.**
1. **Word's list model lives on the text** (`docx_lists.h`): a list
   paragraph's `QTextListFormat` carries Word's own description — the
   `w:abstractNum` (nine levels) as XML, that definition's identity, the
   `w:num` and level, and the instance's start overrides (`kListDefinition`,
   `kListAbstractKey`, `kListNumId`, `kListLevel`, `kListStarts`). Every
   story and every clone carries what it needs; a changed list is a new
   list format, so Undo is the document's own.
2. **Numbers are computed, not stored** (`docx_list_labels.h`): Word's
   counting over the document in order — one counter set per definition,
   or per instance when it overrides a start; `w:lvlRestart`; `%1`–`%9`
   in each level's format; legal numbering — cached until the next change,
   and drawn by Write at left − hanging in the level's font and colour
   (a symbol font's private-use bullet as its Unicode look-alike) on
   screen, paper and PDF. Qt's own marker is switched off per paragraph
   (`QTextFormat::ListStyle` on the block, read by Qt 6.11's
   `drawListItem`); the Qt style, prefix and suffix stay for HTML and
   Markdown. A list renumbers as items are added, promoted or removed.
   Where the text after the number starts (tab, space, nothing; Word's
   next-stop rule for a number wider than its hanging indent) is laid out
   at each list command and at open, display only.
3. **The commands are Word's** (`docx_list_edit.h`, `write_lists.h`): the
   Bullets, Numbering and Multilevel List libraries (a pick on items of one
   list of that kind changes that list, as Word's library does; otherwise
   the selection becomes a new list), Define New Bullet / Number Format /
   Multilevel List, Change List Level, Tab and Shift+Tab at an item's
   start, Increase / Decrease Indent on items, Restart at 1 and Set
   Numbering Value (a new instance with `w:startOverride`), Continue
   Numbering (the list before's `w:numId`), Adjust List Indents, Enter on
   an empty item (up a level, then out of the list), Backspace at an item's
   start (the number goes, the text stays).
4. **Saved as Word writes them**: a list's `w:num` and `w:abstractNum` are
   kept byte for byte while they are as read (the import snapshot
   `{num, def, starts}`); a restart is a new `w:num` over the same
   `w:abstractNum` with `w:lvlOverride/w:startOverride`; a changed or new
   definition is a new `w:abstractNum` (with a `w:nsid`) and `w:num`. A
   paragraph at its level's indents, or numbered by its style, says
   nothing of either.
5. **Styles are data the user edits** (`docx_style_edit.h`,
   `WordParts::styles`): an immutable styles part that each command swaps
   inside its own edit block (an undo item swaps it back). The Styles pane
   lists the document's paragraph, character, linked and table styles and
   Word's built-ins it lacks (one joins the document on first use); the
   gallery is sixteen stable slots (`writeQuickStyle0`–`15`) showing the
   document's quick styles, then Word's; New Style takes the selection's
   formatting (paragraph, character or linked; based on; next; gallery);
   Modify Style runs M70's Font, Paragraph, Tabs and Borders and Shading
   dialogs on a sample paragraph whose markup is what the writer would
   write — the style's own `w:pPr` / `w:rPr` with exactly the changes
   re-derived — plus Numbering; Update Style to Match Selection; Delete
   Style (the document's own styles; its paragraphs fall back to its
   parent). A changed style re-derives its paragraphs by rebasing: what a
   paragraph took from the style follows it, what the paragraph says
   itself stays, and the import snapshots move along, so the paragraph is
   still written as `<w:pStyle/>` alone. Character styles are `w:rStyle`;
   a linked style on part of a paragraph applies its character half.
6. **Clear Formatting keeps the style**, and Enter at a paragraph's end
   gives the next paragraph the style's `w:next` (it moved from the page
   item into the styles controller's key filter, so a Word document's own
   Normal follows its headings, not Write's).
7. **Format Painter** (`write_painter.h`): once on a click, until Esc on a
   double click, Ctrl+Shift+C / Ctrl+Shift+V; looks only, never content.
   **Navigation pane** (`write_navigation.h`): headings by outline level,
   go, collapse, Move Up / Move Down with the whole section. Track Changes
   moves to Word's own Ctrl+Shift+E to free Ctrl+Shift+C.

**Consequences.** Lists and styles made or changed in QindaWrite open in
Word as Word would have written them, and an untouched Word list keeps its
numbering part. The editing control no longer hands Enter, Tab and
Backspace to Qt first: a key filter (lists, painter, styles) sees them.
Not done: picture bullets; Word's "link level to style" (a list level's
`w:pStyle`); a table style's conditional rows and columns are shown after
the next open (its whole-table borders and shading at once); the first
line's offset after a number is not re-laid while typing; list items
pasted from another document join a list of this one that has the same
`w:numId`; the Navigation pane moves sections with buttons, not by drag;
style definitions cannot be changed while a header or footer is open;
Modify Style's Numbering offers none, bullets or 1. 2. 3. QindaTK gaps,
reported and not worked around in the app: no character-map control
(Define New Bullet offers Word's symbols and takes any typed or pasted
character), no gallery control with live previews (the sixteen slots are
ribbon buttons), no drag source on `Tk.TreeRow` (section moves are
buttons), dock side lanes that never shrink below their extents (the two
panes' extents are chosen to fit a 520 px window together), and
`Tk.Scroll` revealing a refocused item by its whole height, so the page
scrolls when focus returns to it after a dialog closes (M70's dialogs do
the same).

## D-081: QindaBooks: owner pay, estimated taxes and payroll (federal + Colorado)

**Date:** 2026-10-08, amended 2026-10-09 · **Status:** accepted (QuickBooks
parity: owner pay, estimated taxes and payroll; M71, amended by M71b;
supersedes the "Payroll" item of the out-of-scope list in
[books.md](books.md#out-of-scope--plainly) and in D-077)

**Context.** A small business pays its owners according to how the IRS
taxes it: a sole proprietorship or single-member LLC that never elected
otherwise reports on Schedule C, a business whose Form 2553 was accepted
(the CP261 notice) is an S corporation, a multi-member LLC is a
partnership. Each pays its owners differently — owner's draws with
quarterly estimated taxes, or a reasonable salary through payroll with the
rest as distributions — and QuickBooks offers both. QindaBooks had no
payroll; M68 left a minimal employees list for payroll to extend.

**Decision.**

1. **The tax tables are data, one file per year, every value sourced.**
   `libs/books_payroll` (Qt Core only, pure computation over the new
   `books_money` target, so it needs no Qt Sql) reads
   `payroll_<year>.json` (schema 1): rates, wage bases, brackets,
   allowances, thresholds, due-date rules and holidays, each traced in
   [payroll-tax-tables.md](payroll-tax-tables.md) to the publication and
   revision it came from. No rate is written in code; a year without a file
   is refused in plain words; a value an official source could not confirm
   is listed `unconfirmed` in the file and noted on every paycheck or
   estimate that used it. Employer-specific values — the UI rate CDLE
   assigned, the FAMLI shares, the deposit schedule, the Colorado filing
   frequency, the city — are company settings.
2. **Computation follows the publications line by line.** Federal income
   tax by Publication 15-T Worksheet 1A (the percentage method, a 2020-or-
   later Form W-4 or an earlier one; supplemental wages at 22 %/37 %);
   social security with the year's wage base, Medicare and Additional
   Medicare; FUTA; Colorado withholding by DR 1098 (DR 0004 lines 2 and 3,
   the no-certificate rules, whole dollars); Colorado UI part by part; FAMLI
   (employee share capped at half); the city occupational privilege taxes.
   Cents round half-up at each percentage line; federal whole-dollar
   withholding is a company setting. Every worksheet line is kept with the
   paycheck and shown.
3. **Employer shares accrue on running totals.** The employer's social
   security, Medicare, FUTA and UI on a paycheck are the rate times the
   quarter's (FUTA: the year's) wages so far, less what earlier paychecks
   accrued — so Form 941 line 5, Form 940 and the UI report agree with the
   books to the cent. Form 941 line 7 carries the employee side's fractions
   of cents, as the instructions say.
4. **One setting decides how the owner is paid.** `PayrollSetup.entity`:
   *unsure*, *scheduleC*, *sCorporation*, *partnership*. A Schedule C or
   partnership owner takes **owner draws** (equity, never an expense) by
   check — through the M68 check queue and its confirm step — or by
   transfer, pays **estimated taxes** planned from the books' profit (Form
   1040-ES worksheet with Schedule SE, Additional Medicare, the simplified
   QBI deduction and the safe harbors; Colorado DR 0104EP), records each
   payment as an owner's draw marked with its year and installment, and
   sees the share of each draw to **set aside**, moved to a tax savings
   account on request; such an owner is never paid by paycheck and takes no
   shareholder distribution. An S corporation pays its owner-employee
   **wages** (Officer Wages) through payroll and the rest as **shareholder
   distributions**, never draws; what salary is reasonable is the business's
   and its accountant's call — QindaBooks records it, it does not compute
   it. "Not sure" keeps both ways open, and the setup explains how to tell.
5. **Payroll extends M68's employees.** `employee_payroll` (one row per
   `employees.id`): legal name and SSN, address, dates, pay type, rate and
   schedule, the W-4 and DR 0004, Colorado withholding on or off, the city,
   the owner-employee and more-than-2 % shareholder flags, and the
   deductions (Section 125, 401(k) or SIMPLE by amount or percent, a
   shareholder's health premium, one after-tax deduction). A paycheck is a
   document (`DocKind::Paycheck`, 20) with a `paychecks` row — keyed by the
   document, immutable — holding every wage base and tax as computed and
   its worksheets. It posts Dr Wages or Officer Wages (gross), Dr Payroll
   Taxes (the employer's taxes), Cr each Payroll Liabilities sub-account,
   Cr the bank (net). It is never edited: Adjust voids it and writes the
   corrected one (`replaces_doc_id`); the M68 queue numbers it like any
   check, and because renumbering keeps the document id the payroll row
   stays live. Liabilities are derived from the live paychecks per agency,
   period and due date (the deposit schedule's monthly or semiweekly
   periods and the $100,000 next-day rule, FUTA's $500 carry, Colorado's
   filing frequency, quarterly UI, FAMLI and OPT); a
   `PayrollLiabilityPayment` (21) clears the accounts, a difference of up
   to $1.00 posting to Payroll Taxes, more than is owed refused.
6. **Forms are reports.** Form 941 (and Schedule B), Form 940, the W-2s and
   W-3, Colorado DR 1094, DR 1093, the UI and FAMLI wage reports, and
   QuickBooks' Payroll Summary, Payroll Liability Balances, Employee
   Earnings Summary and Paycheck History are `ReportTable`s: on screen, on
   paper, PDF, CSV and Excel through the existing report path, every line
   of the form shown. The SSA's EFW2 W-2 file (Publication 42-007, tax year
   2026) is written after validating it. **No e-filing and no e-payment**:
   the app says where each return is filed and each deposit paid.
7. **Identity numbers stay in the company file.** SSNs and EINs leave it
   masked to the last four digits, except the edit fields and the copies
   saved for filing (W-2, W-3, UI and FAMLI PDFs; the EFW2 file) — never in
   the audit log, a note, a notification, an error or test output.
8. **Schema version 5** adds `employee_payroll`, `paychecks`,
   `payroll_payments` and `owner_payments`, and owners become a party kind
   (`PartyKind::Owner`, 3 — QuickBooks' "Other Names") so a draw check has
   a payee and an address. A version-4 file is backed up and migrated.

**Consequences.** A Payroll menu (ten commands), a Payroll ribbon tab, an
eighth workspace (Payroll, Ctrl+8) and thirteen new reports (39 in the
catalog); paychecks print on voucher checks with the pay stub. The setup
screen and [payroll-tax-tables.md](payroll-tax-tables.md) say once that the
numbers come from the official tables, with their dates, and that a
business should confirm how the IRS taxes it and have a tax professional
review its first payroll and its first estimate. Not done: e-filing and
e-payment, direct-deposit files, Colorado's own electronic W-2 file, the
annualized installment method, the QBI deduction above the threshold (Form
8995-A), nonresident-alien withholding, Forms 943/944, and any judgement of
reasonable compensation.

**Amended 2026-10-09 (M71b): a general accounting app.** QindaBooks is for
any business, so payroll and owner pay no longer assume one state or one
kind of business:

1. **Business types.** `EntityTax` adds *cCorporation* and *nonprofit* to
   *scheduleC* (a sole proprietorship or single-member LLC),
   *partnership* (or multi-member LLC), *sCorporation* and *unsure*; the
   setup addresses "the business" and explains each. How owners are paid
   follows the type (`ownerPaymentAllowed`): owner's draws — with the
   estimated-tax planner, estimated payments recorded as draws and the
   set-aside — for a sole proprietorship or partnership; salary through
   payroll plus shareholder distributions for an S corporation; salary
   plus **dividends** (a new owner payment kind, debiting retained
   earnings) for a C corporation; no owner pay for a nonprofit, whose
   people are paid through payroll. "Not sure" leaves every way open. A
   sole proprietor or partner is still never paid by paycheck.
2. **Colorado is a choice.** Federal taxes are built in for every business;
   Colorado — the first state with built-in tables (wage withholding, UI,
   FAMLI, city taxes, DR 0104EP estimates, the DR 1094/DR 1093/UI/FAMLI
   worksheets) — applies only when the business chooses it
   (`PayrollSetup.colorado`). A business elsewhere sees none of Colorado's
   accounts, paycheck lines, liabilities, forms or open questions, and
   names its state for Form 940 line 1a.
3. **Payroll tax items for any other state or locality.** A business defines
   its own items (`payroll_items`): a name, the employee's or the
   employer's side, a flat percentage, an optional wage base and annual
   limit per employee per year, a liability account (created under Payroll
   Liabilities when none is chosen), the agency and a due schedule
   (monthly, quarterly or annually; a due day in the following month). For
   state income tax withholding where no built-in table exists, an item of
   kind *withholding* takes the flat percentage and/or fixed extra amount
   per paycheck each employee carries — labelled user-entered everywhere.
   Paychecks compute them as entered (books_payroll `computeCustomItem`) and
   keep what each took (`paycheck_items`, immutable); liabilities, Pay
   Payroll Liabilities, the pay stub (one shared `payStubLines` for paper
   and screen) and the payroll reports include them. The built-in forms
   stay federal and Colorado. No other state's formulas are built in, and
   nothing is e-filed.
4. **Schema version 5** (not yet released) gains `payroll_items`,
   `paycheck_items` and `employee_payroll.custom`; the version-4 migration
   is unchanged in kind.
5. **Two commands** join the Payroll menu (twelve now) and its ribbon tab:
   *Payroll Tax Items…* (`booksPayrollItemsAction`) and *Pay Dividend…*
   (`booksDividendAction`). No command id is renamed or reused.

## D-078: QindaCalc: structured references, chart sheets, array formulas

**Date:** 2026-10-09 · **Status:** accepted (M69; the owner's workbooks use
Excel tables, charts and comments and must open, edit and save with nothing
missing and still open in Microsoft Office; closes D-075 item 6 and the
formula limits D-069 and D-075 recorded)

**Context.** After M66 a table's formulas (`=[@Qty]*[@Price]`,
`=SUM(Sales[Amount])`, a totals row) loaded as unevaluated `#NAME?`
formulas; a chart sheet opened as an empty sheet and saved without its
chart; a Ctrl+Shift+Enter array formula kept only its anchor and saved as
an ordinary formula; array constants (`{1,2;3,4}`) did not parse; a range
where a function wants one value was `#VALUE!`, where Excel intersects it
(older formulas) or applies the function to each element (dynamic ones);
relative references in a defined name evaluated as anchored at A1; and
functions business workbooks use (the database family, AGGREGATE,
FREQUENCY, TRANSPOSE, MMULT, the array-shaping family, base conversions)
were missing.

**Decision.**

1. **Structured references are references** (`structured_ref.h`, a
   `StructRef` parser node): `Table1[Sales]`, `[@Sales]`,
   `Table1[[#This Row],[Sales]]`, `[#All]`, `[#Headers]`, `[#Data]`,
   `[#Totals]`, `[[#Headers],[#Data]]`, `[[#Data],[#Totals]]`, column ranges
   `[[Jan]:[Mar]]`, `Table1[]`, Excel's `'` escapes, and a table's bare name
   for its data rows (`SUM(Table1)`). Every evaluation resolves against the
   sheet's `TableSpec`, never a remembered address, so a reference follows
   its table; column names match without case; a missing table, column or
   part is `#REF!` and `[@…]` outside the data rows `#VALUE!`. The
   dependency index holds the cells reached now and is refreshed when a
   table changes (`Workbook::refreshStructuredRefs`).
2. **Two spellings, converted only at the package boundary.** The engine
   stores and shows the formula bar's (`[@Sales]`, unqualified inside its
   own table); the file has Excel's (`Table1[[#This Row],[Sales]]`, always
   qualified) in `<f>`, `calculatedColumnFormula` and `totalsRowFormula`.
   `xlsx_formula.h` converts both ways token by token, given the table
   holding the cell; `_xlfn.SINGLE(…)` is the formula bar's `@`.
3. **A table is edited the way Excel edits it** (`table_edit.h`,
   `table_refs.h`, `structure_tables.cpp`). Typing a header renames the
   column and every reference to it — cells, defined names, calculated
   columns, in one walk; a blank header becomes `Column<N>`, a duplicate is
   numbered. A value typed just below a table without a totals row, or just
   right of it, grows the table. A formula typed into an otherwise empty
   data column fills the column and becomes its calculated column (read and
   written as `calculatedColumnFormula`); rows added by typing, inserting or
   growing get it. Rows and columns inserted inside a table grow it (new
   columns are named); a deleted column takes the references to it to
   `#REF!` and shrinks a column range over it. **Insert ▸ Table** (Ctrl+T)
   makes `Table<N>` over the selection or the data around the cursor, with
   filter buttons; **Data ▸ Total Row** adds or removes the totals row
   (`Total` and `SUBTOTAL(109,[Last])`, 103 for a text column), written with
   Excel's `totalsRowFunction` (sum, average, count, countNums, max, min,
   stdDev, var from SUBTOTAL 101–110) or `custom` with `totalsRowFormula`,
   and `totalsRowLabel`. The ribbon's Insert ▸ Tables group carries both
   (new ids `calcInsertTableAction`, `calcTableTotalRowAction`).
4. **Chart sheets are sheets with a chart** (`Sheet::isChartSheet`,
   `xlsx_read_drawings.cpp`, `xlsx_carry_chartsheet.cpp`). A chart sheet
   keeps its place in the tab strip; while it is active the window shows its
   chart sized to the window where the grid was, and cell commands are
   refused with a message. A save copies the chartsheet part, its drawing,
   chart and chart style parts verbatim in its place in the sheet order
   (QXlsx writes an empty worksheet there; the carry stage swaps it out and
   re-points the workbook relationship). The only text that changes is the
   chart's `<c:f>` data references, which follow renamed sheets and
   inserted or deleted rows and columns through the data sheets' edit
   journals (D-075 rule 4). A chart sheet can be renamed, moved, hidden and
   deleted; it cannot be duplicated or created in QindaCalc.
5. **Array formulas** (`spill.cpp`, `Cell::arrayRange`). Array constants
   (numbers, text, booleans, errors; `,` between columns, `;` between rows)
   parse, print and evaluate. A legacy array formula (`<f t="array" ref>`
   without the dynamic-array mark) is one formula over its block: evaluated
   once and laid out as Excel does — a single value, row or column repeats
   to fill the block, anything else past the result's size is `#N/A` — and
   written back on the anchor with the members' cached values. The formula
   bar shows `{=…}`; Ctrl+Shift+Enter (or typing `{=…}`) enters one over the
   selection; changing or clearing part of an array, or inserting or
   deleting rows or columns through one, is refused with Excel's message;
   the whole block can be changed or cleared. Not in a table or a merged
   cell, as in Excel.
6. **Lifting and implicit intersection** (`eval_lift.h`, `ArrayMode`). In a
   dynamic-array formula — every formula typed in QindaCalc, a `cm`-marked
   one from a file, an array formula — a function over a range where it
   wants one value is applied to each element: `=LEN(A1:A3)` spills. A
   formula Excel stored without the mark keeps pre-2019 semantics: implicit
   intersection with its own row or column (`=A1:A10*2` in row 5 reads A5),
   what Excel 365 shows as `@`. The engine finds those arguments by
   watching which ones a function reads as one value (no per-function
   table). Parameters Excel types as arrays (SUMPRODUCT, MMULT, MDETERM,
   MINVERSE, TRANSPOSE, FREQUENCY, the SUMX* family, LOOKUP, INDEX's array,
   AGGREGATE's data) take arrays in both modes. INDEX returns a reference
   (`INDEX(…):INDEX(…)` is a range), as in Excel.
7. **Names, comparisons, functions.** Relative references in a defined
   name follow the cell using it (Excel stores them relative to A1). The
   comparison operators follow Excel: a blank equals `""`, 0 and FALSE, and
   text compares without case, so `LOOKUP(2,1/(A:A<>""),A:A)` finds the
   last entry. Omitted arguments (`IF(A1,,1)`) parse. A number stored as
   text matches a numeric COUNTIF/SUMIF criterion (and a text criterion over
   one no longer throws out of the recalculation). New functions: DSUM,
   DCOUNT, DCOUNTA, DAVERAGE, DMAX, DMIN, DGET, DPRODUCT, DSTDEV, DSTDEVP,
   DVAR, DVARP; AGGREGATE, FREQUENCY, PERCENTRANK(.INC/.EXC), KURT, SKEW,
   SKEW.P, PERMUT, PERMUTATIONA, COMBINA, CONFIDENCE(.NORM), BINOM.DIST,
   POISSON.DIST, EXPON.DIST (and the old names), GAMMA, GAMMALN(.PRECISE),
   FISHER, FISHERINV, PEARSON; SINGLE, TRANSPOSE, MMULT, MDETERM, MINVERSE,
   MUNIT, CHOOSECOLS, CHOOSEROWS, TAKE, DROP, VSTACK, HSTACK, TOCOL, TOROW,
   EXPAND, WRAPROWS, WRAPCOLS; DEC2BIN … HEX2OCT, BIN2DEC, OCT2DEC,
   HEX2DEC, DELTA, GESTEP, BITAND, BITOR, BITXOR, BITLSHIFT, BITRSHIFT,
   DOLLAR. ROW and COLUMN over a range give arrays; PERCENTILE and QUARTILE
   take arrays.
8. **Sizes and cells come from the sheet part** (found by
   `tst_calc_io_corpus` over QXlsx's own Excel test files). The reader walks
   the cells that exist — not the rectangle out to the last one, which hung
   on a single cell in row 1,048,576 or column XFD; it takes row heights only
   from rows that state one (before, every row of the used range got the
   sheet default and was saved back with `customHeight="1"`, so Excel no
   longer fitted those rows to their text) and column widths from `<cols>`
   and `<sheetFormatPr>` itself (QXlsx's per-column lookup is quadratic);
   the writer sets a run of equal widths in one call.

**Consequences.** A workbook with tables, a chart sheet and array formulas
opens with its values and saves with its formulas spelled as Excel spells
them; every package the tests write is schema-valid with every relationship
resolving, the chart sheet's parts come back byte for byte, and LibreOffice
25.2 re-opens the outputs with the same values. Expected function values
come from headless LibreOffice where it agrees with Microsoft's
documentation (`tests/fixtures/functions/functions_m69.tsv`); where it
differs (PERCENTRANK's truncation, out-of-range error kinds, SKEW.P, which
it lacks, EXPON.DIST below 0) they are worked by hand. Undo snapshots and
the recovery payload carry calculated columns, totals rows, array blocks
and chart sheets. `tst_calc_io_corpus` re-saves a list of real workbooks
and compares aggregate counts (run on the laptop by the lead). Behaviour
changes: a range where one value is wanted is no longer `#VALUE!`; text
comparisons ignore case (EXACT is the case-sensitive test); INDEX returns
references; `eval.h`'s "no implicit intersection" (plan section 7.2) is
gone; a saved sheet gives only the rows that had a height of their own one.
Limits: no completion of table and column names while typing (the
toolkit's text field offers no completion list — a QindaTK gap); a legacy
formula that intersects is shown without Excel 365's `@`, and entering it
again makes it a dynamic formula, which may spill; SUBTOTAL and AGGREGATE
do not skip hidden or filtered rows, so a totals row over a filtered table
counts every row; legacy array arithmetic inside an ordinary function's
argument stays element-wise (D-038) where pre-2019 Excel intersects;
tables cannot be renamed in QindaCalc, and a duplicated sheet's tables are
renamed while references qualified with the old name keep meaning the
original; a formula whose result is an empty cell (`=A1` of a blank,
`IF(TRUE,,1)`) shows nothing where Excel shows 0, as before; a sheet whose
cells reach both its last row and its last column (`XFD1048576` with
anything in column A) still takes QXlsx's writer about half an hour, because
it walks the used rectangle to write row spans (QXlsx is vendored
unpatched); Microsoft
Excel itself was not available to open the outputs.

## D-079: QindaWrite: Word's table, paragraph and font formatting

**Date:** 2026-10-09 · **Status:** accepted (owner request: every app at par
with its Office counterpart, "nothing missing that somebody would need"; M70,
builds on D-068)

**Context.** Of the owner's 590 Word documents 88 % have tables, 79 % cell
shading and 41 % lists. QindaWrite read and kept Word's table and paragraph
formatting (D-068) but could only insert or delete rows and columns and merge
cells: no shading, no borders, no table, row or cell properties, and no
Paragraph, Font, Tabs or Borders and Shading dialog. Insert ▸ Table made Qt's
HTML-style table (a frame line around spaced cells), which has no per-edge
borders to format. Qt's text model also lacks most of what those dialogs set:
leaders on tab stops, a paragraph's own spacing (the reader folds Word's
after + before into one margin), borders as Word writes them, underline
styles beyond its six, double strikethrough, hidden text, kerning.

**Decision.**
1. **Word's values are the model of what Qt cannot hold**
   (`docx_properties.h`, offsets 60–81): a paragraph's own spacing,
   contextual spacing, outline level, tab stops with alignment and leader,
   its borders; a run's Word underline name, double strikethrough, hidden,
   kerning; a table's borders, preferred width, indent, layout and default
   cell margins; a cell's own borders and margins; a row's height rule and
   "can't split". Borders are kept in Word's terms (`docx_borders.h`: line
   style, eighths of a point, RRGGBB or auto, space in points). The reader
   sets them from the effective markup, the import snapshots include them,
   and the writer re-derives only what changed (D-068 rule 3) — for borders
   side by side, so a side the user did not touch keeps its source element,
   theme colour included.
2. **The display follows the Word value**, through the one set of
   functions the commands use (`docx_table_format.h`,
   `docx_paragraph_format.h`, `docx_metrics.h`): borders as Qt's collapsed
   per-side cell borders, margins as padding, row heights as padding
   (`kRowPad` remembers what a height added, so a new one replaces it), a
   paragraph's spacing as the reader's folded margins moved by what Word's
   sum moves by (the display extras stay), line spacing with Word's line
   metrics, tab leaders painted by `drawTabLeaders` beside the paragraph
   borders on screen, paper and PDF.
3. **Commands do what Word does.** Borders on some cells go into those
   cells' own `w:tcBorders`, and the cell across an outer edge takes the same
   side (Word resolves a shared edge between both cells; Qt draws the wider);
   on the whole table they go into `w:tblBorders` and the cells' own sides
   they cover are dropped. A single-edge command toggles off only an edge
   already drawn with the pen. Shading is `w:shd w:val="clear"
   w:color="auto" w:fill="RRGGBB"` (no theme). Insert ▸ Table makes Word's
   Table Grid table; a Qt table from HTML takes Word's model at its first
   formatting command. Sort and Convert move whole rows with their cell
   formats and Word markup. Paragraph, Tabs, Font, Borders and Shading and
   Table Properties apply only what the user touched, so a mixed selection
   keeps the rest.
4. **Every command is a persistent `ActionEntry`** (ids `writeBorders…`,
   `writeTable…`, `writeCase…`, `writeFontAction`, `writeParagraphAction`,
   `writeTabsAction`, `writeShading…`, `writeTextToTableAction`) in the
   menu tree and on the ribbon — Home (Font…, Change Case, Shading, Borders,
   Paragraph…), Insert ▸ Tables, Layout ▸ Paragraph and Word's contextual
   **Table Design** (shading slot, pen style, weight and colour, Borders)
   and **Table Layout** (Select, Properties, Delete, rows and columns,
   merge, AutoFit, distribute, the nine alignments, Sort, Repeat Header
   Rows, Convert to Text) — one undo step each, the dialogs in QML with
   QindaTK controls only.
5. **Line and Page Breaks drive the pagination**: the Paragraph dialog asks
   `KeepRules` (`write_pagination.h`) to lay the keep rules out again, and
   repeated header rows repeat on each page through
   `QTextTableFormat::headerRowCount`.

**Consequences.** A table or paragraph formatted in QindaWrite opens in Word
as Word would have written it, and an edited Word table keeps every
untouched cell's markup. Typing into a shaded cell no longer gives the text
the cell's shading (Qt hands out the cell's format at a cell's start;
`withoutCellProperties` strips it, for typing and for a cell paragraph's
mark). Write's existing numeric dialog fields (Insert Table, Page Setup,
Picture) now reach the host: QindaTK's `NumberField` leaves `value` to the
host (QindaTK D-198) and the dialogs never echoed it, so a typed value was
lost. The ruler now moves each selected paragraph's indent and keeps the
rest of that paragraph's format (it merged the caret paragraph's whole
format, Word markup and tab stops included, into the others). Shown
approximately, kept exactly: underline styles Qt lacks (double,
thick, words, heavy, long) as one line, double strikethrough as one, hidden
text shown, bar tabs not drawn, exact row heights as at least (Qt cannot
clip a row), Word's automatic text colour on dark shading shown black, a
table style's conditional borders not redrawn after a whole-table command.
Paragraph borders do not reach HTML export (Qt's writer has none); table
shading and borders do. Rows with vertically merged cells are not sorted.

## D-077: QindaBooks: purchase orders, time tracking, check printing workflow

**Date:** 2026-10-08 · **Status:** accepted (owner request: every app at par
with its Microsoft Office / QuickBooks counterpart, "nothing missing that
somebody would need"; M68, closes what D-071 left open)

**Context.** D-071 made QindaBooks reachable from QuickBooks and printed
checks, and recorded what a QuickBooks user still could not do every week:
order from a vendor and receive against the order, enter time and bill it,
print a run of checks with numbers given at printing, and correct a printer
that feeds the stock off by a little. Payroll was then out of scope; the
owner has since put it in scope as its own milestone (M71), built on this
one.

**Decision.**

1. **A purchase order is a document that never posts.** `DocKind::
   PurchaseOrder` (19) with QuickBooks' fields — vendor, date, number
   (`PO-` + a counter in settings), expected date, ship-to, vendor message,
   memo, lines with an item or a category, quantity, rate, amount and a
   customer:job — through the forms path for print, PDF and e-mail. Status
   is derived: Open, Partially received, Closed (by hand, the whole order or
   one line, or because everything was received), Void.
2. **Received quantities are derived from live bills, never stored.** A bill
   line that receives an order line names it (`document_lines.po_line_id`);
   a line's received quantity is the sum over non-void bills. Voiding a bill,
   or editing it so the line is gone, puts the quantity back with no
   bookkeeping of its own. Receipts are checked where bills are validated
   (no more than remains, the order's vendor, not a closed line); an order a
   live bill receives cannot be voided, loses no received line and keeps its
   vendor. To keep those links through edits, a document rewrite now keeps
   the id of every line it already had (`Documents::write`, kept ids
   re-inserted before new lines).
3. **Billed time is derived the same way.** An invoice line that bills a
   time entry names it (`document_lines.time_entry_id`); an entry is billed
   while a non-void invoice (a draft included) has such a line. Billed time
   cannot be edited or deleted; voiding the invoice or removing the line
   unbills it. The invoice line bills hours to two decimals, half-up (20
   minutes = 0.33 h), at the employee's default hourly rate when one is set,
   else the service item's price; the entry keeps exact minutes and the time
   reports total minutes (a new `Duration` report column, h:mm on screen, in
   PDF and CSV, `[h]:mm` numbers in Excel).
4. **Time is entered for an employee or a vendor.** A minimal `employees`
   list (name, contact fields, active, optional default hourly billing rate)
   — not a party kind — and vendors for contractors; a time entry names
   exactly one (a CHECK in the file). Payroll (M71) extends this list in its
   own schema version; it holds no pay rate, tax field or identity number.
   The weekly timesheet writes a person's week in one SQL transaction.
5. **The check queue numbers checks at print time, through the ledger's
   edit.** A check, or a bill payment drawn on a bank account, can be saved
   to print later: it posts at once without a number (`documents.to_print`).
   Printing gives the chosen checks consecutive numbers from the account's
   next number (`next_check_number:<account>` in settings, never below one
   past the highest number used). Because a posted transaction's number is
   immutable (D-045), giving or taking a number voids the live transaction
   and posts the same lines again under the new number — refused for a
   check that has cleared or sits in a closed period. After printing the
   user says which printed; a misprint goes back to the queue and its number
   is recorded as a void check (number, payee, account, the payment it was
   for), so the checkbook has no gap; "nothing printed" takes the run back
   with its numbers unused.
6. **Printer alignment is per user, per printer name, applied when the page
   is painted.** Offsets in inches (hundredths) or millimetres (tenths), at
   most an inch either way, kept as typed in
   `$XDG_CONFIG_HOME/qindaoffice/books/check-alignment.json` — not in the
   company file, because one printer serves every company the user keeps.
   The check painter shifts the whole sheet by the offset of the printer the
   job goes to (looked up from the QPrinter at paint time); a PDF is never
   shifted. An alignment test page prints a sample check with a mark at each
   field's anchor and a scale in tenths of an inch.
7. **QuickBooks purchase orders come in through IIF.** `PURCHORDR` blocks
   (on QuickBooks' non-posting "Purchase Orders" account) were refused as
   unmapped accounts; they now become purchase orders (vendor, number,
   expected date, ship-to, lines with item, quantity, rate and customer:job;
   `PAID Y` closed) and are skipped when already in the books.
8. **Schema version 4** adds the columns and tables above
   (`documents.ship_to`, `to_print`; `document_lines.po_line_id`,
   `time_entry_id`, `closed`; `employees`; `time_entries`) and seeds the
   purchase-order counter for older files; opening a version-3 file backs it
   up and migrates it.

**Consequences.** Purchase orders, time and the check queue are in the menus
(Expenses, a new Time menu), the ribbon (new Purchases and Time tabs), a
seventh workspace (Time, Ctrl+7) and a purchase-orders tab in Expenses; the
bill editor offers the vendor's open orders and the invoice editor the
customer's unbilled time. Reports gain Open Purchase Orders, Time by Job,
Time by Name and Unbilled Time by Job (26 in the catalog). A number given at
printing leaves a voided transaction behind it in the history, as every edit
does. Not done: a customer:job on a bill line is stored but not posted (no
job costing), billing rate levels and billable expenses, blank-stock (MICR)
checks and words in other languages, QuickBooks time (TIMEACT) and employee
(EMP) IIF import, and payroll itself (M71).

## D-080: QindaWrite: Word forms (content controls) kept and filled in

**Date:** 2026-10-08 · **Status:** accepted (owner request: "open, edit and
save … openable in Microsoft Office"; builds on D-068)

**Context.** Word forms and templates are built from content controls
(`w:sdt`): check boxes, drop-down lists, date pickers, placeholder text,
and the wrappers Word puts around a table of contents or a cover page. The
reader showed their content but a save dropped every control: a form came
back from QindaWrite as plain text.

**Decision.** Model the control, not just its content (`docx_controls`).
Runs inside an inline control carry its key (`kContentControls`);
paragraphs and tables inside a block-level one carry it on their formats
(`kBlockControls`); `WordParts::contentControls` keeps each control's own
`w:sdtPr`/`w:sdtEndPr`. The writer groups tagged content back into `w:sdt`
elements (inline ones as the outermost run grouping, block-level ones
around paragraphs and tables, a cell ending in one still counts as ending
in a paragraph) and patches the kept properties from the text: a check
box's `w14:checked` from its symbol, a list's `w:lastValue` from the chosen
item, a date's `w:fullDate` from its text, and edited content loses
`w:showingPlcHdr` and `w:dataBinding` (a bound control would be refilled
from its XML by Word). The state lives in the text, so Undo needs nothing
else. In QindaWrite a click fills the form (`WriteControls`,
`FormFieldPopup.qml`): a check box's symbol toggles, a list opens its
items, a date opens `Tk.CalendarPicker`, a placeholder is selected so
typing replaces it in ordinary ink.

**Consequences.** Forms round-trip; LibreOffice renders the output. Not
done: repeating sections (row/cell-level controls), interactive controls in
headers and footers, inserting new controls (Word's Developer tab), legacy
`FORMTEXT`/`FORMCHECKBOX` fields. The page view no longer jumps when focus
returns to it from the calendar or the find bar: that was a QindaTK `Scroll`
focus-reveal bug, fixed there (QindaTK D-309).

## D-076: QindaShow: tables, chart data and notes edited in place

**Date:** 2026-10-08 · **Status:** accepted (owner request: Office parity,
"nothing missing that somebody would need"; M67, builds on D-070 and D-068)

**Context.** M62 (D-070) opened and saved PowerPoint decks natively but
stopped at what QindaShow could draw: table cells could not be edited in
place, charts were drawn from their cached values and carried verbatim,
speaker notes were a text field in a side panel whose edits regenerated the
notes slide from scratch, and only cut / fade / slide / zoom transitions and
a few entrance effects were understood. Of the owner's 18 decks 87 % have
tables, 93 % pictures, 33 % charts and 100 % speaker notes.

**Decision.**

1. **Tables are edited on the slide, as in PowerPoint.** A click into the
   selected table puts the caret in the cell under the pointer — the
   in-place editor over the cell's box inside its margins, the text bridge
   text boxes use (the run and paragraph formatting it does not show rides
   along, D-070), an empty cell typing in its region's look (the header's
   white bold) and the deck's font. A drag selects cells, Shift extends,
   Tab / Shift+Tab walk the cells, Tab in the last cell adds a row, Delete
   empties the selected cells, Enter / F2 edit, a drag on a column or row
   boundary resizes (the right and bottom edges resize the last column and
   row; the left and top edges and a 4 pt frame band move the table).
   Insert ▸ Table, the Table menu and the contextual **Table Design** /
   **Table Layout** ribbon tabs carry insert and delete rows and columns,
   merge, split (a merged block divided into equal parts; a single cell
   given grid lines the cells around it span), shading, ten border commands
   with a pen colour, the six table style options and distribute rows and
   columns. The model work is show_model's `table_edit.h` (`TableEdit`):
   merges are edited as a block list and written back onto every cell's
   gridSpan / rowSpan / hMerge / vMerge. Each command is one undo step
   (`ShapeEditCommand`, located by slide and shape id — it holds no
   `Slide*`).
2. **An edited table is written through its source.** `TableOrigin`
   (`show_table.h`, never part of equality) gives every row and grid column
   an id the edits keep; ids below the source counts are the rows and
   columns the reader read. The writer (`pptx_write_table.cpp`) maps each
   row, column and cell back: an unedited cell is its source `a:tc` byte for
   byte wherever rows or columns moved around it; a source row or column
   keeps its `a:tr` / `a:gridCol` (PowerPoint's a16:rowId / a16:colId
   included); `a:tblPr` keeps its `tableStyleId` and only changed options are
   patched into it. Because the model holds effective values, a cell that
   moves into another style region gets that region's look
   (`TableEdit::restyleText`), and the writer compares run formatting with
   the region's look factored out — text that only moved keeps its source
   `a:rPr` — and leaves colour and weight to the table style wherever they
   are the style's, so the table keeps restyling itself in PowerPoint. A new
   table takes the deck's default table style (`tableStyles.xml/@def`, else
   PowerPoint's Medium Style 2 – Accent 1) resolved against the slide
   master's theme (`newTableStyle`, `pptx_reader.h`), PowerPoint's Header
   Row and Banded Rows on and 0.4 in rows, and is written as a real `a:tbl`
   graphic frame.
3. **Chart data is edited in a data sheet and saved into the chart part
   and its workbook.** *Edit Chart Data…* (Shape menu, the contextual
   **Chart** tab) opens the chart's sheet in QindaTK's EditableGrid —
   series across, categories down, lettered as the embedded workbook lays
   them out — with the kinds the renderer draws (column and bar clustered /
   stacked / 100 %, line, stacked line, area variants, pie, doughnut,
   scatter). The writer never re-derives a chart (`pptx_write_chart.cpp`):
   it copies the SOURCE chart part, recomputes the series formulas (`c:f`)
   for the data's new extent where the first series' formulas placed it
   (series in columns or in rows, on the sheet they name), refills the
   caches PowerPoint draws from, adds series as copies of the last one (in
   the model's colour, else the chart's palette) and drops removed series
   and per-point overrides past the last point; a kind change rebuilds the
   first plot in the new element's schema order with the axes the kind
   needs (`pptx_write_chart_kind.cpp`). The embedded workbook
   (`c:externalData`) is rewritten through **calc_io** (`chart_workbook.h`):
   read, the data written where the formulas point, the cells the old data
   held and the new does not emptied, the Excel table PowerPoint keeps over
   the data resized with it — so PowerPoint's own Edit Data opens on the
   same numbers. show_model therefore links calc_io (library to library, as
   books_io and plan_output do). A chart linked to an outside workbook keeps
   its link; a chart without a readable `.xlsx` gets a new one. The stale
   chart part never reaches the package: the frame's reference comes off
   before the frame is carried, and the slide writer no longer carries the
   source shape tree (which copied every part any shape named — deleted
   pictures' media included — into the package).
4. **Speaker notes are edited under the slide and saved into their notes
   slide.** The notes pane sits under the slide behind a splitter
   (`SlideEditor.qml`; View ▸ Notes shows and hides it, PowerPoint's Normal
   view); the side panel keeps transition and layout. Typing is undoable,
   one step per stretch of typing (`NotesEditCommand`). Edited notes go into
   the notes slide they came from — its slide image, header, footer and
   number placeholders and its formatting kept; a line that still reads as
   a source paragraph IS that paragraph (runs and spelling), any other line
   takes the look of the paragraph in its place. The presenter view shows
   the notes; Slide Show ▸ **Presenter View** (Alt+F5) shows it alone on a
   single screen. Screens are compared by name now: a screen-info object
   never equalled the window's screen, so one screen counted as two and the
   presenter covered the player. After the last slide the next preview reads
   "End of the show".
5. **More of PowerPoint's common effects** (widening D-070 point 4): the
   Wipe (from bottom; preset 22 subtype 4, `wipe(up)`) and Split (vertical
   out; 16 / 37, `barn(outVertical)`) entrances; Spin (emphasis 8,
   `p:animRot by="21600000"`) and Grow/Shrink (emphasis 6, `p:animScale` by
   150 %) — an emphasis shape is on the slide before its step, and a grown
   one stays grown for the rest of the show but not in the editor, the
   thumbnails or print; the Wipe and Split slide transitions (`p:wipe`,
   `p:split`); "slide" is labelled Push — it is written as PowerPoint's
   Push — and now pushes the outgoing slide too. Read and written with
   PowerPoint's presets (cross-checked against LibreOffice 25.2's PPTX
   export of the same effects), kept verbatim while unchanged, carried
   through `.fodp`.

**Consequences.** A PowerPoint table, chart or notes page edited in QindaShow
saves as PowerPoint's own markup around the edit: the rest of the table is
the file's, the chart's style and colour parts travel, the workbook holds the
new numbers. Speaker-notes typing joins the undo history (a test that
counted undo steps was updated). Limits: a combo chart edits its first plot
only; multi-level categories become one level after an edit; a kind change
drops per-point colours and data labels (these three closed by M82, D-091);
a chart whose source part is gone
(through `.fodp`) still saves as a picture of itself; a table pasted or
brought through `.fodp` is written fresh; notes stay plain text (the
formatting of unchanged lines is kept); Grow/Shrink always scales to 150 %
and the Wipe / Split directions are PowerPoint's defaults only. PowerPoint
itself is not available here: the markup follows PowerPoint's spelling and
is checked by the ECMA-376 schemas and LibreOffice; the owner's check in
PowerPoint is the manual gate (`docs/verification.md`).

## D-075: QindaCalc: hyperlinks, outlines, protection, carried parts, dynamic arrays

**Date:** 2026-10-08 · **Status:** accepted (M66, the Excel features QindaCalc
still lost or lacked after M61/D-069; docs/plans/office-parity.md)

**Context.** After M61 an Excel workbook opened with its real values, but a
save still dropped its links, its row and column grouping and hidden lines,
its sheet and workbook protection and the cells' locked/hidden flags, and
every part QindaCalc does not model — pivot tables and their caches,
slicers, timelines, query tables and connections, external links, the data
model and custom XML, threaded comments, form controls, printer settings,
the VBA project (D-068 rule 2 was not met for spreadsheets). FILTER, SORT,
UNIQUE and SEQUENCE were missing because nothing could spill (D-069's open
item).

**Decision.**

1. **Links are sheet data** (`hyperlink.h`): a range, an external address
   (URL, `mailto:`, a file; a `#fragment` stays in it) or a place in the
   workbook (`'Q1 Sales'!B2`, a defined name), display text and screen tip.
   Read from `<hyperlinks>` and the sheet's External relationships, written
   back the way Excel writes them (a place has no relationship). Inserted
   and deleted rows/columns move link ranges and rewrite places; a sheet
   rename requalifies them. Insert ▸ Link / Edit Link / Open Link / Remove
   Link; Insert ▸ Link gives the cell Excel's link look and Remove Link
   takes exactly that look away. **Ctrl+click** follows a link or a
   `HYPERLINK()` result: a place moves the cursor (another sheet becomes
   active); an address goes through the host's URL opener only for
   http(s), mailto, ftp(s) and existing non-executable local files —
   anything else (`javascript:`, a program) is refused with a message.
2. **Outlines** (`outline.h`): every row and column has a level 0–7, a
   hidden flag and a collapsed flag, the sheet its summary-below/right
   setting — Excel's own attributes (`<row outlineLevel hidden collapsed>`,
   `<col>`, `<sheetFormatPr outlineLevelRow/Col>`, `<outlinePr>`), so the
   model round-trips without interpretation. Hidden lines live there too,
   grouped or not: one source for the grid, the file and printing. Data ▸
   Outline ▸ Group / Ungroup / Show Detail / Hide Detail (rows, or columns
   for a selection made from the column headers); Format ▸ Hide and
   Unhide; the grid's outline gutter (level buttons, brackets, +/−) drives
   the same undoable operations; a hidden line has no band, and the cursor
   steps over it. Inserted lines take the shallower neighbouring level.
3. **Protection** (`protection.h`). Sheet and workbook protection keep the
   file's hash verbatim (algorithmName/hashValue/saltValue/spinCount, or
   the legacy 16-bit verifier). A password set in QindaCalc is hashed as
   Excel does: SHA-512 over a fresh 16-byte salt and the UTF-16LE password,
   iterated 100,000 times with the little-endian counter; checking accepts
   SHA-1/256/384/512, MD5 and the legacy verifier. `CellStyle::locked`
   (default on) and `hiddenFormula` round-trip as the xf `<protection>`
   QXlsx cannot write (post-pass). On a protected sheet, edits to locked
   cells and every action the sheet's flags lock (format, insert/delete
   rows and columns, sort, links, outline, Lock Cell / Hide Formula) are
   refused with a status message naming Review ▸ Unprotect Sheet; a hidden
   formula shows only its value. The workbook's structure lock refuses
   adding, deleting, renaming, moving, hiding and showing sheets. Review ▸
   Protect Sheet… / Unprotect Sheet… / Protect Workbook… / Unprotect
   Workbook… (the dialog says protection is not encryption); Format ▸ Lock
   Cell / Hide Formula.
4. **Carried parts** (`xlsx_carry*`, D-068 rule 2). On open the source
   package is reduced to what QindaCalc does not model and kept in
   `WorkbookSource::carried` (undo snapshots and recovery carry it); each
   sheet remembers its source part, code name and the structural edits made
   since (`SheetSource`, a journal that maps source positions to current
   ones). On save, after QXlsx and the post-pass, `RelationshipCopier`
   copies those parts in and wires them back while their sheet exists:
   pivot tables and caches (`refreshOnLoad="1"`, so Excel recomputes them
   from the edited data; the cache source follows renames and moved rows
   and columns), slicers and timelines with their caches, `extLst` entries
   and drawing anchors, query tables and connections, external links, the
   data model and custom XML, threaded comments and persons (moved with
   their cells), form controls (VML shapes renumbered into a fresh block),
   printer settings, and the sheet extensions that are not positional;
   sparklines and ignored-error ranges are kept unless rows or columns were
   inserted or deleted on their sheet. What cannot be carried is dropped
   with a warning — at open (cell pictures and linked data types, a package
   signature, chart sheets) or at save (a pivot table whose cells were
   deleted, a slicer whose PivotTable is gone, …) — and every relationship
   in the saved package resolves: never a broken package. **`.xlsm`** opens
   and saves natively, keeps its VBA project (and the project's signature)
   and code names, and never runs a macro; saving it as `.xlsx` warns that
   the macros are dropped.
5. **Dynamic arrays** (`spill.cpp`, `functions/dynamic_array.cpp`): FILTER,
   SORT, SORTBY, UNIQUE, SEQUENCE, RANDARRAY and the `A1#` spill reference.
   A dynamic formula's array result spills into real cells that name their
   anchor; content, a merge or a table in the way gives `#SPILL!` until it
   is cleared; FILTER with nothing left gives `#CALC!`; a spill is capped at
   262,144 cells. Every formula typed in QindaCalc is a dynamic-array
   formula, as in Excel 365; a formula from a file is one only when Excel
   marked it (`cm` → the XLDAPR cell metadata), so legacy array formulas
   keep their meaning. Written as Excel writes them: `<f t="array"
   ref="…" cm="1">` with `_xlfn._xlws.` prefixes, the spilled cells as
   cached values, and `xl/metadata.xml` with its relationship and content
   type.
6. **Not done** (the request's optional item): chart sheets still open as
   empty sheets and save without their chart (warned at open); structured
   references (`Table1[Sales]`) still stay unevaluated formulas (D-069).
   *(Closed by M69, D-078.)*

**Consequences.** A workbook from Excel survives a QindaCalc save with its
links, outline, protection, pivot tables, slicers, connections, threaded
comments and macros, and Excel refreshes the pivot tables on open.
LibreOffice 25.2 re-opens every M66 output, imports the carried pivot table
over the moved range and accepts the SHA-512 sheet password; it does not
import a workbook structure lock from any `.xlsx`. Behaviour changes: a
typed formula whose result is a range now spills (`=A1:A3` fills three
cells); Insert ▸ Link styles the cell; Ctrl+click follows links; a locked
cell on a protected sheet refuses edits. `office_ooxml` gains Excel's
extension prefixes (x15, xr, xr2, xr3, xda, xm, the slicer and timeline
drawing namespaces). Limits: legacy (Ctrl+Shift+Enter) array formulas keep
their anchor formula and the other cells' values and save as an ordinary
formula; array constants (`{1,2;3,4}`) still do not parse and scalar
functions over a range (`=LEN(A1:A3)`) do not spill yet (these three closed
by M69, D-078); protection is not encryption.

## D-074: QindaBase: Excel import, the complete Access import, file fields

**Date:** 2026-10-08 · **Status:** accepted (M65, the Base half of the owner's
Office-interchange request in D-068; docs/plans/office-parity.md)

**Context.** M49 (D-049 §7) imported an Access database as bare tables: types
guessed from text, no keys, no relationships, no queries, binary columns
garbled by mdb-export's raw output, and short date-times printed in the C
locale's two-digit years. There was no Excel import, the Excel export wrote
dates as text, and a record could not hold a picture or a document — the
everyday "staff photo" or "signed contract" field an Access user has.

**Decision.**

1. **Excel comes in through calc_io**, the reader QindaCalc opens workbooks
   with (formulas arrive as their cached values), and through the same plan
   and dialog as CSV. The cells state the types the text would only suggest
   (`base_xlsx_import.h`): all TRUE/FALSE → Yes/No; numbers under a date
   format → Date, or Date & time when the format shows a time or a value has
   one; numbers under a currency format (a currency sign, a `[$€-…]` tag or
   the file's own symbol) → Currency when every value fits its decimals;
   whole numbers → Whole number; other numbers → Decimal number; a column
   with any text cell → the CSV text rules. `CsvTable::types` carries the
   stated types (AGENT-CONTRACT in `base_csv.h`); the dialog picks the sheet
   and previews the first rows. `.xls` is refused with "save as .xlsx".
2. **Excel export is typed so it reads back as itself**: dates and
   date-times are date serials under `yyyy-mm-dd[ hh:mm:ss]`, money is units
   under a format that shows the file's symbol, Yes/No booleans, file fields
   their description. A table exported and imported again has the same
   types and values (a Decimal column whose values are all whole comes back
   as Whole number — Excel does not tell them apart).
3. **Access keeps its design.** The import reads `mdb-schema FILE postgres`
   — the one mdb-tools backend that prints keys, indexes, required fields,
   descriptions and relationships and keeps AutoNumber (`SERIAL`), Currency
   (`NUMERIC(15,2)`) and short dates (`DATE`) apart; it lower-cases names,
   so they are matched back case-blind to mdb-export's spelling — and
   `mdb-export -b hex` with ISO date formats, so OLE and binary columns
   arrive as bytes (file fields) and Replication IDs as their GUID text.
   AutoNumber keys keep Access's values (relationships depend on them).
   Relationships Access enforces are added with their cascades through the
   ordinary relationship plan; one Access does not enforce is reported, not
   created. A Currency column holding fractions of a cent becomes a Decimal
   number, and says so. Without mdb-schema the old text detection runs and
   the report says what that loses.
4. **Saved queries come across only when their text is complete.**
   mdb-queries rebuilds a query from MSysQueries without its joins, Group
   By, Having, aliases and second sort keys, so a query is converted into a
   designer query only when it reads one imported table, totals nothing,
   refers to no form and has no TOP … PERCENT; MSysObjects' Flags (read
   with `mdb-export -b strip`) skip action, crosstab and union queries; the
   ordinary query compiler is the final check (and turns `[Prompts]` into
   parameters, as Access does). Every query, table, field and relationship
   left out is listed with its reason in the import report the dialog shows;
   attachment and multi-valued fields cannot be read by mdb-tools at all.
5. **The whole Access import is one undo step**; a table whose records
   cannot be imported is removed again, never left half-filled.
6. **File fields** (`FieldType::File`, declared `FILE`, a BLOB of at most
   32 MB; `base_file_field.h`). Only the bytes are kept — a saved copy is
   named after its record ("Members-12-Photo.png") — and the kind comes from
   the bytes' signature, never a name. Reads never load the bytes: the
   datasheet selects `length()` and reads the first 32 bytes through
   SQLite's incremental blob I/O, giving the summary that shows as
   "PNG image · 24 KB" with an icon. `Records::setFile` / `readFile` are the
   only writers and readers (one captured change each). A file field can be
   no key, index, default, lookup or required field, and converts to or from
   nothing but a foreign BLOB column. Forms leave it out of the toolkit
   designer's mirror and show it beside the record. Insert File… / Save File
   As… / Remove File are new commands (`baseFile…Action`, Records menu and
   the Home ribbon's File field group); the datasheet filters a file field by
   having one or not.

**Consequences.** An Access database arrives as a working database: keys,
lookups through its relationships, its photos, its simple queries — and a
report naming the rest. Excel round-trips with its types. QindaTK's grid
cells draw text and an icon, not a picture (a toolkit gap, reported), so
the thumbnail lives in a panel beside the datasheet and under a form. An
Access table is read whole (hex doubles an OLE column's size in memory);
mdb-tools stays an optional runtime dependency, and with mdb-tools absent on
the build machines the format is pinned by hand-written captures of
mdbtools 1.0's own output code (tests/base_engine/tst_base_access.cpp).

## D-073: Visio interchange for QindaDiagram

**Date:** 2026-10-08 · **Status:** accepted (M65, the Diagram half of the
owner's Office-interchange request in D-068; supersedes D-050's "Visio out
of scope")

**Context.** QindaDiagram opened `.qdiagram` and draw.io files only, so a
Visio user could not bring a drawing in or hand one back. LibreOffice reads
Visio but cannot write it, so the route QindaWrite takes for `.doc` (convert
through LibreOffice, D-068) offers nothing for saving.

**Decision.**

1. **Native reader and writer** in `diagram_engine` (`visio_*.cpp`, details
   in docs/visio-interchange.md) over `office_ooxml`'s package, XML tree and
   relationship copier: `.vsdx`, `.vsdm` (its VBA project carried, never
   run), `.vstx`, `.vstm`. The Visio 2003–2010 formats are refused with what
   to do in Visio. The desktop entry, the open/save dialogs and the launcher
   know all four.
2. **The ShapeSheet is read, not evaluated**: each cell's cached value,
   inherited local → master shape → style chain, rows merged by index with
   deletions honoured, `V="Themed"` resolved through the theme. A document
   we write asks Visio to recalculate on open (`RecalcDocument`), so Visio
   recomputes the formulas we kept but did not run.
3. **The model learns Visio's shapes instead of guessing a stencil**:
   custom outlines (`Shape::paths`, from every geometry row kind including
   arcs, elliptical arcs, polylines and NURBS), a separate text box and
   connection points, drawn by the one painter everywhere (canvas, print,
   PDF, PNG, SVG). Groups flatten to the model's one level.
4. **D-068's preservation, per item**: the reader records each item as it
   made it (`Source`, immutable and shared); the writer writes an unchanged
   item's `<Shape>` verbatim, a changed one as its source element with only
   the mapped cells rewritten, and a new one fresh; a moved group moves as
   one; IDs, names and z-order stay; masters, theme, VBA and every other part
   are copied. Items carry `extra["vsdx"]` = {source token, key}, so a copy
   in another drawing is never mistaken for the original.
5. **The XML layer honours `xml:space="preserve"`** (Visio's text is mixed
   content: the space between two run markers is text) and writes braced
   values (`UniqueID="{…}"`) as read — the second fix M62 made too; the
   merge kept one implementation.

**Consequences.** A drawing opened from Visio saves back to Visio with what
the user did not touch exactly as Visio wrote it; real Visio 2013 sample
drawings read, write and read back equal (run locally, never committed),
and headless LibreOffice renders our exports with their text. What is
approximate is reported on opening (metafile pictures and OLE objects as
frames, kept shapes not shown, multi-format text, background pages as
ordinary pages). Limits: one text format per shape, connector routes
recomputed, one group level, layers and hyperlinks kept but not editable,
theme effects approximated by plain colours, and no theme part in a drawing
written from scratch. Visio itself is not on the build machines: "opens
without repair" is a manual check (docs/verification.md).

## D-072: Mail essentials: contacts, safe HTML, message files

**Date:** 2026-10-08 · **Status:** accepted (M64, the mail part of the owner's
"match Office, nothing missing that somebody would need" request; plan
[office-parity.md](plans/office-parity.md), details
[mail-interchange.md](mail-interchange.md))

**Context.** The parity survey found QindaMail without an address book
(no vCard, no autocomplete), showing HTML mail as plain text with no inline
pictures, unable to print, and unable to open `.msg` or import `.mbox`.
Three facts shaped the answer. QindaTK's mail providers parse a message at
sync time and keep only its plain text and attachment list
(`MailRecord::fromParsed`): the HTML, the Content-IDs and the part structure
are gone, and the toolkit is not ours to change in this milestone. Qt's
rich-text engine will happily fetch any image URL a document names — through
the QML engine's network access for a QML `TextEdit`, from local files for a
plain `QTextDocument` — so showing untrusted HTML safely is about what the
document may load as much as what it may contain. And a document-less mail
window (D-042) had no printing at all.

**Decision.**

1. **The source is the truth for reading.** QindaMail keeps a message's
   RFC 5322 source in `<dataDir>/sources/`: local imports at import
   (`localSource`), IMAP messages on first display (`sourceCached`) through
   `ImapSourceFetcher` — `UID FETCH … (UID BODY.PEEK[])` over QindaTK's own,
   exported `Imap::Session`/`Protocol::Channel` (TLS, SASL, redaction stay
   the toolkit's), started through `AccountRuntime::run` like every request,
   because the provider's downloads accept numbered parts only. POP3 messages
   keep the record view. An own MIME reader (`rfc822_reader`) gives the
   structure the toolkit drops and numbers parts exactly as
   `QindaTK::Mime::parse` does (identical on the owner's 23 `.eml` files),
   so `<record>/<section>` attachment ids map both ways; attachment bytes
   come from the source when the store has none.
2. **Every message file becomes RFC 5322 first.** `.eml` as is; Outlook
   `.msg` through an MS-CFB reader, the MS-OXMSG mapping (compressed RTF per
   MS-OXRTFCP, HTML de-encapsulated per MS-OXRTFEX) and a deterministic
   RFC 5322 writer; mbox through a pull reader into a folder named after the
   file. One import path, one record shape, ids from the source's SHA-256
   (re-imports deduplicate). Save Message As writes the original source, so
   it goes back to Outlook as `.eml`.
3. **Untrusted HTML is regenerated, and the document can load nothing it
   was not given.** The sanitizer tokenizes and rebuilds the HTML from an
   allow-list (no scripts, frames, objects, forms, event handlers, non-web
   links, external, positioned or at-rule CSS, hidden content, runaway
   tables). The renderer decodes the cid parts, `data:` pictures, attached
   pictures and — only after **Show pictures** or **Always show from this
   sender** — the remote pictures the service fetched (http(s), bounded,
   cookie-less), and lists every image URL its HTML names. Each one is
   registered with the document (the picture or an empty image) BEFORE the
   HTML is set: `QTextDocument` consults registered resources first and its
   loader — for a QML TextEdit, QQuickTextEdit's network fetch through the
   QML engine — before any resource provider, so a provider is no guard
   (found by the UI test: "Host … not found" from the QML engine). Mail is
   shown on paper (white, black ink) in every theme.
4. **The address book is a store of its own** (`ContactStore`,
   `contacts.json` beside the mail store, pictures as files), following the
   `AccountStore` rules; vCard 2.1/3.0/4.0 in and 3.0/4.0 out with unknown
   properties kept, Outlook CSV in; a People workspace in the rail; recipient
   suggestions from contacts, then from addresses seen in mail.
5. **A selected message is a mail window's printable document.** File ▸
   Print, Print Preview and Export as PDF print it as a memo (headers, rule,
   the body as rendered) through `PrintJob`, laid out in CSS pixels and
   painted scaled. D-042's "Print stays disabled" no longer holds.
6. **Meetings go both ways by mail (iMIP).** A `text/calendar;
   method=REQUEST` part shows a card with Accept / Tentative / Decline; the
   local calendar follows (the event carries the iCalendar UID and the
   answer) and a METHOD:REPLY goes to the organizer through the account the
   request came to; a received CANCEL offers to remove it. The event
   dialog's Invite field mails a METHOD:REQUEST (the event keeps UID,
   invitees and SEQUENCE for updates).
7. **Eleven new commands, no renamed ones**: `mailViewPeopleAction`
   (Ctrl+4, in the `mailView` group), `contactNewAction` (Ctrl+Shift+C),
   `contactDeleteAction`, `contactImportAction`, `contactExportAction`,
   `mailAddSenderAction`, `mailShowPicturesAction`, `mailSaveMessageAction`
   (F12), `mailSaveAttachmentsAction`, `mailImportMboxAction`,
   `mailExportPdfAction`; each is on a ribbon tab and in a menu (a People
   menu between Message and Calendar).

**Consequences.** HTML mail, inline pictures, printing, meeting answers and
the three file formats work without changing the toolkit, at the cost of a
second download of an IMAP message when it is first opened (Outlook does the
same), of QindaMail parsing MIME itself, and of depending on QindaTK's
exported-but-internal `imap_session.h`. Toolkit follow-ups (QindaTK): keep
the HTML body and each part's Content-ID / disposition in
`MailRecord::fromParsed` (the unmerged D-308 work is the start); a
whole-message fetch on `ImapMailProvider` (then `ImapSourceFetcher` goes)
and a source-keeping option on `Pop3MailProvider`; an attachment-store limit
above 8 MiB; `Mime::build` with multipart/related Content-ID parts
(pictures in the composer) and with a `text/calendar; method=` part (proper
iMIP replies and invitations); picture insertion in `Tk.FormatBar`;
a mail-body view control. Until then POP3 messages show text only, and a
meeting reply or request travels as a `reply.ics` / `invite.ics`
attachment. Also not done: sending CANCEL, COUNTER, `.pst`, CardDAV,
contact groups.

## D-071: QuickBooks migration and reachable bookkeeping; Project XML preservation

**Date:** 2026-10-08 · **Status:** accepted (owner request: QuickBooks and
Microsoft Project interchange; M63, docs/plans/office-parity.md)

**Context.** The bookkeeping engine (D-045) had company logos, customer
statements, recurring-invoice schedules, budgets and sales-tax payments that
no command reached, and File ▸ Import Lists failed on every use: the window
sent `"customer"`, the service accepted only `customers`, and the answer was
dropped, so nothing happened and nobody was told. A small business leaving
QuickBooks Desktop had no way in.

**Decision.**

1. **The user chooses the list, and every answer is shown.** One dialog
   (`ListsDialog.qml`) imports or exports customers, vendors, products and
   services or the chart of accounts; the service accepts the plural keys,
   the singular party kinds and obvious synonyms, and returns what was added,
   what was already there and each refused row by number. The dialog shows
   all of it.
2. **Every engine feature gets a command, a dialog and a test.** Company logo
   (stored only if it decodes the way the forms decode it), customer
   statements (screen, preview, paper and PDF from one painter through a
   `"statement"` print source; e-mail through the invoice's QindaMail
   hand-off), recurring schedules (create, edit, pause, resume, delete),
   budgets (a fiscal year per account) and sales-tax payments. Dialogs edit
   text; the service splits and sums money exactly.
3. **A changed recurring schedule is re-based, never replayed.** Occurrence
   k is a function of the start date, so editing the rhythm of a template
   that has invoiced would move or repeat dates. `Recurring::update` keeps an
   unchanged schedule as stored and re-bases a changed one on the next
   invoice date the user chose (count reset, "invoices to come"), refusing a
   date on or before the last invoice it made. Deleting a schedule keeps the
   invoices it made.
4. **QuickBooks Desktop comes in through IIF, exactly or not at all**
   (supersedes D-046's "IIF export is one-way"). Lists, then every
   TRNS/SPL block. The ledger must equal the file: a block that does not
   balance, does not read or names an account the company lacks (unless the
   user maps it) is refused with its line numbers; every other block posts
   exactly its rows — as the matching QindaBooks document when that
   document's own posting reproduces the rows line for line (verified after
   posting inside a savepoint, rolled back otherwise), else as a journal
   entry. Payments and credits go to the oldest open documents (IIF carries
   no links). A block already in the books is skipped, so re-importing adds
   nothing. The import is one SQL transaction; the preview is the same run
   rolled back; a backup copy is made before the commit, because postings
   are never undone (D-045). QuickBooks Online and Desktop list exports
   (CSV) go through the list importer's column and type aliases.
5. **Reports go to Excel as numbers.** Every report also exports as
   `.xlsx` through calc_io (books_io links calc_io; libraries never depend
   on apps): money cells are numbers under the company currency's format,
   percentages fractions under `0.0%`, dates date serials — never text, so
   an accountant's formulas work on them. QindaPlan's task sheet does the
   same through plan_output.
6. **Microsoft Project XML keeps what QindaPlan does not model** (D-068's
   rule for Office files, applied to MSPDI; plan.md said it already did).
   Every unmodelled child of Project, Calendar, Task, Resource and
   Assignment is captured verbatim into the object's `extra` and written
   back in the order Microsoft Project 2019 itself writes (its own output,
   with the schema for the rest; an unknown element follows the element it
   followed) — so custom fields, task type, hyperlinks, rate tables,
   baselines 3–10, recurring exceptions and views survive, and a `.qplan`
   save keeps them too. Values Project derives from the schedule (timephased
   data, actuals, variances) carry a stamp of the dates and progress they
   came from and are dropped once the object no longer writes the same, so
   QindaPlan never hands Project stale derived data. Priority and Deadline
   become model fields (sheet, Task Information, missed-deadline flag).
7. **Checks print onto pre-printed voucher stock.** A check, or a bill
   payment drawn on a bank account, prints one check per page (Expenses ▸
   Print Check, or Print on a selected check) through the same PagePainter
   as every form: on the check third only the values — date, payee, the
   amount in figures and in English words starred to the line's end, the
   window-envelope address, the printed memo — at baselines measured from
   the sheet's corner, because the stock carries the labels, the number and
   the MICR line; both stubs print in full (the bills paid or the account
   lines, the check amount, the bank account). Blank-stock printing (MICR)
   and per-printer alignment offsets are not supported yet.

**Consequences.** A list import can no longer fail silently: a refused row is
on screen with its row number. Statements, schedules, budgets and tax
payments no longer need the engine's API to be used. A company can leave
QuickBooks Desktop with its history: the trial balance after an IIF import
is the file's, and QindaBooks' own IIF export round-trips (lists equal,
every balance equal). Imported invoices carry no sales-tax agency tag (the
tax is a plain line on Sales Tax Payable), so the per-agency liability
report starts from the payments made after the move. A Project file opened
and saved by QindaPlan loses nothing it did not change; the price is that
QindaPlan's MSPDI output now carries elements it cannot validate (they are
Project's own, as written), and the export's element order changed to
Project's (tests that counted exported elements were updated). Checks
print from QindaBooks; a misaligned printer cannot yet be corrected in the
app, and purchase orders and time tracking remain open (office-parity.md).

## D-070: PowerPoint interchange

**Date:** 2026-10-08 · **Status:** accepted (owner request: Office parity,
"open, edit and save … openable in Microsoft Office"; M62, builds on D-068)

**Context.** QindaShow reached every format except its own `.fodp` through
LibreOffice and flat ODP, and the `.fodp` mapping itself was broken: the
writer stored geometry as unit-less centimetres that the reader took as
points (shapes shrank to 3.5 % on reopen, in crash recovery and in the
shipped templates) and LibreOffice took as 1/100 mm (every `.pptx` save
piled its shapes into a corner); shape styles were written but never
linked; run and paragraph formatting sat as `fo:` attributes on
`text:span`/`text:p` (invalid ODF, dropped by every consumer); bullets named
undefined list styles; the arrow marker was never defined; rotation had the
wrong sign and pivot; the reader ignored LibreOffice's own styles. Beyond
the bugs, the model could not hold what PowerPoint decks are made of: the
owner's decks are nearly all tables, pictures, placeholders inheriting from
layouts and masters, theme colours, bullets and speaker notes.

**Decision.**

1. **`.fodp` is valid ODF 1.3 and lossless for the model** (step 1).
   Lengths are written in points with their unit (`ptToLength`: the
   shortest digits that read back bit-exact; ODF forbids exponents); a bare
   number is read as the pre-M62 centimetres, since no conforming producer
   writes one. Formatting lives in automatic styles that the body links
   (`gr*` graphic, `P*` paragraph, `T*` text, `dp*` drawing-page, `L1` the
   bullet list style), deduplicated by content (`fodp_styles.h`). Rotation is
   ODF's `rotate(α) translate(x y)`, verified against LibreOffice 25.2:
   `rotate` turns counter-clockwise about the shape's local origin and the
   list applies left to right, so the writer solves for the translation that
   keeps the model's (clockwise, centre-pivot) rectangle where it is. A line
   keeps its direction (`svg:x1/y1` → `x2/y2` from the un-normalised rect),
   the `Arrow` marker is defined in `office:styles`, white space is encoded
   (`text:s`, `text:tab`, `text:line-break`) and never indented inside a
   paragraph. What ODF cannot carry exactly (alpha, a colour invisible for
   the shape kind, a non-bulleted outline level, the exact rect of a rotated
   shape, builds, groups) rides `qq:` attributes; LibreOffice ignores them
   and drops them on save, so they cannot go stale. The reader is a
   namespace-aware tree walk (`odf_dom.h`) that resolves styles through
   `style:parent-style-name` chains and the family defaults, so LibreOffice's
   `gr*`/`P*`/`T*`/`dp*` styles, `text:list` outline levels and `draw:g`
   groups read too, and files the pre-M62 writer produced (unit-less cm,
   unlinked `shape-<name>` styles, `fo:` on spans, `qq-list-N` bullets, a
   clockwise `rotate()` beside `svg:x/y`) keep their geometry and formatting.
   The two shipped templates were regenerated through the fixed writer.
2. **The model holds what a deck draws, as effective values** (step 2).
   `show_model` gains (`show_text.h`, `show_style.h`, `show_table.h`,
   `show_chart.h`, `presentation.h`; every pre-M62 field and its meaning
   kept): flips, Office preset geometry by name with its adjust values,
   custom geometry as a fragment, fills (none / solid / gradient / picture /
   pattern), outlines (colour, width, dash, cap, join, head and tail ends),
   text bodies (insets, anchor, autofit with font scale, wrap, vertical
   text), paragraphs (alignment, margin, indent, level, bullet character /
   auto-numbering / bullet font, colour and size, line and paragraph
   spacing), runs (underline, strike, baseline, caps, letter spacing,
   highlight, hyperlinks, fields), pictures (bytes in any format, MIME,
   crop, natural size), tables (grid, rows, cells with margins, fills,
   borders, merges, the table style's look), charts (type, categories,
   series and point colours from the cached values — no Calc dependency),
   nested groups with their child coordinate space, connectors and their
   connection sites, placeholders, slide layouts, master decorations,
   slide / layout / master backgrounds, hidden slides. Every value is the
   EFFECTIVE one: the reader resolves the inheritance chain (presentation
   default text style → master title/body/other style → master and layout
   placeholder list styles → `p:style` font reference → the shape's list
   style → the paragraph and run) before storing, so the editor, renderer
   and writers never chase a style chain, and theme colours arrive resolved
   through the master's colour map (8 bits a channel, as PowerPoint draws
   them and as every spelling stores them). Office provenance (the source
   XML of a shape, slide, layout, master and the package) rides
   `Provenance<T>`, a shared pointer that never takes part in equality.
3. **The renderer paints all of it** (step 2): preset outlines and
   `a:custGeom` paths with their guides, gradient / picture / pattern fills,
   dashes and arrowheads, flips and rotation, tables with style regions,
   bar / column / line / area / pie / doughnut / scatter charts, cropped
   pictures, groups, and the backdrop (master background and decorations,
   layout background and decorations, the slide's own background, the
   show-master-shapes switches) — the same code for the canvas, thumbnails,
   the player, print and PDF. Text is laid out at 72 dpi with true point
   sizes (the old renderer drew 18 pt as 24 slide points), so a deck's text
   wraps where PowerPoint wraps it.
4. **`.pptx` is read natively** (step 3, `pptx_reader.h`). Slides, masters,
   layouts, the theme, placeholders with their inheritance, notes (the
   notes slide's body placeholder), builds read from `p:timing` (appear,
   fade, fly-in, zoom), transitions mapped onto the player's cut / fade /
   slide / zoom. What QindaShow does not model is **preserved** — SmartArt,
   media, OLE objects, ink, unknown graphic frames, `mc:AlternateContent`
   it cannot choose — as the verbatim fragment and its source part, drawn
   from the fallback picture or (SmartArt) the diagram's drawing part. Two
   rules found in the owner's decks: an `a:ln` with neither a fill nor a
   style draws nothing, and a table naming PowerPoint's default style
   without defining it gets that style's look.
5. **`.pptx` is written natively, to PowerPoint's rules** (step 4,
   `pptx_writer.h`). Each shape takes one of three paths: **verbatim** (the
   shape equals what the reader produced: the source XML, its relationship
   ids carried by `RelationshipCopier`), **patched** (only the changed
   aspects rewritten into the source XML, so effects, 3-D and extensions
   survive) or **generated** (QindaShow's own shapes); a chart or preserved
   frame whose source part is gone is written as a picture of its
   rendering. A run or paragraph whose formatting equals one the reader
   produced reuses that source `a:rPr` / `a:pPr`, keeping its theme links.
   A deck read from `.pptx` carries its masters, layouts, theme, presProps,
   viewProps and tableStyles; otherwise one master is generated with title
   and body placeholders, the layouts Title Slide, Title and Content and
   Blank, a theme and (when a slide has notes) a notes master; a model
   master or layout whose source is gone is generated with its background
   and decorations. Ids follow PowerPoint's rules: `sldId` ≥ 256,
   `sldMasterId`/`sldLayoutId` ≥ 2147483648 and unique deck-wide, unique
   shape ids per slide (kept where they were, fresh above them otherwise),
   one layout relationship per slide, notes slides related to the notes
   master, `[Content_Types]` overrides for every part. `p:timing` is kept
   verbatim (pruned of deleted shapes) while the builds are unchanged and
   regenerated otherwise; a transition's XML is kept while its mapped name
   is unchanged; sections are dropped when the slide list changes and
   custom shows always. The Transitional XSD's `a:buSzPct` is a percent
   string, so bullet sizes are written as `a:buSzTx` (100 %) or `a:buSzPts`.
   Every package written validates against the ECMA-376 Transitional
   schemas and converts in LibreOffice; PowerPoint itself is not available
   here, so its rules are checked structurally (`powerPointRules`).
   In `office_ooxml`, `RelationshipCopier::mapPart` lets a slide's links to
   other slides follow the slide, and the serializer no longer maps braced
   GUIDs in ordinary attributes (`a:ext/@uri`) to namespace prefixes.
6. **QindaShow opens and saves PowerPoint natively** (step 5). `.pptx`,
   `.pptm`, `.potx` and `.ppsx` open through the native reader; `.ppt` and
   `.odp` open through LibreOffice → `.pptx` → the native reader; `.fodp` is
   native; saving `.odp` / `.ppt` writes the native `.pptx` and converts it.
   **`.pptx` is the default save format** (first save filter, an untitled
   deck saves as `.pptx`): it carries everything the model holds, and it is
   the format Microsoft Office writes and opens. The crash journal holds a
   `.pptx` for the same reason, under the journal's binary bound
   (`recoveryPayloadLimit`, as QindaWrite's `.docx`); pre-M62 journals hold
   `.fodp` and still recover. The `.desktop` MimeType list, `ShowDocument::mimeTypes()`
   and the open filters name the same seven types. Editing keeps working on
   PowerPoint text: the in-place editor shows bold, italic, colour, size,
   family, underline and strike, and stashes the rest of each paragraph and
   run (bullets, spacing, baseline, links, fields) so an edit keeps it.
   Print and PDF export render each slide with its master, layout and
   background; the player skips hidden slides.
7. **`.fodp` keeps the extended model** (`fodp_extended.h`). A shape with
   anything beyond the ODF subset also carries its exact clipboard JSON in
   `qq:shape` (with its ids), which the reader prefers; LibreOffice sees the
   ODF approximation — the preset's ODF twin where LibreOffice draws one
   (`right-arrow`, `chevron`, … looked at in LibreOffice's PDF), a picture
   of tables, charts, groups and preserved content, master decorations as
   pictures on the master page, hidden slides as
   `presentation:visibility="hidden"`. Slide backgrounds, master fills and
   decorations, Office layouts and the notes size ride `qq:` attributes.

**Consequences.** PowerPoint decks open in QindaShow with their tables,
pictures, charts, notes, masters and layouts, draw as PowerPoint draws them,
and save back to `.pptx` that the ECMA-376 Transitional schemas and
LibreOffice accept and that keeps PowerPoint's id and relationship rules; an
unedited deck round-trips to an equal model, unknown content byte for byte. `.fodp` files open at their real size in
QindaShow and in LibreOffice; writing a read-back deck reproduces the file
byte for byte. Pre-M62 `.fodp` files are read with their old meaning and
written in the new form on the next save. Limits: charts draw from their
cached values and are kept verbatim, not edited; SmartArt, media and OLE are
carried and drawn from their fallbacks, not edited; table cells are not
edited in place; animations beyond the builds above play as appear and keep
their XML only while the builds are unchanged; through `.fodp` a deck keeps
its look but not its PowerPoint structure (placeholders, Office ids,
connections), so a later `.pptx` save generates masters and layouts and
writes charts and preserved content as pictures. *(Tables, chart data and
speaker notes are edited in place since M67 — D-076.)*

## D-069: Excel interchange: typed cells, future-function prefixes, honest writer

**Date:** 2026-10-08 · **Status:** accepted (M61, the Excel half of the owner's
"open, edit, save … openable in Microsoft Office" request in D-068)

**Context.** QindaCalc already read and wrote `.xlsx` natively (QXlsx plus the
post-pass, D-033…D-040), so the survey behind the office-parity plan measured
it against what Excel itself writes and reads. Every finding was a silent
corruption: Excel writes numbers with no `t` attribute and QXlsx keeps those
as strings, so `5` loaded as the text "5"; error cells loaded as text; only
an inline string's last run survived; functions added after Excel 2007 are
stored `_xlfn.IFS(…)` and evaluated `#NAME?`, and were written back without
the prefix, which Excel answers with `#NAME?`; QXlsx turned text starting
with `=` into a formula and URL-shaped text into a hyperlink; a cached
result that was text, a boolean or an error was written as `0`; a drawing
holding a dialog chart and a picture used an undeclared `r:` prefix; table
column names went stale; inline validation lists exceeded Excel's 255
characters; comments had no VML, so Excel could not show them; `2024` and
`Q1 Sales` went unquoted in print areas and names; the theme and document
properties were replaced by QXlsx's ("Qt Xlsx Library", "Microsoft
Excel"); and sheet-scoped, constant and formula defined names were dropped.
Writing the fail-first tests found three more: the formula printer dropped
the parentheses the parser folds into the tree (`(A2+B2)*2` stored as
`A2+B2*2` — every shared-formula cell, structural edit and sheet rename
wrote the wrong formula); Excel's everyday `$A:$C` did not parse, so whole
filled-down columns of `VLOOKUP(…,$A:$C,…)` vanished on save; and references
to a quoted sheet (`'Q1 Sales'!A1`) were not moved by row inserts or renames.
Measuring the owner's 29 workbooks on the laptop (aggregate counts only)
found two more: a formula reading a sheet that the load had not reached yet
recorded no dependency edge, so the final recalculation ordered such cells by
hash order — the same file opened with 54 to 61 error cells depending on the
run — and COUNTIF failed with `#VALUE!` on a single-cell range or on an error
cell anywhere in its range.

**Decision.**

1. **Literal values come typed from the package** (`xlsx_read_cells`), not
   from QXlsx's value model: numbers with or without `t="n"`, shared strings
   with every rich run and without phonetic guides (`rPh`), inline strings,
   `t="b"`, `t="e"` as engine errors, `t="str"`, ISO-8601 `t="d"`, and
   Excel's `_xHHHH_` escapes decoded. QXlsx still supplies formulas, styles,
   geometry and merges.
2. **Excel's function spellings** (`xlsx_formula`): read strips exactly the
   prefixes Microsoft documents (`_xlfn.`, `_xlfn._xlws.` for FILTER and
   SORT, `_xlpm.` on LET/LAMBDA parameters); write adds them back from the
   same table, to typed formulas too, upper-cases known names and turns the
   engine's accepted `;` separator into `,`. A prefixed function not in the
   table keeps its prefix both ways, so it round-trips byte for byte. Both
   directions work token by token over the engine's lexer: string literals,
   quoted sheet names and structured-reference brackets are never touched.
3. **A formula the engine cannot parse stays a formula**: its text is kept
   for the formula bar and the file, its value is `#NAME?` (honest — the
   engine cannot compute it), and the workbook asks Excel to recalculate on
   open (`fullCalcOnLoad`). Shared-formula cells of such a master get a
   token-shifted copy of its text. `nodeText` puts back every parenthesis the
   precedence needs (print → parse is the identity on trees), and `$A:$C` /
   `$1:$3` parse, print and shift with their anchors (a whole row now spans
   every column; before, `SUM(1:1)` was `#REF!`).
4. **The writer is honest.** Text is written as text through
   `Worksheet::writeString` (QXlsx's guessing is off and bypassed), with
   `_xHHHH_` escapes; a literal error and a non-numeric cached result are
   retyped by the post-pass (`t="e"`, `"str"`, `"b"`); the package is built
   in memory and saved atomically through `QSaveFile`, so a failed save no
   longer leaves a half-rewritten file.
5. **The source's package-level state rides with the workbook**
   (`Workbook::source`, `WorkbookSource`): the theme part verbatim and the
   core properties; a save writes them back (title, author, keywords,
   created kept; Application = QindaCalc; never "Qt Xlsx Library"). A theme
   with relationships of its own stays behind. It is document state: the
   undo snapshot and the recovery payload carry it.
6. **Defined names keep their scope and body.** Workbook-wide plain ranges
   stay in the RangeRef table (now keeping their spelling); every other name
   — sheet-scoped (`localSheetId`), constant, formula, hidden, commented,
   Excel's other built-ins — is a `DefinedName`, evaluated where it parses
   (a sheet's own name hides the workbook one there; a name that reaches
   itself stops as `#NAME?`), followed by structural and sheet edits, and
   written back whole in one `<definedNames>` block. None is dropped.
7. **Sheet names are quoted wherever a reference prints them**
   (`quotedSheetName`: anything but a plain ASCII identifier, or a name that
   reads as an A1/R1C1 address), and every comparison unquotes first.
8. **Package rules Excel enforces**: table column names come from the header
   cells (unique, `ColumnN` for a blank, the header cell written to match);
   an inline list over 255 characters or with a comma becomes a range — the
   source's own range when it came from one (`ValidationRule::listSource`,
   kept live and moved by edits), a range of the workbook already holding
   the items, or a hidden `QindaLists` sheet after the user's sheets;
   comments get their legacy VML drawing and `<legacyDrawing>` (D-034
   skipped it on the openpyxl precedent; Excel cannot show a note without
   it); a picture
   anchor declares the prefixes it uses.
9. **Loads compute what Excel computes.** The end of a bulk load rebuilds
   the dependency index from the stored formulas (`Workbook::endBulkLoad` →
   `reindexAll`) instead of recalculating over edges recorded while later
   sheets did not exist. The criteria family — COUNTIF, SUMIF, AVERAGEIF,
   COUNTIFS, SUMIFS, AVERAGEIFS, MAXIFS, MINIFS — takes a single cell or an
   array as a range, compares an error cell instead of failing on it (it
   matches only a criterion naming that error; in a value range it counts
   only when its row matches), and a blank fails every numeric criterion but
   "not equal", as in Excel; COUNTIF over a whole column stays sparse.
10. **Functions**: XMATCH, IPMT, PPMT, CUMIPMT, CUMPRINC, XNPV, XIRR, MIRR,
   PDURATION, RRI, NETWORKDAYS.INTL, WORKDAY.INTL, HYPERLINK, SUMSQ,
   SUMX2MY2, SUMX2PY2, SUMXMY2, CEILING.MATH/.PRECISE, FLOOR.MATH/.PRECISE,
   PERCENTILE.INC/EXC, QUARTILE.INC/EXC, MODE.SNGL, RANK.AVG, COVARIANCE.P/S,
   COVAR, DEVSQ, NORM.DIST/NORM.S.DIST/NORM.INV/NORM.S.INV (and their old
   names), STANDARDIZE, ISFORMULA, FORMULATEXT, ISREF, SHEET, SHEETS,
   TEXTBEFORE, TEXTAFTER. MODE now breaks ties by data order and
   NETWORKDAYS counts a backwards span negative, as Excel does.

**Consequences.** On the owner's 29 workbooks (laptop, counts only;
`tests/calc_io/calc_io_survey.cpp`): before, 0 load failures, 15 `#NAME?`
cells, 8,261 text cells that read as numbers and 54–61 error cells varying
by run; after, 0 load failures, 0 `#NAME?`, 2,880 text cells that read as
numbers — every one stored as text by Excel itself — and 12 error cells,
all deliberate `=NA()`, identical on every run. Every package the calc_io
tests write validates against
the ECMA-376 Transitional schemas, with one documented allowance: Excel
writes `xml:space="preserve"` on SpreadsheetML `<t>`, which `sml.xsd` does
not declare (`tests/calc_io/calc_io_schema.h`). Expected function values
come from headless LibreOffice 25.2 where it agrees with Microsoft's
documentation; TEXTBEFORE/TEXTAFTER (absent from it) and the cases where it
differs (MODE ties; the `#N/A`/`#NUM!` kinds of MODE.SNGL, PERCENTILE.EXC,
COVARIANCE.P, NORM.INV) are worked by hand against Excel's rules. D-034's
"the live link is lost" no longer holds for the file: a list's range is
written back, although entries are still checked against its values at
load. Limits that remain: a formula the engine cannot parse is not adjusted
by row inserts; relative references in a defined name evaluate as anchored
at A1 (closed by M69, D-078); structured references and CSE array formulas
(written as ordinary ones) (closed by M69, D-078) and the spilling functions
(FILTER, SORT, UNIQUE, SEQUENCE) evaluate `#NAME?`; cell hyperlinks are not
modelled; a chart sheet loads as an empty sheet (closed by M69, D-078).

## D-068: Native Office Open XML, mapped where modelled and preserved where not

**Date:** 2026-10-08 · **Status:** accepted (owner request: "open, edit and save
Office documents … openable in Microsoft Office … embedded images"; M60)

**Context.** Word and PowerPoint files reached QindaWrite and QindaShow only
through headless LibreOffice: `.docx` became HTML (embedded images, page
setup, headers and footers lost on open; save went HTML → LibreOffice),
`.pptx` became flat ODP read by a subset reader that drops most formatting.
QindaCalc's `.xlsx` path is native (QXlsx) but rebuilds the package on every
save, so anything it does not model is silently dropped. The owner's own
documents (590 `.docx`, 15 `.pptx`, 29 `.xlsx` on the laptop, 96 % written by
Microsoft Office) use tables, cell shading, headers/footers with page fields,
lists and pictures far more than anything else.

**Decision.** Every Microsoft Office format gets a native mapper built on one
foundation library, `office_ooxml` (OPC package reader/writer, a namespace-aware
XML tree, `RelationshipCopier`, DrawingML themes/colours, units, document
properties). Each mapper follows three rules:

1. **Map what the app models** into the app's own model (QTextDocument for
   Write, `show_model` for Show, the workbook for Calc), both directions.
2. **Preserve what it does not model verbatim.** The reader stores the
   untouched XML subtree as a self-contained fragment beside the content it
   belongs to, together with its source part; the writer re-emits it, and
   `RelationshipCopier` carries every part it references (pictures, charts and
   their embedded workbooks, diagrams) with fresh relationship ids. Package
   parts the app never models (themes, settings, custom XML, fonts) are carried
   over from the package the document was opened from.
3. **Unchanged stays original.** Where a modelled property still has the value
   the reader produced, the writer emits the source markup rather than a
   re-derivation, so a document the user only partly edited keeps Word's exact
   spelling of everything else.

Writers emit ECMA-376 Transitional with Word's/PowerPoint's conventional
prefixes and are validated against the Transitional XSDs in tests when
`QQO_OOXML_SCHEMA_DIR` points at them. Legacy and foreign formats (`.doc`,
`.rtf`, `.odt`, `.ppt`, `.odp`, `.xls`, `.ods`) still go through LibreOffice,
but to the OOXML format and then through the native reader, never through
HTML.

**QindaWrite (M60).** Word (`.docx`) becomes Write's default Save format
(it was `.odt`): the owner's documents are Word documents. Crash-recovery
snapshots are `.docx` bytes, so layout, rich headers, footnotes and pictures
survive a crash (journals holding HTML still restore); a document declares
its journal bound (`Document::recoveryPayloadLimit`), Write the 16 MiB
binary one, and a snapshot over its bound is announced in the status bar
instead of being skipped silently. Pictures are stored as
bytes in the document, never referenced by path. Where Qt's text layout
differs from Word's (first-block top margin, empty paragraph after a table,
row heights, paragraph borders, tall headers, header-less cover sections),
the reader adds display-only state the writer never exports — see
[word-interchange.md](word-interchange.md#layout-adjustments-display-only-never-written).
Applying Normal, Title, Heading 1–6 or Quote in a Word document applies
that document's own style (`docx_restyle`), written as `w:pStyle` only.
Pictures are selected and resized on the page (Word's handles) and given
alt text; a resized Word picture keeps its own drawing. Lines take Word's
single-line height from the drawn font's Windows metrics (display only).
Headers and footers are edited in place: the page view's one editing
control switches onto the story's live document (`page_story_editor`), so
no command needs a second code path.
Write keeps one header set and one page layout per document. Word's
keep-with-next (paragraphs and a table's leading rows) and widow/orphan
control are laid out as display-only page breaks (`write_pagination`);
pagination still differs where the document's fonts are missing — Word sets
line height from the requested font's metrics, Qt from the substitute's.
Paragraphs marked for HTML autospacing get the gap Word computes (14 pt,
none inside one list or at a cell's edge, adjacent gaps collapsing).
Comments are modelled (`docx_comments`): a comment's range and reference
mark are character properties in the text, the comments themselves sit in
`WordParts::comments`, and Review ▸ Comments adds, replies, edits, resolves
and deletes them. The comment parts are copied byte for byte until a comment
changes; a rewrite keeps every unchanged comment's markup and every comment
Write does not list (one marked in a header, a note or a text box), so no
reference in the file is left without its comment.

**QindaNote (M65).** *Export as Word Document* writes a page through
`office_docx` rather than through QindaWrite: the title as Word's Title,
Markdown headings as Heading 1–6, lists, colours and callouts as rich text,
checklists as ☐ / ☑ lines, pictures with their own bytes, handwriting as one
picture of the ink — in Calibri at the page's size, since the file is for
Office users. *Open in QindaWrite* hands Write the same `.docx` (it was HTML).

**Consequences.** LibreOffice is no longer needed for Office formats.
Rendering can stay approximate for preserved content (a placeholder, or the
picture fallback Word/PowerPoint embed) without losing it on save. The
foundation is Qt Core/Gui + KArchive only, so every mapper and its tests build
without the desktop. Format mappers live in their own libraries
(`office_docx`, `show_model`'s pptx reader/writer, `calc_io`) and never
reach into an app.

## D-067: Native imported Mail Passwords have a typed read-only client bridge

**Date:** 2026-10-04 · **Status:** accepted (owner recovery request);
the Password codec is amended by [D-111](#d-111-imported-mail-passwords-are-read-in-kwallet-6s-utf-8-form-too)

**Context.** QtKeychain's native libsecret lookup matches `user`, `server`
and `type` attributes. Generic native KWallet import deliberately preserves
the original folder/key/type attributes and serialized entry bytes instead
of rewriting them into another application's schema. A normal missing
lookup therefore cannot find the preserved Mail Password records. Their
locked collections also require the native provider's ordinary prompt.

**Decision.** Keep QtKeychain first and add a small client-owned adapter
inside `office_mail`, with a private Qt DBus dependency and standard Secret
Service wire types. Only a primary `NotFound` may discover an exact
`qindaoffice-mail` folder, validated `<accountId>/<service>` key and Password
type `1`. No native provider initially means the bridge is inapplicable:
normal missing reads and successful ordinary removal remain unchanged.
Otherwise pin equality of `org.qindaqt.Keyring1` and
`org.freedesktop.secrets`, address the original unique owner without service
activation, observe owner changes and re-pin before returning a value.
This is the ordinary same-user client boundary. Qt's
[reply `service()` implementation](https://raw.githubusercontent.com/qt/qtbase/6.11/src/dbus/qdbusmessage.cpp)
deliberately returns empty; no raw reply-sender or executable attestation is
claimed and no additional libdbus transport is introduced.

Standard `Unlock`/`Prompt` is used only for a unique locked import, with
bounded asynchronous calls. After unlock, decrypted item attributes and
one-match uniqueness are checked before an owned plain Secret Service
session reads the value. The imported content type must be
`application/vnd.kde.kwallet-entry`. KDE's
[Password entry codec](https://raw.githubusercontent.com/KDE/kwallet/master/src/runtime/kwalletbackend/kwalletentry.cc)
is QDataStream QString. Pin compatible Qt6.0 big-endian framing, check
declared length before allocating, and reject null/empty/NUL, unsupported
extended lengths, malformed UTF-16, oversized, truncated or trailing data.
Stream and Map are never interpreted as passwords. Primary errors are not
recovery signals; ambiguity, changed identity and protocol failures fail
closed. Standard prompt dismissal cannot distinguish cancellation from
refusal, so it reports denied rather than claiming credential loss.

**Consequences.** New writes remain native QtKeychain writes. There is no
migration, original mutation, KWallet activation, private keyring-header
dependency, filesystem tombstone or plaintext disk fallback. Reads require
the normal application-memory password lifetime; no secret value reaches
logs or QML. The adapter owns its primary backend and callbacks on one
event-loop thread. Destroying it cancels callbacks; bounded in-flight
session/prompt creation is drained and only its owned resources are closed
on the originally pinned owner. Ordinary removal followed by import
presence returns an honest incomplete-cleanup error; Mail forwards that
as its existing visible warning after durable account removal. Synthetic
private-bus and codec gates exercise these contracts, including actual
QtKeychain lookup/preference, without production credential access.
The exact behavior, bounds and standalone command are in
[Mail secrets](mail.md#secrets).

## D-065: Note AI uses session evidence, atomic edits and reviewed follow-ups

**Date:** 2026-09-29 · **Status:** accepted (owner request; M59)

**Context.** The owner wants QindaNote's AI to help in technical discussions,
project planning and troubleshooting, with broader meeting/event usefulness
and a CLI or embedded AI partner. An audit found read-only assistant context
omitted speech, edit batches could partially apply, title changes bypassed
undo, whole-page rewrites lost session metadata, and asynchronous study/task
generation lacked a source-bound review step.

**Decision.** Bounded page evidence labels notes and speech with page/block
identity, times and explicit omissions; unread ink/images stay identified.
Add eight stable scenarios with opt-in structures, emphasizing decisions
versus proposals, failed attempts versus verified results, and source-backed
owners/dates. Six follow-up kinds generate ephemeral previews. Acceptance
checks the unchanged source again and creates a new adjacent page or an
explicitly reviewed QindaMail handoff. Relative dates use the recorded session
date; unknown/invalid dates stay unscheduled. Navigation/cancel/model failure
cannot add a draft to another page or leave the operation busy.

Adopt the existing granted QindaTK SDK in `NoteAgent`, with bounded live state,
typed current-page edits, receipts and named undo. `NoteTools` validates each
entire batch; title and content share one undo step. Human typing/drawing,
live sessions and modals block agent edits. Rewrites preserve transcript,
recording references, ink and images. The built-in assistant follows the same
revision contract. Narrow panel requests use DockModel commands to make room.

**Consequences.** Models draft; application code owns mutation and lifecycle.
Prompts request evidence grounding but do not guarantee factual accuracy.
No implicit capture, message sending, RPC task handoff, OCR, all-page reading
or navigation is added. Exact human flows, bounds and verification are in
[QindaNote AI](qindanote-ai.md) and [agent interface](agent-interface.md).

## D-064: Agents work on the live document through a granted semantic service

**Date:** 2026-09-29 · **Status:** accepted (owner request; M58)

**Context.** The owner wants an AI partner to understand and operate actual
application workflows through structured state and actions, from a built-in
assistant, CLI or API, without needing screenshots to discover controls.

**Decision.** Adopt QindaTK's independent `QindaTK::agent` contract. Apps own
domain providers over existing document/undo code; `office_quick` supplies a
private Unix endpoint and persistent per-window Off/Read/Edit commands. No
remote method increases a grant. Calc is the first implemented provider:
active-sheet edits, typed/recalculated state, the grid's actual visible bands,
input/draft/modal rules, revision preconditions, idempotent request receipts
and an undo reference that cannot undo an intervening human edit.

The built-in assistant's optional `DocumentTools::revisionToken()` closes the
same stale-reply/undo gap. Calc bulk assistant edits validate before mutation
(an intentional tightening of D-058's bulk-input behavior). Session grants
are menu/command-search/global-menu controls rather than new ribbon chrome.

**Consequences.** Models plan; application code owns facts and writes. The
same-user local boundary is cooperative, not per-client sandboxing. Providers
for Write/Show/Note and other apps remain required. This milestone is bounded
and synchronous, without remote access, async tasks, cross-document atomicity
or automatic semantic adapters for all toolkit controls. Exact contracts,
limits, usage and tests are in [agent-interface.md](agent-interface.md).

## D-063: Organised, typeset live notes revised by section edits

**Date:** 2026-09-28 · **Status:** accepted (owner request; M57)

**Context.** Live notes read like a themed Markdown log: sections in the
order things were said, one highlight colour, and every update rewrote the
whole notes. The owner asked for notes sorted by subject or by other
predefined and user-defined criteria, revised in place as more is said, and
typeset — colours, bold, italic, underline, superscript and subscript, sizes
— so that important things stand out and the notes are worth rereading.

**Decision.**
1. **Layouts** (`LiveNotesLayouts`): by subject (default), chronological,
   learning objectives, study/retention (Cornell), meeting minutes, argument
   map, Q&A, story guide, and the user's own sections. Any layout can also
   keep extra user sections and a `## Timeline` — the chronological layer
   under the organised notes. The ids are persisted (`setup.layout`) and
   never renamed.
2. **Section-edit revisions** (`LiveNotesEdits`): once notes exist, the
   model answers with an edit script (APPEND / REPLACE / NEW UNDER / NEW
   AFTER / NEW / MOVE / DELETE / SUMMARY / TITLE / TIMELINE / ACTIONS /
   END). This makes filing a late point in an old section natural. It also
   bounds each turn's output to what changed, which a slow local writer
   needs (D-062). A missing target degrades to keeping the content. Whole
   notes are still accepted.
3. **The final pass is a tidying edit script**, not a full rewrite. A full
   rewrite cost two minutes per pass on the laptop's model and risked
   dropping content.
4. **A typesetting vocabulary** on the page (`note_markdown_style`):
   highlight colours by meaning, underline, stand-out text, super- and
   subscript, tag badges, small timestamps, callout boxes and ruled tables.
   It is Obsidian-compatible where Obsidian has an equivalent. Three
   intensities (plain, styled, rich) decide how much of it the model uses.
   The colours are paper colours (D-004).
5. The QindaWrite hand-off becomes HTML from the rendered page, so the
   typesetting survives. Markdown export keeps the markup.

**Consequences.** The prompt ↔ renderer vocabulary and the prompt ↔ parser
edit protocol are AGENT-CONTRACT pairs. Small models misuse the syntax, for
example by putting a callout inside a bullet; the renderer accepts that form.
The M52 FULL/TAIL path stays behind `Options::editMode = false`.

## D-062: Offline live notes — an on-demand local model on the laptop

**Date:** 2026-09-28 · **Status:** accepted (owner request)

**Context.** The owner wants live notes to work fully offline on the
laptop (qinda-top: 8-core Zen 3, 13 GiB, Radeon Barcelo iGPU) next to the
desktop and QindaNote, with local Whisper, and without the Laya gate,
which judged poorly and slowly (live-notes.md).

**Decision.**
1. The model is Qwen3.5-4B, the official instruct weights at unsloth's
   UD-Q4_K_XL. No fine-tune on Hugging Face was better suited: the popular
   ones are reasoning distillations (slower with thinking on, no gain with
   it off), agentic or uncensored variants, and the DFlash drafter needs
   SGLang/vLLM.
2. It is packaged, not hand-installed: `sci-ml/qinda-notes-llm` in the
   overlay (weights pinned; llama.cpp from ::guru with Vulkan).
3. It is socket-activated and unloads when idle, so the ~4 GB is held only
   while a client uses it.
4. The suite ships a provider preset `qinda-notes-llm` for it
   (`127.0.0.1:8080`, model `qwen3.5-4b`); thinking is disabled by the
   server, not by the client.
5. The key-reference field also accepts a bare path (`~/…` or `/…`), and
   stores it as `{file:…}`.

**Consequences.** Offline sessions update about half as fast as Ornith on
qinda (measured, live-notes.md). Full rewrites dominate the time on a slow
writer, so the next notes-engine change should rewrite less per revision.
The preset's address and the overlay's socket are an AGENT-CONTRACT pair.

## D-061: Live notes, round two — flag, prep, recording, review, hand-offs

**Date:** 2026-09-27 · **Status:** accepted (owner request; M56)

**Context.** From a list of twenty ranked ideas for better notes, the
owner chose fifteen: 1–10, 14, 17, 18, 19 and 20.

**Decision.**
1. **"This matters" (F9).** The line being heard and the next one are
   marked ‼. The prompt requires them in the notes, highlighted.
   Recognition lags speech, so both lines are marked.
2. **Prep material and series memory.** Files (.pdf through poppler,
   .txt, .md, .html) and, optionally, the notes of the earlier pages in
   the section are added to the system prompt as REFERENCE MATERIAL and
   EARLIER SESSIONS (`SessionContext`, 24k and 12k characters).
3. **Audio-linked notes.** `WavRecorder` keeps the session as
   16 kHz mono WAV beside the notebook (`assets/live-<uid>.wav`,
   relative), and the block stores the path. The header is patched every
   5 s, so a crash leaves a playable file. Ctrl+click on a `[12:40]` in
   the notes, or a section in the **Session Review** panel, plays from
   there. The QtMultimedia player is created on first play, not with the
   panel.
4. **Ask the session.** The assistant's QindaNote snapshot carries the
   transcript of a live block, so the assistant answers "what did she say
   about X?" with times.
5. **Screen capture.** Only for sessions using desktop audio and with a
   model that reads images: `spectacle -b -n -f` (KWin ScreenShot2, no
   portal prompt) every 20 s. A capture is sent only when a 32×18 thumbnail
   differs from the last one sent. At most two images ride with an update.
6. **Learned key terms.** One model call over the prep material and
   earlier notes at start, and one over the first 3 minutes of transcript.
   The terms join the notes' spelling glossary and the recognizer's
   keyterms; realtime ElevenLabs picks them up on its next connection.
7. **Speaker names.** Named in the live panel. Transcript lines read
   "Maria (Speaker 2):", and naming triggers a restyle that replaces the
   labels in the notes.
8. **Unclear spots.** The prompt asks for `*(unclear at mm:ss: …?)*`. The
   Session panel lists them with Listen and a correction field; a fix
   replaces the annotation as one undo step.
9. **Action items → QindaMail.** A model call extracts
   `[{title, owner, due, notes}]` with dates resolved against today. An
   .ics file (a VTODO per item, plus a VEVENT on each due date) is handed
   to `qindamail`. QindaMail now imports the VTODOs of any .ics as tasks
   (`parseIcsTasks`, `MailService::importIcsTasks`); QindaTK's calendar
   import keeps taking only events.
10. **Study pages.** Flashcards as a `| Front | Back |` table, plus
    practice questions, go on a new page after the notes.
14. **Silence.** After 20 s below the level floor, audio stops going to
    the recognizer and resumes with sound (the recording keeps
    everything). Auto-stop comes after N minutes (default 15, 0 = never).
    Music is not detected.
17. **Jargon notes.** `[[ai: …]]` after hard terms, painted as a small
    teal italic ⓘ aside so it is never mistaken for what was said.
18. **Export.** Markdown (file), QindaWrite (a hand-off .md opened in
    `qindawrite`), and Anki (a tab-separated import of the flashcard
    tables).
19. **Split into pages by topic.** On demand, or automatically at Stop
    for long notes. Each `##` topic becomes a page after the index; the
    summary, definitions, open questions and action items stay on the
    index.
20. **Usage meter.** Billed audio minutes (per recognizer: streamed,
    uploaded clips, or diarization windows including overlaps and voice
    samples), model calls and tokens, gate calls, screens sent, and terms
    learned.

**Consequences.**
- QindaNote links Qt6::Multimedia (playback) and poppler-qt6 (PDF prep).
- The recordings are ordinary files beside the notebook; deleting a page
  does not remove its recording yet.
- Global hotkeys depend on the desktop: F9 works while the window has
  focus, and the panel can activate `noteLiveFlagAction` by id.
- Found and fixed while building this: Move Page Up/Down left the page
  item's pointer on the neighbouring QVector element, so the next edit
  landed on the wrong page (`NotePageItem::rebindPage`, with a regression
  test).

## D-060: Who said what — speaker labels through ElevenLabs batch diarization

**Date:** 2026-09-27 · **Status:** accepted (owner request; M55)

**Context.** Live notes transcribed everything as one unlabelled stream.
Realtime Scribe does not tell speakers apart and faster-whisper cannot.
The owner chose ElevenLabs for speaker separation; local pyannote was
deferred for later.

**Decision.**
1. **A recognizer of its own** (`office_speech/elevenlabs_speakers.h`):
   batch Scribe (`scribe_v2`, `diarize=true`, `timestamps_granularity=word`,
   `file_format=pcm_s16le_16`) over overlapping windows of 45 s of new
   audio plus 15 s already sent. It emits one committed segment per
   speaker turn, labelled "Speaker N". Only words past the previous
   window's end are emitted.
2. **Labels stay stable across windows.** Batch diarization numbers
   speakers per request, so each window is prefixed with a voice sample
   (≤ 4 s) of every known speaker (up to 8). Whichever local speaker the
   diarizer hears in sample k is global speaker k. Speaking time shared
   in the overlap also votes. A local speaker with no evidence is a new
   speaker.
3. **The notes use the labels.** Transcript lines carry `Speaker N:`. The
   prompt says to attribute decisions, claims and quotes, and to write
   "Maria (Speaker 2)" once the transcript reveals a name, without ever
   guessing.
4. **Opt-in per session**: *Who said what* in the session setup, available
   with the ElevenLabs engine. Text then arrives about every 45 s instead
   of live; there are no partials.

**Consequences.**
- Each request carries a few extra seconds of sample audio, which costs
  ElevenLabs credits.
- Labels are "Speaker N"; names come only from the conversation.
- Also fixed here: SystemOneClient did not read Laya's `noul` field, so
  every Laya yes/no answer read as 0. Probed with the gate's questions, the
  installed Laya English checkpoint judged poorly (small talk above lecture
  content, everything a "new topic"), so the gate stays off by default.

## D-059: Live notes start with a briefing

**Date:** 2026-09-27 · **Status:** accepted (owner request; M54)

**Context.** One universal note-taking prompt cannot know that a meeting
wants owners and deadlines, that a lecture wants definitions and exam
hints, or that this user does not care about the sponsor segment. The
owner asked for pre-qualifiers when starting a session: what to take
notes about, what to leave out, sensible universal presets, a few
predefined scenarios, and custom instructions.

**Decision.**
1. **The briefing is data, not prompt text** (`NotesBriefing`,
   `office_ai/live_notes_briefing.h`). It holds:
   - a scenario: general, lecture, meeting, interview, tutorial or talk;
   - focus, skip, and custom instructions;
   - five section switches: timestamps, quotes, action items, open
     questions, definitions.

   It is persisted in live-notes.json under `setup`.
2. **The system prompt is assembled.** The section switches change the
   format rules themselves (for example "No timestamps", "No quotes").
   The scenario, focus, skip and custom instructions form a SESSION
   BRIEFING at the end of the prompt, which wins over the general rules
   where they conflict.
3. **Start asks first.** Start (the panel button or the Live ribbon
   command) opens **New live notes session**, pre-filled with the last
   setup. A checkbox turns that off; the panel's setup button opens the
   same dialog without starting. Changing the setup mid-session applies
   from the next update, like the Detail slider.

**Consequences.** Scenario ids are stable, and new scenarios only add ids.
The merge contract is unchanged: `## Summary` and `## Action items` keep
their names, and optional sections such as Definitions and Open questions
are ordinary sections.

## D-058: The assistant edits documents itself; live notes have a detail level

**Date:** 2026-09-27 · **Status:** accepted (owner request; M53)

**Context.** The owner asked the assistant to condense notes that had come
out too verbose. They chose **Replace selection** with the whole document as
context and nothing selected. The reply, raw Markdown, was pasted as a
plain text block under the notes. The assistant could only paste its reply
at the cursor (the `EditApplier` seam) in all four apps that have it:
Write, Calc, Show and Note. The owner asked to "give it some fingers" in
every one of them. They also asked for live notes to condense by default,
with a slider for people who need more detail.

**Decision.**

1. **DocumentTools, one per app** (`office_ai/document_tools.h`). Each app
   provides:
   - `snapshot()`: the document with addressable parts;
   - `operationGuide()`: the operations it supports;
   - `apply(edits)`: runs them as ONE undo step;
   - `undo()`.

   The adapters:
   - **Note**: typed blocks `[n]`; replace, delete, insert blocks,
     `replace_page` (one markdown block), rename the page. After each apply
     the blocks are reflowed so none overlaps the one above.
   - **Write**: the document as Markdown, plus the selection;
     `replace_document`, `replace_section` (by heading), `replace_text`,
     `insert`, `replace_selection`. All of one reply's operations run in
     one `QTextCursor` edit block. The first block keeps the heading format
     that `insertMarkdown` would drop.
   - **Calc**: the active sheet's filled cells as `A1: input → result`;
     `set_cells`, `set_range`, `clear`. They become one `applyInputs()`
     call.
   - **Show**: slides with their text boxes as `[slide.box]` and speaker
     notes; `set_text`, `add_slide` (the Slide menu's own layouts),
     `delete_slide`, `move_slide`, `set_notes`. They become one
     `SlideListCommand`.
2. **The protocol is a fenced block, not native tool calling.** The model
   replies with prose, then one fenced `qinda-edits` block holding
   `{"edits": [...]}`. Every provider the suite drives can emit this: the
   CLI subscriptions, llama-server, and OpenAI- and Anthropic-shaped HTTP.
   The parsing is ours and is tested.
3. **Edits apply at once, and Undo sits right there.** With **Edit the
   document** on (the default wherever tools exist), every turn carries
   the current snapshot. The reply's edits are applied, the conversation
   shows what changed instead of the JSON, and **Undo change** reverts it
   (so does Ctrl+Z). An operation whose target no longer matches the
   snapshot is refused and listed, never guessed. With the switch off, the
   assistant only answers.
4. **Pasted replies render.** In QindaNote a reply inserted with no editor
   open becomes a markdown block, not a raw text block.
5. **Live notes detail**, from 1 to 5: Key points, Concise (the default),
   Balanced, Detailed, Comprehensive. Each level is a writing brief in the
   system prompt, and length governs above everything else. Moving the
   slider during a session rewrites the notes at the new level (a
   "restyle"). A restyle is exempt from the guard that refuses a revision
   dropping more than half the notes.

**Consequences.**
- In Write, rewritten parts come back through Markdown: fonts, colours and
  custom styles are not kept in those parts. `replace_text` keeps the
  formatting around the replaced words.
- In Calc, edits apply to the active sheet only, and bulk input skips
  data-validation prompts, as Replace All does.
- The assistant's snapshot is capped at 60k characters; longer documents
  say so and steer the model to section-level edits.
- Speaker notes, previously absent from Show's assistant context, are in
  the snapshot.

## D-057: Live notes — speech to markdown notes, revised as the session goes

**Date:** 2026-09-27 · **Status:** accepted (owner request; M52, [live-notes.md](live-notes.md))

**Context.** The owner asked for QindaNote to take notes by itself from any
live audio source: a lecture, a meeting, or desktop audio such as a
YouTube video. The notes should stay well formatted, highlighted and
annotated, and should be revised as more information arrives. Speech
recognition had to match the desktop's own dictation (Gabbee: ElevenLabs
Scribe realtime, with local faster-whisper as fallback). The notes had to
come from the self-hosted model on qinda (Ornith on llama-server over
Tailscale) or any hosted provider, and the owner suggested borrowing how
OpenCode connects to many providers. Jev and Laya (Jev-compatible System
One decision models) were welcome if they helped speed.

**Decision.**

1. **A speech library of its own.** `office_speech` (Qt
   Core/Network/WebSockets) has three recognizers behind one contract
   (16 kHz mono s16le in; partial and committed text out):
   - ElevenLabs realtime, using server-side VAD because live notes are
     continuous, plus a forced commit after 25 s;
   - local Whisper, through a `tools/qindaoffice-whisper` helper around
     faster-whisper, which is what Portage installs; whisper.cpp is not on
     these machines;
   - OpenAI-compatible `/audio/transcriptions`.

   Capture is `pw-record`, like Gabbee. QtMultimedia cannot open a sink
   monitor, and desktop audio needs one. It does not reuse
   `org.qindaqt.Voice1`: that contract is push-to-talk with a 512-byte
   transcript cap, and extending it would need a desktop ADR.
2. **Notes are one markdown block.** A new block type, `markdown`, is
   painted through QTextDocument by the same code for screen and print.
   `==highlight==` is painted as a marker stroke. Older builds skip the
   unknown type and keep its index (§5 of the overhaul plan). The live
   block has a `uid` and carries its `transcript`.
3. **Full rewrites while the notes are short, tail rewrites when long.**
   The model returns complete revised notes until they pass about 9000
   characters. After that it revises only the last sections, the summary
   and the action items, and the engine splices them back around the
   untouched middle. Only one request runs at a time, and user edits
   always win: a reply is dropped if the notes changed since the request.
4. **A System One gate is optional and fails open.** Jev (hosted) or Laya
   (self-hosted) judges each stretch as filler or not, as a new topic, and
   for importance. Filler costs no big-model calls, and a topic change
   triggers an update promptly.
5. **OpenCode's provider model, adopted.**
   - Compiled-in presets distilled from models.dev by a checked-in script.
   - `{env:}`/`{file:}` key references.
   - Conventional env variables.
   - OpenCode's `auth.json` and `opencode.json` import.
   - Per-row wire options.

   This extends D-052 without breaking it. Keys typed into the suite go
   only to the keyring. A reference is a pointer to a secret the user
   already keeps, never a copy, and a literal key in a settings file is
   ignored. The assistant and inline actions use the same resolver, so
   every app benefits.
6. **Nothing is captured or sent before Start.** The panel badges every
   stage that leaves the machine.

**Consequences.**
- Live notes need PipeWire's `pw-record`, and they say so when it is
  missing.
- Local Whisper needs `dev-python/faster-whisper` and a model package.
  The ebuild should list them as optional run-time dependencies and
  install the helper into libexec (`CMakeLists` already does).
- Laya runs locally from the overlay's `sci-ml/laya` and `sci-ml/laya-models`
  (Portage-only rule): the checkpoints are pinned data under
  /usr/share/laya, and a patch lets `laya-serve` serve them offline.
- The real pipeline (Whisper, then Ornith) was run end to end on
  2026-09-27 (live-notes.md). The automated gates use a local SSE model
  server, a WebSocket mock of ElevenLabs, fake `pw-record` and Whisper
  helpers, and a local System One server.

## D-056: Destroy QML windows before their required C++ objects

**Date:** 2026-09-26 · **Status:** accepted (owner-reported shutdown warnings)

**Context.** Closing Calc and then the launcher logged many QML `TypeError`
messages about a null `host`, `controller`, or `launcher`. The bindings
worked while the windows were open. During shutdown, the Calc host left its
window for later deletion and the launcher destroyed its controller before
the QML engine destroyed its root window.

**Decision.** A `DocumentHost` deletes its owned window in its destructor
while the host and its action model still exist. The launcher constructs
its controller before its QML engine so the engine and its windows are
destroyed first. Required QML properties remain valid for the whole QML
window lifetime.

**Consequences.** Normal window closure no longer emits null-property
warnings. A headless shell test checks that host teardown destroys the
window synchronously without those warnings.

## D-055: Recovered documents are offered in one dialog; a dismissal sticks

**Date:** 2026-09-26 · **Status:** accepted (owner request)

**Context.** Since D-027 every pending recovery-journal entry reopened in
its own window at launch — up to 32 windows — and the owner found that
"spamming me with a million open windows". Discarding had to work window by
window, and (before the D-053 fixes) did not even stick.

**Decision.** `runOfficeApp` asks `OfficeApplication::pendingRecovery()`
before the first window; when entries exist it shows `RecoveryDialog.qml`
alone: one ticked row per document (title, path or "Never saved", when it
changed, a line of its text), "Recover Selected/All" and "Discard All".
The answer goes to `resolveRecovery(recover, discard)` BEFORE the dialog
closes (so the application never loses its last window), then the normal
start (paths, inventory, blank window) continues. Closing the dialog is a
dismissal: everything is discarded. `RecoveryJournal::discard` moves the
envelope to `<recovery>-discarded/` (newest 20 kept), so a dismissal never
comes back but a mistake can still be dug out by hand.

**Consequences.** One launch step when there is something to recover and
none otherwise. Tests: `tst_recovery_flow` (rows, merge, apply, dialog
clicks, close = discard), `tst_recovery_journal` (discard, bounded backup).

## D-054: The global menu export holds changes while its window is inactive

**Date:** 2026-09-26 · **Status:** accepted (owner-reported regression)

**Context.** Clicking an Office app's menu on the QindaQt panel showed it
for an instant and closed it; other apps were fine. The panel dismisses an
open menu whenever the app publishes a changed tree (container-wm
fc6b1468 — no gesture may reach a retired item), and opening that menu
moves keyboard focus to the panel, which is exactly when the suite changed
state: Wayland re-announces the clipboard on focus changes, so the
Paste-enabled check flipped (QindaWrite, QindaCalc, QindaShow), and an
inline editor losing focus commits, so Undo flipped (QindaNote,
QindaCalc). `GlobalMenuExport` republished within one event-loop pass.

**Decision.** `GlobalMenuExport` coalesces changes over 120 ms (long enough
for the queued focus-out to land) and publishes only while its window is
active; changes made while inactive are published once when the window is
active again. The panel only shows the focused window's menu, so a held
change is never a stale menu the user can act on — the state the user left
is what the open menu shows.

**Consequences.** Menu state reaches the panel up to 120 ms after a change.
`tst_global_menu_hold` pins both orders (change then focus-out, focus-out
then change).

## D-053: QindaNote takes touch — a finger inks, two fingers zoom and pan

**Date:** 2026-09-26 · **Status:** accepted (owner request)

**Context.** QindaNote ignored touch entirely (D-027's V2 baseline: "touch
never reaches it"), so a touchscreen could neither draw nor zoom, and the
live text editor was unreadable on dark themes: it was a chrome
`Tk.TextField`/`Tk.TextArea` whose theme `inputBg` sat under the paper ink
colour. Separately, a recovered QindaWrite window re-journalled itself
under a fresh untitled key on every launch (the restore's own
`contentChanged` ran before the window knew its key), so Discard removed
only the original entry and the copies came back, doubling each launch.

**Decision.**

1. **Toolkit first** (QindaTK D-entry of the same date): `Tk.StylusHandler`
   inks with one finger when the consumer lists `TouchScreen` in
   `acceptedDevices`, reports `pointerType: "touch"`, and cancels when a
   second finger lands; `Tk.Viewport` pinch-zooms about the fingers'
   centroid and pans with two fingers (touchpad pinch too) and, with
   `touchPan`, pans with one.
2. **QindaNote** opts the handler into touch only while an ink tool is
   active and *Draw with Finger* (`noteTouchDrawAction`, Preferences
   `note/touchDrawing`, default on) is checked. A finger stroke that a
   second finger interrupts is dropped (or its erase undone) — no dot, no
   undo step. With the Text tool, or Draw with Finger off, one finger pans
   and a tap places or opens a block.
3. **The live editor is paper** (D-004 extended): transparent over the
   page, `#202028` ink, a light selection, and a focus-role outline; its
   padding is the painted text inset (`NotePageItem.textPadding`) so text
   does not jump when a block opens.
4. **Recovery keeps its key**: `DocumentHost::restoreFromJournal` adopts the
   journal key and silences snapshots while the payload loads; the startup
   sweep drops untitled entries byte-identical to one already restored
   (the duplicates earlier builds left behind).

**Consequences.** A palm resting on the screen inks while Draw with Finger
is on — the toggle is on View ▸ Touch, in Ink ▸ and in Preferences for pen
users (not on Home: Home fills 1280 px exactly at squeeze level 0).
`tst_note_input` drives real touch sequences; `tst_document_host` pins the
one-key restore.

## D-052: Bring your own key — the user chooses every provider

**Date:** 2026-09-25 · **Status:** accepted (owner's product principle)

**Context.** The suite now reaches outside the machine: mail and calendar
accounts (D-042–D-044), the AI assistant (office_ai), bank and payment
connections for QindaBooks (D-048), and more integrations are being
researched (`plans/integrations-research.md`). The owner's stated
philosophy: users bring their own keys and pick whichever providers meet
their needs — often far cheaper — instead of being locked into the
Microsoft or Intuit ecosystems.

**Decision.**

1. **Every external service is reached with the user's own credentials**:
   a personal or read-only API token, a restricted key, or an OAuth client
   ID the user registers (loopback redirect, PKCE). The suite ships no
   vendor client IDs and runs no relay or backend of its own; nothing the
   user connects passes through us.
2. **Providers are interchangeable.** An integration is an adapter behind
   the same contract as its peers (the toolkit's provider result contract
   for mail/calendar; `Banking::importLines` + rules for bank feeds; the
   chat provider interface for AI). Removing one never strands data: what
   was imported stays in the user's files.
3. **Ranking new integrations**: a token or key the user creates in the
   provider's dashboard beats OAuth with a user-registered app, which beats
   anything needing partner approval or a hosted callback; for the last
   kind we ship a BYOK alternative that reaches the same data.
4. **Secrets live only in the desktop keyring**, keyed per account or per
   company; never in documents, settings files, logs or results (D-043,
   D-048).
5. **Open formats in and out** (ODF/OOXML, iCalendar, MSPDI, IIF/CSV,
   SQLite): leaving is as easy as arriving.

**Consequences.** Setup asks the user for a key or client ID with plain
instructions and a link to the provider's page, and says clearly when one
is missing (as the mail account dialog does). Integration research reports
a BYOK rating per candidate. Features that only work through a vendor's
partner programme are optional adapters, never the only way in.

## D-048: Bank and payment connections: feed lines first, tokens in the keyring

**Date:** 2026-09-25 · **Status:** accepted (M48)

**Context.** The user banks at Mercury (Mercury Business Checking) and
takes card payments through Stripe, and asked for both to flow into
QindaBooks "super easy". D-045 had put online bank connections out of
scope. Three risks shaped the design: a credential ending up in a company
file that gets copied and backed up; card income booked twice (once from
Stripe, once when the payout lands in the bank); and one business's
Stripe payment landing on another business's invoice.

**Decision.**

1. **Everything enters through the bank feed.** Mercury transactions go
   to the linked bank account's feed, Stripe's balance history to a
   bank-type **clearing account** ("Stripe (USD)") — FITID = the
   provider's id, so re-syncing adds nothing and rules, matching, review
   and reconciliation behave exactly as for imported statements. Only
   Mercury transactions with status `sent` and a `postedAt` are imported.
2. **Stripe's accounting model**: charges at gross, fees as separate
   lines booked to Merchant Fees, refunds and disputes left for review,
   payouts as transfers clearing → the payout bank account. The bank's
   STRIPE deposit is **matched** to the payout transfer (same amount,
   ≤ 7 days), never categorized — in either import order. The clearing
   account's balance equals Stripe's available + pending balance.
3. **Payment links, not Checkout**: a Price for the open balance plus a
   Payment Link (no expiry, one completed session) carrying
   `qindabooks_invoice` / `qindabooks_company` / `invoice_number` in its
   and its payment intent's metadata, with an Idempotency-Key per invoice
   and amount. A charge with this company's metadata becomes a customer
   payment applied to the invoice; another company's uuid is never looked
   up. A link is printed and mailed only while it charges the open
   balance.
4. **Tokens only in the keyring** (QtKeychain, service
   `qindaoffice-books`, key `<companyUuid>/<provider>`; in-memory for
   tests via `QQO_BOOKS_SECRET_BACKEND=memory`), stored only after the
   provider accepted them; the company file refuses token-shaped values;
   error text is redacted. `companyUuid` is a stable per-company id in the
   file's settings. HTTPS only (http to loopback for tests), no redirects.
5. **A small library of its own.** `books_connect` (Qt Core/Network +
   `books_engine` + qt6keychain) with its own `SecretBackend` equivalent,
   rather than linking `office_mail`, which would drag the QML/QindaTK
   mail stack into the bookkeeping libraries. Schema v3 adds
   `connections` and `payment_links`.
6. **QindaMail takes attachments from the command line**:
   `qindamail --attach <path> mailto:…` (folded into one private
   `qindamail-compose:` positional so the single-instance hand-off carries
   it); a mailto: URL still never attaches a file. Invoices are e-mailed
   with their PDF attached.

**Consequences.** Mercury and Stripe need no bank-file downloads; every
other bank still does. Read-only Mercury tokens suffice; Stripe needs a
restricted key with read permissions, plus write on Products, Prices and
Payment Links only for payment links. Multi-currency Stripe balances are
reported and skipped. `connectMercury` / `connectStripe` / `disconnect`
are synchronous for QML (a local event loop with input excluded, ≤ 30 s);
sync and payment links answer through signals. The Stripe permission
labels and the live API behaviour were checked against the published
documentation only, not a live account (docs/books.md).

## D-050: QindaDiagram: a drawing model of its own on the toolkit's canvas stack

**Date:** 2026-09-25 · **Status:** accepted (M50)

**Context.** The suite needed a Visio replacement for everyday diagrams:
flowcharts across swimlanes, org charts, office networks — stencils of
different shapes and sizes, connectors glued to connection points or
outlines that follow their shapes, containers, text in shapes, shape
data, pages, auto-layout, print/PDF/PNG/SVG. The plan named QindaTK's
`DiagramCanvas` + `DiagramDocument` as the base. Reading them settles it:
they are a *dataflow node editor* — uniform cards ("cards share one
size"), typed input/output port rows, output→input edges only, routes
computed for that card geometry. A Visio shape is none of those. Growing
that control into a general diagram editor would have rewritten it, not
extended it.

**Decision.**

1. **The model is the app's own** (`libs/diagram_engine`, Qt Core/Gui/Svg,
   no Quick): a `Drawing` of pages, shapes (stencil id, unrotated rect,
   rotation, flips, one-run text, style, shape data, one-level group) and
   connectors (two endpoints glued to a connection point, the outline, or
   free; routing; arrows; label). Stencil geometry, routing (orthogonal
   with obstacle avoidance, straight, curved, line jumps), layout
   (layered, tree), themes (document palettes), edits and importers are
   pure functions over it and unit-tested without a UI.
2. **One painter** draws everything — the canvas, the Shapes panel
   thumbnails, Print / Print Preview / Export PDF (one
   `PrintRenderCallback`), PNG, SVG, Copy as Picture. Text lays out at a
   fixed reference size and scales, so breaks match on every device.
3. **The editor is QindaTK's canvas stack, used as designed**:
   `DiagramCanvasAdapter` (the `SlideCanvasDocument` pattern) projects a
   page onto `CanvasView` as *pick proxies* — a shape an invisible image
   object on its rotated box, a connector a polyline on its route — so
   `ToolController` (selection, marquee), `SpatialTransform` (move,
   eight-handle resize, rotate, aspect lock, numeric entry through
   `SpatialTransformEditor`), `SnapModel`, `SelectionOverlay`, hover
   outlines, `NavigatorView` (minimap) and `Ruler` work unchanged. The
   pixels come from `DiagramPageView`, painted under the transparent
   canvas by the engine's painter — which is also what makes a drag
   preview live (shapes follow the handles, connectors re-route) and keeps
   the screen identical to print. A gesture's `commit()` is one undo step.
4. **Undo is snapshots**: `DrawingDocument::edit` pushes (before, after)
   onto the `Core::Document`'s `QUndoStack` only when the drawing really
   changed; implicit sharing makes a step cost one page. Nudges merge.
5. **The file is versioned JSON** (`.qdiagram`, `application/x-qindadiagram`),
   saved atomically, with unknown members kept per object and newer
   versions refused. draw.io (uncompressed) and org-chart CSV import;
   Visio `.vsdx` is out of scope.
6. **The toolkit grew where a control was missing**: `ShapePalette`
   thumbnail tiles, a category menu, search across categories and drag
   reports (QindaTK D-302, branch `work/diagram-shape-palette`) — the
   Shapes panel needed all four and they are general.

**Consequences.** `DiagramCanvas` stays what it is (dataflow graphs);
QindaDiagram depends on the canvas boundary instead, like Show's
`SlideCanvas`. Connectors paint above all shapes (Visio's default; no
per-connector z among shapes). Text is one run per shape. The app builds
against a QindaTK prefix with D-302 until that branch is merged and
installed.
## D-051: QindaPlan: a deterministic scheduling engine behind a Project-shaped window

**Date:** 2026-09-25 · **Status:** accepted (M51)

**Context.** The suite adds a Microsoft Project equivalent for small teams
(the user's scope decision, docs/plans/ribbon-and-mail.md). QindaTK already
had a `GanttView`, `ResourceTable`, `EditableGrid` and `CalendarGridView`,
but the Gantt drew only FS links over one single-shift working calendar and
could not sit beside a table. A plan's numbers — dates, slack, the critical
path, cost — must be the same in the sheet, the chart, the reports, the
printout, the PDF and Microsoft Project XML, and a Project user expects
Project's semantics (typing a start pins it, % complete records actuals,
hard constraints win over links).

**Decision.**

1. **One engine computes; every view paints.** `plan_engine` (Qt Core) owns
   the model and a deterministic critical-path pass (summaries as entry and
   exit nodes; FS/SS/FF/SF with lag, lead and percentage lag; the eight
   constraints, conflicts reported; ALAP by free slack; resource calendars;
   cycles from files ignored per strongly connected component). Views,
   printouts and MSPDI read its computed fields; QML never computes a date,
   a span or an amount.
2. **Undo is whole-project snapshots.** Every edit runs on a copy, is
   rescheduled, and swaps in through one `QUndoCommand` holding before and
   after (100 steps; a 2,000-task plan is a few hundred KB). Undo and redo
   can never disagree with the scheduler, and refusals change nothing.
3. **The toolkit draws a host's schedule** (QindaTK D-303, branch
   `work/plan-gantt`): Gantt rows carry the engine's exact
   `finishUtc`/baselines, kinds, critical/inactive flags, outline levels,
   bar text and link types; the view gains a calendar time scale, markers
   (today, status date), row/header sizing and `contentY` for a table beside
   it; the grid gains an `indent` style; `ResourceTable` gains `showZeros`
   and `summaryMode`. Instants cross as wall-clock minutes × 60,000 with a
   UTC `GanttCalendar`, so no time-zone arithmetic exists anywhere.
4. **Leveling is a documented heuristic**, not an optimiser: delay within
   slack first, beyond it only when nothing else fixes the day; started and
   pinned tasks never move (docs/plan.md "Leveling").
5. **Files**: `.qplan` is versioned JSON of inputs only (unknown keys kept,
   newer versions refused); Microsoft Project XML is read and written in
   full (`.mpp` is out of scope); CSV and a Timeline PNG are exports.
6. **One print source** per view (the Gantt, or the report on screen)
   through `plan_output`'s painters for paper, preview and PDF. `DocumentHost`
   gains one general hook, `printPrefersLandscape()` (default false), so a
   job and Export PDF start in the orientation the app's pages need.

**Consequences.** The Gantt, the sheets, reports, printouts and exports
cannot drift apart. The network diagram is not built (a readable automatic
layout is a project of its own; the Gantt's links carry the same facts).
Leveling can leave a day unresolved and says so. Durations are working
time only (no elapsed durations; MSPDI elapsed lags import as working time
with a warning).

## D-049: QindaBase: one SQLite file, exact money, every change previewed and undoable

**Date:** 2026-09-25 · **Status:** accepted (M49, `libs/base_engine`, `apps/qindabase`)

**Context.** The user runs a community centre and a creative studio and
wants an Access-class tool for their own records (donors, volunteers,
clients, projects, stock) next to QindaBooks — without coupling the two
file formats. QindaTK already has the database pieces an Access needs:
`LocalDatabaseProvider`, `FormDesigner`, `ReportDesigner` +
`LocalReportDocumentModel`, `DatabaseSchemaView`, `QueryBuilder` /
`PivotView`, `EditableGrid`, `DiagramCanvas`. What it does not have is a
file format, exact money, a query language people know, or undo for
database changes. Small-office data is irreplaceable and rarely backed up.

**Decision.**

1. **One `.qbase` = one SQLite file = one window.** An ordinary SQLite 3
   database (`application_id` "QBAS", journal `DELETE`) with the user's
   tables plus `qb_meta`, `qb_objects` (queries, forms, reports as JSON;
   unknown members kept) and `qb_fields` (captions, lookups, type ids). A
   plain SQLite file opens as it is and is written to only after the user
   agrees to add the system tables. Everything commits immediately (Access
   semantics); Save is a no-op, Save As is copy-and-switch.
2. **Types have fixed storage.** Currency is integer minor units parsed
   digit by digit (no floating point in the engine's money path);
   Decimal number is REAL; dates are ISO text; Yes/No is 0/1. The declared
   type is the source of truth so other tools see sensible types.
3. **Schema changes are plans.** Every design, relationship or DDL change
   is an ordered list of single statements, shown with its SQL, previewed
   against the data in a rolled-back transaction, applied in one
   transaction with a foreign-key check before commit. Renames are plain
   `ALTER … RENAME` (so references follow); everything else uses SQLite's
   12-step table rebuild with the engine's own value conversion. A backup
   (`VACUUM INTO`) precedes anything that drops or narrows data.
4. **Undo is recorded, not reconstructed.** The engine talks to SQLite's C
   API directly (not Qt Sql) for its session extension: a data edit's
   changeset — cascades included — is the undo step, replayed with foreign
   keys off; a schema step swaps whole-database images
   (`sqlite3_serialize` + backup API; none over 64 MB, then a backup
   instead). A replay that no longer applies clears the history and says
   why. Action queries run only with the count the user confirmed.
5. **Access's query grid, compiled to plain SQL.** Criteria and
   expressions are Access-style text compiled by a small typed parser:
   literals converted by the field they meet and quoted, `[unknown]`
   becomes an asked-for parameter; the output is core SQLite only.
   QindaTK's `QueryBuilder`/`PivotView` serve the PivotTable view (their
   engine is a typed in-memory aggregator, not a SQL designer).
6. **The toolkit renders, the engine owns the data.** Forms and reports
   use QindaTK's designers over scratch *presentation databases* the
   service writes (a form mirror with lookups as text; a report snapshot
   with lookups as names, money as units) and design files the window
   opens with `Tk.DocumentManager` — so the toolkit's pages, designers and
   print path are reused unchanged while every record write goes through
   the engine.

**Consequences.** A `.qbase` opens in any SQLite tool, and any SQLite file
opens in QindaBase. Money is exact in datasheets, totals rows and saved
queries; QindaTK's report and pivot engines total in double precision, so
money there is exact to ~15 significant digits (documented in
qindabase.md). Reports read at most 4,000 rows. Undo does not survive
closing the window or Compact and Repair. Access import depends on
mdb-tools at run time and brings tables only. Toolkit follow-ups noted:
report number formats per column, `FormDesigner` label alignment,
`DatabaseSchemaView`'s path badge crowding its table picker.

## D-047: Bookkeeping app: one company per window, a service over the engine, one print source

**Date:** 2026-09-25 · **Status:** accepted (M47)

**Context.** The engine (D-045) and its I/O (D-046) are C++ values and
functions; the QindaBooks window is QML written in parallel by another
lane. The user keeps several businesses strictly apart, prints and
e-mails invoices, and prints whatever report is on screen. The app needed
one boundary the QML could be written against before either side
existed, and it had to hold the suite's rules (1: one document per
window, 5: stable command ids) and the engine's (integer money).

**Decision.**

1. **One company file per window.** `BooksHost : DocumentHost` owns one
   `BooksDocument`; File ▸ New opens a new window whose host asks for the
   setup wizard (`companySetupRequested`) once it reaches the event loop
   still without a company; Open into a pristine window loads there. A
   window never switches to a different company except through Save As
   (copy and switch). Company-dependent commands are disabled until a
   company is open.
2. **A QVariant service over the engine.** `BooksService` (the host's
   `books`) is the whole QML API — lists, documents, payments, journal,
   banking, reconciliation, reports, dashboard, housekeeping — as maps
   and lists with fixed key names, `{ok, id, error}` results and
   `changed()` after every commit. It holds no engine state and never
   caches the `CompanyFile*` (Save As replaces it). Money crosses as
   integer minor units plus formatted text; input is text or minor units;
   the only doubles are chart series named `…Chart`.
3. **Commands only request.** Every command is a `books…Action` whose
   handler emits a request signal (`documentEditorRequested`,
   `paymentDialogRequested`, `exportRequested`, …); dialogs and views are
   QML. The workspace is a radio group mirrored by `currentView`.
4. **One print source.** QML names what is printable now
   (`setPrintSource("report" | "document", …)`); Print, Print Preview and
   Export PDF render it through books_io's page painter wrapped as
   office_quick's `PrintRenderCallback`, so screen preview, paper and PDF
   are the same pages. No source, no print commands.
5. **E-mail through QindaMail, honestly.** An invoice goes out as a
   `qindamail mailto:` draft with the subject filled in and its PDF
   written to a per-user outbox; QindaMail takes no attachment argument
   yet, so the app says where the PDF is rather than pretending.

**Consequences.** The QML and C++ lanes met on names alone (the host and
service headers carry the contract). The C++ side is tested headless
over real company files without any QML. `register(…)` from the brief is
`accountRegister(…)` (a C++ keyword). Engine limits show through as
honest refusals: only invoices keep drafts; only invoices, bills,
estimates and journal entries edit in place; rules and tax rates are
replaced rather than edited. The QSQLITE driver is a run-time
dependency packaging must declare.

## D-046: Bookkeeping I/O: one page painter for PDF and paper, bank files in, accountant files out

**Date:** 2026-09-25 · **Status:** accepted (M46)

**Context.** QindaBooks has to print and e-mail invoices and statements,
hand reports to people, read what banks actually let you download, and
give an accountant something their software opens. office_quick already
prints through one render callback shared by Print, Preview and Export PDF
(plan §5.2); the bookkeeping forms must not grow a second layout.

**Decision.**

1. **Forms and reports are painted once.** `books_io` builds a value
   (`PrintableDocument`, `ReportTable`) and paints its pages onto any
   `QPagedPaintDevice` through a `PagePainter`
   (`std::function<void(QPagedPaintDevice*, QPainter*)>`). QPdfWriter
   uses it for PDF; the app wraps the same painter as office_quick's
   `PrintRenderCallback` for paper and preview — so paper and PDF cannot
   drift. Paper rule D-004 holds: white page, black ink, one accent colour
   from the company settings.
2. **Bank files in, in their own conventions, out as one sign.** CSV
   (column and date-format detection with an explicit mapping override,
   single amount or debit/credit columns), OFX/QFX (SGML 1.x and XML 2.x)
   and QIF parse into `BankLine`s signed as a debit to the account; the
   engine alone dedups (FITID, else content hash + occurrence) so every
   format behaves the same on re-import. Online bank connections are out
   of scope.
3. **Accountant files out.** General-journal and list CSV, and QuickBooks
   IIF for lists and journal entries (the one format most accountants'
   tools still import); CSV import of customers, vendors, items and the
   chart goes through the engine's validating APIs, so imports are audited
   like typing.

**Consequences.** The app lane gets print/preview/PDF of every form and
report by wrapping one callback. Amounts in every file are parsed and
written exactly (minor units, no floating point). IIF export is
one-way; importing IIF or QBO/QBW files is not offered.

## D-045: Bookkeeping model: one company file, integer money, immutable postings

**Date:** 2026-09-25 · **Status:** accepted (M45)

**Context.** The user runs more than one business (a nonprofit-style
centre and a creative studio) and wants QuickBooks-scope bookkeeping —
records, invoices, reporting, analysis — with the businesses' records
never mixed. Bookkeeping is unforgiving in exactly the places office
documents are relaxed: a cent lost to rounding, an edited posting or a
silently overwritten period is a defect with legal weight.

**Decision.**

1. **One company = one `.qbooks` SQLite file = one window.** The file
   carries its identity (`application_id` "QBKS") and schema version
   (`user_version`); older files are backed up and migrated forward,
   newer ones refused; `journal_mode = DELETE` keeps it one copyable file;
   backups are `VACUUM INTO`. Everything commits immediately, so the
   `Core::Document` adapter is never dirty and needs no recovery journal
   (SQLite's journal already rolls a crash back to the last commit); Save
   As means "save a copy and switch to it".
2. **Money is integer minor units** of the company's one ISO 4217
   currency; factors are decimal strings; rounding happens only where a
   call names its mode (half-up, half-even per tax agency); allocation is
   largest-remainder. No floating point exists in the engine — a test
   scans the sources — and report ratios are fixed-point.
3. **Postings are immutable.** A document (invoice, bill, …) is what the
   user edits; its posting is a balanced journal transaction written in
   the same SQL transaction. SQL triggers refuse changes to posted
   amounts, accounts, dates and parties, deletes, un-voids and any edit of
   the audit log. Edit = void + repost (the document keeps its id);
   void = zero effect with the lines kept; every change is in
   `audit_log` with before/after JSON.
4. **A lock date closes periods**: posting or voiding on/before it needs
   an explicit override with a reason, which is stored and audited.
5. **Reports are pure functions over one aggregation primitive**
   (`LedgerQuery`): SQL `GROUP BY` for accrual; for cash, deferred
   documents are recognised cumulatively in proportion to what has been
   applied to them, so both bases balance and a fully paid document
   recognises exactly its lines.

**Consequences.** Corrections are visible forever (void/edit history,
audit log) — the point. A reconciled transaction cannot be voided until
its reconciliation is undone. Payroll, inventory quantities,
multi-currency revaluation and online bank connections are explicitly out
of scope (docs/books.md). 50,000 journal lines report in well under a
second.

## D-042: QindaMail is a document-less window over one mail service per process

**Date:** 2026-09-25 · **Status:** accepted (M44, `apps/qindamail`)

**Context.** Every suite app so far is one `Core::Document` per ordinary
window (rule 1, ADR-0110). Mail, calendar and tasks are not documents: they
are one local store and a set of accounts that every window of the app shows
at the same time, and they must work with no account at all. Protocol
exchanges (IMAP, POP3, SMTP, CalDAV, iCalendar feeds, EWS, Graph) are
asynchronous and need credentials applied before each request and refreshed
after an authentication failure (QindaTK D-189, D-043 here).

**Decision.**

1. **A main window is a `MailHost : DocumentHost` without a document.**
   Save/Save As/Print stay disabled (D-011); the menu, the panel export, the
   fail-closed menu bar and the per-window `ActionModel` are the shell's.
   `fileNewAction` keeps its id and becomes *New Window* (Ctrl+Shift+N);
   *New Message* takes Ctrl+N. `DocumentHost` gained two protected hooks for
   such hosts, `openWithoutDocument(path)` and `reusableWithoutDocument()`,
   and a virtual `title()`, so `mailto:`/`webcal:`/`.ics`/`.eml` paths (also
   those a second launch hands over) reach the open window instead of a
   document loader.
2. **One `MailService` per process**, shared by every main window
   (`MailHost.service`): the `LocalProductivityStore` file, the attachment
   store, `AccountStore`, `MailSecrets`, `AutoConfig` and one
   `AccountRuntime` per configured account. Folder, selection and search
   state live on the service, so all main windows show the same mailbox.
3. **One credential path.** `AccountRuntime::run(service, provider, start,
   done)` is the only way a remote request starts: keyring secret or OAuth
   token first, then the request, then one retry with a refreshed credential
   after an authentication rejection; a missing or dead sign-in is status
   `needsSignIn` and never reaches the server. IMAP gets one provider per
   mailbox (the provider applies results to its `mailbox`).
4. **Composers are secondary `Window`s** owned by the main window's QML, one
   draft each, reached through `MailHost.composeRequested(draft)`; drafts are
   store records, sending is `MailService.send(draft)`.
5. **"On this computer" always exists** (id `local`, not in
   `accounts.json`): Inbox (opened `.eml` files), Drafts, Outbox, Sent,
   Archive, Trash, the default calendar and the task board — the app is
   useful with no account, and POP3 accounts file their Sent copies there.
6. **The Sent copy is filed exactly once**: Gmail and Microsoft 365 file it
   themselves; other IMAP accounts APPEND to their Sent mailbox; POP3 (or a
   failed APPEND) keeps a local copy.

**Consequences.** QindaMail reuses the shell unchanged apart from the three
hooks, and every account kind goes through one tested credential path.
Main windows cannot show different folders at once (a second window is a
second view of the same mailbox). Calendar/tasks views read service state
too, so a second window's calendar follows the first's range. The launcher
card, the QML (ribbon, panes, dialogs, composer) and the fixtures are the
app lead's part of M44.

## D-044: Exchange and Microsoft 365 calendars are host adapters over the store

**Date:** 2026-09-25 · **Status:** accepted (M43)

**Context.** QindaMail's `exchange` and `microsoft365` accounts need their
calendars, and neither speaks CalDAV: on-premises Exchange offers Exchange
Web Services, Microsoft 365 offers Microsoft Graph, and Microsoft is
retiring EWS in Exchange Online, so one protocol cannot serve both. The
toolkit implements only the standard protocols and leaves hosted services
to host adapters with the same surface (QindaTK D-189 item 3); its
CalDAV provider already fixed what the calendar views and the store expect
(QindaTK D-186–D-188).

**Decision.**

1. **Two adapters, one surface.** `libs/mail_exchange` has
   `EwsCalendarProvider` (EWS SOAP 1.1, on-premises Exchange 2010 SP1+) and
   `GraphCalendarProvider` (Graph v1.0, Microsoft 365) over a shared
   `HostedCalendarProvider`: `CalDavProvider`'s invokables, signals, result
   states and record fields, plus `listCalendars`. The views, the projection
   and the store do not know which service an event came from. The library
   depends on QindaTK and Qt Network only; secrets arrive via `setSecret`, so
   it does not depend on `office_mail` (D-043).
2. **One sync engine, a backend per service.** A worker-thread engine makes
   CalDavJobs' decisions — remote change by version (`ChangeKey` /
   `@odata.etag`), local edit by the toolkit's own `ICal::digest`, pushes
   only for clean conflicts — over a backend with `list`/`fetch`/`create`/
   `update`/`remove`. Each request runs sequentially on a job-local
   `QNetworkAccessManager` (HTTP/2, system proxy) and the result is applied
   on the GUI thread, the D-186 shape.
3. **Writes are conditional and minimal.** EWS `UpdateItem` carries the
   stored `ChangeKey` with `NeverOverwrite`; Graph `PATCH`/`DELETE` carry
   `If-Match`. A `remoteBaseline` of the last synced mapping makes a write
   send only the changed fields, so HTML bodies, attendees and categories the
   adapters do not map are never rewritten. After a write the item is read
   back and its canonical mapping adopted. Anything the server cannot hold
   (a 29–31 monthly rule, restoring a deleted occurrence, editing a
   relative pattern, a read-only item) becomes a conflict with a reason,
   never a silent loss.
4. **Windows zones from Qt's CLDR table.** `QTimeZone`'s
   `windowsIdToDefaultIanaId`/`ianaIdToWindowsId` (CLDR `windowsZones.xml`,
   the call QindaTK's CalDAV codec uses) maps both ways, preferring the
   record's current zone; no second table is shipped. Times travel as UTC
   instants and become wall time in the event's zone.
5. **Exchange patterns map to the rule subset only where the semantics are
   equal.** Exchange's month-end and 29 February behaviour and its
   relative patterns become `recurrenceRaw` (an equivalent RRULE), read-only.
6. **Credentials never leave their origin.** https or loopback (or an
   explicit `allowInsecureAuth`), no redirects, same-origin
   `@odata.nextLink` only, bounded paging that fails rather than syncs half
   a window, secrets redacted everywhere (D-187 there).

**Consequences.** QindaMail's Exchange and Microsoft 365 calendars reuse
every calendar view unchanged; the app lane registers the two types in its
QML module and feeds tokens from `office_mail`. Graph knows deleted
occurrences only inside the sync window, EWS addresses plain occurrences by
`InstanceIndex`, and Graph notifies attendees when the organizer moves a
meeting; docs/mail.md lists these limits. Qualification against real
servers is WP-089/WP-090, deferred with the toolkit's hosted accounts; the
tests run against in-process EWS and Graph endpoints on 127.0.0.1.

## D-043: Hosted accounts sign in with PKCE over loopback and keep secrets in the keyring

**Date:** 2026-09-25 · **Status:** accepted (M43, `office_mail`)

**Context.** QindaMail needs Gmail and Microsoft 365 / Outlook.com, which
sign in with OAuth 2.0 (Microsoft refuses passwords for IMAP/SMTP), plus the
password and app-password services. The toolkit implements only the
protocols and leaves sign-in, discovery and the keyring to the host (QindaTK
D-189). A native app cannot keep a client secret, the suite has no client ID
it could ship, and a password or refresh token in a config file or a log is
a credential leak.

**Decision.**

1. **Authorization Code + PKCE over a loopback redirect** (RFC 8252 §7.3,
   RFC 7636 S256): a one-shot `QTcpServer` on `127.0.0.1` with an ephemeral
   port, a CSPRNG verifier and `state`, and a flow that ends on a state
   mismatch without exchanging the code. The browser gets a static page;
   the query is never echoed.
2. **Tokens per resource.** Microsoft issues one token per resource, so the
   session consents to every resource at authorization and fetches the Graph
   (or EWS) token by a refresh-token grant with that resource's scopes;
   Google's one token covers mail and calendar. `invalid_grant` means the
   refresh token is dead: it is wiped and the host must re-authorize.
3. **No shipped client IDs.** `OAuthClientRegistry` reads the account's own
   ID, then `$XDG_CONFIG_HOME/qindaoffice/mail/oauth-clients.json`, then a
   distributor's `/usr/share/qindaoffice/oauth-clients.json`; with none it
   says so and the dialog offers an app password for Gmail mail.
4. **Secrets live only in the keyring** (QtKeychain, service
   `qindaoffice-mail`, key `<accountId>/<service>`). No file backend, no
   `insecureFallback`; a missing secret service is an honest error. The
   account file refuses secret-looking keys, and no QML-visible call or
   result carries a secret: QML hands them to the providers' write-only
   `setSecret` through `MailSecrets.applySecret` and
   `OAuth2Session.applyAccessToken`.
5. **Discovery is https-only**: presets, then autoconfig.&lt;domain&gt;,
   .well-known, the Mozilla ISPDB (Thunderbird's order without its http and
   MX steps); only the provider's own server sees the full address.

**Consequences.** Every hosted sign-in needs a client ID the user or the
distribution registers (documented in `docs/mail.md`). Tests run the whole
flow against local fake servers and assert that tokens appear in no log
output, result or file. Accounts on unusual servers without autoconfig
are entered by hand; MX-based detection and CalDAV principal discovery are
later work.

## D-041: The ribbon is a third view of the same commands

**Date:** 2026-09-25 · **Status:** accepted (M40)

**Context.** The suite's windows carried one or two wrapping tool strips
(`ToolBarFromModel`) with every command at the same weight; the finished
QindaTK has a `Ribbon`. The user asked for "something similar to the
Office ribbon, without copying it". The suite's rules still hold: the
window's menu is data and the panel export is a view of it (rule 4), every
command is a persistent ActionEntry with a stable id (rule 5), and at
520 px no command may be hidden.

**Decision.**

1. **One `RibbonFromModel` per window**, created by `OfficeWindow` from the
   app's `ribbonTabs` layout (a `<App>RibbonLayout.qml` per app, shared
   File/View/Clipboard/Editing/Assistant pieces in `StandardRibbon.js`).
   Items name ActionEntry ids; the ribbon binds to the entries themselves
   (QindaTK's Action-shaped `item.action`), so the ribbon, the menus, the
   keyboard and the panel can never disagree. Unknown ids are skipped with
   a warning. The menu tree stays the source of the panel export.
2. **File is a tab.** When the panel exports the menu the local menu bar
   hides, so the ribbon itself reaches New/Open/Save/Print/Export.
3. **The look is QindaTK's** (D-297 there): pill tabs, soft group cards
   with Overline captions, a primary (`large`) command per group, two-row
   stacks, a command search beside the tabs, contextual tabs in the accent
   (Write *Table*, Show *Shape*), View ▸ Compact Ribbon (persisted,
   `ui.ribbonCompact`), collapse by the chevron or a double-click on a tab.
4. **Search Commands… (Alt+Q)** is a real command (`helpSearchCommandsAction`)
   that opens a `Tk.CommandPalette` over the menu tree — the ribbon's
   search field is only a launcher for it.
5. **The ribbon gate replaces the strips' squeeze tests** (verification.md
   M40): coverage of the menu tree, real icon names, every item of every
   tab inside the ribbon at 520 px.

**Consequences.** `ToolBarFromModel` is gone; `viewShowToolBarsAction`
keeps its id and now reads "Show Ribbon". Apps derive contextual tabs in
QML (`ribbonContexts`) or in C++ (`DocumentHost::setRibbonContexts`). A new
command must be placed in the app's ribbon layout or listed as menu-only
in its gate, or the app's UI test fails.

## D-040: Pictures keep the author's bytes

**Date:** 2026-09-19 · **Status:** accepted (M39)

**Context.** The last floating object the engine could not carry. QXlsx has
`Document::insertImage`, and the plan assumed it — but reading the vendored
source settles it: `DrawingAnchor::setObjectPicture` does
`img.save(&buffer, "PNG")` for every image, and `insertImage` computes the
on-sheet extent from the QImage's `dotsPerMeter`. A JPEG photograph would
come back a PNG several times its size, at a size the author never chose.

**Decision.**

1. **`ImageSpec` holds encoded bytes, never a QImage.** `calc_engine` links
   Qt Core only, and the file's own bytes are the thing that has to survive.
   The bytes are a `QSharedPointer<const QByteArray>`: an image is never
   edited in place, every undo step copies the whole workbook, and a
   two-megabyte photo copied per keystroke is a stalled grid. Equality
   compares the pointer, which is what a snapshot comparison wants.
2. **Pictures are written by the post-pass.** By the write-path rule
   (D-035) QXlsx owns what it serializes completely; re-encoding the bytes
   and re-deriving the size is "drops semantics", so images go through the
   package like tables and comments: the file's bytes into `xl/media`, a
   relationship from the sheet's drawing, an `<xdr:pic>` anchor at the
   author's extent. `ensureDrawingPart` is shared with the chart writer, so
   a sheet carrying both gets ONE drawing with both anchors — gated, because
   a rival drawing the sheet does not point at would be invisible.
3. **One walk reads both.** Charts and pictures live in the same drawing
   part, so `readSheetCharts` became `readSheetDrawings`: one anchor walk,
   branching on whether the anchor holds a `<c:chart>` or an `<a:blip>`.
4. **The recovery payload carries the bytes, base64.** A side-car directory
   would be smaller, but a recovery file that cannot restore what was on
   screen is worse than a large one.

**Consequences.** Images paint on the grid above the cells and below the
cursor, decoded through a cache keyed on the shared bytes (the entry holds
the byte array alive, so an address can never be recycled under a stale
entry). Insert ▸ Image… is one undo step. Formats Qt cannot decode are
still stored and written back untouched — they simply do not paint.

## D-039: Recalculation cost was ordering, not arithmetic

**Date:** 2026-09-19 · **Status:** accepted (M38)

**Context.** Typing one value into the sample workbook took about three
minutes. Instrumenting `Workbook::recalc` showed where: ordering a
106,464-cell dirty set took **177 seconds**, while evaluating every formula
in it took **1.7**. A single-cell edit spent four seconds sorting 4,162
cells to do a third of a second of arithmetic.

**Decision.**

1. **The hot paths borrow, they do not copy.** `directDependentsOf` returns
   a freshly built `QSet` (a union of the single-cell map and the band's
   set) and `targetsOf` returns a `QVector` by value. Both were called once
   per dirty cell, so a band holding a thousand range formulas rebuilt that
   thousand-entry set a thousand times. `bandDependents` and `targetsFor`
   hand out the stored containers instead; the by-value pair stays for
   callers outside a recalc.
2. **Candidates come from the band index alone.** `updateCell` files every
   target in the band index, single cells included, so the band set is a
   superset of the exact map: consulting both found nothing extra and
   risked counting an edge twice. The closure consults only the band index
   too — it was always deliberately over-approximate there.
3. **The dirty set is grouped by band before sorting.** A band's candidate
   set and each candidate's target list are then looked up once per band
   instead of once per cell in it. Edges stay exact (`targetCovers` against
   the real range), so the cycle detection D-019 depends on is unchanged.
4. **`QUndoStack::push()` redoes immediately — that redo must do nothing.**
   Every workbook command is built *from* the workbook's current state, so
   the "after" snapshot it carries is what the workbook already holds.
   Restoring it rebuilt every sheet and recalculated every formula to
   arrive where it started. The first `redo()` now only notifies; later
   ones (a real redo) restore. `restoreSnapshot` also recalculates formula
   cells rather than every restored cell — the value cells could never
   change, but they made the dirty set ten times larger.

**Consequences.** One edit in the sample workbook: 181s → **0.9s**. The
sample gate that exercises it: 302s → 7.8s (it had been failing on QtTest's
300-second watchdog). Whole-suite time fell too. The remaining cost is the
exact edge set, which Kahn's algorithm needs; if that ever dominates, the
next step is binary-searching a band's sorted dirty cells against each
target's row span rather than testing every pair.

## D-038: Arrays live in arguments, not in cells

**Date:** 2026-09-19 · **Status:** accepted (M38)

**Context.** `SUMPRODUCT($C$8:$C$19,(1+rate)^$B$8:$B$19)` — the shape every
discounted-cash-flow model in the wild uses — evaluated to `#VALUE!`. An
operator whose operand was a range collapsed the range into a scalar
position, and a range in scalar position is `#VALUE!` by design (D-028: no
implicit intersection). Those six cells on the sample workbook's Forecast
sheet, and the six that read them, were the last error cells in the file.

**Decision.** `ArrayValue{rows, cols, cells}` joins `Value` and `RangeView`
in `Arg`, the argument-position variant — and nowhere else.

1. **`Value` is untouched.** A cell can hold a number, text, a boolean or
   an error; it can never hold an array. So cell storage, undo snapshots,
   the recovery payload, number formats and the paint path all stay exactly
   as they were: this milestone changes no persisted state at all.
2. **Operators broadcast in argument position only.** `evalArg` evaluates
   both operands and, when either carries a grid, applies the operator
   element-wise; `evalNode` (scalar position) keeps its old behaviour, so
   the implicit-intersection rule for `OFFSET`/`INDIRECT` results is
   preserved. Shapes follow Excel: 1x1 stretches to anything and a single
   row or column stretches along its degenerate axis; any other mismatch
   is `#VALUE!`.
3. **No spilling.** An array reaching a scalar position derefs only when it
   is 1x1; anything larger is `#VALUE!`. Spilling is a different model — it
   needs cell ownership, a spill range and `#SPILL!` — and it is out of
   scope here. The consequence worth naming: we broadcast in *every*
   function argument, where legacy Excel broadcast only in array-aware ones
   (SUMPRODUCT) or under Ctrl+Shift+Enter. That matches modern Excel's
   dynamic-array semantics for everything that does not spill, which is the
   behaviour an author writing the file today expects.
4. **One reader per argument shape.** `flatArgValues`/`sparseArgValues`
   replace the `holds_alternative<RangeView> ? … : std::get<Value>(arg)`
   pattern that had been copy-pasted through eight function files. That
   pattern was not just repetitive, it was a crash: with a third variant
   alternative, the bare `std::get<Value>` in the else branch throws
   `std::bad_variant_access`. Every site that collects an argument's values
   now goes through one helper that knows all three shapes.
5. **An error argument is the answer.** The new readers propagate an error
   from any shape, scalar included — previously `SUM(A1, 5)` with `A1`
   holding `#DIV/0!` quietly returned 5 while `SUM(A1:A2)` propagated. The
   LibreOffice oracle fixture (300+ rows) agreed with propagation before
   and after, which is the proof that this was a bug and not a choice.

**Consequences.** The sample workbook now opens with zero error cells on
all eleven sheets. Array-valued *functions* (TRANSPOSE, MMULT, SEQUENCE)
still do not exist — `ArrayValue` gives them somewhere to land when they
arrive. A whole-column operand materializes, so both broadcast and array
reads keep `flatRangeValues`' four-million-cell ceiling.

## D-037: View and print state is document state, and it round-trips

**Date:** 2026-09-19 · **Status:** accepted (M37)

**Context.** A workbook opened in Excel the way its author left it — frozen
panes, hidden sheets, the active tab and cursor, print areas and page
setup — lost every one of those on open and on save. Freeze panes also
lived only in the view (`SpreadsheetItem::m_frozen`): not per-sheet, not
persisted, not undoable, not in the recovery payload.

**Decision.**

1. **Freeze state moves to the engine.** `Sheet::freezeRows/freezeCols`,
   mutated only through `SpreadsheetDocument::setFreeze` (one undo step);
   the item reads through and mutates nothing. `Sheet` also gains
   `hidden`, `cursor`, `printArea`, `printTitles`, and `pageSetup
   {orientation, fitToWidth, fitToHeight}` — all of it snapshot and
   recovery state (D-019). The workbook gains `activeTab`.
2. **Read is QXlsx where its API is honest, package XML elsewhere.**
   Hidden sheets read via `sheetState()`; panes, selection and pageSetup
   parse from the sheet XML; the active tab comes from
   `<workbookView activeTab>` — NOT from QXlsx's `activeSheet()`, which
   the read loop's own selectSheet calls move (a read that asks the
   mutable document what the file said reads its own writes). Print areas
   and titles parse `_xlnm.*` defined names with `localSheetId` into the
   per-sheet FIELDS — never into the formula name table (the M3 reader's
   `_xlnm` skip was silently destroying them).
3. **Write is QXlsx where it serializes, post-pass elsewhere.** Hidden
   sheets and the active tab go through QXlsx (the write loop restores the
   engine's active tab unconditionally — it selects every sheet in turn,
   so without the restore the file opens on the LAST sheet). Frozen panes
   and the selection expand QXlsx's self-closed `<sheetView>`; pageSetup
   inserts at its schema position; print names merge into the
   `<definedNames>` block (QXlsx's `defineName` has no localSheetId).
   The post-pass gate now fires for print-name-only workbooks too —
   the feature that nearly shipped broken is the one whose trigger
   condition forgot its own trigger.
4. **The tab strip shows visible sheets only.** CalcHost maps view↔engine
   indices internally (the one place an indirection belongs); every
   public sheet index is the strip's. Switching sheets saves the outgoing
   sheet's cursor and restores the incoming one, per Excel. Sheet menu
   gains Hide/Unhide (unhide answers a small picker dialog with the
   hidden names). Hiding the active sheet activates the first visible
   one; hiding the last visible sheet is refused.
5. **Print honors the file.** The render callback prints the sheet's
   print area when set (the used range otherwise) and applies the file's
   orientation.

**Consequences.** `tst_calc_io_view` gates every piece both directions
(package-inspected: `state="frozen"`, `state="hidden"`, `localSheetId`,
the `_xlnm` names never entering the formula name table);
`freezeToggleIsUndoableAndRecovered`, `hiddenSheetsLeaveTheTabStrip` and
`printHonorsThePrintArea` (a real PDF read back through Poppler) gate the
app side. The sample workbook gains nothing visible here — it carries no
panes or hidden sheets — but every one of its successors keeps them.

## D-036: Charts render without QtCharts, and Excel tables round-trip

**Date:** 2026-09-19 · **Status:** accepted (M36)

**Context.** Testing the sample workbook on a full window surfaced a latent
M28 regression: QtCharts' `ChartView` dereferences null under
`QGuiApplication` — its title machinery creates a `QWidgetTextControl`,
which needs a `QApplication` (proven with a minimal probe: QApplication
works, QGuiApplication dumps core; the stack is `QChartPrivate::init()` →
`decorateChart` → `setTitleFont` → `QGraphicsTextItem::document()` →
`QWidgetTextControl::setCursorWidth`). The whole suite runs QGuiApplication
by design (D-031: no file names `QApplication` or derives from `QWidget`),
so every chart window — insert or open — crashed, on the desktop too. The
Imported-charts milestone was merely the first reliable trigger.

**Decision.**

1. **Charts render through a custom `ChartItem`** (`apps/qindacalc/src/
   chart_item.*`), a `QQuickPaintedItem` over the same
   `{title, kind, categories, series}` map `chartSeriesData` produces: all
   six kinds (grouped/stacked bars with a zero line, lines with markers,
   area fills, pie, scatter), value axis with gridlines and tick labels,
   sparse category labels, title and legend in the Office series palette.
   No QtCharts, no Widgets, fully offscreen-testable — matching the
   suite's custom-paint culture (SpreadsheetItem, SlideRenderer). The ink
   follows `Tk.Theme.color.text` via a QML-set property. The QtCharts
   build/runtime dependency is gone (`QQO_WITH_CHARTS` now just gates the
   feature; the ebuild's qtcharts dependency is stale until the next
   packaging revision).
2. **Excel tables (ListObjects) round-trip.** `TableSpec` joins the
   sheet-rules family (range-addressed, moved by structural edits, carried
   by undo/recovery like every other rule): name, range, header/totals
   rows, styleName, stripes, column names. Read parses `xl/tables/`
   through the sheet's rels; write generates table parts +
   `<tableParts>` + content-types in the post-pass. Table-scoped filters
   are NOT imported (the sheet's autofilter stays singular) and the
   totals row is recorded, not evaluated.
3. **Banding paints as the LOWEST layer.** A table's header/stripes paint
   under the cell's own fill and under conditional formats (Excel's
   precedence — a navy KPI header cell keeps its navy), using the stock
   `TableStyleMediumN` palettes with Medium2 as the fallback.

**Consequences.** The sample workbook opens with its four charts rendered
in floating windows (verified pixel-wise) and its six tables banded;
`chartWindowsRender`, `sampleTablesImportAndBand` and
`tablesRoundTrip`/`tablesFollowStructuralEdits` gate it. The crash hunt
also fixed `ChartDialog`'s preview (same ChartView disease) and confirmed
`ChartCanvas.qml`'s removal leaves zero QtCharts references.

## D-035: Charts round-trip, series and grouping included

**Date:** 2026-09-18 · **Status:** accepted (M35)

**Context.** Opening a workbook with charts dropped every one of them on
the floor: QXlsx's chart read is write-oriented (no public series accessor,
grouping parsed into dead branches), and the bridge never looked at chart
parts. Exported stacked bars silently became clustered (QXlsx's grouping
serialization is commented out upstream), and the engine's single-range
`ChartSpec.rangeText` could not even SAY an imported chart's shape — a
shared category column with scattered value columns.

**Decision.**

1. **ChartSpec grows an explicit series list.** `ChartSeriesSpec{name,
   catRange, valRange}` (xlsx reference spelling, sheet-qualified) rides
   `ChartSpec.series`; a non-empty list wins for rendering and export,
   and rangeText+headerH/V stays the UI authoring path (ChartDialog
   untouched). Structural edits move series ranges through the same
   `adjustRef` as formulas (a series whose range dies is dropped; a chart
   with no data source left goes with it); the recovery payload carries
   them.
2. **Chart import is a direct package read** (`xlsx_read_charts.cpp`):
   sheet rels → drawing anchors (twoCellAnchor/oneCellAnchor) →
   graphicFrame → drawing rels → chart part — always by relationship,
   never by path convention (a real producer uses `xl/drawings/charts/`).
   Plot type and grouping map to Kind (`barChart`+`stacked` → StackedBar),
   title and per-series tx/cat/val references read directly. Mixed charts
   read as their first plot type (documented).
3. **The write splits by authoring path.** rangeText charts keep the
   QXlsx path, with a manifest entry sending StackedBar's
   `<c:grouping val="stacked"/>` into the saved chart part in the
   post-pass. Series-authored charts travel whole in the manifest: the
   post-pass generates the chart part (`xlsx_write_charts.cpp`), mints a
   fresh rId, and merges a graphicFrame anchor into the sheet's drawing —
   appending to a QXlsx-created drawing when one exists, creating drawing
   part + rels + content-types + `<drawing r:id>` otherwise. All anchors
   and part names are asserted (D-012).
4. **References carry a display spelling.** `RangeRef.sheet` keeps the
   file's quoting ("'Data'"), and every consumer that compares against
   workbook names must unquote first — `unquotedSheetName()` (value.h)
   now exists next to `rangeRefText`, and the chart series paths use it
   (eval's `resolveSheet` had the same logic inline). Two bugs this
   surfaced are worth recording: a QStringView taken from
   `QXmlStreamReader::name()` dangles once the reader advances (anchor
   parsing must compare against compile-time literals), and a generated
   part that uses a prefix WITHOUT declaring it is namespace-invalid —
   the `a:` namespace on the chart part root, or every reader stops at
   the title element.

**Consequences.** `tst_calc_io_charts` gates kind/grouping import,
   multi-series refs, the StackedBar grouping on export (both write
   paths), and the full write→read trip including package inspection;
   `chartSeriesFollowTheEdit` pins the structural moves;
   `sampleChartsImport` proves the sample workbook's four charts land on
   their sheets with titles and six series total. xlsx_read_xml.cpp was
   split (validations/autofilter/comments moved to `xlsx_read_parts.cpp`,
   helpers to `xlsx_parts.*`) to stay inside the line budget.

## D-034: Conditional formats, validations, filters and comments round-trip

**Date:** 2026-09-18 · **Status:** accepted (M34)

**Context.** The engine has modelled the four range-rule kinds since M21 —
conditional formats, data validation, autofilter, cell comments — but no
file kept them: the xlsx bridge read and wrote none of it, so every rule
died on open and on save. Conditional-format *merging* also used M21's
"later rules win", which is not Excel's model.

**Decision.**

1. **Excel's precedence model replaces "later rules win".** A sheet's rule
   list is in precedence order (xlsx priority ascending); evaluation walks
   it with first-wins-per-field and stopIfTrue truncation. The engine enum
   gains GreaterThanOrEqual/LessThanOrEqual, Expression (formula stored
   relative to the range top-left, evaluated shifted — the shared-formula
   trick) and DataBar (fraction over the range's numeric extent, cached
   and invalidated on every recalc). `Workbook::condFormatFor(sheet, addr)`
   is the one evaluation path the grid and printer share.
2. **Read is direct package XML** (`xlsx_read_xml.cpp`): conditional
   formats + the dxf table, validations, autofilter, comments — QXlsx has
   no public model for any of them. dxf visible fills come from `bgColor`
   (Excel's dxf convention); colour attributes resolve through the
   theme/indexed/rgb resolver from M33. Unmappable rules (exotic
   operators, color scales, custom validations, Warning-style prompts,
   non-literal cellIs bounds) are SKIPPED with a count, never
   approximated — a wrong min/max is a trap, and an imported Warning
   validation would block valid input. Range-ref validation lists resolve
   to their current values (the live link is lost, noted here).
3. **Write splits by capability**: validations and conditional formats go
   through QXlsx's public model (`addDataValidation`,
   `addConditionalFormatting` — a dxf's visible fill is `P_Fill_FgColor`,
   which QXlsx's solid-fill swap emits as the file's `bgColor`, exactly
   Excel's dxf shape); autofilter and comments go through the new
   post-pass (`xlsx_post.cpp` + `xlsx_manifest.h` + `xlsx_xml.cpp` +
   `xlsx_write_xml.cpp`): the write half builds a manifest while the model
   is in hand, and after `saveAs` the pass rewrites the package in place —
   `<autoFilter>` after `</sheetData>`, comments parts plus rels and
   content-type overrides. VML is skipped (the openpyxl precedent: Excel
   and LibreOffice read the comments part without it; a live-Excel check
   can revisit). Part names and anchors are asserted — a silent miss is
   data loss the user never hears about (D-012).
4. **The dialog preserves what it cannot represent.** CondFormatDialog
   shows import-only rules (Expression, DataBar, or-equal comparisons)
   read-only; the host re-inserts them at their original positions on
   Apply, so a dialog visit never demotes or drops an imported rule. New
   rules land at the end (lowest precedence).
5. **Two read-side bugs the gates caught**: an absent `dxfId` attribute
   must not read as dxf 0 (every dataBar silently gained dxf 0's format),
   and xlsx hex colours carry no `#`.

**Consequences.** `tst_calc_io_rules` gates all four kinds both directions
(package-inspection included); engine tests cover expression shifting,
data-bar fractions and stopIfTrue; `sampleRulesEnforceAndImport` proves
the sample's dropdowns reject off-list input and its data bars measure
live values. The M21 "later rules win" test flipped to first-wins with
the semantics change documented here. Table-scoped filters and comments
with rich text remain out of scope (tables land in M36).

## D-033: The full cell-style set round-trips xlsx, fills included

**Date:** 2026-09-18 · **Status:** accepted (M33)

**Context.** An 11-sheet production workbook rendered wrong in every
styled region: `styleFromFormat` imported only numberFormat/bold/italic/
fontSize/fontFamily/font-colour and the writer emitted the same subset —
underline, solid fills, alignment, wrap and borders were lost in both
directions, formula cells exported with the default format, styles set on
EMPTY cells never reached the file, and the style dedup key
cross-contaminated formats that differed only off the happy path.

**Decision.**

1. **calc_io is split per the M33 file map** (`xlsx_read.cpp`,
   `xlsx_write.cpp`, `xlsx_style.*`; the bridge keeps its public API in
   `xlsx_bridge.h`). The 531-line `xlsx_bridge.cpp` is gone.
2. **The full CellStyle set maps both directions** (`xlsx_style.cpp`):
   underline, strikeout (new field), solid fills, horizontal AND vertical
   alignment (new `vAlign`), wrap and the border presence mask. Theme
   +tint and legacy indexed colours resolve through the package's own
   `xl/theme` palette (with the stock Office palette as fallback) via the
   raw `XlsxColor` from `Format::property()` — QXlsx's public colour
   accessors surface only literal RGB. Tint uses the ECMA-376 lumMod/
   lumOff channel approximation. On write, colours serialize as resolved
   RGB (QXlsx writes its own fixed theme; RGB renders identically
   everywhere).
3. **Solid fills follow the FILE's semantics, not QXlsx's naming.** QXlsx
   swaps the roles on purpose ("Excel reverses the role of foreground and
   background colours"): for a solid fill the file's `fgColor` — the one
   Excel and LibreOffice paint — lands in `P_Fill_BgColor`, and only
   `P_Fill_BgColor` is written back out as `fgColor`. Reading or setting
   the public `patternForegroundColor()` loses the fill for every
   external consumer (it is the file's `bgColor`, usually white). Both
   directions of the bridge use `P_Fill_BgColor`, pinned by a package
   inspection gate.
4. **Formula cells keep their format** (`writeFormula(row, col, formula,
   format, cached)` registers it) and **styled empty cells write** via
   `writeBlank`; the v1 "Document vs Worksheet" note was stale. Dedup is
   workbook-wide on QXlsx's `formatKey()` (covers every attribute).
5. **Borders stay a 4-bit presence mask** (any real edge sets its bit;
   export writes thin) — per-side styles/colours remain out of scope.
   **Font sizes are whole-point both directions** for now: QXlsx reads
   `<sz val>` with `toInt()` and writes the int getter, so half points
   (10.5/13.5) arrive as engine-default and export truncated. Restoring
   them needs the styles.xml xf/font parsing of the M34+ package readers.
6. **New style fields ride the existing seams:** `StylePatch` and
   recovery JSON gain `strikeout`/`vAlign` (absent-key tolerant; old
   payloads decode vAlign as centre), the grid paints strikeout, vertical
   alignment and `[Red]`-style number-format section colours (section
   colour beats font colour, Excel's order), and the Format menu gains a
   Strikethrough action reusing the shared `formatStrikeoutAction` id.

**Consequences.** `tst_calc_io_styles` gates the round trip on value,
formula and empty cells, custom codes, theme+tint resolution and the
fgColor external contract; `sampleDashboardKeepsItsDarkTitle` flipped
from red-by-design to green (the sample's navy banner fills in);
`largeSheetStaysResponsive` stays green with the hoisted style cache.
The paint-layer and import audit behind M32/M33 also produced the
verified QXlsx API map the M34+ package readers build on (fill swap,
write-only chart read, public DataValidation, private cond-format lists).

## D-032: Sheet tabs that render, and loads that don't freeze the window

**Date:** 2026-09-18 · **Status:** accepted (M32)

**Context.** Opening a real 11-sheet workbook, the window showed no way to
switch sheets: the tab bar rendered its add button and nothing else. The
structural fixtures even enshrined the empty bar as "correct" — no test had
ever asserted a tab delegate exists.

**Decision.**

1. **The root cause lived in QindaTK, and that is where it was fixed.**
   `Tk.TabStrip` counted its model with `Array.isArray(model)`; a C++
   `QStringList`/`QVariantList` property reaches QML as a *sequence object*
   (it has `length` and indexing but is not a true JS array), so the count
   was 0 and zero delegates were created. Fixed in QindaTK (7fdc60c):
   count by `.length`, with a regression test that feeds the strip
   `Qt.application.arguments` (a genuine in-process C++ sequence) and a
   docs row stating the contract. The suite consumes the fix through the
   QindaTK install prefix; the `dev-libs/qindatk` package carries it to
   installed systems.
2. **The app-side tab bar scrolls.** `CalcSheetTabs.qml` wraps the strip in
   a `Flickable` (interactive only while the model overflows) with nudge
   buttons that appear on overflow, and switching sheets by any path
   scrolls the active tab into view. QindaTK's strip keeps its
   no-overflow contract; composition is the app's job.
3. **Native loads run on a worker thread.** A real workbook imports for
   seconds; a synchronously blocked GUI thread reads as a dead app (no
   repaint, no tabs, "nothing works"). `Core::Document` gains an opt-in
   seam — `loadCanRunOnWorker(path)` / `loadStaged(path, error)` /
   `adoptStagedLoad(path)` — and `DocumentHost::loadPath` runs the staged
   half through `QtConcurrent` with a wait cursor, a persistent "Opening …"
   status and a `loading` property, adopting on the GUI thread when the
   `QFutureWatcher` finishes. SpreadsheetDocument opts in for
   xlsx/csv/tsv; foreign formats stay synchronous because the LibreOffice
   bridge's nested event loop belongs to the GUI thread. The other three
   apps keep the default (synchronous) path unchanged.
4. **Error cells are counted by value, not by glyph.** The real-workbook
   diagnostic flagged any display text starting with '#' — including a
   literal text cell whose content IS "#". It now counts `isErr(value)`
   and asserts the sample's exact known gap: 12 `#VALUE!` cells from
   array arithmetic in function arguments (the M38 follow-up; array
   constants and spill are out of scope).

**Consequences.** The 100k-cell perf gate and the whole suite stay green;
`windowResponsiveAfterSampleLoad`, `allTabsReachableAtSmallWidths` and the
red-by-design `sampleDashboardKeepsItsDarkTitle` (green at M33) lock the
fixes in. The import audit behind this milestone also confirmed the M33+
backlog: fills/borders/alignment/wrap/underline are dropped by
`styleFromFormat`/`formatFromStyle` both directions (the sample's title is
white text on a navy fill — it renders only because the cursor's selection
overlay sits on it), charts/tables/cond-formats/validations/filters/
comments are not read or written, formula cells export unformatted, and
styles on empty cells are lost on save.

## D-031: Qt Widgets are gone from the suite

**Date:** 2026-09-17 · **Status:** accepted (M31) · **Plan:**
`docs/plans/qindatk-conversion.md` §6 M31 (the plan calls this entry D-028;
that number went to QindaCalc, so the ledger keeps this one as D-031)

**Decision.** The conversion is finished, so the Widgets half of the suite
is deleted rather than kept switchable:

- `libs/office_shell` (the `QMainWindow` document frame, `WrappingToolBar`,
  `FlowLayout`, `PreferencesDialog`, the Widgets `PrintHelper` and the
  first global-menu export) and `tests/office_shell` are gone;
  `libs/office_quick` is the suite's only shell.
- `office_ai` loses its Widgets `AssistantPanel` and
  `proposal_dialog_widgets`; the panel and the proposal dialog are QML
  (`QindaOffice.Ai`), and `InlineActionFlow::run()` loses the
  `dialogParent` argument that only the deleted fallback used.
- The `QQO_WIDGETS_APPS` option, the `QQO_WIDGETS_AI` define and every
  `Qt6::Widgets` / `Qt6::WidgetsPrivate` link are gone. No file in the
  suite names `QApplication` or derives from `QWidget`.
- The launcher is the fourth QtQuick app (`QindaOffice.Launcher`), so all
  five binaries are QtQuick over QindaTK.

**What still links QtWidgets, and why that is fine.** `libQt6Widgets.so`
is loaded into every process because QtPrintSupport links it, and the
suite prints through `QPrinter`/`QPdfWriter` (no `QPrintDialog`: the print
and preview dialogs are ours, `PrintDialog.qml` and `PrintPreview.qml`).
The ebuild therefore keeps `dev-qt/qtbase[widgets]`. What is gone is
QtWidgets *as a UI framework*: no widget hierarchy, no `QApplication`, no
style, no palette.

**Nothing depended on it.** The four document apps had already moved
(D-027 through D-030) and the launcher moved here; `office_core`,
`calc_engine`, `calc_io`, `show_model` and `office_ink` were Qt Core/Gui
from the start, and their tests only needed `QApplication` for a font
database they get from `QGuiApplication` just as well. The one real seam
was `InlineActionFlow`'s presenter, which each QtQuick host now fills with
`Ai.ProposalDialog`.

## D-030: QindaShow on QtQuick, one renderer from canvas to projector

**Date:** 2026-09-17 · **Status:** accepted (M30) · **Plan:**
`docs/plans/qindatk-conversion.md` §5.3

**Decision.** QindaShow is the fourth app on `office_quick` (D-027).
`SlideCanvasItem` is a `QQuickPaintedItem` the size of the slide, in
slide points, painting the page and every shape through `show_model`'s
`renderShape` — the same call the thumbnails, the player, the presenter
and the PDF make, so the editor cannot drift from the projector. The
`Tk.Viewport` around it (`fitMode: "page"`) is the only zoom.

The `QGraphicsScene` and its item-per-shape are gone, and with them a
whole class of defect: selection is now a `QSet` of shape ids, so there
is no item list to walk while items are being destroyed (the crash the
Widgets canvas guarded against three separate times), and no item can
cache a `Shape *` into a list that reallocates. Hit-testing is a
topmost-first walk of the model, gestures (move, corner-grip resize,
marquee) are the item's own, and snapping, grouping and z-order stay
geometry over `show_model`.

Two sibling items keep the rest honest: `SlideThumbItem` paints slide
*n* for the sorter and repaints on the host's `deckRevision`;
`SlideFrameItem` paints a controller's slide letterboxed on black at a
build step and progress. The player is a QML `Window` with two stacked
frames — the frozen outgoing one under the live incoming one — and the
transition (cut / fade / slide / zoom) is a `NumberAnimation` over 350 ms
`OutCubic`; a build step animates `buildProgress` for the arriving shapes
instead of blending whole frames; both are skipped under
`accessibility.reducedMotion`. Pen and laser annotations are a `Canvas`
over the frames, still ephemeral and per slide. The presenter view is a
second `Window` on another screen over the same `PresentationController`.

The controllers keep their logic and lose their widgets: `ShowToolbox`,
`ShowArrangeActions` and `ShowDesignActions` own `ActionEntry`s, and
their dialogs are request signals the window answers (`MasterDialog`,
`ApplyMasterDialog`, the replace prompt, the outline prompt, the
toolkit's colour dialog, `Ai.ProposalDialog`). Masters travel to and
from the QML editor as one `QVariantList`, applied in one undo step.

**Two defects the port found.** `selectAllShapes()` built a `QSet` from
`begin()` and `end()` of two *separate* temporary lists — undefined
behaviour that reached `std::bad_alloc` under the new test; and the
Snap to Guides check mark only followed the click that flipped it, not
the canvas, so preferences or code changing snapping left the menu lying.
**Known limitation:** the sorter's drag reorder moves one slide at a
time (the drop row comes from the uniform card height); there is no
multi-slide drag.

## D-029: QindaWrite on QtQuick, with its own editing control

**Date:** 2026-09-17 · **Status:** accepted (M29) · **Plan:**
`docs/plans/qindatk-conversion.md` §5.1, A7

**Decision.** QindaWrite is the third app on `office_quick` (D-027). The
plan named `QQuickTextControl` as the editing engine behind the page
item; Qt builds that class with `Q_AUTOTEST_EXPORT`, so its symbols are
not in `libQt6Quick` and nothing outside Qt can link it, and
`QWidgetTextControl` needs a `QApplication`. `PageTextControl`
(`apps/qindawrite/src/page_text_control.h`) is therefore the suite's own:
the subset of that API QindaWrite uses, over the `QTextDocument` alone —
one cursor, a pinned char format for the next keystroke, the standard key
bindings through `QKeySequence::StandardKey`, mouse selection (drag,
double-click word, triple-click paragraph, Shift-extend), the clipboard as
HTML + text, input-method preedit on the block layout, find, and a paint
call that draws text, selection and caret in document coordinates with
the paper palette pinned (D-004). Documented gaps against the Widgets
control: no link activation on click, no drag-and-drop of selections.

`PageTextItem` is a `QQuickPaintedItem` that paints every page (paper,
text through the control, the header/footer/footnote bands through the
same painter print and PDF use) in DOCUMENT units, stacked with
`PageGeometry`'s gaps; the `Tk.Viewport` around it is the only zoom
(D-009), so the TOC's and footnotes' page mapping, the print paginator
and the item cannot disagree. Accessibility is a `QAccessibleQuickItem`
subclass with the text and editable-text interfaces (`Qt6::QuickPrivate`,
version-locked like the rest of the suite).

The controllers (`FormatController`, `WriteTypography`, `TableController`,
`WriteReviewActions`, `WriteRevisions`) keep their logic and lose their
widgets: their commands are `ActionEntry`s, their dialogs are request
signals `WriteHost` relays to the window (`TableDialog`, `SymbolDialog`,
`HyperlinkDialog`, `FootnoteDialog`, `PageSetupDialog`, the toolkit's
colour dialog, `Ai.ProposalDialog`). The ruler is `Tk.Ruler` (A7:
`markers`, `band`, `activeBand`, `markerMoved`) plus a 30-line binding
file; the context menu leads with spelling suggestions carried by seven
reusable entries whose text and visibility the host sets per request.
**Known limitation:** the shared `FindBar` has no "whole words" toggle
(the Widgets bar had one); case sensitivity remains.

## D-028: QindaCalc on QtQuick, and real-world Excel workbooks open

**Date:** 2026-09-17 · **Status:** accepted (M28) · **Plan:**
`docs/plans/qindatk-conversion.md` §5.2

**Decision.** QindaCalc is the second app on `office_quick` (D-027).
`SpreadsheetItem` is a `QQuickPaintedItem` over the sparse engine: one
pair of visible-band lists drives painting, the header bands and
hit-testing (frozen panes stay consistent by construction), scrolling is
the item's own `scrollX/scrollY` bound to two `Tk.ScrollBar`s, and the
one live cell editor is a `Tk.TextField` the QML grid places at
`editorRect` — Return commits and moves down, Tab commits and moves
right, Escape cancels, a printable key opens it with that character.
`CalcHost` owns the Insert / Format / Data / Sheet command sets as
`ActionEntry`s (the strips, the menus, the grid and sheet-tab context
menus and the panel are one set), and every dialog is a request signal
answered by QML (`SizeDialog`, `CondFormatDialog`, `ValidationDialog`,
`CommentDialog`, `FilterPopover`, `ChartDialog`); the whole rule list
travels through the dialog so one visit is one undo step. Charts render
through QtCharts' QML `ChartView` from series data the host derives
(`chart_series.h`); the Widgets chart dialog is gone.

**Excel packages that would not open.** A workbook written by the Open
XML SDK family (`Northstar_Excel_Demo.xlsx`) did not open at all. Three
causes, each fixed where it belongs:

- *Absolute part names.* Its relationships say `Target="/xl/workbook.xml"`;
  QXlsx composes targets relative to the source part and read the package
  as "no sheets". `calc_io` hands QXlsx a normalised copy with relative
  targets (`xlsx_package.h`), leaving the vendored library untouched.
- *No `<dimension>` element.* QXlsx then reports no columns, and the
  importer walked nothing. The walk is bounded by the cells QXlsx loaded
  (`getFullCells`).
- *Quadratic import.* Every imported cell ran the incremental recalc over
  its dependents and every volatile cell; 95 000 cells and 10 000 formulas
  took minutes. `Workbook::beginBulkLoad()/endBulkLoad()` defers to one
  `recalcAll()` — the import now takes ~10 s, most of it the single
  recalc.

- *Console noise.* QXlsx's worksheet reader calls `qWarning("no count")`
  for every `mergeCells` element without the optional `count` attribute
  (eleven times for this workbook), which was the only thing the console
  showed when a user opened a file. `third_party/QXlsx` stays pristine —
  it is upstream at a pinned commit, and a local commit there would not
  survive a fresh `git submodule update` — so `readXlsxFile()` installs a
  scoped message handler that drops exactly that message and forwards
  everything else. And a path handed over by a second launch now activates
  the window it loads into: it used to land silently in the pristine
  window behind the terminal.

The engine also gained `LET` (scoped bindings in `EvalContext::locals`),
`SUMIFS`, `SUBTOTAL` and the renamed twins `RANK.EQ` / `FORECAST.LINEAR`,
which that workbook uses throughout. **Known limitation:** array
arithmetic inside a function argument (`SUMPRODUCT(range, (1+x)^range)`)
is not evaluated — twelve cells of that workbook's Forecast sheet show
`#VALUE!`; an array value type in the evaluator is the follow-up.

## D-027: The suite's UI is QindaTK on QtQuick; paper stays paper; the panel menu is exported from an action model

**Date:** 2026-09-17 · **Status:** accepted (M27; M28–M31 extend it to the
other apps) · **Plan:** `docs/plans/qindatk-conversion.md`

**Decision.** The office suite's user interface is QindaTK (QML, on
QtQuick) — the same toolkit the QindaQt desktop's first-party apps use —
not Qt Widgets. One document is still one ordinary top-level window
(ADR-0110), now a `Tk.AppWindow` over a `DocumentHost` in `libs/office_quick`
(`QindaOffice.Shell`): the host owns the document, the commands
(`ActionModel`), the menu tree (`MenuTree`) and every flow (open, save,
close consent, overwrite, print, preferences) as *asynchronous requests the
QML window answers with dialogs*; the window renders bands and dialogs from
the host and never owns state. QindaNote is the first app on it.

**What was verified before deciding (plan §2).**

- *V2 — the pen.* QtQuick delivers a raw `QTabletEvent` (pressure, tilt,
  pointer type) only to a C++ `QQuickPointerDeviceHandler` subclass and only
  through the platform path; plain items and QML handlers see synthesised
  mouse events with no pressure. Hence `Tk.StylusHandler` (a QindaTK
  addition) and `NotePageItem` as a `QQuickPaintedItem` in document units
  under a `Tk.Viewport`. Touch never reaches it: the palm baseline
  (superseded by D-053: a finger inks when Draw with Finger is on).
- *V3 — the desktop's `AppShell::ActionRegistry`* refuses commands without
  a shortcut and models flat menus only, so the suite keeps its own
  exporter over the desktop's toolkit-neutral `Exporter::MenuSource`
  (*V4*: validator limits depth 6, 128 children, 1024 items, unique ids,
  one checked item per radio group).
- *V5 — the Widgets suite's panel menu was dead for 71 of 72 commands*,
  in every app, since the start: activation resolved through
  `menuBar()->findChild<QAction*>(id)` while the actions were parented to
  the window. `ActionModelMenuSource` exports from the model and
  `GlobalMenuExport` resolves an activation by id *in the model*;
  `tests/qindanote/tst_note_menu_export.cpp` asserts that every exported
  command resolves and fires (a hard failure now, not an expected one).
- *V9 — one announcement.* With `QGuiApplication` there is no
  `QDBusMenuBar`, so the double export (`/MenuBar/2` from Qt plus the
  suite's own endpoint) disappears; the suite's export is the only one.

**Paper stays paper (D-004 kept).** The page is pinned white with dark ink
under every theme. The chrome follows the desktop: nothing publishes QST
tokens *into* a process for it, so — like the desktop's own standalone
apps — `DesktopAppearance` reads `appearance.theme` from
`org.qindaqt.Settings1`, loads that theme from the installed catalog and
publishes it on the `QindaQt.Tokens` singleton before the first window;
`ThemeBridge.qml` (`QindaTK.QindaQt`) derives the toolkit's roles from it.
An unknown theme id is refused, never mapped to a neighbour. Off the
desktop, or when the bridge is missing, the window applies the
`Preferences.themePreset` (`sloom-dark`) at `Preferences.density`, and one
log line says which palette it is on. `OfficeWindowTest::
desktopThemeWinsOverThePreset` and `NoteInputTest::pageIsPaperUnderTheDarkPreset`
cover both halves.

**Printing without a QApplication.** `QPrintDialog`/`QPrintPreviewDialog`
are Widgets-only. `PrintJob` renders the app's callback into a PDF; the
preview is that same PDF rendered by Poppler (`PagePreviewItem`); the
dialog (`PrintDialog.qml`) lists printers from `PrinterModel`. What you
preview is what prints.

**Rules superseded** (AGENTS.md is rewritten in M31): rule 3 (Widgets
palette roles → QindaTK theme tokens; no literal colours in chrome), rule
4 (`QAction` per command → one `ActionEntry` per command; the `objectName`
becomes the entry id, the same stable string), rule 8 (menu shape is the
`MenuTree`, exported through `ActionModelMenuSource`). The Widgets apps
build behind `QQO_WIDGETS_APPS=ON` until their milestone lands.

**Consequences.** Every window has a structural `--dump` fixture
(`tests/qml_fixtures/`); QML files obey the same 500-line budget;
`office_ai` is Widgets-free (`AssistantController` + `AssistantPanel.qml`,
`ProposalDialog.qml`, an `InlineActionFlow` presenter seam), its Widgets
panel compiled only behind the option.

## D-026: Ink is filled geometry, the eraser is live, and pen state is window-independent

**Context.** QindaNote's M22 pen overhaul (`docs/plans/qindanote-ux-overhaul.md`).
Ink was drawn segment by segment with `drawLine`: no antialiasing anywhere,
the highlighter's width multiplier was dead code overwritten inside the
loop, and a translucent stroke double-painted every joint into blobs. The
eraser did nothing until pen-up, pushed an undo snapshot even when it
erased nothing, and scanned the whole layer per sample. Colour needed a
modal dialog, the tool strip was a column of text buttons down the left,
every keystroke rewrote the page JSON, and pen state was forgotten on
restart. The page also followed `palette().base()`, so a dark theme hid
the default black pen (the exact bug D-004 pinned out of QindaWrite).

**Decision.**

- Strokes are **filled outline paths** (`office_ink/stroke_geometry`):
  midpoint-quadratic smoothed centreline, walked at ≤ 2 page-unit steps and
  offset by ±width/2 — `widthAt()` pressure width for Pen, constant
  `stroke.width` for Highlighter; round caps for Pen, flat for Highlighter.
  `renderStroke` fills one path with antialiasing set inside the function,
  so every caller gets smooth ink. The highlighter fills at alpha 90 as ONE
  path (no joint blobs), and `renderStrokes` paints in two passes —
  highlighters first, then pens — so highlighting over ink keeps the pen
  readable. Screen and print use the same render order (background →
  images → blocks → highlighter → pen); the page itself is pinned white
  per D-004.
- The eraser is **live**: `Ink::eraseAt` runs on every press/move sample
  against spatial-grid candidates (whole-stroke mode, or partial mode that
  drops samples and splits at gaps). One undo command per gesture, pushed
  at release only when something actually changed. Repaints are narrowed
  to the touched rect, inking repaints only the fresh segment.
- The page history is **one QUndoStack** (`note_page_history`) replacing
  the two hand-rolled snapshot vectors; M22 wires `InkCommand` only, M23
  adds blocks/background commands to the same stack.
- Tools, colours, widths and eraser options are **one action set** shared
  by the `&Ink` menu and the strip's two popup buttons (rule 5: the strip
  never clones a menu action). The strip moved to the top area and is
  icon-only through shipped `draw-*` glyphs (D-013); Undo/Redo left it
  (they are on the main toolbar).
- Per-tool state is **state, not preference** (`tools.json` in the app's
  state dir): last tool, colours, widths, eraser mode/size change every
  few seconds and no dialog should claim them. Preferences gains exactly
  two note keys — `note/pressure`, `note/smoothing` — both read by the
  view (D-014). Position smoothing itself is a render-time EMA in
  `StrokeBuilder`; stored samples are never rewritten.
- Page writes are debounced (500 ms) with a synchronous flush at page
  switch, export, the replace sweep and close; the recovery journal
  already covers the window in between.

**Consequences.** An M21 notebook opens unchanged and saves byte-identical
until edited (no format keys were touched). The stylus barrel button
borrows the eraser for one gesture (MiddleButton; RightButton becomes the
M24 lasso). Single-letter tool shortcuts (P/H/E/T) work because text
editors accept `ShortcutOverride` for printable keys; the navigator tree
does not, so a letter with the tree focused switches tools instead of
keyboard-searching — accepted and documented in `docs/verification.md`.
D-009's zoom-as-view-transform stands unchanged.

## D-025: The package ships runtime files only

**Context.** `make install` exported the suite's insides: seven static
archives in `/usr/lib64`, every first-party header under
`/usr/include/qindaoffice/`, and — worse — the vendored QXlsx as
`/usr/lib64/libQXlsxQt6.so.1` with its headers and CMake package config.
Nothing consumes any of it. The libraries are the apps' own implementation,
split up for testing, not a public API; there is no second consumer in the
overlay or anywhere else, and the headers carry no stability promise.

The QXlsx half was an active hazard rather than mere clutter. The vendored
copy is built static by default, but Gentoo's `cmake.eclass` sets
`BUILD_SHARED_LIBS ON CACHE BOOL ""` for every package it builds, so under
Portage — and only under Portage — it became a shared library installed
under the same SONAME a system-wide QXlsx would use, ready to collide with
a real `dev-libs/qxlsx` on any machine that later installed one.

**Decision.** The libraries drop their `install()` rules entirely. The
vendored QXlsx is pinned static with a NORMAL `BUILD_SHARED_LIBS` variable
— normal shadows cache, so the eclass cannot override it — and added with
`EXCLUDE_FROM_ALL`, which keeps its own unconditional `install()` rules out
of the image; QXlsx offers no option to disable them.

**Consequences.** The image is five binaries, five desktop files, the
hicolor icons, the mime package and the templates: nothing a user cannot
run. QXlsx links into `calc_io` instead of being loaded at runtime, so the
apps no longer depend on a library the suite itself planted in
`/usr/lib64`. The libraries are still ordinary CMake targets, so the tests
link them exactly as before; anyone who genuinely needs them builds the
tree. Re-exporting them later means restoring a real versioned API, not
just the `install()` lines — which is the right bar for making them public.

## D-024: The package is a snapshot tarball, not a git checkout

**Context.** The ebuild used `git-r3` against
`file:///home/cabewse/work_SPaC3/QindaOffice` with an empty `EGIT_COMMIT`
— a path that exists on one machine, pinning nothing. Worse, the tree it
cloned carries QXlsx as a git submodule, and Portage's default `FEATURES`
include `network-sandbox`: `src_unpack` cannot reach `https://` at all, so
the submodule could never be fetched. The package was unbuildable anywhere
but its author's desktop, and not reproducible even there.

**Decision.** `SRC_URI="${P}.tar.xz"` with `RESTRICT="fetch"`, the shape
the rest of the `qindaqt` overlay already uses for unpublished snapshots.
`tools/make-dist.sh` cuts the archive from a commit: it refuses a dirty
tree, exports the tracked tree at `HEAD`, exports QXlsx **into**
`third_party/QXlsx`, and writes `.dist-commit`. `pkg_nofetch` prints that
command, so an operator who has only the ebuild can still produce the
distfile.

**Consequences.** The build needs no network and no submodule support, so
it works under stock sandbox settings. Every installed tree names the
commit it came from. The cost is a manual step per snapshot — the archive
has to be cut and manifested before the version can be merged — which is
the right trade while the repository is unpublished, and disappears the
day it is hosted (the `SRC_URI` becomes a URL and nothing else changes).
The in-repo `packaging/gentoo/` copy is the source of truth; the overlay
copy must match it, and `docs/verification.md`'s M21 packaging gate checks
that they have not drifted.

## D-023: The suite has a front door

**Context.** Four apps and no way in. The desktop launcher listed them
individually, so "open the thing I was working on" meant remembering which
app owned it, starting that app, and finding the file in its own recent
list. Nothing showed the suite as one thing.

**Decision.** `qindaoffice` — a launcher, not a document window, so
ADR-0110's one-document-per-window rule does not apply to it, but
everything else does: an ordinary top-level window, the desktop identity
pinned before it maps (rule 2), stock widgets and palette colours only
(rule 3).

It shows one painted card per app (mascot, name, what it is for) and the
suite's recent documents merged from the four apps' own lists. It READS
that state and never writes it: recents live in each app's config dir
(rule 7, bounded persistence per app, never shared), so the launcher walks
four files rather than introducing a shared one — a shared list is exactly
the cross-app store that rule exists to prevent. A file it cannot parse is
skipped, never rewritten, because it belongs to another app.

Apps start DETACHED (`QProcess::startDetached`): the launcher is a front
door, and closing it must not take the documents with it. A card for an app
whose binary is missing says so instead of looking clickable and doing
nothing, and a launch that fails says so in the status line — a launcher
that silently does nothing is the worst possible front door.

`AppCard` is painted rather than assembled from labels so the whole card is
one hover and one click target and the mascot can be as large as it
deserves. Painted widgets have no accessible identity for free, so each
card sets its name and description explicitly.

**Consequences.** The launcher links `office_core` only (for the per-app
config paths) and never `office_shell`: it hosts no document, so pulling in
the document frame — and the desktop's global-menu archives with it — would
be dependency for its own sake. `appIdForPath` is the one place the suite
decides which app owns a suffix; it mirrors what each app's own `load()`
dispatches on, and the two must not drift.

## D-022: A note page has three kinds of block, and one layout

**Context.** A note page carried typed text only, stacked at a fixed 100 px
per index, and the on-screen layout and the print layout each computed that
stride for themselves. Adding checklists and images — blocks of different
heights — made that duplication untenable: a layout computed twice is a
layout that drifts, and the symptom is typed text printing somewhere the
user never saw it.

**Decision.** `note_blocks.h` decides where every block sits. The view
positions widgets through it and the pure page renderer prints through it;
neither computes geometry of its own. Checklist items are a checkbox plus
an editable label that write back to the envelope on every change — the
contract the text blocks already had. Images carry their BYTES, base64 in
the page envelope, because a notebook page is one self-contained JSON file
and a path reference breaks the moment the notebook moves; they are painted
rather than hosted in a widget so they sit under the ink, and their height
is bounded so one photograph cannot push everything else off the page.

**Consequences.** A new block kind is a case in `layoutBlocks` plus a case
in each of the two painters; nothing else needs to know. An unknown kind
from a newer version is skipped rather than renumbering everything after it.

## D-021: QindaShow's design layer is model state

**Context.** M20 left QindaShow with one build effect ("appear"), no
masters, no snapping and no grouping — the four things that separate a
slide someone arranged from a slide someone typed into.

**Decision.** All four are fields on the model, not scene constructs, so
all four survive save and reload (through the fodp writer's qq: extension
namespace) and undo like any other edit.

* **Masters** carry the background and the default type. The RENDERER
  applies them, so the editor canvas, the sorter thumbnails, the presenter
  view, the player and the PDF all show the same deck. Only runs that never
  chose for themselves inherit, so a deliberately red word stays red.
* **Animations** are a per-shape kind and duration the renderer applies at
  a progress value. The player tells a build advance from a slide change
  and animates the arriving shapes rather than cross-fading two whole
  frames — blending frames for a revealed bullet flashes everything else on
  the slide. Reduced motion still means the shape is simply there.
* **Snapping** works in slide points, not pixels, so the threshold means
  the same at every zoom. Only the shape the pointer has hold of snaps: the
  rest of a multi-selection follow it exactly, or a group gets pulled apart.
* **Grouping** is a shape field. Selecting one member selects the group.

**AGENT-GUARD.** `rebuildItems()` clears the scene, and
`QGraphicsScene::clear()` fires `selectionChanged` WHILE the items are being
destroyed — any listener that walks the item list then touches half-dead
objects (two SIGSEGVs found by test). The rebuild blocks the scene's signals
and emits one honest notification afterwards; a pure z-order change reorders
the model and re-applies z values instead of rebuilding at all; and moving a
shape's rect calls `prepareGeometryChange()` first, because the scene indexes
items by bounding rect.

**Consequences.** A gesture that touches several shapes now brackets itself
(`compoundEditStarted`/`Finished`) and the window folds everything between
into ONE `SlideStateCommand`. Anything that moves more than one shape must
use that bracket, or it is one undo step per shape again.

## D-020: QindaWrite's document-scale features, and two defects they found

**Context.** Footnotes, a table of contents and tracked changes are the
three things a word processor is expected to do that Qt's QTextDocument has
no concept of at all.

**Decision.**

* **Footnotes** are two halves: a superscript MARKER carrying an id in the
  body, and the note text beside the document keyed by that id. Numbering is
  never stored — it is the marker's position in document order, recomputed
  on every read, which is what makes inserting a note in the middle
  renumber the rest. The notes print in the page's bottom margin band
  through `drawPageDecoration`, which the screen view, the print path and
  the PDF exporter all already call. Documented bound: the band is the
  bottom margin, so a page shows about six short notes before the rest are
  elided — a growing band needs per-page re-layout, which a single
  QTextDocument flow cannot express.
* **The table of contents** reads the document's own heading styles and
  takes page numbers from the SAME `PageGeometry` the view paints with,
  which is the only thing that makes printed page numbers worth printing.
  Generated blocks carry `kTocBlockProperty` so Update replaces exactly the
  previous table, and the table never lists itself.
* **Tracked changes** are built from a char-format property per run.
  Insertions are marked after the fact from `contentsChange`; deletions
  cannot be (the text is already gone), so while recording the delete
  gestures are intercepted on the view and turned into strikethrough marks
  that stay until the change is resolved. Accept and reject are exact
  inverses.
* **The ruler** draws the page band at the view's own zoom and scroll
  offset and carries the three indent markers, which write into the cursor
  block's format. It numbers centimetres from the TEXT COLUMN: numbering
  from the paper edge reads one margin out.

**Two defects these surfaced.** Enter at the end of a heading kept writing
in heading style, because Qt carries the block format forward — so
everything after a heading was a heading, which is also why the contents
listed body paragraphs. And Heading 1 forces a page break before it, so a
document whose first paragraph is a Heading 1 opened with a blank page 1
and every page number in it was one out; the break is now suppressed for
the first block only.

**Consequences.** Anything that walks fragments and rewrites them must do
it from the END backwards — replacing a run changes every later position,
so a forward pass edits at stale offsets. Both the footnote renumberer and
the revision resolver say so at the loop.

## D-019: QindaCalc's rules live in the engine

**Context.** Conditional formatting, data validation, the autofilter and
cell comments are the four things a spreadsheet says about a RANGE rather
than about one cell's value. All four could have lived in the app.

**Decision.** They live in `calc_engine` (`sheet_rules.h`) for the same
reason the structural edits do: the grid, the printer and the
crash-recovery payload have to evaluate them identically, and all four have
to survive undo and move with the rows and columns they cover.

* Conditional formats layer rule by rule, later rules winning field by
  field, so "highlight the row" and "make negatives red" compose. They sit
  over the cell's own style but under the selection, so a formatted block
  never hides the cursor. A blank cell satisfies no comparison — treating
  it as zero paints every empty cell of a "less than 10" rule.
* Validation is enforced in `SpreadsheetDocument::applyInput`, the one path
  every UI edit takes, so the in-cell editor, the formula bar, paste and the
  AI apply are all covered. A refused value SAYS why; clearing a cell is
  never refused, or a mistyped value cannot be taken back.
* The autofilter hides a row by giving it no band at all: painting, the
  header, hit-testing and scroll-into-view walk the same list, so a hidden
  row is uniformly absent rather than painted blank.
* Comments draw the usual corner triangle and show as a tooltip from the
  VIEWPORT — tooltips never reach the scroll area itself.

**Consequences.** `structure.cpp` moves all four with the rows and columns
they cover, and `calc_undo`/`calc_recovery` carry them: a rule the payload
does not carry is a rule the user loses on recovery, silently. A new rule
kind has to be added in all three places or it is a defect.

## D-018b: Open replaces the blank document you opened from

**Context.** ADR-0110 already said a pristine untitled window may absorb an
opened path, and `OfficeApplication` implemented it — but it never worked
the way it read. QindaWrite's fresh window was never pristine, because
`WriteDocument` marked itself dirty from `QTextDocument::contentsChange`,
which also fires for FORMAT-only edits, and the spell checker is a
`QSyntaxHighlighter` whose first pass runs while the window is still being
built. And the reuse picked whichever blank window came first in the list,
not the one the user pressed Open in.

**Decision.** Dirty follows `QTextDocument`'s own modified flag — which is
what "the user edited this" means — while `contentChanged` still fires for
the recovery journal, but only when characters actually moved.
`openPaths()` takes the requesting window and prefers it when it is
pristine. A window that has been typed into is not pristine, so its content
is never displaced: that open goes to a new window.

**Consequences.** All four app suites assert that a freshly created window
is pristine. Anything that dirties a document during window construction
breaks pristine reuse silently, which is exactly how it broke.

## D-018: QindaWrite gains the typography a word processor is reached for

**Context.** The Format menu covered bold/italic/underline/strikethrough,
one colour, alignment, lists and indent; Insert covered page break, table,
image and columns. That leaves out what people actually open a word
processor to do: highlight a passage, set a footnote marker in superscript,
change line spacing, drop today's date into a letter, turn a URL into a
link. There was no word count anywhere — the one number a word processor is
asked for most — and the font-size combo showed an EMPTY box on a pristine
document, because a fresh char format carries no explicit point size and the
sync wrote `QString()` for that case.

**Decision.** `WriteTypography` (a controller beside `FormatController`,
same action discipline) owns highlight colour, superscript/subscript,
grow/shrink font, line spacing (single / 1.5 / double, as
`ProportionalHeight` so it means what it says elsewhere), and Insert ▸
Hyperlink / Special Character / Horizontal Rule / Date / Time. The
horizontal rule is a block with `BlockTrailingHorizontalRulerWidth`, not a
drawn line, so it survives the HTML round trip like the rest of the
document; a hyperlink resets the char format afterwards (clearing the
foreground rather than setting black, so the page stays readable under a
dark theme) instead of letting link styling bleed into the next keystroke.

Word and character counts live in the permanent status field and follow the
selection when there is one; Tools ▸ Word Count… shows the full breakdown.
Both size combos (QindaWrite's and QindaCalc's) now fall back to the
effective font rather than going blank — a blank size box reads as "no
size", which is not a state the user can act on.

**Consequences.** Format/Insert commands belong in one of the two
controllers, never inline in `write_window.cpp`; the window is at its line
budget. `SpellChecker::setEnabled()` exists so the Preferences ▸ Writing page
is a real setting and not a checkbox over nothing.

## D-017: A notebook you cannot organise, and a page view that owned the window's height

**Context.** QindaNote's Page menu held two entries — New Page and
Background… — so a notebook could grow but never be tidied: no second
section, no rename, no delete, no reordering. Three defects sat underneath
that. `NotePageView` set the full page size as its `minimumSize`, so the
whole window could not be made shorter than roughly 1100 px and did not fit
on a laptop screen. A pristine `NoteDocument` had no section and no page at
all, so a fresh window showed an empty navigator and a page surface bound to
nothing. And `rebuildNavigator()` selected the first page INSIDE a
`QSignalBlocker`, so `currentItemChanged` never fired for it — the navigator
showed a highlighted page that had never actually been opened.

**Decision.**

1. **The page lives in a `QScrollArea`.** `NotePageView::updatePageMetrics()`
   resizes the widget to the zoomed, grown page; the scroll area supplies
   the scrollbars. Zoom and page growth are reachable instead of clipped,
   and the window's minimum is the window's own.
2. **A pristine notebook carries one section and one page**, so the first
   window is writable immediately. `Notebook::create()` seeds only when the
   notebook is really empty — seeding unconditionally on the first save gave
   that notebook a second, duplicate "Notes" section.
3. **Select outside the blocker.** The blocker covers the teardown and
   rebuild (clear() fires `currentItemChanged` for every item it destroys);
   the selection happens after it, through the normal open path.
4. **`NoteStructureActions`** owns new page/section, rename, delete, move
   up/down and the background picker, reached from the Page menu and the
   navigator's context menu. `Notebook` gained the matching structure edits;
   `removePage`/`removeSection` delete the page FILES too, because an index
   entry removed without its file leaves an orphan the next load resurrects.
   Deletions are not undoable (the notebook has no structural history), so
   each one asks first and names what it will remove.
5. **The declared-but-dead commands are implemented**: Edit ▸ Cut/Copy/Paste/
   Select All follow the focused text block, Edit ▸ Replace sweeps the whole
   notebook (reading unopened pages from disk first, and detaching the open
   page so its live editors cannot write the old text back), the AI
   Assistant docks like every other app's, and Page ▸ Export PDF goes
   through the same paginating callback Print uses.

**Consequences.** Anything that changes the notebook's structure goes
through `NoteStructureActions` and ends with `refreshNavigator()` +
`selectPageById()`, which is what keeps the navigator, the status field and
the command enablement agreeing.

## D-016: QindaShow drew no slide, and Arrange held two commands

**Context.** The editor canvas is a `QGraphicsView` with one item per
SHAPE — and no item for the slide itself. Nothing painted the page, so an
empty slide rendered as a flat dark-grey view with no page edges anywhere in
it; a new deck opened on exactly that, because `newDeck()` used
`Presentation::addSlide()` (no shapes) while `addSlide()` used `makeSlide()`
(layout placeholders). The sorter's thumbnails were built from a single
pixmap, so Qt rendered the SELECTED one tinted with the highlight colour —
the current slide showed as a flat blue rectangle. Arrange held "Bring
forward" and "Send backward", built as anonymous lambdas with no
objectName, so they were unreachable from the panel's global menu.

**Decision.**

1. **`SlideCanvas::drawBackground()` paints the page** — shadow, white
   sheet, hairline frame — and `fitScale()` scales the whole slide into the
   viewport, with the user's zoom multiplying it. Zoom 100% means "the whole
   slide, as large as it goes", which is what a slide editor is expected to
   show.
2. **A pristine deck carries the layout's placeholders** ("Click to add a
   title"), so the first thing the user sees is something to type into.
3. **Thumbnails register the same pixmap for Normal, Active and Selected.**
4. **`ShowArrangeActions`** owns front/forward/backward/back, duplicate,
   delete, align (six), distribute (two) and move-slide up/down. One shape
   aligns to the SLIDE, several align to each other, so "align centre" is
   useful in both situations without a mode. Multi-shape geometry is pushed
   as ONE `SlideStateCommand`: aligning six shapes is one action to the user
   and must be one Ctrl+Z.
5. **Deck-wide Replace** (Edit ▸ Replace, previously a dead entry) rewrites
   titles, shape runs and notes in one `SlideListCommand`.

**AGENT-GUARD (two crash shapes found by test).** `rebuildItems()` clears
the scene, and `QGraphicsScene::clear()` fires `selectionChanged` WHILE the
items are being destroyed — any listener that walks the item list then
touches half-dead objects. The rebuild now blocks the scene's signals and
emits one honest `selectionChanged` afterwards, and a pure z-order change
reorders the model and re-applies z values instead of rebuilding at all.
Changing a shape's rect calls `prepareGeometryChange()` first: the scene
indexes items by bounding rect, and moving the model behind its back leaves
stale entries that hit-testing follows.

## D-015: QindaCalc could not insert a row

**Context.** An audit of what the spreadsheet could actually do found the
whole Insert menu was "Chart…", the whole Sheet menu was "Insert Sheet",
there was no Data menu, and the grid had no context menu. There was no way
to insert or delete a row or column, sort, merge, put a border on a cell,
widen a column, freeze a header, fill a formula down, total a column, or
rename, reorder or delete a sheet. Clicking a row or column header did
nothing at all (the press fell through to `QAbstractScrollArea`), **the
Delete key did not clear a cell** — Cut was the only way to empty one — and
nothing anywhere reported the sum of the selection, which is a
spreadsheet's most-read number. The cursor started at a
default-constructed `CellAddr`, which is `{-1,-1}` and not a cell at all.

**Decision.**

1. **Structural edits live in the engine** (`calc_engine/structure.h`),
   because moving a cell is only half the job. `applyStructureEdit()` moves
   cells, styles, merges and explicit geometry, then rewrites EVERY formula
   in the workbook — including ones on other sheets that name this one — so
   references follow; a reference that falls inside a removed band becomes
   `#REF!` rather than silently re-pointing at whatever slid into its place.
   Named ranges and chart anchors follow too. `Workbook::reindexAll()`
   rebuilds the dependency index afterwards: it is keyed by sheet INDEX and
   cell position, both of which the edit moves.
2. **Sheet operations rewrite references by name.** Rename requalifies every
   formula (a rename that does not would turn each cross-sheet formula into
   `#NAME?`); delete turns references to the removed sheet into `#REF!` and
   leaves every other sheet working; the last sheet cannot be removed.
3. **Sort moves rows with their formulas**, shifting relative references by
   the row delta, blanks last in both directions, `std::stable_sort` so a
   second sort on another column acts as a tie-break.
4. **The view owns no document mutation.** Header clicks select whole rows
   and columns (bounded by the USED range — a literal 1,048,576-row
   selection would hang every range command and mint a style per cell),
   boundary drags resize with live feedback and report the final size for
   ONE undo step, double-clicking a boundary autofits, Delete emits
   `clearRequested`, and right-click emits `contextMenuRequested`.
5. **Freeze panes is a band problem, not a scroll-offset problem.**
   `visibleRowBands()`/`visibleColumnBands()` are the single source of
   position for painting, the header bands and hit-testing. Deriving a
   position from the scroll value alone stops being true the moment a pane
   is frozen.

**Consequences.** New spreadsheet commands belong in
`CalcStructureActions`; new document mutations follow the existing
snapshot-push-dirty-notify shape in `calc_structure_ops.cpp`. A latent
engine bug surfaced on the way: `Workbook::recalcAll()` read the packed cell
key with row and column swapped, so every formula cell off the diagonal was
marked dirty at an address holding no cell and was skipped — exactly the
stale cross-sheet reference the function exists to fix.

## D-014: The suite has settings, a status bar, and no dead menu entries

**Context.** Settings ▸ Preferences… was created disabled by
`createStandardActions()` and never enabled, so all four apps shipped a dead
menu entry and the suite had no settings UI at all. No window created a
status bar until something called `showMessage()`, at which point the bar
appeared and pushed the document area up under the user's cursor. Three of
the four apps added "New from Template" with `QMenu::addMenu()`, which
appends — so it sat BELOW Quit. QindaCalc and QindaNote offered an AI menu
whose only entry was a permanently disabled Assistant….

**Decision.**

1. **`Shell::Preferences`** — one atomic JSON store per app under
   `$XDG_CONFIG_HOME/qindaoffice/<app>/preferences.json`, written through on
   every change and announcing one coarse `changed()` so every window of the
   app re-applies. **Every key is read by something**: adding one means
   wiring it in the same change (D-012).
2. **`Shell::PreferencesDialog`** with shell pages (chrome, default zoom,
   auto-save, document font) plus `addPage()` so an app adds its own —
   which is what keeps `office_shell` from having to know about `office_ai`
   or any engine.
3. **Auto-save never opens a dialog.** It runs on a timer the user is not
   watching, so every case that would ask a question — no path yet, the file
   changed on disk — is skipped and left to the explicit Save. Crash
   recovery still covers what auto-save declines to write. Default off.
4. **The status bar is created eagerly** with a permanent right-hand field
   (`setStatusInfo`), so a transient message can never displace it and the
   first message can never resize the document. Every app fills it: word and
   character counts, cell aggregates, "Slide 3 of 12", the current page.
5. **View ▸ Show Toolbars / Show Status Bar** are persistent named actions
   backed by the store. **`DocumentWindow::fileMenuAnchor()`** is the
   insertion point for app File-menu entries; appending is the defect shape.
6. **Every app's Assistant is wired.** A declared capability is implemented
   or not offered.

**Consequences.** `applyPreferences()` and `addPreferencePages()` are the
two app hooks; both run after the subclass exists (`finalizeAppMenuHooks`),
never from the base constructor. Window chrome that the store controls must
be applied in `applyChromePreferences()`, which is guarded against chasing
its own toggles.

## D-013: Toolbars wrap, and the suite ships the action icons its theme lacks

**Context.** The formatting strip showed **Bold Italic Underline Text Color
Fill Color Align Left Align Center Align Right** as words and ended in a "»"
chevron: at the window's real width the last commands were not on screen at
all. Two independent causes.

First, the icons never resolved. The actions already asked for the right
freedesktop names (`format-text-bold`, `format-justify-left`, …), but the
desktop's QindaQt icon theme carries the shell family (`document-new`,
`edit-undo`) and **not** the format/insert/zoom family, and its
`index.theme` says `Inherits=hicolor` — not breeze, which has them. A
missing name makes `QIcon::fromTheme()` return a null icon and Qt falls back
to the action **text**, so every button became as wide as its label.
QindaWrite's format actions had no resolving icon at all.

Second, `QToolBar` does not wrap. Whatever does not fit goes behind the
extension chevron — buttons that exist, are enabled, and are never seen.

**Decision.**

1. **`WrappingToolBar` + `FlowLayout` (office_shell).** Every command strip
   in the suite — the shared main toolbar and QindaCalc's, QindaWrite's,
   QindaShow's and QindaNote's own — hosts its items in a flow layout that
   wraps onto further rows and grows the toolbar. Nothing is ever hidden for
   want of width. `QToolBar::actions()` no longer reports strip contents
   (they live on the buttons), so `stripActions()` is the contract, and the
   UI tests assert against it.
2. **Per-action button style.** Icon-only when the theme resolved an icon,
   text otherwise — an icon-only button with a null icon is a blank square.
   The full text is always the tooltip, and a long label can be shortened
   for the strip alone through `QAction::setIconText()` (`QToolButton` labels
   itself from `iconText()`), which is how the main toolbar stopped carrying
   "Number format: #,##0.00" at full width.
3. **The suite ships the 24 action icons it needs**, into
   `hicolor/scalable/actions` — the freedesktop fallback every theme ends
   at, so `fromTheme()` resolves them under any active theme and a theme
   that *does* carry the name still wins. One neutral mid tone, because
   hicolor has no light/dark variants; verified legible at 16 px on both a
   light and a dark toolbar. **Never ship `hicolor/index.theme`** — that
   file belongs to `x11-themes/hicolor-icon-theme` and installing one would
   collide with it.

**Consequences.** The fix for a missing icon is to add it here, not to reach
into the desktop's theme. If the QindaQt theme later grows the format family
it takes precedence automatically and nothing here needs changing. A new
command strip should be a `WrappingToolBar`; a plain `QToolBar` is the
defect shape. Regression coverage: `tst_calc_ui` and `tst_write_ui` squeeze
their windows to a third of the width and assert every strip command still
has a visible button inside the strip.

## D-012: A stub is a bug — every declared capability is implemented or not declared

**Context.** A second audit pass asked what the suite *claims* to do and
compared it with what it does. Five capabilities were declared and not
delivered, which is indistinguishable from a defect at the UI:
`recoverySnapshot()` returned `{}` in QindaCalc and QindaNote (the mandated
default-on crash safety net was a no-op for half the suite); QindaNote had
an undo stack with no inverse, so Edit ▸ Redo could never enable;
`QindaCalc.desktop` declared `ods`/`xls` while `load()` rejected everything
but xlsx/csv; and the engine resolved named ranges that nothing could ever
create or persist.

The same pass found the shape of bug those stubs hide. `Notebook::save()`
wrote **every** page, but pages load lazily — so opening a notebook, viewing
one page and pressing Ctrl+S replaced every other page's file with an empty
envelope. The lazy-load model had no "is this loaded?" bit, so no caller
could tell content from absence.

**Decision.**

1. **Lazy content carries a loaded flag.** `NotePage::loaded` is the single
   source of truth: `save()` and `copyStructure()` never write an unloaded
   page (Save As materialises them from the source first), the navigator
   never re-reads a page that is already in memory, and the recovery payload
   records which envelopes it actually holds. Anything that loads content on
   demand must carry the same bit.
2. **Recovery payloads are the document's own serialization, not a file
   format.** QindaCalc's is the undo layer's `WorkbookSnapshot` in JSON
   (`calc_recovery.cpp`) — deliberately not an in-memory xlsx, because QXlsx
   has no chart read path and the round trip would drop every chart. Values
   are typed (`n`/`t`/`b`/`e`), never display text, or the text cell `007`
   comes back as the number 7. (2026-10-08: the JSON is zlib-compressed
   behind a `QINDACALC-Z/1` tag and the document declares the journal's
   16 MiB binary bound, `Document::recoveryPayloadLimit`; plain JSON
   journals still restore.) QindaNote's is the notebook index plus the
   loaded envelopes plus the source directory.
3. **A declared MIME type is a promise.** QindaCalc opens and saves foreign
   spreadsheet formats through the headless LibreOffice bridge, so its
   `.desktop` list, `mimeTypes()` and the file-dialog filters agree. The
   blocking converter glue moved to `Core::convertBlocking()`; QindaWrite
   and QindaShow each carried a byte-identical private copy.
4. **Named ranges round-trip.** The Name Box defines a name over the
   selection (and navigates to a reference or an existing name), names are
   pinned absolute on the defining sheet — a name is an address, not a
   relative offset — and they travel through xlsx both ways. Import reads
   them **before** the cells: `installFormula()` resolves a name to its
   dependency targets at install time, so a name defined afterwards leaves
   every formula that uses it unindexed and evaluated against nothing.
5. **A file we cannot parse is moved aside, never overwritten.**
   `Core::JsonSettings` and `Ai::ModelCatalog` rename an unreadable file to
   `<path>.corrupt` and continue from defaults. Refusing to write leaves the
   app permanently stuck; overwriting destroys the user's data; quarantining
   does neither.

**Consequences.** The four apps now either do the thing or do not offer it.
`Notebook::persistPage()` refuses without a directory (it used to write
`sections/…` into the process's working directory for untitled notebooks)
and writes atomically like every other document path. The regression tests
that matter — a notebook save that must not blank untouched pages, a
recovery payload that must survive typed values and styles on empty cells,
an xlsx that must carry its names — live in `tst_qindanote`,
`tst_calc_window` and `tst_calc_io`.

## D-011: Command availability is a property of the document host, not of the stub engine

**Context.** A second audit pass ran the four real windows offscreen and
dumped every window-scoped `QAction` with its enabled state, objectName and
shortcut. Three shell-level defects showed up in all four apps at once, none
of them visible from the test suite (which drove documents directly and
never asked whether the commands that reach them were reachable):

1. `createStandardActions()` creates Save/Save As disabled ("no engine
   yet"), and the only code that re-enabled them was
   `DocumentWindow::setDocument()`'s `PlainTextDocument` branch. All four
   apps install their engine through `setDocumentHost()` instead — so
   **File ▸ Save, File ▸ Save As, the toolbar Save button and Ctrl+S were
   dead in QindaWrite, QindaCalc, QindaShow and QindaNote**, while
   `saveDocument()` itself worked (the close-consent dialog reached it).
2. Close Window and Quit were bound with `QKeySequence::Close` / `::Quit`.
   Those resolve through the platform theme's keyboard scheme, and the
   qindaqt platform theme (ADR-0115) delegates `KeyboardScheme` to Qt's
   generic Unix theme → X11 scheme, where they are **Ctrl+F4** and the
   **"Exit" media key**. AGENTS.md rule 1 names Ctrl+W and Ctrl+Q.
3. Menu commands built with the `addAction(text, receiver, functor)`
   overload carry no objectName, which is the dbusmenu activation identity
   (rule 5) — those entries were unreachable from the panel menu.

**Decision.** (a) `setDocumentHost()` enables Save/Save As: a window that
owns a document can save, and command availability belongs to the host, not
to the stub engine's branch. (b) Ctrl+W and Ctrl+Q are literal
`QKeySequence`s in `standard_actions.cpp`, mirroring the first-party text
editor; the shortcut assertions in `tst_standard_actions` were pinning the
defect and now assert the mandated chords. (c) Every menu command in the
suite carries a stable objectName — `ActionId` for suite-standard commands,
an app-scoped literal (`calcTemplate_*`, `showAi*`, `notePenTool`, …) for
app commands, matching QindaWrite's existing pattern. The QindaNote tool
strip also gained the toolbar objectName `QMainWindow::saveState()` needs.

**Consequences.** Offscreen action-state dumps are the cheap way to catch
this class: a command can be perfectly wired and still be unreachable.
`tst_document_window` now installs a non-`PlainTextDocument` engine through
`setDocumentHost()` and asserts both the Save enablement and the two chords,
so neither can regress silently.

## D-006: QindaCalc undo is snapshot-based; clipboard carries a rich JSON format

**Context.** QindaCalc grew edit depth (M12): undo/redo, cut/copy/paste, cell
formatting toolbar, find bar. Cell-level inverse commands would duplicate
the engine's parse/dependency/recalc pipeline; the style table turned out
to already reserve id 0 as "no style" (ctor-seeded default, 1-based ids).

**Decision.** Every structured mutation (cell input, clear, paste,
StylePatch restyle, sheet insert) snapshots the whole workbook before and
after into one `QUndoStack` command (`calc_undo.h`). The snapshot skips the
reserved style id 0 - re-appending it on restore shifted every real style
id by one (cells pointed at wrong entries; found by test). Restore rebuilds
a fresh `Workbook` through public mutators, re-registers the dependency
graph from the stored ASTs and recalcs once; the rebuilt book is
move-assigned in. **Consequence:** `Sheet`/`CellStyle` references dangle
across any undo point - code must re-fetch from the document (rule recorded
where the seam lives). Clipboard: `text/plain` TSV (display text) plus
`application/x-qindacalc-cells` JSON (raw inputs) so in-app copy/paste
keeps formulas exact; cell styles do not travel yet (documented
limitation).

**Consequences.** Ctrl+Z/Y, Ctrl+X/C/V and F3 now behave like every other
spreadsheet; formatting actions share the suite-standard `ActionId` names
with QindaWrite's toolbar (same conceptual commands, different host).

## D-007: QindaShow styling flows through canvas old/new payloads; selection survives rebuilds

**Context.** M13 added shape styling (bold/italic/fill/stroke), a shapes
toolbar with persistent insert actions, and a shape clipboard. Two
invariants turned out to be load-bearing. First, the canvas owns all model
mutation and reports old/new payloads the window turns into undo commands;
letting the toolbox mutate shapes directly would have bypassed that. Second,
every undo push fires `indexChanged` -> `fullRefresh()` -> `setSlide()` ->
`rebuildItems()`, which recreates every item - selection used to die there,
and during window teardown the scene re-fires selection changes after the
window's actions are already destroyed (SIGSEGV found by test).

**Decision.** Styling ops are canvas methods (`setSelectedFill/Stroke/TextBold/
TextItalic`) emitting a new `shapeStyled(shapeId, before, after)` payload the
window wraps in `ShapeStateCommand`. `setSlide` preserves selection by shape
id across rebuilds; `~SlideCanvas` disconnects the scene before item
destruction so no signal escapes teardown. The clipboard codec
(`show_model/shape_json`) is total (images base64, colors, runs) and assigns
fresh shape ids on decode, so paste never collides.

**Consequences.** Insert-style ops, styling and clipboard all share one undo
stream; new ShowWindows are safe to create/destroy in tests and real sessions.

## D-008: Write page setup persists in HTML metas; headers/footers render from the shared page loop

**Context.** M14 added table operations and headers/footers. Two findings:
the `qindawrite-page` meta was written on save but never parsed on load
(HTML reload always reverted to A4), and QTextDocument has no header/footer
concept at all.

**Decision.** `page_setup_io` owns three HTML metas (`qindawrite-page`,
`-header`, `-footer`); `WriteDocument::load` parses the raw source HTML
(ODT/DOCX via the LibreOffice bridge still lose them - documented).
Headers/footers are `PageDecoration` text with `{page}/{pages}` tokens,
drawn by `drawPageDecoration` from THE shared pagination loop
(`renderDocumentPages`), which the screen view also calls - so screen,
print and PDF agree by construction. Two Qt quirks are load-bearing and
recorded as AGENT-NOTEs: `QTextTable::splitCell`'s row/col args are the
spans AFTER splitting (1x1 = full split), and on an empty cell
`firstCursorPosition()` lands on the boundary character where `cellAt()`
answers invalid - table row/column deletion repositions the cursor with a
one-character nudge.

**Consequences.** Save/reload now round-trips page size, margin and
header/footer through HTML; table row/column ops keep the cursor in the
table so follow-up ops and action enablement stay live.

## D-009: QindaNote zoom is a view transform; ink stays in page coordinates

**Context.** M15 added pen width/color, page background choice and zoom.
Strokes are stored in page coordinates with per-sample pressure; text
blocks are child QTextEdits positioned in widget space.

**Decision.** Zoom is purely a view transform: `pageRect`/`growHeight`
scale, events map widget->page coordinates through `toPagePos`, and the
spatial grid is queried in page space (the grid indexes page coordinates
and must not be rebuilt on zoom). Text block geometry derives from the
block index in page coordinates, so zoom repositions blocks without
touching their content; fonts intentionally stay unscaled (documented).
Pen width/color are presentation state on the view (toolbar widgets, not
ActionId commands - they are not document commands), and flow into every
new stroke; the highlighter keeps its fixed translucent yellow.

**Consequences.** Zoom never rewrites the document (no dirty flag, no
persistence impact); inking at any zoom lands identical page coordinates
(test-verified). Shape tools remain the one deliberate boundary: they need
a new envelope block kind and are recorded as future work.

## D-003: App-menu hooks are finalized explicitly after subclass construction

**Context.** `DocumentWindow::createMenus()` runs inside the base
constructor, so its `insertApplicationMenus()` / `insertFileMenuActions()`
calls dispatch to the base no-ops — the subclass vtable does not exist
yet. The contract said "the subclass ctor calls the hooks again", but only
QindaShow did: at runtime QindaWrite, QindaCalc and QindaNote had **no app
menus at all** (no Format/Insert/Page/Sheet), and the template submenu was
never inserted anywhere. Surfaced by the M11 UI-completeness report.

**Decision.** `DocumentWindow::finalizeAppMenuHooks()` (public,
idempotent) runs both hooks against the named `fileMenu`/`aiMenu` anchors.
Every app ctor calls it once its own state exists, and `showEvent` calls
it again as a safety net before the global-menu export snapshots the menu
bar.

**Consequences.** All four apps reliably have their app menus before first
show; a future app that forgets the ctor call still works via the
showEvent net. The two-pass comment in `createMenus()` still describes
why the base pass is a no-op.

## D-004: The page is paper, not chrome — pinned light palette for the document surface

**Context.** `PageTextView` filled the page with `palette().base()` and
let the text control inherit the desktop palette. Under the QindaQt dark
platform theme that made the *page* dark, while .docx imports (LibreOffice
HTML bridge) carry explicit white block backgrounds — the "white boxes
floating on dark" rendering bug. New typed text also came out light-on-dark.

**Decision.** ADR-0115 (stock Qt + platform theme) governs window chrome;
a document page is *paper* and must match the print/PDF path. The view
pins a paper palette (white Base/Window, black Text/WindowText) on the
viewport and the `QWidgetTextControl`; only the canvas between pages
follows the theme. Recorded with an AGENT-NOTE in `page_text_view.cpp`.

**Consequences.** Documents render identically under light and dark
desktop themes and match exported PDFs. Any future editor surface for
paged documents must make the same pin (QindaNote's page view already owns
its paper color).

## D-005: QTextDocument equivalents for word-processor features

**Context.** The M11 formatting toolbar needed column layouts and exposed
two Qt behaviors that leak into the product.

**Decision.** (a) Multi-column text: `QTextDocument` has no native
column-section layout (ODF `text:columns`), so *Insert ▸ Columns* inserts
a borderless 1×N table — the serialization-safe equivalent that
round-trips through HTML/ODT/DOCX (AGENT-NOTE in
`format_controller.cpp`). (b) `QTextDocument::setPageSize()` records an
undo item (Qt 6.11), so every pristine document was born with a phantom
undo step; `WriteDocument` clears the stacks after its initial paged
setup (AGENT-NOTE in `write_document.cpp`).

**Consequences.** Pristine documents have an empty undo stack (Undo
disabled until the first real edit); column layouts survive every export
format. Revisit (a) if Qt ever grows native text columns.

## D-001: Repository directory is `QindaOffice`, not `QindaQt_Office`

**Context.** The implementation plan (§1, §4) names the new repo
`~/work_SPaC3/QindaQt_Office`. The user's prepared workspace is
`~/work_SPaC3/QindaOffice` (this directory), which is where the session and
the writable sandbox root point.

**Decision.** The repository lives in `QindaOffice`. The CMake project
name, desktop IDs, namespace and suite name stay exactly as planned
(`qindaoffice`, `org.qindaqt.Qinda*`, `QindaOffice`, "QindaQt Office").

**Consequences.** The ebuild `EGIT_REPO_URI` points at this checkout. If a
remote is created later it can be named either way; nothing in the build
depends on the directory name.

## D-002: D-Bus hand-off uses raw method calls; QDBusInterface introspection can hang

**Context.** The single-instance hand-off (ported from QindaQt_Apps) used
`QDBusInterface` to call `OpenPaths`. In this development environment the
session bus accepts connections but denies Qt name ownership
(`registerService` returns `ServiceNotRegistered` where `busctl` succeeds),
and the `QDBusInterface` constructor's blocking introspection then parked
the calling thread forever — observed as a main-thread futex wait with no
bus socket ever opened.

**Decision.** `SingleInstance::invokeOpenPaths` builds a raw
`QDBusMessage::createMethodCall` and `QDBusConnection::call(message,
QDBus::Block, 2000)` — no introspection, explicit timeout, fails fast. When
the bus denies registration or the primary is unreachable,
`acquireOrHandOff` returns "not acquired, not handed off" and the runner
falls through to a standalone degraded process (never blocks). The
single-instance test spawns its own private `dbus-daemon` so it is hermetic
and skips with an explicit message where buses are unavailable.

**Consequences.** Degraded D-Bus environments degrade visibly instead of
hanging — the same rule as the global-menu export. QQTerm carries the same
`QDBusInterface` hand-off pattern and may need the same hardening if it ever
runs against such a bus.

## D-010: Office-wide bug-audit hardening (2026-09 audit batch)

**Context.** A full-repo audit (~212 findings) exposed recurring defect
patterns: cross-filesystem save (EXDEV after `QFile::remove` destroyed the
target), undo commands pushed before their mutation, raw element pointers
held into mutating containers, unchecked terminal signal emission, and
atomic-write gaps.

**Decision.** Five durable rules, now enforced in code with AGENT-GUARDs:

1. **Convert-then-save goes through `QSaveFile` at the destination.** Never
   `QFile::remove` + `QFile::rename` from a `QTemporaryDir` (tmpfs) onto the
   user's filesystem — the rename fails with EXDEV after the original is
   gone (`format_io.cpp`, `show_document.cpp`, `notebook.cpp`).
2. **Undo commands are pushed AFTER the mutation.** `QUndoStack::push` runs
   `redo()` synchronously; pushing before the mutation captured a stale
   after-image (redo became a no-op that resurrected old state) and refreshed
   observers against pre-mutation data (`show_window.cpp` slide-list ops,
   drag reorder). Documents that own raw-typed commands clear the undo stack
   whenever the backing model is replaced (`ShowDocument::load/loadRecovery`).
3. **UI holds IDs, never element pointers.** `Notebook`'s vectors reallocate
   on append/load; the navigator and window state carry section/page ids
   resolved through `Notebook::sectionById/pageById` (`note_window.cpp`).
   `SlideStateCommand` resolves its slide by id the same way.
4. **Terminal provider signals go through `ChatRun::emitFinished/emitFailed`.**
   The guards make the documented exactly-once contract (chat_types.h)
   structural; bare `emit finished/failed` in providers is the defect shape
   that double-freed the inline flow's state.
5. **All direct document writes are atomic and error-checked.** HTML/MD/TXT
   saves, fodp saves, notebook index+pages use `QSaveFile` with write/commit
   checks; notebook pages are persisted before their index so a mid-save
   crash never strands the index (violations of "fail honestly, stay
   visible").

**Consequences.** New apps/formats must reuse the same seams
(`writeUtf8Atomically` in format_io, `writeJsonAtomically` in notebook,
`pushSlideListCommand` after mutation). Calc import always finishes with
`Workbook::recalcAll()`; volatile cells are registered inside
`Workbook::installFormula` (after `updateCell`, which clears the flag).
