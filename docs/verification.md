<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Verification

## M100 gates (D-116)

Excel's financial, engineering and maths worksheet functions (74 new
registry entries). Headless, synthetic data only, no live desktop app, no
Microsoft Excel (none exists on these machines); builds and tests used the
configured parallelism (`-j24 -l24`) with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`:

```
cmake --build --preset dev --target tst_calc_functions tst_calc_functions_m100 \
    tst_calc_functions_m100_eng tst_calc_completion tst_calc_io_m100 -- -j24 -l24
ctest --preset dev -R 'tst_calc' -j24 --output-on-failure
```

- **Oracle fixture.** `tests/fixtures/functions/functions_m100.tsv`
  (`tools/lo_oracle.py exprs_m100.txt functions_m100.tsv`): **1,117** rows
  evaluated by LibreOffice 25.2.7, every function with an oracle answer
  covered (coupons across all bases and month ends, PRICE/YIELD, the
  discount securities, ACCRINT, ODDL*, DURATION on coupon dates, AMOR*,
  VDB whole and fractional, DOLLARDE/FR, Bessel, ERF, COMPLEX and every IM*
  function, CONVERT in every group with prefixes, ROMAN in all forms,
  SERIESSUM, MULTINOMIAL, YEARFRAC). Complex results compare as numbers (the
  oracle writes a lower-case `e` and differs in a last digit now and then).
  The header lists what the oracle answers differently from Microsoft and
  what is therefore asserted by hand instead.
- **Beyond the fixture, against the oracle, not committed:** 3,200 random
  COUP*/PRICE/YIELD calls (only the one-coupon PRICE/YIELD differ, by
  design), 2,400 discount-security calls (the older LibreOffice day count
  differs on 30/360 spans starting in February and on actual/actual leap
  years), 1,450 ACCRINT/ODDL*/VDB/AMOR* calls (three ACCRINT differ through
  that same day count), 6,000 complex-number calls (agree to 3e-14 of the
  modulus), 20,000 ROMAN (number, form) pairs
  (identical), 4,054 CONVERT unit pairs and prefixes (identical but for the
  `p` alias LibreOffice lacks), 2,501 calls of the simpler maths functions
  (identical to 1e-9).
- **Microsoft's examples** (`tst_calc_functions_m100`, `_m100_eng`): 42
  financial, 25 numeric and 29 text examples from the function pages,
  each to the digits the page prints, including ODDFPRICE 113.597717,
  DURATION 5.993775 and Excel's inexact Bessel digits (BESSELJ(1.9,2) =
  0.329925829).
- **Identities:** PRICE then YIELD returns the yield on every basis,
  frequency and month end (single coupon and zero coupon included);
  MDURATION equals minus the slope of the full price; an odd first or last
  coupon of exactly one period equals PRICE on bases 0, 1 and 4; ODDFYIELD
  and ODDLYIELD invert their prices; ARABIC reads ROMAN's five forms for
  every 37th number.
- **Hand-worked where the oracle differs:** the last coupon period (simple
  interest), DURATION off a coupon date, ACCRINT on actual/actual and with
  calc_method FALSE, a long odd first and last coupon, T-bills on actual
  days, AMORDEGRC's 15-digit rounding and the AMOR functions' basis 2, VDB's
  fractional periods, every error kind Microsoft's pages specify (CONVERT
  `#N/A`, COMPLEX/ROMAN `#VALUE!`, IMARGUMENT(0) `#DIV/0!`, DOLLARDE/FR,
  ISPMT), `i` mixed with `j`, the E notation and the exact whole powers of
  complex results, ranges for IMSUM/IMPRODUCT, left-to-right argument errors
  and text dates.
- **Interchange.** `tst_calc_io_m100` builds an Excel-shaped package with
  one formula per new function (cached values 0, spelled as Excel writes
  them: `_xlfn.` on ACOT, ACOTH, ERF.PRECISE, ERFC.PRECISE, IMCOSH, IMCOT,
  IMCSC, IMCSCH, IMSEC, IMSECH, IMSINH and IMTAN; ISO.CEILING and the
  Analysis ToolPak names bare), loads it (the recalculation produces every
  value), saves it schema-valid, checks the `<f>` text and the cached
  values, loads it again and compares cell for cell; 49 more names go both
  ways through `formulaForFile`/`formulaFromFile`; a file with
  `_xlfn.ISO.CEILING` reads and is written bare.
- **Whole calc suite:** `ctest --preset dev -R 'tst_calc' -j24` passes
  **78/78** in 88.8 s (30 calc_engine, 28 calc_io, 20 QindaCalc), the schema
  gate active; the new binaries add 28 QtTest cases (13 financial, 12
  engineering and maths, 3 interchange). The owner-workbook and corpus cases
  skip without `QQO_XLSX_SAMPLE` / `QQO_XLSX_CORPUS`. No UI changed, so no
  grabs and no fixture regeneration; the ribbon-squeeze and menu-export tests
  pass unchanged.

Open (also in [QindaCalc](qindacalc.md)): STOCKHISTORY needs a data
provider; the odd-coupon functions have Microsoft's examples and the
identities above but no second implementation to compare with; the CONVERT
constants and Bessel digits are as faithful as Microsoft's pages and the
reference engine allow.

## M114 macros gates (D-131)

Qualified on qinda on 2026-11-03 with Portage QindaTK 0.1.0-r18 and
Qt 6.11.1. Builds used the `dev` preset with `-j24 -l24` while other lanes
were building. No software was installed and no app was launched in the
live desktop.

- **Compound files and projects.** `tst_cfb` checked CFB reading and
  writing: mini stream, FAT/DIFAT chains, the red-black directory, and
  python `olefile` (`python3 -I`) reading what the writer made. It passed
  **7/7**. `tst_vba_project` checked MS-OVBA compression against the
  spec's 3.2 vectors byte for byte, the dir stream, PROJECT/PROJECTwm,
  2.4.3 data encryption, code pages, and a hand-built project read back
  and rewritten. It passed **12/12**.
- **Runtime.** `tst_vba_language` covers the language, coercions,
  errors and `On Error`, classes, user types, arrays and the budget.
  `tst_vba_library` covers the library functions, Format, dates and the
  refusals. Expected values were worked out by hand from VBA's
  documentation (en-US). Results: `tst_vba_language` **44/44** and
  `tst_vba_library` **35/35** (QtTest totals, init and cleanup included).
- **Excel object model.** `tst_calc_vba` runs code against calc_engine
  with hand-worked expected values. It covers values and formulas (A1 and
  R1C1), navigation, edits and formats, sheets, names and
  WorksheetFunction, Application, events, user-defined functions with
  recalculation and their budget, protection, the refusals, and one undo
  snapshot per run. It passed **10/10**.
- **Interchange.** `tst_calc_io_vba` ran with the schema gate
  (`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`). It checks
  that modules and code names are read, an untouched project (signature
  included) is saved byte for byte, and an edited project is rewritten
  with Excel's content type and relationship and with the signature
  dropped. It also checks a new project in a workbook that had none, that
  `.xlsx` keeps no project, and that locked and unreadable projects are
  carried. As an independent check, headless LibreOffice opened an
  `.xlsm` whose project QindaCalc wrote and converted it to `.fods`, and
  the modules and the edited code were in the output. It passed **9/9**.
- **Through the window.** `tst_calc_macros_ui` covers:
  - Consent: the message bar and Enable Content, `#NAME?` until then,
    Workbook_Open, a typed user-defined function, and Worksheet_Change
    as its own undo step.
  - Trusted documents: Trust this file; a trusted file runs on open, and
    a different project at that path is asked about again; Macro
    Security's list and Clear All.
  - The editor: Insert Module, an edit as one undo step, a run, undo and
    redo of the code; Save As `.xlsx` asks Excel's question (No goes back
    to Save As, Yes saves without the project); `.xlsm` is written,
    reopened disabled with its code, and crash recovery keeps the
    modules.
  - The Macros dialog: Run as ONE undo step, then Options (Ctrl+K and a
    description, stored as Excel's attributes; Ctrl+K outranks Insert
    Link), Create and Delete.
  - Dialogs and Stop: MsgBox through the window's dialog. During a
    runaway macro, Ctrl+Z and typing do not reach the workbook; the
    running dialog appears and Stop ends the run, and Esc ends it too.

  It passed **8/8** (QtTest totals, grabs included when `QQO_GRAB_DIR` is
  set).
- **Calc suite.** `ctest --preset dev -R 'tst_calc' -j24` passed
  **78/78** in 132 seconds. QindaMail's `.msg` and `.pst` tests
  passed after the CFB reader moved (`tst_mail_msg`, `tst_mail_pst`), and
  so did the DocumentHost save and close tests (`tst_document_host`,
  `tst_office_window`, `tst_drive_flow`).
- **Ribbon and menu.** The ribbon gate (every menu command reachable,
  the 520 px squeeze, real icons) and `tst_calc_menu_export` pass. The
  Developer menu adds one submenu and three commands to the exported
  tree. The structural fixtures were regenerated on purpose, and the diff
  was reviewed. The only additions are the hidden message bar with its
  buttons and the Developer tab button.
- **Grabs.** These were inspected with the image viewer and published to
  the validation gallery as `M114-*.png`:
  - the Developer tab with the message bar, at 1280 and 520, light and
    dark;
  - the Visual Basic editor at 1280 and 520, light and dark;
  - the Macros dialog at 1280 and 520, light and dark;
  - the MsgBox, and Excel's macro-free question.

No owner workbook was opened. The desktop checks for the owner, in a
copy of a macro workbook: open it, check the bar, use Enable Content, run
a macro from the panel's Developer menu, edit code in the editor, save it
as `.xlsm`, reopen it, and use Stop on a long macro.

## Printing reliability (D-110)

The focused gates are `tst_print_service` and `tst_write_print`; the latter
isolates CUPS by default and never prints. They cover missing queues without
default fallback, invalid ranges, backend finalization, QindaWrite original
page numbers and selected-section paper, plus the real Print action's setup,
refresh and persistent error dialog. Capture and inspect the 520 px dialogs
with `QQO_GRAB_DIR=build/print-grabs`. The configured-queue dialog inspection
and generated one-page hardware test are explicit separate opt-ins documented
in [Printing](printing.md); only observing the physical page and queue state
closes the hardware gate.

Verified 2026-10-12: `tst_print_service` (9 passed), `tst_write_print`
(6 passed, 2 explicit opt-in skips), its configured-printer read-only case
(3 passed), `tst_write_view` (9 passed), and the focused
`tst_write_sections pdfPagesTakeTheirSectionsSize` case (3 passed).
The full legacy sections suite passed all six behavior cases but exceeded
the 60-second gate during its final large-document `grabs` case; it was not
repeated. The new print dialog's empty/error 520 px and configured-printer
1280/520 px captures were inspected. Physical output remains a separate gate.

## M94 native Word references gates (D-102)

Qualified on qinda from `finish/m94-write-references`, based on integration
`af7bac0`, with the frozen QindaTK M98b build-tree package. Builds used
`~/scratch/qqo/qq-build` and unchanged configured parallelism; all tests ran
headlessly with nice 19 / idle I/O priority. The ten-target suite passed
**10/10 in 68.47 s: 101 Qt checks passed, zero failed**. The two optional
owner-corpus checks in `tst_write_docx` were intentionally skipped because no
owner documents were supplied. The new reference targets passed **19/19 Qt
checks with no skips** (Docx references 9, Write references 10). After a final
null-page guard and dead-code cleanup, the rebuilt references/control rerun
also passed **2/2 in 49.76 s** (18 Qt checks, zero failures or skips).

Targets: `tst_docx_references`, `tst_docx_read`, `tst_docx_write`,
`tst_write_references`, `tst_write_control`, `tst_write_ui`,
`tst_write_review`, `tst_write_menu_export`, `tst_write_docx`, and
`tst_write_mailings`. Coverage includes native source/custom-XML schemas,
unchanged source bytes and unknown fields, multi-paragraph/nested field
identity, empty and copied field occurrences, bookmark ranges, source CRUD,
citation edit/tag rename/style/Undo/Redo/recovery, caption renumbering,
text/number/page cross-references, locked/unsupported fields, reopened TOC
options and refresh, and ordinary typing after a citation. The real source
editor's New/Save/Delete buttons and field bindings run at both widths.

LibreOffice independently rendered three synthetic documents (bibliography,
captions/references, and TOC). The caption test asserts the exact separate
number and page result lines: adding a second `w:hyperlink` around a native
`PAGEREF \h` cache duplicated the number in LibreOffice, so the native field
now owns its hyperlink. Caption-number bookmarks surround the entire `SEQ`
field. Write's PDF path was also inspected.

Reviewed **19 PNGs**: the five reference dialogs at 1280/520, References
ribbons at both widths, a populated TOC document, Write PDF, three LibreOffice
PDF pages, and both default-window fixtures. Commands stay visible at 520 px;
TOC links, level selection and dot leaders remain readable. The default
structural fixtures are unchanged and pass without fixture-update mode.
Evidence is retained on qinda in
`/mnt/archive/qindaoffice-validation-20261010/m94/` (qualified build/tests,
JUnit, final focused Qt output and `grabs/`). Source was synchronized with checksum
rsync before each build; no private corpus was copied or opened.

The integrated `referencesBesideInlineObjects` regression covers both an
equation and a shape followed by source editing, ordinary typing, citation
insertion/editing, captions, cross-references and bibliography. It checks clean
text formats, retained explicit styles, native DOCX save/reopen and exactly one
original object. This additional mixed-workflow gate must run against the
combined M92b/M94 integration build.

Manual follow-up: Microsoft Word desktop refresh comparison and live print
portal/device behavior. Full CSL/style catalogs, online/global source
libraries, chapter-based caption numbering, indexes and tables of authorities
remain outside this bounded milestone; unsupported native markup is retained.
## M98 Books IIF gates (D-106)

On qinda with the frozen QindaTK r18 SDK, the focused
`tst_books_io_iif_time`, `tst_books_io_iif`,
`tst_qindabooks_essentials` and `tst_qindabooks_dialogs` CTests passed
**4/4**, zero failures. The employee/time gate verifies that an Intuit
`!TIMEACCT` header with `TIMEACT` rows parses, preview rolls back,
duplicate-looking source rows remain distinct on first import, a repeat
adds none, and billed/unknown-status time refuses the whole strict batch.
The real dialog shows employee and time counts, imports one time entry,
and runs at 1280 and 520 px. After stacking the two tables at 520 px,
the affected service and dialog targets passed again **2/2**. The final
`qindabooks_iif_time_preview_{1280,520}.png` grabs were inspected: the
list names, counts, status, and Import control are readable at both widths.
The import dialog did not alter the default-window structure. The later
compact dashboard header correction deliberately updates both 1280/520
fixtures to name the header/title and nest the three shortcuts there. The
test data are synthetic; no private company file was copied or changed.

The 520 px dashboard behind the import dialog is also a visual gate: its
company heading and New invoice, Receive payment and New expense shortcuts
must wrap without painting over each other. Review the unshaded dashboard
grab as well as the modal grab when qualifying the integrated release.
`tst_qindabooks_ui` checks that all four named items have positive, contained
and disjoint rectangles at 1280 and 520 px. Its fixture update and no-update
rerun each passed **3/3 Qt checks** on qinda. I inspected both unobscured
dashboard grabs: at 520 px the heading and New invoice share the first line;
Receive payment and New expense wrap below it without overlap.

The remaining manual gate is a real QuickBooks Desktop employee/time IIF
export, plus an explicit decision on how to handle already-billed and
payroll-transferred rows from that file. The importer refuses those rows
today rather than inventing an invoice or paycheck link.

## QindaWrite long-document display (D-109)

`tst_write_long_pages` opens a 35-page synthetic document at 1280 and
520 px, checks the full scroll extent against the bounded paint tile, scrolls
to later pages, round-trips document coordinates, verifies the caret's
full-document scroll request and samples the rendered paper pixels. With
`QQO_PRIVATE_DOCX_PATH` set, it also opens the affected Word document in
both widths; the test never writes that file. Review all four PNGs via
`QQO_GRAB_DIR`, and run `tst_write_ui` for the updated structural fixtures.
Because these tests use the software backend, reopen the file on the QindaQt
desktop after installing the updated Portage package to verify the GPU path.
On qinda with installed QindaTK r17, `tst_write_ui` and
`tst_write_long_pages` passed (2/2); the adjacent story, picture, form
control and section tests passed (4/4). The 1280- and 520-pixel synthetic
and private-document grabs were reviewed: paper and later-page content are
visible at both widths. The private file stayed unmodified.

## M97 form-event gates (D-105)

The focused seven-target gate passed, including the shared OfficeWindow
asynchronous close hook, macro catalog and typed expressions, menu export,
M80/M89 UI workflows and the real form-event workflow at 1280 and 520 px.
Nested button/Close events complete; 25 sequential macro calls return their
depth to zero, while recursive calls stop at the depth limit. Before Update
cancellation leaves the database unchanged, SetValue applies before the
save, and typed currency TempVars retain exact minor units.

Both Form Events dialog captures were inspected: all bindings and Apply
remain contained at 1280 and 520 px. All **31 Base regression targets are
qualified** against frozen QindaTK `e6837dc5`. The first run passed 28/31;
two obsolete lookup assertions were corrected to the M89 contract (visible
labels plus separately retained typed keys), and both structural fixtures
were updated for positioned forms, value-list cell editors and tree drag/drop
items. The default datasheet windows were reviewed at both widths.

The final four-target rerun passed **4/4** in 180.43 s, including the three
corrected targets and the expanded event suite (**6 Qt checks, zero failures
or skips**). A native close request exercises Base's Close-event veto; the
shared OfficeWindow gate separately proves asynchronous refusal, acceptance
and duplicate-request suppression. Source checksums match the qualification
tree. Evidence on qinda is `~/scratch/qqo/m97-final-qualification.log`,
`m97-final-rerun-tests.log`, and the retained `m97-base-all-qt.log`;
captures are in `/mnt/archive/qindaoffice-validation-20261010/m97/`.

## M96 page-version gates (D-104)

`tst_note_versions` covers deduplication, five-minute capture coalescing,
retention, complete-envelope round trips, invalid paths, integrity failures,
prior content on autosave, Save As to a sibling directory with assets and
history, lazy pages, and the persisted retention preference. The real window
at 1280 and 520 px opens the dialog and restores through a mouse click:
current content is retained and Restore/Undo/Redo replay the entire page.
Qualification on qinda against frozen QindaTK `e6837dc5` passed all **18
Note CTest targets** across the suite run and final reruns. The first full
run passed 17 targets; only the structural fixtures needed the toolkit's
new named drag/drop and colour-clear items. After reviewing both default
windows and updating those fixtures, all three UI, menu-export and version
targets passed without fixture-update mode (30.82 s). The final version
integrity rerun passed **9 Qt checks, zero failures or skips** (4.18 s),
including a corrupted matching snapshot before forced capture.

The default window and Page Versions dialog were inspected at 1280 and
520 px: history, first-sheet preview and restore controls remain contained.
The mouse-driven restore gate also exercises QindaTK's corrected canvas
pointer-grab boundary so the ink handler cannot steal dialog buttons.
Evidence is retained in `~/scratch/qqo/m96-final-{qualification,ui,integrity-tests}.log`
and `/mnt/archive/qindaoffice-validation-20261010/m96/` on qinda.

## M95 Mail workflow gates (D-103)

Headless qinda qualification with the frozen QindaTK r18 development SDK:
The four focused CTests passed (4/4, zero failures); the standalone
`structuralFixtures` case passed at both widths.

- `tst_qindamail_quick_steps` checks persistence, validation, cancellation,
  ordered fake-IMAP provider calls and resulting read/flag/category/folder
  state. Draft steps save without sending.
- `tst_qindamail_meetings` checks an edited recurring occurrence keeps its
  master series and sends a parseable calendar MIME invitation with
  `RECURRENCE-ID`, matching UID and no occurrence `RRULE`.
- `tst_mail_sieve` checks the toolkit-backed ManageSieve refusal, including
  that a rejected secret is never echoed. The adjacent Mail PST, calendar,
  organizer and account gates run against the same SDK.
- `tst_qindamail_organizer_ui` opens the real Quick Steps dialog at 1280 and
  520 px, saves and runs a step, and grabs both sizes for review. The Mail
  structural fixtures were regenerated after adding the ribbon command and
  checked at both widths. The 520 px dialog and ribbon remain usable.

The broader isolated r18 integration gate qualifies all 37 Mail targets across
its initial run and the corrected host rerun. `tst_qindamail_host` now expects
66 window commands and includes the shipped `zap` icon used by Manage Quick
Steps; the old 64-command assertion predated M95. The complete corrected host
target passes 10 Qt checks, including unique shortcuts, selection state,
validated panel export and real window creation. The application command
catalogue is unchanged by this test correction.

The on-desktop pass still needs a real IMAP/SMTP/CalDAV account, including a
provider refusal after an earlier Quick Step action, a recurring meeting
round trip with an external calendar, and dark/light density checks. Do not
open QindaMail in the owner's live session without consent.

## M93 Write graphic gates (D-101)

Qualified on qinda on 2026-10-10 from `finish/m93-write-graphics`, based on
integration `8e8b84c`. Builds used `~/scratch/qqo/qq-build`, unchanged
system parallelism, checksum source sync, archive-backed build storage and
`QindaTK_DIR=/home/cabewse/scratch/qtk-m98b/build/dev/cmake-build` after the
toolkit freeze. Tests used nice 19 / idle I/O, offscreen Qt and the software
Quick backend. No live desktop or owner's documents were opened.

Resumed qualification on **2026-10-11 UTC** checksum-verified source
`5bb83b1`, rebuilt/relinked the application and all eleven focused targets,
and passed **11/11 CTest targets, 112 QtTest checks, zero failures and zero
skips** in 82.59 seconds. This completed the interrupted shared Show chart
relink. The installed toolkit was still r17; the tested build deliberately
used the frozen build-tree package above. No packages were installed.

The new final suites passed **35/35 QtTest cases, no failures or skips**:
`tst_docx_graphics` 28/28 and `tst_write_graphics` 7/7. All fourteen chart
kinds insert/write/schema-check/reopen; edited chart values also match the
embedded workbook read through `calc_io`. Diagram schemas now join the
ECMA package validator. SmartArt data and cached drawing text, multiline
nodes, untouched part bytes, one edited reference beside an untouched twin,
resize without rewriting chart data, shape geometry, Undo resources and
invalid-edit atomicity are covered.

The real Write window passes at 1280 and 520 pixels: insertion, chart data,
per-node SmartArt text, shape appearance, validation, stale-dialog rejection,
Undo/Redo, normal typing after graphics, save/reopen and crash recovery.
The normal PDF path produces visible coloured graphics when read by Poppler.
An independent headless LibreOffice conversion also retains the synthetic
chart's categories, SmartArt node text and shape text; its pixels show the
chart bars and all three graphic kinds. That gate caught and fixed the
cached-diagram relationship id needing to resolve from both story and data
part, and new chart series requiring explicit colours without a theme.

Existing `tst_docx_read`, `tst_docx_write`, `tst_pptx_charts`,
`tst_pptx_chart_combo`, `tst_write_control`, `tst_write_picture`,
`tst_write_wrap`, `tst_write_ui` and `tst_write_menu_export` passed during
qualification. The ribbon's coverage/icon/squeeze validator and the
desktop menu validator pass. The two default structural fixtures were
regenerated deliberately for the final toolkit's No Color marker items.
They passed unchanged in the resumed run.

Reviewed twelve PNGs: the default window at both widths; Chart, SmartArt
and Shape editors at both widths; the finished graphic document at both
widths; Write's PDF page; and the LibreOffice PDF page. All twelve were
reviewed again after resumption. Fresh evidence is in
`~/scratch/qqo/m93-resume-grabs/` on qinda, including the synthetic
`word_graphics_interop.docx` and its independently rendered PDF. Logs:
`/tmp/m93-resume-build.log`, `/tmp/m93-resume-tests.log`,
`/tmp/m93-resume-details.log`; machine-readable results:
`/tmp/m93-resume-junit.xml`. No private corpus was copied or opened. M88's
separate 596-document corpus remains baseline Word-interchange evidence,
not an M93 graphics corpus claim.

Manual work remains: Microsoft Word desktop regeneration of SmartArt,
actual printing and floating-object comparisons. SmartArt topology/layout
selection, legacy VML editing, grouped/custom drawing adjustment handles,
ChartEx and unsupported chart kinds retain the limits documented in
[word-graphics.md](word-graphics.md). External workbook links are preserved;
QindaWrite never modifies the outside workbook.
## M92 equation library gates (D-100)

Resumed from the preserved M92 source on 2026-10-10. `tst_math_omml`,
`tst_math_layout`, `tst_math_linear` and `tst_math_editor` are the headless
gates. Schema checks use `QQO_OOXML_SCHEMA_DIR`; capture sheets use
`QQO_GRAB_DIR`. Final qualification on qinda passed **4/4 CTest targets**, **142 Qt
checks, zero failures and zero skips** (50 OMML, 6 layout, 77 linear
format, 9 editor). `shared-math.xsd` validated the Word-shaped samples
and all 23 inserted templates. The latest library and test sources were
checksum-compared with the qualification tree. Both `office_math_1x.png`
and `office_math_2x.png` were inspected: fraction rules, radicals, stretched
brackets, limits, matrices, accents and styled runs are contained and
legible. The first sample sheet overlapped tall equations; its row spacing
was corrected and both densities reviewed again. No owner documents, desktop windows or external typesetter
are used by these tests.

The tests cover preserved and edited OMML, every structure family, all 23
insertion templates against the Office math schema, font MATH metrics,
fraction/script placement, growing brackets, matrix alignment, caret hit
testing, 72 text round trips, Unicode deletion, selection wrapping, owned
snapshots and undo/redo. Captures must be checked at both 1× and 2×.
## M88 Write sections gates (D-096)

Qualification resumed on 2026-10-10 from Claude's preserved M88 branch,
with M86 and M87 retained. The headless gate is
`ctest --preset dev --output-on-failure -R '^(tst_write_|tst_docx_|tst_ooxml|tst_note_word)'`
after building every matching test. Final source qualification passed
**42/42 CTest targets**, **334 Qt checks**, with three optional corpus cases
skipped in that run. Schemas were enabled. Mixed-orientation and header
editor captures at 1280 and 520 px were inspected, and the PDF gate confirms
every source paragraph appears exactly once on its correctly oriented page.

The separate real-document run on 2026-10-10 passed **596/596 reads, writes
and rereads**, with no changed text, table counts or picture counts and
**zero schema-invalid saved packages**. It covered 137,691 paragraphs,
8,836 tables, 553 pictures, 12,652 list items and 505 preserved objects.
Inputs were copied privately to qinda's archive drive for validation;
originals were not modified and their contents are absent from the repo.
The run took 1,216.9 seconds.

The nine multi-section inputs include eight with a Microsoft Word page
count. Before and after M88, the same comparison gives two exact, three off
by one and three longer by at least two pages: 143 pages recorded by Word,
186 by Write, with no unreadable inputs. Section layout is improved, but
this corpus does not demonstrate aggregate page-count parity. Physical
printing remains a manual gate; Word itself is not available here (D-120).

- `tst_write_probe_sections` records the Qt frame, line and table pagination
  behavior behind the flat document layout.
- `tst_docx_sections` covers modeled and preserved section properties,
  linked stories, edited section markup and schema validation.
- `tst_write_sections` also proves every source paragraph occurs exactly once
  in the mixed-orientation PDF. It drives the real window: mixed orientation, section
  widths, page sizes in PDF, linked and independent headers, number restart,
  undo, keep rules, and a three-section Word-shaped file.
- `tst_write_endnotes::editingOnlyNoteTextUpdatesPageFrames` grows an
  existing note without changing its body marker, then undoes/redoes it;
  the page inventory follows all three states. Profiling the longer UI
  gates also exposed repeated font database enumeration in the CONSTANT
  `fontFamilies` getter; its list is now a window-owned snapshot.
- `tst_write_ui` and `tst_write_menu_export` cover named commands, ribbon
  squeeze, structural fixtures and panel export.
- Reviewed the mixed-orientation and header-editor PNGs at 1280 and 520 px,
  plus portrait/landscape PDF pages. The remaining desktop checks are
  physical printer paper changes and opening an edited document in Word.

Columns remain preserved as Word markup but displayed in one column.
Very tall paragraphs or rows in a shorter section and page-relative
floating pictures retain the limitations in [word-interchange.md](word-interchange.md#known-limits).

## M91 gates (D-099): actions, shows, media and export

Verified on qinda, 2026-10-10, Qt 6.11.1 and system QindaTK r17. Builds used
`~/scratch/qqo/qq-build`, unchanged parallelism, nice 19 and idle I/O; tests
ran offscreen/software with the same priority. No live desktop was launched.

- **28/28 CTest executables; 251 QtTest cases passed, zero failures/skips**
  (17 show_model executables / 152 cases and 11 QindaShow executables / 99
  cases; counts include each QtTest setup/cleanup). Final run: 178.56 seconds.
- `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`: package/schema
  gates passed, including action settings, text links, custom shows, show
  properties, transition timing, trim/fades/bookmarks, effect directions,
  narration flags and preserved source parts. Existing LibreOffice tests pass.
- System ffmpeg/ffprobe: three visible slides produce 75 frames at 64×36,
  2.5 seconds, with mixed audio; Show Without Narration removes the narrated
  track. Cancel preserves a previous destination and removes temporary output.
- Real-window tests cover action/link dialogs and undo, custom show definition
  and ordering, Set Up Show, hidden-slide navigation, custom-show return,
  executable refusal/file consent, rehearsal pause/repeat/keep and one-step
  undo, media edits/bookmarks, effects, picture export and comment positions
  saved to PowerPoint. Presenter highlights align with the preview; action
  audio has only one owner across the two show windows.
- Ribbon squeeze and the desktop menu-export validator pass. The 1280/520
  fixtures gained only the 11 expected named items at each width. Regenerated
  deliberately, diff reviewed, then `tst_show_ui structuralFixtures` passed
  again without update mode (3/3 cases including setup/cleanup).
- Inspected 1280/520 grabs of Action Settings, Custom Shows, Define Custom
  Show, Set Up Show, rehearsal, video export and media editing; inspected the
  main windows, comment pins/position fields and all twelve action glyphs.
  Logs and synthetic PNGs: `/mnt/archive/qindaoffice-validation-20261010/m91/`
  on qinda. All changed hand-written source files are at most 500 nonblank lines.

Known integration follow-up: r17 emits the existing NumberField binding-loop
warnings; the coordinated r18 toolkit rebuild must requalify consumers. The
pre-existing 520 px document canvas remains squeezed between both docks; a
responsive dock layout is tracked for the next application UI pass. M91 dialogs
and ribbon commands fit at that width. Actual PowerPoint interoperability,
audible media, URL/file handlers and multiple physical screens remain manual
checks. Video export uses poster frames for embedded video and cross-fades for
non-cut transitions; [QindaShow](qindashow.md) documents the remaining limits.

## M89 toolkit adoption gates (D-097)

Qualification resumed on 2026-10-10 with M86/M87 retained. Build with the
frozen QindaTK `e6837dc5` build-tree package until the coordinated release:
`cmake --preset dev -DQindaTK_DIR=/home/cabewse/scratch/qtk-m98b/build/dev/cmake-build`.
This uses matching headers, library and QML without installing a home prefix.
The final suite also runs against the released toolkit before delivery.

The new gates exercise positioned forms and typed lookup keys (including
M86 Value Lists), one gesture per undo step, grouped Plan rows and Gantt
markers, Calc formula completions and the Write color/symbol dialogs.
Every affected app requires menu/ribbon checks and inspected 1280/520
captures; toolkit structural fixture changes are accepted only after their
diff is reviewed. Existing Mail contact/PST and Note rich-text tests cover
removed workarounds. Final counts and remaining limitations are recorded
here before integration. Final focused qualification passed **9/9 CTest
targets, 54 Qt checks, zero failures or skips** (92.40 s). Evidence is
`~/scratch/qqo/m89-newtoolkit-tests2.log`; captures are retained under
`~/scratch/qqo/m89-final-grabs/`. The grouped Plan chart was reviewed again
at 1280 and 520 px after the toolkit repair: the chart-side collapse
chevron remains visible with a zero-width label column.

Resume fixes: accepting a formula completion closes its suggestion list;
Escape then reaches the editor. Form lookup arrays are copied from Qt's
sequence wrappers before adding the optional empty item, so every later
design gesture validates. Form width follows its allocated view rather than
the scroll viewport, eliminating the sizing loop. Focused reruns pass both
completion widths, both Base service/UI targets, and the grouped Plan
service. The Gantt mouse gate passes with the toolkit's label-column-free
chevron repair. The Plan preview uses an unstarted
task: moving actual work remains correctly refused.

## Build gates (every milestone)

```
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

Every test runs under `QT_QPA_PLATFORM=offscreen` and, for the QtQuick
windows, `QT_QUICK_BACKEND=software` (pinned via ctest `ENVIRONMENT`; each
test's `main` also sets both defensively). A build against a QindaTK
development prefix needs `-DCMAKE_PREFIX_PATH=<QindaTK>/install`.

The shell lifetime check in `tst_office_window` destroys a document host
while its QML window is still bound to it. It checks that the window dies
first and that no null-property warning is emitted (D-056).

The UI tests also write what a reviewer looks at: the structural fixtures
in `tests/qml_fixtures/` (`QQO_UPDATE_FIXTURES=1` rewrites them) and, with
`QQO_GRAB_DIR=<dir>`, a PNG of each window at 1280x800 and 520x700 — saved
*before* the fixture comparison, so a failing layout is still captured.
`QQO_GRAB_PREFIX` prefixes the file names.

**Validation gallery.** `tools/validation_gallery.py` (default
`http://127.0.0.1:8788/`) is a live page of every capture of the current
work: untracked or modified PNGs in the checkout, its `QindaOffice-*`
worktrees and the plan's QindaTK lane worktrees, plus
`~/.local/share/qindaoffice-validation-gallery/inbox/`. Grab straight into
it with `QQO_GRAB_DIR=~/.local/share/qindaoffice-validation-gallery/inbox
QQO_GRAB_PREFIX=M40-`; captures are archived by content hash, so later
runs never overwrite earlier evidence.

## M99 cell-formatting gates (D-115)

Qualified on qinda from `feat/xl-format` (base `12f2328`) with Portage
QindaTK 0.1.0-r18 and Qt 6.11.1. Builds used the existing `dev` preset
(`-O0`) through `cmake --build --preset dev -- -j24 -l24`, i.e. the configured
`MAKEOPTS` unchanged, with `CCACHE_BASEDIR` set. Every test ran headless
(`offscreen` / `software`), the ECMA-376 schema gate was active
(`QQO_OOXML_SCHEMA_DIR=~/scratch/qqo/ecma-xsd`), nothing was installed and no
app was launched into the live desktop session.

- **36 new cases in six executables, all green.** `tst_calc_style_model` (11):
  the default style is id 0, equal styles share an id, every field is part of
  the identity, `replaceStyles` keeps the table exact, the old border mask and
  boolean underline keep their meaning, a plain `Rgb` compares with a
  `StyleColor` by painted colour, runs stay until the cell is retyped and are
  refused by a cell whose text differs, `PHONETIC` answers the guide or the
  text, the tab colour is sheet state. `tst_calc_io_format` (10) builds an
  Excel-shaped `styles.xml`, `sharedStrings.xml`, theme and sheets by hand
  (`format_fixture.h`, `excel_package.h`): every one of the 13 border styles
  with a colour per side (rgb, theme + tint, indexed, auto) and the
  diagonals, every horizontal / vertical alignment with rotation, indent,
  relative indent, shrink, reading order and justify-last-line, the four
  underlines and both scripts, all 18 pattern types and `none` and the linear
  and path gradients with stops, a named cell style, a custom number format and
  protection, runs (shared and inline strings, half-point sizes, theme-coloured
  runs) and phonetic guides, and the rgb / theme / indexed tab colours; then
  the package is saved, schema-validated, read back equal, the style parts
  nobody touched come out equivalent, and editing one format appends a record
  instead of rewriting the tables. `tst_calc_io_format_made` (2): a workbook
  made in the model alone writes every feature, schema-valid and read back
  equal; LibreOffice re-opens a saved workbook and renders it to PDF — the
  double line has two bands, the thick line is thicker than the thin one, the
  text turned 90° is taller than wide while the flat one is not, and the
  pattern and gradient cells read as the blend of their colours (LibreOffice
  has no cell patterns or gradients, so a missing fill would be white).
  `tst_calc_format_ui` (5), through the real window: every Borders command
  (shared edges stored on both cells, one undo step each, every one of the
  thirteen Borders commands), Line Style and Line Color with their checked
  state and More Colors, a heavier neighbour replaced by the facing line and
  restored by undo, Increase / Decrease Indent, all five orientations, every
  horizontal and vertical placement (each horizontal one with its checked
  state), Shrink to Fit
  against Wrap Text, Double Underline, and Tab Color (the palette, No Color,
  More Colors, undo, the bar on the tab). `tst_calc_format_paint_ui` (5):
  pixels of every border style in its colour per side and the diagonals, of a
  border on column A and row 1 beside the headers' own lines, of the patterns
  (density order, both colours only), gradients, runs, accounting and double
  underlines, text turned, stacked, indented, distributed, centred across a
  selection, shrunk and justified, and the 1280 / 520 px grabs.
  `tst_calc_format_data_ui` (3): Export PDF read back through Poppler shows the
  same lines, patterns, gradients, turned text and runs; formats and runs
  survive the clipboard, undo and the recovery journal (older journals still
  read); retyping replaces the runs and committing the editor unchanged keeps
  them.
- **Whole calc suite:** `ctest --preset dev -R 'tst_calc' -j24` passed 81/81
  (99 s), plus `calc_agent_process` 1/1. The other consumers of calc_io's
  style path passed 14/14: books reports and export, plan output, base
  interchange and service, PPTX charts, DOCX graphics, mail-merge sources and
  the diagram data link. The fixtures `qindacalc_{1280,520}.txt` were
  regenerated deliberately (the tab-colour bar, the new ribbon items, the
  Orientation / alignment / Border Style / Border Color dropdowns, the
  Underline split button) and the
  diff reviewed; the ribbon squeeze and the panel-export test stay green.
- **Public QXlsx corpus:** 482/482 workbooks read, written and re-read with
  the schema gate active — 0 failed, 0 re-reads failed, 0 save warnings,
  **0 schema-invalid**, 0 changed cells or formula texts, 271 charts and 48
  pictures kept, 47 sheets' print settings kept, 6 data validations modelled; the one
  known carried-parts difference (an empty relationships part) is unchanged.
  One process took 11 min 47 s of wall clock on a machine shared with other
  builds, for 156 s of CPU (116 s user + 40 s system, the 157 s M90 recorded
  on a quiet machine: each schema-checked part spawns an `xmllint`), and
  needed `QTEST_FUNCTION_TIMEOUT` raised because Qt Test aborts a test
  function after five minutes; the same list also passes as eight parallel
  chunks. Without the schema checks the round trips cost 19.5 s of CPU for
  all 482 workbooks, process start-up included (0.24 s for the slowest), so
  the new styles path adds no measurable cost.
- **Pixels.** The grabs were opened and checked: `M99-formats-{1280,520}`
  and `M99-formats-light-{1280,520}` (every border style, diagonals,
  alignments, turned, indented and justified text, patterns, gradients,
  underlines, runs, in the dark and light chrome), `M99-tab-colour-1280` and
  `M99-tab-colours-{1280,520}` (the bars on the tabs), `M99-formats-paper`
  (the exported PDF page) and `M99-libre-look` (LibreOffice's rendering of a
  saved file). They are in the validation gallery's inbox.

Limits, stated plainly. The in-cell editor is a `Tk.TextField` (plain text),
so character formatting inside a cell being edited is not offered: runs come
from files, the clipboard and undo, and the toolkit's `RichTextEditor` is a
different editing surface that would need its own bridge (D-115). The
default formats of whole rows and columns (`<row s>`, `<col style>`) were not
modelled by M99; M107 models them. `slantDashDot` is drawn as the medium
dash-dot without the slant. LibreOffice draws a pattern or gradient fill as
the blend of its colours, so its rendering confirms the fill was read, not
the pattern. The Format Cells dialog, Cell Styles gallery and Format Painter
are M107 ([gates](#m107-format-cells-and-styles-gates-d-124)).

Desktop checks for the owner: activate Borders, Orientation, Tab Color and
the alignment commands from the panel and the sheet-tab context menu; look at
a bordered, indented and rotated sheet on the dark and light themes at
comfortable density.

## M108 Calc data tool gates (D-125)

Qualified on 2026-11-03 in worktree `QindaOffice-xl-data` (branch `feat/xl-data`,
based on `int/excel-parity`) with the `dev` preset (`-O0`, ccache), every build
`cmake --build --preset dev --target … -- -j24 -l24` (the configured
`MAKEOPTS`, nothing reduced), `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`
and LibreOffice headless. No software was installed, no live desktop app was
launched, and no Excel was involved: every package is built by hand in the
tests the way Excel writes it (`excel_package.h`).

- **115/115** CTest targets (`ctest --preset dev -R 'tst_calc|calc_agent_process'
  -j24`), all green. New: engine `tst_calc_sort` (18 cases), `tst_calc_filter` and
  `tst_calc_filter_state` (9 + 10 cases), `tst_calc_advanced_filter` (9 cases),
  `tst_calc_subtotal` (11 cases), `tst_calc_forecast_sheet` (9 cases), `tst_calc_toolpak`
  and `tst_calc_toolpak_tables` (6 + 8 cases), `tst_calc_text_query` (12 cases); calc_io
  `tst_calc_io_filter` (6 cases) and `tst_calc_io_queries` (6 cases); the real window
  `tst_calc_data_ui` (8 cases) and `tst_calc_analysis_ui` (7 cases) — QtTest
  cases, not counting initTestCase and cleanupTestCase (119 new in all). The
  115 are 50 calc_engine, 36 calc_io, 28 QindaCalc UI and `calc_agent_process`;
  the calc_io consumers are listed under the corpus.
- **Hand-worked and published results** the ToolPak tests cite: three groups of
  six (SSB 84, SSW 68, F 9.2647, F crit 3.6823), a 3x3 table (SSR 14, SSC 38,
  SSE 10), Anscombe's quartet I (r 0.8164205), Student's sleep data from R
  (paired t -4.0621 on 9 df, p 0.002833; pooled t -1.8608 on 18 df, p 0.07919;
  Welch p 0.07939; F 0.79834), the women's height and mass regression
  (slope 61.272, intercept -39.062, R² 0.98920, standard errors 1.77592 and
  2.93800 worked from Sxx, Sxy, Syy), the DFT of 1, 2, 3, 4 (10, -2+2i, -2,
  -2-2i), and the worksheet functions that compute the same quantity (T.TEST,
  F.TEST, CORREL, COVARIANCE.P, LINEST, KURT, SKEW, CONFIDENCE.T,
  PERCENTRANK.INC), which M101 checked against LibreOffice. LibreOffice's own
  Statistics dialogs have no headless entry point, so they cannot be driven
  the same way.
- **Package gates** (calc_io, schema-validated with xmllint): every
  `<filterColumn>` kind and the `<sortState>` of a sheet, a table and the
  worksheet read, edited, written and read back equal, a hidden-row sheet,
  dxf ids that stay untouched, LibreOffice filtering the saved file as a
  database range; a connection with a `textPr` and a `queryTable` part made
  here and read back, a hand-built Excel package whose text connection is read
  into the model while its Power Query connection stays byte for byte through a
  save, a removed query leaving the file (the connections part with it when it
  was the only one), LibreOffice re-opening the table with its data.
- **Public corpus** (`tst_calc_io_corpus` over the Excel-written workbooks vendored
  with QXlsx, `data03.xlsx` left out as in D-078; 480 here): 480 read, 480
  written and re-read, **0 cells and 0 formula texts changed**, 0 schema-invalid,
  271 charts and 48 pictures kept, 47 sheets with print settings unchanged — the
  same line, count for count, as the integration branch's build (its one
  workbook whose carried-part count differs is the same there). None of those
  files holds a table query, so this gates the reader and writer changes (the
  `<autoFilter>` rewrite and the carry stage), not the new features. The
  calc_io consumers pass: `tst_docx_graphics`, `tst_plan_output`,
  `tst_plan_output_m83`, `tst_pptx_charts`, `tst_pptx_chart_combo`,
  `tst_books_io_reports`, `tst_books_io_orders`, `tst_qindabase_interchange`,
  `tst_diagram_m87_data` (**9/9**).
- **Real window**: Sort on two levels in one undo step; the AutoFilter
  dropdown's checklist with Search, Custom AutoFilter, Top 10, Clear and
  Reapply with the "N of M records found" status; Advanced Filter and its
  refusal; Subtotal with its outline, the level buttons and Remove All; Auto
  Outline, Clear Outline and Outline Settings; Forecast Sheet (preview from the
  real numbers, the new sheet, table, formulas and chart, one undo step); Data
  Analysis (list, a tool's dialog, new sheet or output range, the refusal over
  data, a seeded distribution twice); From Text/CSV (detected delimiter and
  File Origin, typed preview, Load, Refresh All reading the changed file, the
  missing file said without changing anything); the Connections dialog with
  Properties and Remove; the consent bar and the every-N-minutes refresh
  waiting for it; recovery carrying filters, sort state and queries; the Data
  tab holding every new command at 1280 and 520 px.
- **Ribbon squeeze, menu export and fixtures**: see the full-suite line above;
  the desktop validator accepts the Data menu with its 14 new entries, and
  `qindacalc_{1280,520}.txt` were regenerated deliberately (the diff is the new
  ribbon groups and the hidden dialogs and notice bar).
- **41 PNGs** were read with the image viewer and published to the gallery
  inbox as `M108-*.png`: the Sort, filter menu, Custom AutoFilter, Advanced
  Filter, Subtotal (and its outline on the sheet), Outline Settings, Forecast
  Sheet, Data Analysis (list, Regression, Descriptive Statistics and its output
  sheet), From Text/CSV, Connections and Connection Properties dialogs and the
  Data tab, at 1280 and 520 px on the dark preset and the light one.

Not covered here: Microsoft Excel itself (not available; the interchange gates
above are the stand-in), the ToolPak's chart outputs and New Workbook output,
fixed-width text files, text imports into a plain range (carried, not
refreshable), the right-click Filter by Selected Cell's Value commands and
Power Query (M116); see [QindaCalc](qindacalc.md#limits).

## M103 Calc 3-D and external reference gates (D-119)

Qualified on 2026-11-03 in worktree `QindaOffice-xl-3d` (branch `feat/xl-3d`)
with the existing `dev` preset (`-O0`, ccache), every build `cmake --build
--preset dev --target … -- -j24 -l24` (the configured `MAKEOPTS`, nothing
reduced), `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` and
xmllint, LibreOffice 25.2.7 headless. No software was installed, no live
desktop app was launched, and no Excel was involved: every package is built
by hand in the tests the way Excel writes it (`excel_package.h`,
`extlink_fixtures.h`).

- **82/82 CTest targets** (`ctest --preset dev -R 'tst_calc|calc_agent_process'
  -j24`): 30 calc_engine, 29 calc_io, 22 QindaCalc UI and
  `calc_agent_process`. The consumers of calc_io also pass: `tst_docx_graphics`,
  `tst_plan_output`, `tst_plan_output_m83`, `tst_pptx_charts`,
  `tst_pptx_chart_combo`, `tst_books_io_reports`, `tst_books_io_orders`,
  `tst_qindabase_interchange`, `tst_diagram_m87_data` (**9/9**). The one
  timing test in the suite, `tst_calc_recalc`'s three-second ordering
  benchmark, passes alone in 1.7 s (its threshold is unchanged); it exceeded
  the threshold once under concurrent load from the other lanes' builds.
- **3-D references** — `tst_calc_3d` (20 QtTest cases): every form parses and
  prints as Excel prints it (quoted pair, absolute, ranges, whole rows and
  columns, `'Bob''s:Sheet3'`); the 22 functions Excel allows over a span,
  worked by hand (SUM 6, STDEV 1, STDEVP √(2/3), AVERAGEA 7/5, VARA 1.3, VARPA
  1.04, …); thirteen refusals (`=Sheet1:Sheet3!A1`, ROUND, COUNTIF, SUMIF,
  VLOOKUP, INDEX, ROWS, MEDIAN, SUBTOTAL, SUMPRODUCT, an operator, INDIRECT)
  `#VALUE!` / `#REF!`; a missing end sheet; every sheet of the span a
  dependency (a middle sheet's edit recalculates the sum); insert between the
  ends joins, before and after does not; a middle sheet moved out and back; a
  moved end past the other written first sheet first; deleting the first end,
  the last end and every sheet (`#REF!`); renames of either end and of a
  middle sheet; row and column edits leave a span alone; filling shifts the
  relative axes only; spans in a range name and a formula name (dependencies,
  rename, `#VALUE!` outside a function); a span over its own cell is a cycle;
  hidden sheets are in the span.
- **External references** — `tst_calc_extlinks` (17): the file spellings
  (`[1]Sheet1!A1`, `'[1]Q1 Sales'!A1`, `[1]!Total`, `[1]Sheet1:Sheet2!A1`) and
  the screen spellings (`[Book2.xlsx]…`, `'/dir/[Book2.xlsx]Sheet1'!A1`,
  `'C:\…\[Book2.xlsx]…'`) round-trip; values, text, booleans and errors read
  from the cache, an absent cache `#REF!`; typed spellings resolve to the
  link (a new link when no file matches); names from the cache; spans of
  another workbook; renames and row edits never touch an external reference;
  refresh reads only the cells the formulas use, scoped names and sheets,
  reports a missing sheet; Change Source keeps the cache; Break Link turns
  formulas, names and arrays or spills into values and renumbers later links.
- **Interchange** — `tst_calc_io_extlinks` (13): spans and span names read,
  evaluate and are written in Excel's spelling (`_xlfn.STDEV.S` over a span
  keeps its prefix); the externalLink part evaluates from its cache; an
  untouched part is saved **byte for byte** under the right
  `<externalReferences>` slot (directly after `</sheets>`, before
  `<definedNames>`); a refreshed link is written as Excel writes it
  (`sheetNames`, `definedNames`, `sheetDataSet` with `t="str"`, `"e"`, an
  escaped `&`/`<`) and reads back equal; Change Source rewrites the
  relationship; a new reference makes three valid parts whose relationships
  resolve; Break Link leaves no part behind and renumbers; a DDE link beside
  a workbook link is listed, never updated or broken, and saved byte for byte;
  `refreshError="1"` makes the cells a cache lacks `#REF!` and survives a
  rewrite. Every saved
  package passes the ECMA-376 schema gate and the dangling-relationship
  check. `tst_calc_io_extlinks_libre` (4): LibreOffice re-opens the span
  workbook (600, 101, 6 and `$'Jan 2026'.B2:$'Mar 2026'.B2`) and the linked
  workbook (200, 600 and the file name in its formula).
- **Oracle** — `tools/lo_oracle.py exprs_m103.txt functions_m103.tsv`: 29 rows
  of STDEVPA, VARPA and the *A and deviation functions over several arguments
  evaluate in LibreOffice as the engine does (`tst_calc_functions`).
- **Real window** — `tst_calc_3d_ui` (5): 3-D references through Duplicate
  Sheet, Move Sheet, delete and rename with undo and recovery; Insert Sheet
  after the active sheet; sheet names `: \ / ? * [ ]` refused; the name box
  does not try to go to a span. `tst_calc_links_ui` (12): a workbook with
  links opens **without reading any other file** (Book2.xlsx
  sits beside it with different numbers) and shows the notice bar; Update
  and Don't Update; Edit Links with Update Values, Change Source (kept
  relative), Open Source (the application's open signal) and Break Link
  after confirmation, each one undo step; a missing source says so and
  keeps the values; a DDE link is listed as not supported and left alone; a
  typed `[Book3.xlsx]Sheet1!A2` makes a link that is saved and read back;
  links carried by recovery; Edit Links on the Data tab at 1280 and 520 px
  and the notice bar and dialog on the light preset.
- **Public corpus** (`tst_calc_io_corpus` over the 482 Excel-written
  workbooks vendored with QXlsx, `data03.xlsx` left out as in D-078): 482
  read, 482 written and re-read, **0 cells and 0 formula texts changed**, 0
  schema-invalid, 271 charts and 48 pictures kept, 47 sheets with print
  settings unchanged — the same counts as before M103. None of those files
  holds a 3-D or external reference, so this gates the lexer and reader
  changes, not the new features.
- Ribbon squeeze and the desktop menu validator pass with the new command
  (`calcEditLinksAction`, Data menu and Data ▸ Queries & Connections). The
  structural fixtures `qindacalc_{1280,520}.txt` were deliberately
  regenerated; the diff is the hidden `Notice#linksNotice` and its parts.
- **10 PNGs** were read with the image viewer and published to the gallery
  inbox as `M103-*.png`: the notice bar at 1280 and 520 px (it wraps to
  three lines and nothing clips) and on the light preset, Edit Links before
  and after an update (dark and light), with a missing source, the Break Link
  confirmation, and the Data tab at 1280 and 520 px (the Queries &
  Connections group wraps with Analyze).

Not covered here: Microsoft Excel itself (not available; the interchange
gates above are the stand-in), sources other than `.xlsx`/`.xlsm`, DDE and
OLE links beyond keeping them, and external references in conditional
formats, validations and charts; see [QindaCalc](qindacalc.md#limits).

## M107 Format Cells and styles gates (D-124)

Qualified on qinda on 2026-11-03 with Portage QindaTK 0.1.0-r19 and Qt 6.11.1.
All builds used the existing `dev` preset (`-O0`) with the configured
`MAKEOPTS` (`-j24 -l24`) unchanged; all tests ran headless
(`QT_QPA_PLATFORM=offscreen`, `QT_QUICK_BACKEND=software`). No software was
installed and no live desktop app was launched.

- **Engine** (`tst_calc_numfmt_m107`, 72 cases): Excel's number-format
  grammar — sections with conditions and colours, `[$sym-LCID]`, fractions of
  every width, scientific and engineering notation, elapsed time, `_x`
  spacing, `*x` fill, 15 significant digits, AM/PM, locale names — and the
  catalog both ways: every category and option writes the code Excel writes
  and reads it back (Number, Currency, Accounting, Date, Time, Percentage,
  Fraction, Scientific, Text, Special, Custom), Special's Zip, Zip + 4,
  Phone and SSN, the samples, and a code the parser refuses.
  `tst_calc_styles_m107` (7): the 47 built-in cell styles with Excel's
  definitions and builtinIds (the exact colours, tints and groups), the
  gallery order, applying copies only the included groups, modifying carries
  into the cells that follow a style group by group, deleting falls back to
  Normal, names are checked, duplicates, merge re-resolves theme colours.
  `tst_calc_table_styles_m107` (7): the 60 table styles, the layering of
  Excel's elements (whole table, stripes of any size, first and last column,
  header and total rows, corners), Medium 2's familiar look, the formats of
  whole rows and columns showing where nothing else is, moving with
  structural edits (insert, delete, move) and the default width.
- **calc_io, schema-validated:** `tst_calc_io_styles_m107` (3 functions): a
  hand-built Excel-shaped `styles.xml` — five cell styles (built-in and
  custom, each with the groups it includes, a hidden alias, an xf no style
  names, a `cellStyle` extension), a custom table style whose elements name
  dxfs, cells that name their style and override a group, `<row s
  customFormat>`, `<col style>` and `defaultColWidth` — is read, saved,
  validated against the ECMA-376 schemas and read back equal; the part comes
  out equivalent where nothing was touched; a style modified, one added, a
  table style made, a row and a column formatted and the default width set
  are appended without disturbing what the source said.
  `tst_calc_io_styles_made_m107` (2): a workbook made in the model alone
  writes its named styles, schema-valid and read back equal, and LibreOffice
  renders a saved workbook — the Good and Bad fills, a formatted column and a
  formatted row are on the page. The M99 gates `tst_calc_io_format` and
  `tst_calc_io_format_made` pass (the cell styles and table styles are model
  state now, so the "parts nobody touched" check compares a style xf's apply
  flag written as "1" and one left out as the same).
- **The real window:** `tst_calc_format_dialog_ui` (8): Ctrl+1 and the
  group launchers open Format Cells on the right tab, a mixed selection shows
  its mixed states and an untouched field stays, OK applies formats, lines
  and merge as one undo step, and the Alignment, Font, Border, Fill and
  Protection tabs are driven through their own controls (every control of a
  tab changes the draft, OK writes it); the Border diagram's lines, the Fill
  Effects shadings and variants, No Color. `tst_calc_format_number_ui` (3):
  each of the twelve categories writes its code with the live Sample, a bad
  Custom code is refused by the engine's parser and the dialog comes back with
  the reason, Delete takes a code away, the Number and Font groups'
  commands, the combo's Excel list and its label for a format outside it.
  `tst_calc_styles_ui` (8): the 47 gallery styles with live previews, Apply,
  New / Modify / Duplicate / Delete a style (Modify restyles the cells that
  follow it in one undo step), Merge Styles from a saved workbook, the Format
  Painter (a click paints once, a double click until Esc, one undo step per
  paint, whole rows with their heights, conditional formats), Move or Copy
  Sheet (one undo step), Default Width and AutoFit Row Height.
  `tst_calc_table_styles_ui` (4): Format as Table over a range and over the
  table under the cursor (the header fill painted), Table Style Options, New
  Table Style and the default of the document, formats of whole rows and
  columns painted and carried through an insert, Accounting's repeat-fill at
  the cell's edges. `tst_calc_format_data_ui` (+1): a table style and an
  Accounting cell on the exported PDF page (Poppler).
- **Whole calc suite:** `ctest --preset dev -R 'tst_calc' -j24` passed 90/90
  (about 106 s), plus `calc_agent_process` 1/1. The other consumers of the
  calc libraries passed 14/14: books reports, export and orders, plan output
  (2), base interchange and service, PPTX charts (2), DOCX graphics, mail-merge
  sources, QindaWrite mailings and lists, and the diagram data link. The
  fixtures `qindacalc_{1280,520}.txt` were regenerated deliberately (the Format
  Painter in Clipboard, Increase / Decrease Font Size and the Font, Alignment
  and Number launchers, the Number group's Accounting split, Percent, Comma and
  Decimal buttons in place of the old `#,##0.00` button, Format as Table and
  Cell Styles in Styles, the Format menu in Cells) and the diff reviewed; the
  ribbon squeeze (every command reachable and inside the ribbon at 1280 and
  520 px, icons real) and the panel-export test stay green. The menu tree grew
  by eight entries, one per dialog (Format Cells, Cell Styles, Format as
  Table, AutoFit Row Height, Default Width, Move or Copy Sheet, Tab Color,
  Format Painter); the per-option commands (the Number and Font groups, the
  Table Style Options) are ribbon-only.
- **Public QXlsx corpus:** 482/482 workbooks read, written and re-read with
  the schema gate active — 0 failed, 0 re-reads failed, 0 save warnings,
  **0 schema-invalid**, 0 changed cells or formula texts, 271 charts and 48
  pictures kept, 47 sheets' print settings kept, 6 data validations modelled;
  the one known carried-parts difference (an empty relationships part) is
  unchanged. 196 s of wall clock on a machine shared with other builds
  (`QTEST_FUNCTION_TIMEOUT` raised for the single test function). The reader
  and writer of `xl/styles.xml` changed in M107 (cell styles and table styles
  are model state, the whole-row and whole-column formats are read and
  written), so this is the gate that says an Excel-written file still makes
  the round trip. An earlier run of the same list in the middle of a build
  reported every workbook after the 123rd as unreadable; the same workbooks
  read alone, 260 of them in one process without the schema checks, and the
  full list with them, all pass, so it is not counted.
- **Pixels.** The grabs were opened and checked: `M107-format-cells-{number,
  alignment,font,border,fill,protection}-{1280,520}` and the same in the light
  chrome (`-light-`), `M107-cell-styles-{1280,520}` and `-light-`,
  `M107-table-styles-{1280,520}` and `-light-`, and
  `M107-formatted-sheet-{1280,520}` (a title style, a table in Medium 9 with
  Accounting figures, Good / Bad / Neutral cells and a formatted column). They
  are in the validation gallery's inbox. Two things the first grabs showed
  were fixed: the Font and Fill previews drew the cell's lines (Excel's show
  the text and the fill only) and a font with no size of its own drew at 1 pt.

Limits, stated plainly. The 60 built-in table-style definitions are
reconstructed from the structure of Excel's families (no preset file is
available here), so a border or stripe detail may differ from Excel's. Modify
on Normal changes the cells that have a format of their own. Number formatting
is en-US: a locale tag chooses names and symbols only. Move or Copy Sheet works
within one workbook (a QindaCalc window owns one workbook and the windows do
not exchange sheets). The Format Painter does not copy merged cells, data
validation or comments. The galleries open as dialogs, not as inline ribbon
strips.

Desktop checks for the owner: Ctrl+1 on a mixed selection, the Cell Styles and
Table Styles galleries and their New Style dialogs, the Format Painter
(single and double click, Esc), Move or Copy Sheet, activating the eight new
menu entries from the panel, on the dark and light themes at comfortable
density; open a saved workbook with custom cell and table styles in Excel.

## M90 Calc gates (D-098)

Qualified on qinda on 2026-10-10 with Portage QindaTK 0.1.0-r17 and
Qt 6.11.1. All builds used the existing `dev` preset (`-O0`) through
`~/scratch/qqo/qq-build`, preserving configured parallelism; all tests ran
at nice 19 / idle I/O. No software was installed and no live desktop app
was launched.

- **74 CTest targets qualified:** 27 calc_engine, 27 calc_io, 19 QindaCalc,
  plus `calc_agent_process`. The final parallel run passed 73/74 in
  222.97 seconds; the existing three-second recalculation benchmark took
  3.446 seconds under concurrent load, then passed alone in 1.92 seconds.
  Its threshold was unchanged. Earlier overlapping-build launch failures
  and obsolete expectations were corrected before this run.
- A final recovery audit added persistence for the stale-kept-formula warning
  flag. The rebuilt `tst_calc_m90_ui`, `tst_calc_condformat_ui` and
  `tst_calc_whatif_ui` all passed (**3/3**, 30.00 seconds), including the new
  recovery regression. Only source-comment/whitespace corrections followed compilation.
- The schema gate was active throughout:
  `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`. New packages
  include hidden Solver names, Excel-shaped sparkline groups and calculated
  pivot fields with date filters; saved files pass ECMA schemas and reopen.
- Public QXlsx corpus: **482/482** vendored workbooks read, written and
  re-read in **157.211 seconds** (`data03.xlsx` excluded per D-078).
  **Zero** changed cells/formula texts, lost charts/pictures, changed print
  settings, lost rules or schema-invalid outputs. All 271 charts and 48
  pictures survived; 47 sheets retained print settings. The existing empty
  relationships-part count difference remains in one public fixture.
- Solver: known product-mix, transportation, diet, binary knapsack,
  all-different, bounded Rosenbrock and constrained quadratic results;
  evolutionary search, infeasible/unbounded/nonlinear-LP refusals and stop.
  Real-window gates check constraints/options, Keep/Restore, Answer Report,
  one undo step, recovery, and discarding a worker result after a newer edit.
- Sparklines: ranges, gaps/zero/connect, hidden and filtered data, date axes,
  group/custom limits, theme tints, structural edits and Excel interchange.
  Real-window insertion, type/highlight commands, contextual tab, clear,
  undo and recovery pass at 1280 and 520 pixels. Empty sparkline locations
  extend the printable used range.
- Totals: every AGGREGATE option, nested-call detection, sparse whole-column
  SUBTOTAL, hidden/filtered rows, and recalculation after filter-input edits.
  Table rename/resize and kept-rule structural edits have engine/window
  coverage. Unsupported kept formulas remain unchanged with a save warning.
- Pivots: calculated formulas use aggregated field totals, survive refresh,
  schema roundtrip and recovery; source-field/unknown/circular references
  are refused. Date boundaries include leap day and month/quarter/year
  transitions. Both new dialogs are exercised at 520 pixels.
- PDF gates inspect actual output: a cropped embedded header logo has the
  expected red pixels and no cropped blue pixels; visible legacy notes
  print while hidden ones do not; a long end-of-sheet note continues across
  pages through its final marker. No owner workbook was opened.
- Ribbon squeeze and the desktop menu validator pass, including explicit
  M90 command identities. The default 1280/520 structural fixtures were
  deliberately regenerated and are unchanged. All **13 M90 PNGs** were
  inspected: Solver parameters/results at both widths, its constraint and
  options dialogs, Answer Report, sparkline insertion/cells/contextual tab
  at both widths, and calculated-field/date-filter dialogs at 520.

The optional owner-workbook cases remain unrun: nine QtTest cases need
`QQO_SAMPLE_XLSX`. Microsoft Excel itself, first/even header-picture
variants and modern threaded-comment layouts remain manual checks; see
[QindaCalc](qindacalc.md) for the implementation's limits.

Desktop checks for the owner: activate Solver and Sparkline commands from
the panel; keep/undo a solution in a copy of a workbook; verify its Solver
model, sparkline groups and calculated pivot formulas in Excel; compare
first/odd/even headers and note placement on exported PDF with Excel.

## M87 Diagram gates (D-095)

Qualified on qinda (Portage QindaTK 0.1.0-r17, Qt 6.11.1) in one tree built
with `-O0` through `qq-build` (nice 19, idle I/O; no parallelism flags),
only the diagram scope (diagram_engine, the QindaDiagram app and their
tests), with `QQO_OOXML_SCHEMA_DIR` set and LibreOffice and `pdftotext`
present: `ctest --preset dev -R diagram` — **14/14 passed, 41.46 s**, no
compiler or QML warning. QtTest totals (test functions plus
init/cleanup): `tst_diagram_model` 12, `tst_diagram_ops` 13,
`tst_diagram_output` 10, `tst_diagram_visio_read` 12,
`tst_diagram_visio_write` 6, `tst_diagram_visio_roundtrip` 6 + 1 skipped
(the corpus, below), the new `tst_diagram_m87_structure` 8,
`tst_diagram_m87_review` 7, `tst_diagram_m87_data` 5,
`tst_diagram_m87_visio` 6, `tst_qindadiagram_host` 10,
`tst_qindadiagram_menu_export` 4, `tst_qindadiagram_ui` 10 and the new
`tst_qindadiagram_m87` 7 — 116 passed, 1 skipped.

- `tst_diagram_m87_structure` (every edit settled as the service settles
  it): Insert ▸ Container wraps the selection behind it with its margin; a
  member dragged half out grows the container, one dragged right out
  leaves it alone, a shape dropped in is taken in; Always fit hugs the
  members, No automatic resize never moves; Delete takes the members and
  the connector between them, Disband keeps them. Pools: Swimlane after
  and before (the lanes after move with their shapes), a lane with no
  reference joins the nearest pool, a phase spans the pool and no lane
  takes it in, a deeper lane pushes the rest and a longer one lengthens
  all, a lane dragged along the stack takes that place with its shapes, a
  deleted lane closes the pool, a member growing past its lane grows the
  lane and the pool. AutoConnect adds the quick shape 48 units beyond on
  the facing connection points, connects to a shape in line instead, and
  steps past one in its way. Re-Layout: bottom to top and right to left
  mirror the layered layout (connectors leave the facing side), compact
  tree indents each level, radial puts one level per ring with the next
  further out and straight outline-glued connectors, circular puts every
  shape on one ring without overlaps. A wall that every L/Z/U candidate
  crosses: the searched route clears every shape and stays right-angled.
  Line jumps: the last routed line hops by default, the horizontal one
  when asked; arc, gap and square draw three different paths.
- `tst_diagram_m87_review`: layers (unique names, the active layer for new
  shapes, unknown indexes dropped; hidden only when every layer is, not
  picked and not painted; locked when any is; off paper when none prints;
  the layer colour on the line, checked in pixels; a layer refusing glue
  takes no ends; removing a layer renumbers); links (blank ones dropped,
  addresses trimmed, a page link resolved); comments (on a shape or the
  page, a reply in its thread, Done for the thread, removal with replies);
  background pages (a title block painted and printed behind its page,
  chains drawn farthest first, cycles and foreground pages refused, users
  cleared when a page stops being a background); Auto Size growing by a
  whole sheet, pulling content in from above, shrinking to what is used;
  print tiles (the M50 default turned to the sheet, fit to 2 × 1, actual
  size on landscape letter as 2 × 2 sheets centred, a 1200-dpi device, a
  page that fits on one sheet); the `.qdiagram` file keeping all of it,
  unknown members of layers and comments kept, a drawing without M87
  features writing none of their members, a pasted copy keeping only the
  layers and data its page has.
- `tst_diagram_m87_data`: CSV (quotes, blank rows, duplicate and empty
  headers) and an Excel workbook through calc_io (an empty first sheet
  skipped, the named sheet, numbers as Excel shows them; `.xls` and a
  missing file refused with why); link by matching text keeping a shape's
  own fields, a keyless recordset linked by position, refresh with the key
  column moved, a vanished row counted and its shape keeping its values;
  unlink keeping the values; removing data unlinking its shapes; shapes
  made from rows placed in a row and linked.
- `tst_diagram_m87_visio` (on a hand-built Visio-shaped package,
  `visio_fixture.h`): its layers (a hidden one's shape read, not dropped),
  hyperlinks, swimlane container, comments, background page (no longer
  reported as approximate), print, Auto Size, jump and data parts read;
  the untouched package written byte for byte part by part, then a renamed
  layer rewriting the Layer section only, a reply rewriting the comments
  part with Visio's IDs kept (the reply on the shape it answers), refreshed
  data rewriting the data parts and the `_VisDM_` rows with `RowMap`; a
  drawing made here (pool, layers, link, comment, jumps, print, Borders &
  Titles, a linked recordset) written with the content types, the
  relationships, the PageSheet cells, the container cells and
  Relationships and the rowset, schema-checked where the shared OPC rules
  apply and read back equal; **LibreOffice** converts an edited drawing (a
  lane inserted into the pool, a new comment) to PDF and `pdftotext` finds
  its labels.
- `tst_qindadiagram_m87` (the host and its service, each command one undo
  step): Swimlane and Swimlane Before join the pool, Phase spans it,
  deleting the middle lane with a step in it closes the pool and one undo
  brings all back, Insert ▸ Container wraps the selection, the Container
  ribbon context, Fit and Disband; a hidden layer's shape has no canvas
  proxy and Select All skips it; a page link followed; comment threads
  walked across pages and wrapping, selecting their shapes; Link Data to
  Shapes from a CSV, Refresh All after the file changed, Unlink, shapes
  from rows; AutoConnect, radial Re-Layout, Auto Size; a page printed
  across two sheets in the PDF with its background under it.
- **Visio corpus** (`QQO_VISIO_CORPUS`, run by hand on qinda, never
  committed): a Visio 2013 sample drawing and the two M65 exports — **3
  files, 5 pages, 23 shapes, 5 connectors, 0 failures** (read, write,
  re-read, compare).
- **LibreOffice, looked at**: `visio_m87.pdf` (pdftoppm at 60 dpi) — page
  1 shows the pool with the inserted Support lane stacked under Sales and
  the background page's title block drawn behind the page; page 2 is the
  background page itself.
- Fixtures `qindadiagram_1280/520.txt` regenerated deliberately
  (`QQO_UPDATE_FIXTURES=1`, 40 lines each): the hidden Comments pane, the
  inspector's hidden container section, the Data and Review tabs, Home's
  Layers button; nothing else moved.
- Grabs reviewed (`QQO_GRAB_DIR`): `qindadiagram_m87_swimlanes_{1320,520}`
  (the three-lane pool with a phase, the red Review layer on the
  decision, two comment markers and the Comments pane — in the closed
  drawer at 520 — the page breaks of letter paper at 100 % as single
  dashed lines, the AutoConnect arrows round the hovered start shape, the
  Data linked toast inside the window), `qindadiagram_m87_{layers,link,
  layout,externalData,linkdata,pagesetup}_{1320,520}` (every dialog
  inside the window at 520 px; the data columns share the table's width)
  and `qindadiagram_tab_{data,review,container}_1320`. They caught three
  defects fixed before commit: a toast spilling past the window's edge
  (`Tk.Toast` sizes without its text — an explicit width), page breaks
  drawn twice as overlapping rectangles, data columns too narrow to read.
- The ribbon gate (every menu command on the ribbon, icons real, every item
  inside the ribbon at 1320 and 520 px) and the menu-export gate (the
  desktop validator; File Edit View Insert Format Arrange Design Data
  Review AI Settings Help; every exported id resolves) pass.
- Found and fixed on the way: a lane inserted before another was pulled
  back by the settle pass (a pool still whole is now left alone); a new
  phase was taken into the lane under its centre and grew the pool;
  `addBorderAndTitle` read a page through a pointer that adding the
  background page had moved; `Tk.Flex.wrap` is an enum, and a dialog's
  `background` property is FINAL (`PageSetupDialog` failed to load);
  number fields with no model must echo `valueModified` (D-198), else edits
  snapped back.

**Owner's desktop check (QindaQt session, not run here):** draw a
cross-functional flowchart — Insert ▸ Swimlane three times, Swimlane
Before, a Phase, shapes in the lanes; drag a lane's edge and a lane along
the pool; delete a lane; wrap a selection in a container and drag a member
past its edge; AutoConnect from the hover arrows; Layer Properties (hide,
lock, colour, non-printing) and Assign to Layer; Insert ▸ Link to a page
and to a web address, Ctrl+click both (the web one through the portal);
comments with a reply in the pane, Previous / Next; Link Data to Shapes
from a real Excel workbook, change the workbook, Refresh All; Re-Layout
radial and circular; Page Setup at 100 % on letter with Page Breaks on,
then print to PDF and to paper; Borders & Titles; save as `.vsdx` and open
it in **Microsoft Visio** — no repair prompt, the pool and phase as
containers, layers, links, comments, the background page, print setup and
External Data's rows (expect a prompt to relink the source before Refresh)
— then change things in Visio and open it back here; dark and light
themes; the panel menu's new Data and Review menus.

## M86 Base gates (D-094)

Qualified on qinda (branch `m86-base-access2` on `m60-office-formats`
9b94a9d) as a targeted build — base_engine, the QindaBase app and their
tests only (configured without debug info; every build through the shared
`qq-build` slots, every test at the lowest CPU and I/O priority): **26/26
CTest targets passed, 157.7 s** (`ctest --preset dev -R "base"`). QtTest
counts (functions incl. init/cleanup), none skipped; **new** binaries in
bold:

- base_engine — `tst_base_types` 6, `tst_base_file` 12, `tst_base_schema`
  11, `tst_base_records` 9, `tst_base_query` 9, `tst_base_io` 7,
  `tst_base_access` 7, `tst_base_rules` 10, `tst_base_query_m80` 7,
  `tst_base_access_sql` 6, `tst_base_macro_report` 10,
  **`tst_base_fields_m86` 8, `tst_base_indexes` 6, `tst_base_query_m86` 8,
  `tst_base_report_m86` 7, `tst_base_data_macro` 5, `tst_base_xml_links`
  6**.
- QindaBase — `tst_qindabase_service` 9, `tst_qindabase_interchange` 6,
  `tst_qindabase_host` 7, `tst_qindabase_menu_export` 4,
  `tst_qindabase_ui` 13, `tst_qindabase_m80` 9, `tst_qindabase_ui_m80` 9,
  **`tst_qindabase_m86` 10, `tst_qindabase_ui_m86` 9**: 210 QtTest
  functions in all (134 base_engine, 76 QindaBase), 0 failed. The only
  warnings are QindaTK's own (`FormDesigner.qml:190`, a binding loop in M80's
  form test, outside M86).

The fixtures are hand-built (the engine tests' lines, gifts, notes, visits,
donors and members tables, a CSV file, Access-shaped XML) and the seeded
Donors & Donations starter (40 donors, 120 donations); no owner database
was opened. Existing expectations changed by design: a UNION parses now, so
the refusals use a union whose parts differ in width and, in the window, a
join on two pairs of fields (`tst_base_access_sql`, `tst_qindabase_m80`,
`tst_qindabase_ui_m80`); an Access table's descending two-field index
arrives as a designed index (`tst_base_access`); `TableDef::ruleTriggers`
is `derivedTriggers` (`tst_base_rules`). The structural
fixtures were rewritten with `QQO_UPDATE_FIXTURES=1` and the diff read:
additions only — the calculated, value-list and zero-length properties, the
union pane's buttons and part notice, the datasheet's link notice, the
report's page and running-sum controls, the Home ▸ Hyperlink group — and
`Card#tableProperties` now `TableProperties#tableProperties`; the same at
1280 and 520.

**Fields by hand** (automated: `tst_base_fields_m86`, `tst_base_indexes`):
`[qty] * [price]` is 3 × $19.99 = 5997 minor units, `[price] * 0.9` 1799,
`[item] & " x" & [qty]` "Pen x3", a Null quantity a Null total; the total
is read-only, follows an edit and its undo, survives a rebuild, and `+ 100`
recalculates every record to 15997; Date(), Sum, the field itself and a
prompt are refused; a foreign `STORED` column keeps `a * 2` through a
rebuild. A value list refuses "Wire" from another SQLite writer ("must be
one of its list: Check, Card, Cash"), stores "card" as "Card", offers 1, 2,
5 typed, and limiting a list is refused while 1 record holds 7. Allow Zero
Length No refuses `''` from any writer; typing `""` stores an empty text
where allowed; turning it off is refused while 1 record holds one.
Hyperlinks parse into their four parts (a bare `https://example.org/#top`
keeps its fragment); `HYPERLINK TEXT` and `BIGINT` read back as their types;
9,007,199,254,740,993 is stored exactly. Indexes: `ByDonorDay` (donor,
day descending, Ignore Nulls) is `CREATE INDEX … "day" DESC … WHERE "donor"
IS NOT NULL AND "day" IS NOT NULL`, read back and kept by name; adding and
dropping one needs no rebuild; a unique one is refused while "2 set(s) of
values repeat in city"; names survive renames and rebuilds; a missing
field, a duplicate name, a file field and an empty index are refused.

**Queries by hand** (automated: `tst_base_query_m86`): over four donors and
five gifts the Simple wizard's totals by donor are Ada 3801 / 1267 / 3,
Grace 5199 / 2599.5 / 2 (from the relationship's join), by month December
2025 199 … April 2026 1000 in calendar order, an unrelated table refused;
the Crosstab wizard by quarter is Card 7801 (Qtr 1), Cash 199 (Qtr 4),
Check 1000 (Qtr 2) with "Total Of amount"; Find Duplicates gives Ada × 2,
the two Ada records with their cities, and ids 1 and 4 for name + e-mail;
Find Unmatched ids 3 and 4. Unions: Portland ∪ Bend sorted (Ada Bend, Ada
Portland, Alan Portland), UNION 3 cities, UNION ALL 8, `ORDER BY 1 DESC`;
a PARAMETERS union prints and parses back to the same SQL and runs for
Bend; a part that sorts is refused. Subqueries: `In (SELECT …)` {1, 2},
above the average {2500, 5000}, Exists, refused in rules and with prompts.

**Reports by hand** (automated: `tst_base_report_m86`): over seven gifts —
first letters A and G ($68.64 for A); months November 2025 … March 2026
with January's 3 gifts $130.30 and March's "—"; quarters Q4 2025, Q1 2026;
years descending 2026 ($163.64), 2025; $50 ranges $0.00 – $49.99 (5 gifts,
$68.64), $100.00 – $149.99, (blank); a month on text, a range on a date,
characters of money refused. Four levels nest (16 headers, 6 innermost
groups, 7 records), eleven are refused. Running sums: the group's column
10.10, 30.30, 30.31, then 33.33 …, the records numbered 1–7, the donor
footers' running sum $68.64 and $168.64, a running average refused. Page
flags: a title page, then Card, Cash, Check and the report total each
starting a page (a new page after each method footer), Keep Together on
the bands, a whole group kept with its
footer, a new page before every record but each group's first (4 spacers),
the totals on their own page; the levels round-trip beside the toolkit's
one group, and the toolkit's own change of groups wins.

**Data macros by hand** (automated: `tst_base_data_macro`): Before Change
raises "Amounts are positive." for 0 from QindaBase and from a plain
`UPDATE`, sets "New" on insert and counts updates (`Nz([updated], 0) + 1`,
2 after two edits), StopMacro skips "Anonymous", After Insert logs "New gift
from Ada", Before Delete keeps receipted gifts, After Delete logs; undo and
redo of the insert and of a delete replay the record and its log line once,
with no `qb.%` rows left; window actions, a missing field, SetField after a
delete, an expression as an error message, the key, an empty LogEvent and
an unknown event are refused; a removed macro takes its trigger, a renamed
table keeps its macros (`qbm:gifts:ai`).

**XML and links by hand** (automated: `tst_base_xml_links`): M80's export of
a members table (every type, the key's numbers, required fields, an index,
a calculated field) imports into an empty file with the same design and
records (`members.xsd`, 3 steps, undone); an Access-shaped file with its
schema inline gives AutoNumber, "Item Name", Currency, Date, Yes/No; one
without a schema reads Integer and Date & time from the values. A link to
another `.qbase`: 2 records, read-only for QindaBase, other writers,
designs, relationships and macros; a refresh to 3 is one undo step; a new
source field redesigns the copy; a missing source keeps 3 records with the
reason (also at open); relinked; converted to an editable table. A CSV link
types `joined` Date and `dues` Currency (6032 in all) with the path kept
relative; an Excel link without the window's reader says so.

**Through the service and the window** (automated: `tst_qindabase_m86`,
`tst_qindabase_ui_m86`): on the seeded starter the four wizards match SQL
worked out by hand (repeated cities, donors who never gave, Check's 2026
cell and total to the cent, the summary's sums and counts adding up to all
120 gifts); a union parses, runs (UNION ALL: 160 rows), saves and opens;
a calculated `[amount] + 100` shows $100.00 more and refuses typing; a
hyperlink shows "Ada's page" and edits as its four parts; 9007199254740993
stays exact; a value list stores "Silver" for "silver" and refuses
"Platinum"; Allow Zero Length No refuses `''`; a Before Change macro refuses
$0.50 from the datasheet and a cent from SQL, an After Insert line follows a
datasheet record, the Application Log shows it, undo takes both and redo
brings both, and undoing the saves removes the triggers; the donors XML
(`donors.xsd`, 40 records) imports into an empty database with the same
keys, e-mails and dates; links to a `.qbase`, a CSV file and an Excel sheet
are read-only, refresh (one undo step), convert, keep their copy when the
CSV goes, and are read again by a second document opening the file
(`databaseOpened` once; goals and members fresh, prices not); four report
levels print beside the toolkit's ≤ 3; a new page before each donor gives
one break per page flag, all on the document; whole groups move;
`AutoExec` is found by name. In the window at 1280 and 520 px: the Crosstab
and Find Duplicates wizards from the ribbon (the crosstab saved and shown,
4 rows); the union designer with its parts, a part in the grid and back,
run; a value list, a calculated field, the Indexes dialog (donor and date
descending) applied at 1280 (`qbi:donations:GiftsByDonor`, `with_fee`
stored as integers); the After Insert event in the macro designer (Run
disabled), saved, a raw insert logged and shown in Application Log; a
hyperlink cell's target, Open's URL and Edit Hyperlink writing
`Ada Lovelace#https://example.org/ada##Her page`; Access XML import and its
report (campaigns as campaigns 2); a CSV link chosen in the dialog, its
datasheet notice, the manager, Refresh All Links; four report levels with
a page break per donor (107 pages) and whole groups kept (8 pages); a
database whose AutoExec opens campaigns as it loads. The ribbon gate
(coverage, icons, squeeze at 520), the panel export's validator and the
icon check (`tst_qindabase_ui_m80::iconsExist`, every `base…` action) hold
with the 18 new commands.

**Grabs looked at** (`QQO_GRAB_DIR`, 1280 and 520): the wizards, the
crosstab result, the union designer and a part, a value list, a calculated
field, the Indexes dialog, the data macro designer, the application log,
Edit Hyperlink, the XML import and its report, Link Table, the linked
datasheet and the manager, report levels and Keep Together, AutoExec.
Fixed on the way: a calculated field showed the Validation rows, the
crosstab wizard proposed a foreign key as the value, the hyperlink dialog's
label was cut, the navigation pane's record counts lagged an import, the
ribbon fell back to File after a designer, and at 520 px the Group, Sort
and Total pane was clipped (the pages now give it room).

**Owner's desktop check** (not run here — no app was launched into the
live session): on a copy of a real database, add a calculated field and a
value list and type into them; open Indexes and Data Macros from Table
Design; run each query wizard from Create ▸ Queries; write a union in the
SQL view; group a report by month with a running sum and Keep Together,
then print it; save a data macro that logs, add a record and open Database
Tools ▸ Application Log; save a macro named AutoExec and reopen the file
(and again holding Shift); export a table as XML, import it into a new
database, and import Access's own ExportXML of the same table; link a
`.qbase`, a CSV and an `.xlsx` sheet, change each source and reopen; check
Edit and Open Hyperlink with a web and a mailto address; repeat in the dark
and light themes and at compact density.

## M84 Note gates (D-093)

Qualified on qinda (Portage QindaTK r15, Qt 6.11.1) in one tree built
with `-O0` and `nice -n 19 ionice -c3`, only the Note scope (office_ink,
office_speech, office_ai, office_docx, the QindaNote app and their tests):
`ctest --preset dev -R "note|live_notes|ink" -E "calc_io|write_|show_"` —
**22/22 passed, 122.24 s** (the regex's three other-app matches,
`tst_calc_io_links`, `tst_write_endnotes` and `tst_show_chart_notes`, are
the lead's full-suite run). The five new binaries: `tst_note_rich` 8/8,
`tst_note_export` 5/5, `tst_note_tags` 6/6, `tst_note_search` 4/4,
`tst_note_import` 7/7 (QtTest totals, init/cleanup included);
`tst_note_ui` 9/9, `tst_note_menu_export` 5/5, `tst_note_input` 13/13.

- `tst_note_rich`: every run format (bold, italic, underline, strike,
  super/subscript, font, size, colour, highlight, link), the Title, Heading
  2, Quote and Code styles, a bulleted and a numbered list and a table with
  a header row round-trip through the notebook's files (`"version":2` on
  disk); a page as M65 wrote it loads unchanged, lays out on the plain path
  and is saved byte for byte, and a stale `rich` under edited `text` shows
  the text. Through the real window: typing, Bold, typing are three undo
  steps with the editor staying open and the redo path back; bullets with
  Enter/Tab levels; a table in the block with Tab between cells, rows and
  columns added and deleted from the Table tab, the table deleted; a paste
  of hostile HTML keeps bold, colour and the https link and drops the
  script, the handler, the `javascript:` link and the remote picture; Title,
  Heading 2 (one undo step back to Title), Normal; Link and Link to File;
  Ctrl+K asks for the link dialog.
- `tst_note_export`: the formatted, tagged page in Word, read back through
  `office_docx` — every run format, Heading 2, Word's Title, Quote and Code
  styles, two lists, the table, ☐ / ☑ and the tag icons as pictures; in
  PDF, rendered back through Poppler — the text layer, the red run, the
  highlight and the boxes; in Markdown — the vocabulary, `- [ ]` / `- [x]`,
  `[#Question]`, a GFM table — and back through Import with its To Do boxes.
  With `QQO_OOXML_SCHEMA_DIR` the package is schema-validated.
- `tst_note_tags`: tags toggle on paragraphs (undo keeps the editor open),
  a tag with nothing open starts a tagged note, a checklist takes a block
  tag; Ctrl+1 / Ctrl+2 in the window, Enter carries To Do to the next line,
  the margin box ticks and undoes; Find Tags over three pages in two
  sections (order, scopes, grouping), a click goes to the line, ticking from
  the pane, the summary page; custom tags keep their look after removal.
- `tst_note_search`: titles, text, checklists, live-notes Markdown and tag
  names; every word on the page; section and page scopes; all notebooks —
  another open window's untitled notebook and a recent one on disk; Ctrl+E
  focuses the pane; a hit opens Garden with the caret in its block.
- `tst_note_import`: a Word report (preamble, two Heading 1s, bold, a
  picture, Heading 2, a list, a table) becomes three pages with all of it;
  Markdown (title, To Do boxes, table) and hostile HTML (title, sanitised,
  no remote picture); `.one` refused with MS-ONESTORE and the way round, in
  the window's message; pages land after the open one in order; templates,
  page colour and subpages through the commands and the files.
- Fixtures regenerated deliberately (`QQO_UPDATE_FIXTURES=1`): the editor
  is a `RichTextEditor` (and the Markdown editor `noteMarkdownEditor`), the
  Search and Tags panes, the Text and Insert tabs; nothing else moved.
- Grabs reviewed (`QQO_GRAB_DIR`, `qindanote_m84_{formatted,table,tags,search}_{1280,520}`,
  `qindanote_tags`, `qindanote_formatted_pdf`): the formatted page is the
  same open and closed (no jump), tag icons hang in the margin, the Table
  tab shows while the caret is in a table, the panes fit at 520 px (the
  narrow dock hides the navigator), the ribbon wraps its groups at 520 px.
  The Word export was also rendered through LibreOffice: styles, lists,
  table, boxes and icons as written.
- The ribbon gate (every menu command on the ribbon, icons real, every
  item inside the ribbon at 1280 and 520 px) and the menu-export gate (the
  desktop validator; File Edit View Insert Format Tags Ink Page AI Settings
  Help) pass. The new shortcut gate (`noTwoCommandsShareAShortcut`) keeps
  every key in the window unique; it caught F9 on both Show Navigator and
  This Matters (now Ctrl+Shift+G for the navigator) and kept OneNote's
  Ctrl+-, Ctrl+= and Ctrl+0 off the suite's zoom keys.

**Owner's desktop check (QindaQt session, not run here):** type a note and
format it from the Text tab and the keys (Ctrl+B/I/U, Ctrl+Alt+1–6,
Ctrl+./Ctrl+/ lists with Tab, Ctrl+K); paste a web page and a Word
paragraph; insert a table and Tab through it; tag lines with Ctrl+1–9,
tick a To Do, open Find Tags and click an item; Ctrl+E across two open
notebooks; import a real Word file (expect one page per Heading 1) and a
`.one` (expect the explanation); Export as Word Document and open it in
Word; print a formatted page; dark and light themes (the page stays
paper); the panel menu's new Insert, Format and Tags menus.

## M83 Plan gates (D-092)

Qualified on qinda (branch `m83-plan-task-types`, merged with
`m60-office-formats` ca3cbeb) as a targeted build — plan_engine,
plan_output, calc_io, the QindaPlan app and their tests only, every step at
`nice -n 19 ionice -c3` (the owner's game server runs there): **25/25 CTest
targets passed, 67.8 s** (`ctest --preset dev -R "plan"`). QtTest counts
(functions incl. init/cleanup and data rows), none skipped; **new** binaries
in bold. Every file M83 touched was recompiled without a compiler warning.

- plan_engine — `tst_plan_calendar` 8, `tst_plan_schedule` 15,
  `tst_plan_edit` 9, `tst_plan_file` 8, `tst_plan_resources` 9,
  `tst_plan_mspdi` 6, `tst_plan_mspdi_keep` 6, `tst_plan_critical` 7,
  `tst_plan_leveling` 11, `tst_plan_views` 9, `tst_plan_mspdi_m79` 12,
  **`tst_plan_task_types` 11, `tst_plan_custom_fields` 9,
  `tst_plan_tracking_m83` 7, `tst_plan_recurring_import` 6,
  `tst_plan_mspdi_m83` 9**.
- plan_output — `tst_plan_output` 9, **`tst_plan_output_m83` 4**.
- QindaPlan — `tst_qindaplan_service` 11, `tst_qindaplan_menu_export` 4,
  `tst_qindaplan_ui` 8, `tst_qindaplan_tracking` 11, `tst_qindaplan_views` 9,
  **`tst_qindaplan_m83` 8, `tst_qindaplan_m83_ui` 4**: 210 QtTest functions
  in all (142 plan_engine, 13 plan_output, 55 QindaPlan), 0 failed.

The fixtures are hand-built: a Project-shaped
`tests/plan_engine/data/project_m83_sample.xml` (a Fixed Work task with two
assignments' Work and Units, an elapsed duration after an elapsed lag, a
Fixed Duration task split by Project's own daily TimephasedData, a
recurring summary with its occurrences, custom field definitions with
Project's Guid / SecondaryPID / SecondaryGuid, an alias, a restricting
lookup table and a formula, a resource's Text1 and an unknown FieldID), the
M63 keep sample and the seeded gala; no owner file was opened. Existing
expectations changed by design: Work is typed (`tst_plan_edit`: 8 h on a
task without resources is kept), the 2016 sample's elapsed duration is
modelled instead of warned about (`tst_plan_mspdi`), and the filter list
has twelve entries (`tst_plan_views`).

**Task types by hand** (automated: `tst_plan_task_types`): Fixed Units — a
4-day task at 100 % is 32 h; 10 days makes 80 h; 60 h makes 7.5 days
(Wednesday 11 noon); 50 % makes 15 days at 60 h ($3,600 at $60/h). Fixed
Duration — 20 h over 10 days is 25 %; 50 % makes 40 h. Fixed Work — 10 days
halves the units; 200 % makes 2.5 days; 80 h at 200 % is 5 days; effort
driving cannot be turned off. Effort driven: a second person halves a
Fixed Units task (and removing him restores it), 48 h over 100 % + 50 % is
4 days, a Fixed Duration task's units halve, Fixed Work is always effort
driven, a task that is not adds Ben's work; Resource Names typed follow
the same rules. Work typed on a task without resources (24 h) is taken by
the first resource (3 days). One assignment's work typed apart: Ben done
Tuesday night while Ana works 4 days (the daily load says so), then Ben
the longest at 6 days; 12 days stretches both. `.qplan` and MSPDI carry
types, effort driving, the defaults, work and spans.

**Custom fields** (automated: `tst_plan_custom_fields`): the 120 fields
and Project's FieldIDs; values of every kind typed and shown (12.5, Yes,
dates at 08:00 / 17:00, $1,234.50, 3 days, 2 edays, NA); aliases unique,
lookup tables restricting, an empty definition removed; formulas —
`[Duration]/480` = 5, `IIf([% Complete]=100,…)`, `[Cost]>1000`,
`[Finish]+7`, `ProjDateDiff([Start],[Finish])/60` = 40, an alias and `Mid`
in a text — a bad formula refused before it is stored, a circle shows
`#ERROR`, 1/0 an error, removing a formula keeps its values; filters
(equals, contains, is set, greater, less, not equals — an unset number is
0, as in Project) and sorts both ways; typing the default stores nothing;
the keep sample's Text1 "Department" read, changed values and alias
written from the model, the rest replayed, re-read equal and re-written
byte for byte; an M82 `.qplan`'s kept Type, EffortDriven, definition and
value adopted, each written once.

**Elapsed time, splits, tracking** (automated: `tst_plan_tracking_m83`):
2 edays from Friday 08:00 end Sunday 08:00 (48 h of work at 100 %), a
successor starts Monday, a 2-eday lag from Friday 17:00 too; LinkLag 28800
with LagFormat 8 and DurationFormat 8 both ways. A 4-day task split
Tuesday night to Thursday finishes Friday (Wednesday's load 0), a split
inside a gap or past the finish is refused, a task without resources is
split too; MSPDI writes 3 + 3 periods (a placeholder for the task without
resources) and reads the splits back; Remove Splits. Reschedule
Uncompleted Work after Wednesday 17:00: Monday done of four days → Tuesday
and Wednesday skipped, finish Monday 9; a should-have-started task gets
Start No Earlier Than Thursday; a later one is untouched. The progress
line at Thursday 17:00 bends to Tuesday night (behind), to Monday 9 (ahead),
to Tuesday 08:00 (should have started), straight for done and future
tasks. Act. Work 10 h of 40 = 25 %; 50 h finishes the task with 50 h of
work; Act. Cost refused while calculated, then $700 typed: remaining $500,
cost $1,200, `.qplan` round trip, NA restores $1,000.

**Recurring tasks, calendars, import** (automated:
`tst_plan_recurring_import`): a weekly Monday/Wednesday stand-up, four
occurrences at 09:00 (Mon 2 … Wed 11), the recurring indicator and text;
every two weeks three times (7-day blocks); every second working day; the
last Friday of the month; the pattern through `.qplan`, the flag and the
occurrences through MSPDI; a pattern refused once an occurrence has
progress. Three Mondays closed move a 5-day task to Tuesday 10; Christmas
yearly; Fridays instead (two); a work week with Fridays off in March;
refusals for a bad index or no days; `.qplan` and MSPDI carry them as
Project's elements. CSV: BOM, quotes, embedded line breaks, the
semicolon; the mapping guessed from Project's titles. Import: six tasks
under an outline, links by source ID with a lag, resources created, a
custom field; warnings for the unknown predecessor 99 and the duration
"abc"; nothing mapped to Task Name is refused.

**Microsoft Project XML** (automated: `tst_plan_mspdi_m83`): the fixture
reads with no warning and schedules as Project did — every task's Start,
Finish and Duration are written as the file has them (Cure the screed
Wednesday 17:00 → Friday 17:00; Fit cabinets Monday 9 → Thursday 12 with
Tuesday's split; Snag walk 13 → 20 March 10:00); the definitions element is
written back byte for byte, all 7 task values, the resource's value and
Project's four daily periods too, and re-reading the export gives the
same model and the same bytes. Changes are written from the model: Text1
renamed keeps Guid / SecondaryPID / SecondaryGuid in the schema's order
and its ValueList, a new formula keeps Number1's Guid and SecondaryPID, a
cleared Flag1 value is gone, a new Text2 gets a bare definition after the
kept ones, the unknown FieldID stays; a task type and effort driving
changed; Ana's 8 h on the Fixed Work task end Monday 17:00 (assignment
Finish and Work) and read back as her span. Splits moved inside the same
dates replace Project's periods with ours (Mon–Tue 8 h, a zero gap,
Thursday 4 h); Stop/Resume-style actual + remaining periods are a split,
a weekend between daily periods is not; a rescheduled task without
resources goes out through a placeholder and back. `.qplan` keeps it all.
**Schema:** `writtenShapeFollowsTheSchema` checks every Task, Resource and
Assignment child against Project's order, every ExtendedAttribute
definition against the schema's sequence (FieldID … ValueList) and every
value against FieldID, Value, DurationFormat, and the spelling of Type,
EffortDriven, Recurring, LagFormat and FieldID; no MSPDI XSD ships through
Portage.

**Printed output and Excel** (automated: `tst_plan_output_m83`): a task
sheet written to `.xlsx` (ID, WBS, name, duration, predecessors, Text1
titled "Trade", Number1) reads back through calc_io as a table whose
headers map onto every field in a project that renamed Text1 the same way
(and "Trade" is left unmapped in one that did not); importing it gives the
same outline, durations, links (FS + 1 day), custom values and dates; a
file that is no workbook is refused with a reason. The printed Gantt draws
the split gap and, only when asked, the progress line (bent to Survey's
Monday night and Order's Tuesday start).

**Through the host and the window** (automated: `tst_qindaplan_m83`,
`tst_qindaplan_m83_ui`): the 15 commands exist; Task ▸ Fixed Duration and
Effort Driven on the selection (checked state follows); a second person
halves Recruit volunteers (10 → 5 days, 80 h) and undo restores it; Sam's
4 h on Venue setup (one day, 20 h) through the assignment API, "soon"
refused; the Custom Fields table titled "Owner", a restricted value
refused, a formula column (Sponsor outreach 39), the Custom Field filter
(2 rows, "Custom Field: Owner"), the custom sort; Task Information's
Custom Fields page saves with the dialog; Split Task, the split indicator,
Remove Splits; a recurring check-in inserted and cut to two occurrences;
Reschedule Uncompleted Work after 3 April splits Sponsor outreach, undone
in one step; a CSV imported (links translated) and undone in one step; a
yearly holiday and a work week made, listed, deleted, a backwards one
refused; the Gantt PDF with a split and progress lines. In the real
window at 1280 and 520 px: the Custom Fields table, Custom Fields with
its lookup table, the Custom Field filter, Recurring Task, Split Task, Task
Information's Resources (three people on Venue setup), Advanced and Custom
Fields pages, Change Working Time with a recurring exception being edited
and a work week, Reschedule Uncompleted Work, and Import Tasks with its
guessed column map importing two tasks.

**UI gates**: the structural fixtures `qindaplan_{1280,520}.txt` were
regenerated deliberately (`QQO_UPDATE_FIXTURES=1`; the diff is the new
ribbon items — Task Type and Effort Driven, Split, Recurring, Custom
Fields, Reschedule, the Custom table / filter / sort, Progress Lines,
Import Tasks — with some Task-tab labels squeezed at 1280 as the squeeze
design allows); the ribbon gate (every menu command on the ribbon, every
icon real, every tab inside the ribbon at 1320 and 520 px) and the panel
export's validator pass with the 15 new commands. Grabs looked at
(`QQO_GRAB_DIR`): `qindaplan_m83_{custom_table,custom_fields,custom_filter,
recurring_task,split_task,task_info_resources,task_info_advanced,
task_info_custom,working_time,working_time_editing,reschedule,
import_tasks}_{1280,520}`, the Gantt PDF rendered with `pdftoppm`
(`qindaplan_m83_gantt.pdf`), and plan_output's `gantt_m83_split` and
`gantt_m83_progress_line`.

**QindaTK gaps** (reported, not worked around in the toolkit): GanttView
draws no split bars (the window shows a split task as one bar with the
split indicator; paper and PDF draw the gaps) and no progress lines
(paper and PDF only), besides D-088's slack bars, deadline markers, bar
styles and second baseline lane.

**On the desktop (manual, the owner):** in Microsoft Project, save as XML
a plan with a Fixed Work task, a split task (Task ▸ Split Task), a
recurring task and a custom field with a lookup table and a formula (e.g.
Number1 = `[Duration]/480`); open it in QindaPlan and compare dates, the
custom columns (View ▸ Tables ▸ Custom Fields) and the split's dates in
Task Usage with Project's. In QindaPlan, add a resource to an
effort-driven task, type an assignment's work in Task Information ▸
Resources, split another task, Insert ▸ Recurring Task, rename Text2 in
Project ▸ Custom Fields and type values, add a yearly holiday in Change
Working Time; save as XML and open it in Project — the durations and work
match QindaPlan's, the split shows as a split bar, the recurring task as a
recurring summary, the custom fields with their names, lookup values and
formula results, and the holiday in Change Working Time; the rest of the
file is unchanged. Import an Excel task list of yours (File ▸ Import Tasks
from Excel or CSV) and check the column map's guesses.

## M82 polish gates (D-091)

Qualified on qinda (branch `m82-calc-show-polish`, merged with
`m60-office-formats` a320863) with `QQO_OOXML_SCHEMA_DIR=~/scratch/qqo/ecma-xsd`
and xmllint, as a targeted build at the lowest CPU and I/O priority (the
calc and show libraries, QindaCalc, QindaShow and their tests):
**86/86 CTest targets passed, 653.01 s**
(`ctest --preset dev -R "calc|show|pptx|fodp"`). QtTest counts
(init/cleanup included):

- calc_engine — `tst_calc_parser` 57, `_functions` 6, `_recalc` 12,
  `_numfmt` 7, `_csv` 8, `_structure` 18, `_rules` 13, `_spill` 11,
  `_features` 10, `_tables` 13, `_arrays` 12, `_pivot` 25, `_pivot_values`
  18, `_pivot_edit` 10, `_datatools` 17, `_flashfill` 16, `_whatif` 12,
  `_datatables` 9, `_pagelayout` 20, `_condformat` 15, `_validation` 5,
  **`_views` 7**: 321 passed.
- calc_io — `tst_calc_io` 9, **`_styles` 7**, `_rules` 7, `_charts` 5,
  `_tables` 4, `_view` 4, `_images` 5, `_excel` 10, `_package` 9, `_links`
  4, `_outline` 3, `_protect` 3, `_carry` 7, `_carry_sheet` 6, `_arrays` 5,
  `_structured` 6, `_chartsheets` 5, `_corpus` 2 (1 skipped without a
  corpus), `_libre` 7, `_print` 9, `_pivot` 12, `_whatif` 6, `_kept` 9,
  **`_views` 5**: 149 passed.
- QindaCalc — `tst_calc_window` 12 (1 skipped), `_sample` 3 (8 skipped
  without `QQO_SAMPLE_XLSX`), `_ui` 16, `_rules_ui` 6, `_menu_export` 3,
  `_tools` 4, `_agent` 5, `_features_ui` 7, `_tables_ui` 6, `_pivot_ui` 8,
  `_whatif_ui` 6, `_print_ui` 7, `_datatools_ui` 8, `_condformat_ui` 6,
  **`_overflow_ui` 9, `_views_ui` 6**, and `calc_agent_process`: 112
  passed.
- show_model — `tst_show_model` 8, `tst_fodp` 7, `tst_pptx_read` 17,
  `_write` 9, `_tables` 10, `_charts` 7, `tst_show_effects` 5,
  `tst_pptx_design` 13, `_masters` 10, `_review` 12, `_media` 9,
  **`_slides` 10, `_chart_combo` 7**: 124 passed.
- QindaShow — `tst_qindashow` 12, `tst_show_ui` 19, `_design` 11,
  `_menu_export` 3, `_tools` 3, `_table` 8, **`_chart_notes` 6**,
  `_design_tab` 9, `_review` 10, **`_layouts_ui` 7**: 88 passed.

In all 794 QtTest cases passed and 10 skipped; bold: new or changed in M82.

The gates, per item (packages are built by hand the way Excel 365 and
PowerPoint 365 write them; every saved package — and every chart's
embedded workbook — validates against the Transitional XSDs):

- **Text overflow** (`tst_calc_overflow_ui`, `tst_calc_io_styles`): on real
  window grabs, left-aligned and General text runs on over empty
  neighbours and ends where the label does, with no grid line under it
  while the empty row below keeps its; a number, a merged range and a
  formula showing nothing stop it, a neighbour's fill does not;
  right-aligned text runs left and centred text both ways; wrapped,
  Fill-aligned and merged text and numbers never spill (`####` for a
  number too wide, a General number shortened first); the overflow keeps
  painting while the sheet scrolls and past a freeze; the PDF Export
  draws the same (read back through Poppler); the layout rules on their
  own; `horizontal="fill"` round-trips.
- **Split** (`tst_calc_views_ui`): View ▸ Split at D10 splits at its corner
  at 1280 and 520 px; with every pane scrolled home A1 shows in all four
  (checked on the grab); the top panes scroll together and the bottom ones
  stay; a dragged bar follows the pointer, a double click takes one away;
  Freeze Panes and Split take each other's place; the command's check
  follows.
- **New Window** (`tst_calc_views_ui`): a second window titled "Book:2",
  sized from the document window, view-only (a key opens no editor,
  Delete clears nothing), on its own sheet while the document window moves
  on, showing that sheet's edits at once (on the grab), with a Split of its
  own, and gone when the document window closes.
- **Custom Views** (`tst_calc_views`, `tst_calc_io_views`,
  `tst_calc_views_ui`): Add, Show (document part: frozen panes, sheet
  visibility, hidden rows and columns with the filter, print settings, as
  chosen), Add replacing a view of the same name, Delete, the table
  refusal, structural edits and a renamed sheet; an Excel package with two
  views (a frozen one with its own breaks, margins, page setup and filter;
  a split one) reads into the model — the `Z_…wvu` names not among the
  workbook's names, a part no workbook view lists dropped — saves
  schema-valid with `customWorkbookViews` right after `calcPr`,
  `customSheetViews` before `mergeCells` and the CT_CustomSheetView child
  order, keeps the sheet's printer-settings part byte for byte and reads
  back equal; views made in QindaCalc (a quoted sheet name, a split pane)
  are written the same way; through the window the dialogs add a view,
  Show puts back zoom, freeze, hidden rows, sheet and cell as one undo
  step, Delete removes it, the view rides the recovery payload, and a
  table turns the command off.
- **Slides on the deck's layouts** (`tst_pptx_slides`,
  `tst_show_layouts_ui`, over the hand-built decks of
  `pptx_fixture_m82.h`): the deck's masters and layouts listed in
  PowerPoint's order; a new slide on a layout written as PowerPoint writes
  one (related to the layout, placeholders without a position or look of
  their own, the footers of the slide before, the slide number renumbered)
  and inheriting it; Layout keeping the text and taking the new places;
  Reset Slide; Duplicate Slide owning its chart; Reuse Slides keeping or
  taking the source formatting; Browse for Themes taking a template's
  masters and layouts for every slide or the selected ones — every package
  schema-valid, with PowerPoint's id rules (`sldId` ≥ 256, master and
  layout ids in one space ≥ 2147483648), read back equal, the parts not
  touched byte for byte; LibreOffice renders a deck made from layouts and
  reused slides with its shown slides as pages. Through the window: the
  gallery's thumbnails, the Slide menu and the ribbon's New Slide and
  Layout menus list the layouts by name; New Slide picks PowerPoint's
  layout; each command is one undo step; an empty placeholder shows its
  prompt; Browse for Themes asks All or Selected; the panel export takes
  the deck's entries; grabs at 1280 and 520 px.
- **Charts** (`tst_pptx_chart_combo`, `tst_pptx_charts`,
  `tst_show_chart_notes`): a PowerPoint combo chart over two-level
  categories reads both plots and the groups; an unedited one travels
  byte for byte; an edit reaches both plots' formulas and caches (an added
  series joins the line, an added category the West group) and the
  workbook (both category columns, the table grown over the data); a
  deleted category takes its point's colour and label along and leaves its
  group's label to the next point; a combo's columns turned to a line, to
  stacked columns, and a pie turned to columns keep per-point colours and
  data labels without a position the kind cannot take; the slides and
  notes the edit does not touch are byte for byte against a plain re-save,
  the media and theme against the source; LibreOffice renders the edited
  combo. Through the window, Edit Data on a combo offers a kind per plot
  (the kinds with axes), an added series joins the plot before it, and
  the saved deck reads back equal.
- **Commands** (`tst_calc_ui`, `tst_calc_menu_export`, `tst_show_ui`,
  `tst_show_menu_export`): every new command is on its menu and the
  ribbon, keeps a visible button at 520 px, and resolves in the panel
  export.
- **Fixtures and grabs**: `qindacalc_{1280,520}.txt` and QindaShow's
  structural fixtures regenerated with `QQO_UPDATE_FIXTURES=1` (the diff
  is the split scroll bars, the Workbook Views and Window buttons, the
  Slide panel's gallery and the new Home / Insert buttons); the grabs of
  the overflow, the split panes, the second window, a Custom View shown,
  the layout gallery, Reuse Slides and a combo's Edit Data at 1280 and
  520 px were looked at.

**Owner's desktop check (QindaQt session):**

1. QindaCalc: a sheet with long labels next to empty cells, numbers and a
   merged range — the labels run on as in Excel, Print Preview and Export
   PDF agree; View ▸ Split, drag both bars, double-click one away; View ▸
   New Window, choose another sheet there, edit in the document window and
   watch it follow; the QindaQt containers place the two windows.
2. Custom Views: add two views (one without print settings), save as
   `.xlsx`, open it in Excel: View ▸ Custom Views lists both and Show puts
   back zoom, hidden rows, filter and print settings; check that a view's
   split bars land where they were (the twips reading is LibreOffice's).
3. QindaShow on a PowerPoint deck: New Slide's gallery shows the deck's
   layouts with thumbnails; a slide on Title and Content, typed into;
   Layout, Reset Slide, Duplicate Slide; Reuse Slides from another deck
   with and without Keep source formatting; Browse for Themes with a
   `.potx`, Apply to All and to one slide. Save and open in PowerPoint: no
   repair prompt, each slide on the layout chosen.
4. A combo chart with grouped categories: Edit Data, change both plots'
   kinds, add a series and a category, save; PowerPoint's Edit Data opens
   the workbook with both category columns and the new numbers, and the
   points keep their colours and labels.

## M81 Mail gates (D-090)

Qualified on qinda (branch `m81-mail-outlook`, merged with
`m60-office-formats` 2ed1d90) as a targeted build — `office_mail`,
`mail_exchange`, the QindaMail app and their tests only, configured with
`-O0` and built and run at the lowest CPU and I/O priority (`nice -n 19
ionice -c3`) beside the owner's game server — with `ctest --preset dev -R
"tst_mail_|tst_qindamail_" -V`: **36/36 CTest targets passed,
643 QtTest cases, 0 failed, 0 skipped, 335 s** (init/cleanup
included; bold = new or extended in M81); no compiler warnings in the M81
sources and tests (all recompiled for the check). Every server is a local
fake on 127.0.0.1; no real account was contacted and no mail was sent.

- office_mail — `tst_mail_accounts` 39, `tst_mail_autoconfig` 20,
  **`tst_mail_oauth` 19**, `tst_mail_messages` 13,
  `tst_mail_contacts` 14, `tst_mail_contact_csv` 8,
  `tst_mail_contact_store` 15, `tst_mail_contact_groups` 9,
  `tst_mail_html` 137, `tst_mail_msg` 49, `tst_mail_pst` 30,
  `tst_mail_carddav` 13, **`tst_mail_rules` 29**,
  **`tst_mail_organize` 36**, **`tst_mail_sieve` 12** (443).
- mail_exchange — `tst_mail_exchange_mapping` 7, `…_ews` 4,
  `…_ews_writes` 5, `…_graph` 4,
  `…_graph_writes` 5, **`…_mailbox` 8** (33).
- QindaMail — `tst_qindamail_drafts` 33, `tst_qindamail_service` 8,
  `tst_qindamail_accounts` 18, `tst_qindamail_calendar` 8,
  **`tst_qindamail_host` 10**, `tst_qindamail_flow` 6,
  `tst_qindamail_ui` 16, `tst_qindamail_files` 11,
  `tst_qindamail_people` 8, `tst_qindamail_meetings` 5,
  `tst_qindamail_pst` 9, `tst_qindamail_carddav` 8,
  **`tst_qindamail_rules` 10**, **`tst_qindamail_organize` 8**,
  **`tst_qindamail_organizer_ui` 9** (167).

What they check:

- **The rule engine** (`tst_mail_rules`): every condition type with
  matching and non-matching messages (from, sent to, sent only to me, to
  me, To or Cc me, subject, body, subject or body, header, attachment,
  importance from `Importance` / `X-Priority` / `Priority`, size bounds,
  received dates, account, category, flagged, unread, older than) and
  that a condition without its facts (no header block, unknown size) does
  not match, an unknown (newer) type never matches and is reported, several
  values are alternatives and several conditions must all match; every
  action's effect on the plan; rule order, exceptions,
  turned-off rules, Run Rules Now's chosen rules, `stop`, the first move
  winning and later moves becoming copies, delete beating a move and
  permanent delete beating both; validation (folder, flag, category,
  importance, forward and redirect addresses through the composer's
  parser); JSON export and import (schema, fresh ids, unknown keys kept, a
  bad rule coming in turned off).
- **Categories, flags and search folders** (`tst_mail_organize`): the
  25 presets and the six defaults, colours both ways; the IMAP keyword
  encoding round trip for plain, spaced, underscore, `&`, atom-special,
  leading-`$`, accented and emoji names, every keyword an RFC 3501 atom,
  `$`-keywords and system flags never categories, a known category winning
  over decoding; Outlook's follow-up dates for each preset on the days that
  change them (Friday's Tomorrow, This Week from Monday, Thursday, Friday
  and Saturday, Next Week), a Sunday week start, a four-day work week,
  custom dates, completion, the due labels; every search folder preset
  with and without its argument, the account scope, a custom folder
  matching any or all.
- **Sieve and ManageSieve** (`tst_mail_sieve`, `fake_managesieve_server.h`
  on 127.0.0.1 with a Sieve check that refuses unrequired extensions): the
  require line and the block placed after the script's own requires with
  its line endings (CRLF and LF, without requires, empty, only a comment),
  the user's script restored byte for byte, a scheduled block (`date`,
  `relational`), reading the settings back, a foreign vacation left alone;
  through the server: turning on, changing and turning off over PLAIN and
  LOGIN, CHECKSCRIPT before PUTSCRIPT, the secret (and its SASL form) in no
  answer, a mailbox without a script (`qindamail` created, activated, then
  removed); refusals: a wrong password, a server without `vacation`
  (plainly unavailable), a time range without `date`/`relational`, and
  STARTTLS asked for but not offered (no credentials sent).
- **Exchange mailboxes** (`tst_mail_exchange_mailbox`, the Graph and EWS
  fakes): Graph automatic replies read and written (always, scheduled,
  audiences), master categories listed and added, inbox rules listed, a
  message found by Internet message id and its categories and flag dates
  patched, an event's categories, recent tags pulled; the same over EWS
  (`Get/SetUserOofSettings`, `CategoryList`, `GetInboxRules`, `FindItem`
  + `UpdateItem` with `item:Flag`), addCategory refused for EWS; a refused
  token (`authRejected`), no credentials, an EWS mailbox without its
  address, a malformed item, and no secret in any result or log line. `tst_mail_oauth`
  adds the `mailbox` resource and the consent gap that keeps the sign-in.
- **The app** (fake IMAP with folders, keywords, PERMANENTFLAGS with and
  without `\*`, MOVE/COPY/UIDPLUS; fake SMTP; fake ManageSieve; the EWS
  fake): `tst_qindamail_rules` — rules on arrival but not on a mailbox's
  first download; a header condition (one `BODY.PEEK[HEADER]`), a copy
  (`UID COPY`) and a permanent delete (`UID STORE` + `EXPUNGE`); forward,
  redirect (Resent-* block, the sender's From kept) and a desktop alert,
  never back to the sender; a redirect waiting offline in the Outbox and
  delivered when back online; order, exceptions and stop on Run Rules Now;
  Create Rule, export and import; Ignore and Clean Up Conversation,
  arrivals in an ignored conversation going to Trash.
  `tst_qindamail_organize` — the local list (Outlook's six) with a category
  on a message, an event, a task and a contact, renamed on every item,
  recoloured, deleted from the list (items keep it); categories as IMAP
  keywords both ways, a server
  without keyword support keeping them local with one notice; follow-up
  flags as `\Flagged`, the task board's cards (Done completes, deleting
  clears); an Exchange account's tags pulled after a sync and pushed
  through the EWS fake (no IMAP keywords; `\Flagged` as well) and its
  automatic replies; search
  folders following the mail as it changes; automatic replies over
  ManageSieve and "not available" for POP3.
  `tst_qindamail_organizer_ui` — through the real window at 1280 and
  520 px: Rules and Alerts and the rule editor (a rule made by clicking,
  saved, listed, turned off), Create Rule from a message, Categorize, the
  Color Categories dialog (Enter adds a category and keeps the dialog up),
  Follow Up ▸ Tomorrow in the reading pane and the row, Mark Complete, the
  flagged card on the task board, New Search Folder in the folder tree
  (edit and delete enabled on it), Automatic Replies over the fake
  ManageSieve server and plainly unavailable for POP3.
  `tst_qindamail_host` — 64 ids with shipped icons, the Folder menu and the
  M81 submenus, every shortcut unique (Ctrl+Shift+G, Ctrl+Delete), the
  panel export through the desktop's validator. `tst_qindamail_ui` — the
  ribbon gate (coverage, icons, the 520 px squeeze) in Mail, Calendar,
  Tasks and People with the new commands; fixtures `qindamail_{1280,520}.txt`
  regenerated (`QQO_UPDATE_FIXTURES=1`) and the diff reviewed: the Folder
  ribbon tab, Categorize and Follow Up in Home ▸ Tags, Clean Up and Ignore
  in Delete, Rules in Move, the list's category filter button and each
  row's due, complete and importance markers, the reading pane's tags bar,
  the task board's category filter and the seeded flagged messages as
  `mailflag:` cards.
- **Grabs reviewed** (`QQO_GRAB_DIR`, offscreen software renderer):
  `qindamail_rules_empty_{1280,520}`, `qindamail_rule_editor_{1280,520}`,
  `qindamail_rules_{1280,520}`, `qindamail_create_rule_1280`,
  `qindamail_categorize_menu_1280`, `qindamail_follow_up_1280`,
  `qindamail_categories_dialog_1280`, `qindamail_tasks_flagged_1280`,
  `qindamail_search_folder_dialog_{1280,520}`,
  `qindamail_search_folder_{1280,520}`, `qindamail_auto_replies_{1280,520}`,
  `qindamail_auto_replies_pop3_{1280,520}`, and the workspaces' ribbons in
  `qindamail_mail_{1280,520}`, `qindamail_tasks_520` (flagged mail as
  cards) and `qindamail_people_520`. Found and fixed while looking: Enter in Color Categories'
  name field also accepted the dialog; Rules and Alerts offered a Cancel
  that cancelled nothing; Create Rule's editor was titled "Edit rule"; the
  Automatic Replies account box kept the previous account; dialogs
  listed accounts and folders as they were when the window opened.
- Not run: a check against real servers (by design); Graph automatic
  replies through the app (the library test covers Graph, the app test
  EWS).

**Manual, on the desktop** (with the owner, real accounts): Create Rule
on a message from a mailing list (Move to a folder), let new mail arrive
and see it filed; a rule with "Display a desktop alert" (the notification
appears, silent); Run Rules Now on a folder; a forward and a redirect to
another address of the owner's; Categorize a message on an IMAP account
and see the keyword in another client (Thunderbird shows it as a tag); on
Microsoft 365, sign in again once (the `mailbox` scope), categorize and
flag Next Week, and check Outlook on the web shows the category, the flag
and its dates, then change one there and see it come back after a sync;
New Search Folder ▸ Unread Mail and watch it follow reading; Automatic
Replies on Microsoft 365 (scheduled) and on an IMAP server with
ManageSieve (Dovecot / Pigeonhole), a test message from another address
getting the reply, then turning it off and checking the server's script
is as it was; Ignore Conversation on a thread and a reply landing in
Trash; the new commands from the panel's global menu (Message ▸
Categorize, Follow Up, Rules; Folder); the new dialogs in the dark and
light themes and at comfortable density.

## M80 Base gates (D-089)

Qualified on qinda (branch `m80-base-access`, merged with
`m60-office-formats` e9d4852) as a targeted build — base_engine, the
QindaBase app and their tests only (qinda's disk is shared; configured
without debug info, every step at the lowest CPU and I/O priority): **18/18
CTest targets passed, 86.7 s** (`ctest --preset dev -R "base"`). QtTest
counts (functions incl. init/cleanup), none skipped; **new** binaries in
bold:

- base_engine — `tst_base_types` 6, `tst_base_file` 12, `tst_base_schema`
  11, `tst_base_records` 9, `tst_base_query` 9, `tst_base_io` 7,
  `tst_base_access` 7, **`tst_base_rules` 10, `tst_base_query_m80` 7,
  `tst_base_access_sql` 6, `tst_base_macro_report` 10**.
- QindaBase — `tst_qindabase_service` 9, `tst_qindabase_interchange` 6,
  `tst_qindabase_host` 7, `tst_qindabase_menu_export` 4,
  `tst_qindabase_ui` 13, **`tst_qindabase_m80` 9, `tst_qindabase_ui_m80`
  9**: 151 QtTest functions in all (94 base_engine, 57 QindaBase), 0
  failed.

The fixtures are hand-built (the engine tests' gifts, bookings, contacts
and donors tables) and the seeded Donors & Donations starter (40 donors,
120 donations); no owner database was opened. Existing expectations changed
by design: a form's mirror leaves lookup fields out (they are combo boxes
now — `tst_base_io`, `tst_qindabase_service`), and a report's print source
is the engine-built document (`tst_qindabase_host`).

**Rules and masks by hand** (automated: `tst_base_rules`): `> 0` on money
refuses 0 with its validation text and lets 0.01 and an empty amount
through; `<= Date()` refuses a date ten days ahead naming the rule;
`Between 1 And 5` refuses 9; a direct `INSERT` from another SQLite writer is
refused too; the record rule `[ends] >= [starts]` refuses an end before the
start on insert and update; a field rule naming another field, asking for
`[Ask me]` or totalling is refused at design time; adding `> 0` while two
records hold −100 and −1 is refused with "2 record(s) break the validation
rule of amount (> 0)" and accepted once they are fixed; the rules survive a
rebuild (a retyped field) and a table rename, and removing one is undone
with the design; an M65 file without the three `qb_fields` columns reads
and gains them. Masks: `(999) 000-0000` takes `3035551234`, `(303)
555-1234`, `303 555 1234` and `303.555.1234` alike and refuses too short,
too long and a letter; `!` right-fills `555-1234`; `00000-9999` keeps
`97201` and `972011234`; `>L<??????` makes `Grace`; `>L0L 0L0` makes
`K1A0B1`; `;0` stores `(503) 555-0142`; Password shows asterisks.

**Queries by hand** (automated: `tst_base_query_m80`, `tst_base_access_sql`):
the donors-by-year crosstab is Ada {2025: empty, 2026: 35.00}, Alan {—,
1.00}, Grace {50.00, 123.45} in minor units, with a row summary of 173.45
for Grace, Count leaving empty cells empty, fixed headings 2026 and 2024 in
that order, criteria on the heading before the pivot, and headings following
`[From]` (2025 and 2026 without a value, 2026 with 1/1/2026); the make-table
query copies 3 gifts of at least 25.00 (198.45 in all) into a table typed
Text / Currency / Date, is undone and redone as one step, replaces its table
after a backup (1 gift of at least 100.00) and refuses to replace a table
it reads, a system table or one with dependants; declared parameters come
first and keep their types; Top 40 % of 5 is 2, 50 % is 3. Access SQL:
exact texts for a join with criteria and sort, a totals query with HAVING
and a PARAMETERS / TOP PERCENT query; select (Or rows), totals (WHERE and
HAVING), crosstab with fixed headings, update, delete, append, make-table
and a DISTINCT parameter query print and parse back to the same SQL or the
same records; hand-written `SELECT *` with Like and DESC, PARAMETERS,
TRANSFORM, a LEFT JOIN written right-first, an OR across fields and an
UPDATE become designs that run; UNION, a two-field join, INSERT … VALUES,
two statements, a missing table, an Or inside an And and DROP are refused
with reasons.

**Macros, form controls, reports, labels, XML** (automated:
`tst_base_macro_report`): a macro opening Donor where `[city] = "Portland"`
passes; a bad where condition, a wrong choice, a missing report, an empty
required argument and an unknown action give five numbered problems; a
macro is kept with unknown members and may not run itself; where conditions
`[name] Like "A*"` → {1, 3}, `[email] Is Null Or [name] = "Alan"` → {2, 3},
`[amount] > 20` on money → {1, 3} (20 = 2000 minor units), a quote-laden
value matches nothing, an unknown field, a total and a missing table are
refused; subform choices come from relationships, and a duplicate id, a
missing form, a missing macro and a wrong link field are four problems. The
two-level report (donor, then method; newest first) over six gifts:
group headers in order, Card 30.30, Check 0.01, Ada 30.31 with an average
of 10.10 (3031 / 3 rounded), three values and the latest date, Cash "—"
(only an empty amount), Grace's average 100.00, the report total 163.64 and
the lowest 0.01, page breaks only on the outer level, a summary with the
case-blind `card` filter totalling 130.30, a sum over text refused; the
toolkit's report map reads into the spec (columns, labels, groups, sort,
filter, A4 landscape, the page footer off), and a parameter query's source
asks for its prompts. Labels: 5160 has 30 to a sheet, two labels skipped
put the first at (409.5, 36) pt and the next at (13.5, 108), the 31st on
sheet 2, three copies of five make 15; two contacts sorted Z → A give
Grace's four lines and Ada's three (her empty second street closed up), a
lookup line prints the donor's name, an unknown field is refused. XML: two
records with `first_x0020_gift`, money as 25.00 and 1.99, 1/0, escaped text,
base64 bytes, a Null left out; the schema has currency, AutoNumber, a 64-bit
number as double and the primary key, and both files parse.

**Through the service and the window** (automated: `tst_qindabase_m80`,
`tst_qindabase_ui_m80`): Totals by Donor's Access SQL round-trips; the
starter's crosstab shows four methods and Check's 2026 cell to the cent; a
make-table query's plan counts the gifts of at least 500.00 and its run is
one undo step; Test Validation Rules finds the record another tool wrote
around a dropped trigger; the datasheet refuses 0.00 with the rule's text
and stores `(503) 555-0142` through the mask; macros save, undo and refuse
a loop; ApplyFilter narrows a datasheet to Salem's donors and clears; the
Donation Entry lookups are combo boxes, a list box and a button save as one
undo step and a subform to a missing table is refused; a subform's
datasheet shows donor 1's gifts without its link column and adds one; the
engine-built report has 120 records, one group per donor and the exact sum
in its footer; the labels make 2 sheets (30 + 10) sorted by name on
612 × 792 pt paper; the Label Wizard previews 6 labels; a query-sourced
label report asks for its 2 parameters; the XML export holds 40 records. In
the window at 1280 and 520 px: the crosstab grid, the Access SQL view
(edited text back into the grid, UNION refused with Keep as SQLite SQL, run
as SQLite), Query Parameters, a make-table plan applied; validation and mask
fields with Test Validation Rules and a record rule's trigger in the plan;
the Macro Design tab, adding and deleting actions, Open on a macro landing
on Donation Entry's new record; the Donor form's subform and button, the
lookup combo saved at once, the button's macro, Add Button; Group, Sort and
Total with a second level and the PDF; the label sheets and their PDF, the
Label Wizard making a new label report. Every QindaBase command's icon and
the icons the new views name exist in QindaTK.

**UI gates**: the structural fixtures `qindabase_{1280,520}.txt` were
regenerated deliberately (`QQO_UPDATE_FIXTURES=1`; the diff is the Macros
section with New Donation, the crosstab query and the label report in the
navigation pane, the macro designer, the validation and mask fields, the
table properties card, the query header and SQL pane as their own types,
the form filter chip, lookups and controls, the Group, Sort and Total
panel, the label pages and the record bar's field info); the ribbon gate
(every menu command on the ribbon, every layout icon real, every tab —
Table Design, Query Design, Form & Report and Macro Design forced on —
inside the ribbon at 1280 and 520 px) and the panel export's validator pass
with the 15 new commands (71 `base…Action` ids, each in the tree once).
Grabs looked at (`QQO_GRAB_DIR`): `qindabase_crosstab_{1280,520}`,
`qindabase_accesssql_{1280,520}`, `qindabase_sqlrefused_1280`,
`qindabase_queryparameters_1280`, `qindabase_maketable_1280`,
`qindabase_validation_{1280,520}`, `qindabase_macro_{1280,520}`,
`qindabase_formcontrols_{1280,520}`, `qindabase_formlookups_{1280,520}`,
`qindabase_formbuttondialog_1280`, `qindabase_reportgroups_{1280,520}`,
`qindabase_reportgroups2_1280`, `qindabase_labels_{1280,520}`,
`qindabase_labelwizard_1280`, and the PDFs `qindabase_report.pdf` (16
Letter pages, two group levels, "Page n of N") and `qindabase_labels.pdf`
(two 5160 sheets). Known noise: QindaTK's FormDesigner logs a binding loop
on its Redo button's `enabled` when a window switches from one form's
design document to another's (15 lines in `tst_qindabase_ui_m80`); the
forms work.

**On the desktop (manual, the owner):** create a database from Donors &
Donations; in Table Design give a field a validation rule and an input mask
and type a bad value and a phone number in the datasheet; open Donations by
Method and Year, then its SQL view, and run it; make a crosstab and a
make-table query of your own (undo the table); open the Donor form — the
Donations subform, the combo boxes on Donation Entry, the New donation
button; run the New Donation macro from the navigation pane; open
Donations by Donor, add a group level in Group, Sort and Total, export the
PDF; print Donor Mailing Labels on a sheet of Avery 5160 (or plain paper
held against one) and check the alignment; Export as XML a table and import
it in Microsoft Access (External Data ▸ XML File) — the types, the key and
the records come across.

## M78 Calc gates (D-087)

After merging (lead): the full suite on qinda 267/267 at 3e00dd4; the
owner's 27 workbooks (laptop, XSD-validated): 0 failed, 0 cells or
formula texts changed, 0 schema-invalid; 216 sheets with their own print
settings, none changed by the round trip; 185 conditional-format rules
and 168 validations all modelled, none kept-as-written, none lost (the
earlier "skipped unmappable rule(s)" warnings are gone).

Qualified on qinda (branch `m78-calc-whatif`, merged with
`m60-office-formats` a994c60) with `QQO_OOXML_SCHEMA_DIR=~/scratch/qqo/ecma-xsd`
and xmllint, as a targeted build (calc_engine, calc_io, office_ooxml,
QindaCalc and their tests, and the calc_io consumers; qinda's disk is
shared): **64/64 CTest targets passed, 352.88 s** (`ctest --preset dev -R
"calc|tst_pptx_charts|tst_books_io_reports|tst_books_io_orders|tst_plan_output|tst_qindabase_interchange"`).
QtTest counts (init/cleanup included):

- calc_engine — `tst_calc_parser` 57, `_functions` 6, `_recalc` 12,
  `_numfmt` 7, `_csv` 8, `_structure` 18, `_rules` 13, `_spill` 11,
  `_features` 10, `_tables` 13, `_arrays` 12, `_pivot` 25, `_pivot_values`
  18, `_pivot_edit` 10, **`_datatools` 17, `_flashfill` 16, `_whatif` 12,
  `_datatables` 9, `_pagelayout` 20, `_condformat` 15, `_validation` 5**:
  314 passed.
- calc_io — `tst_calc_io` 9, `_styles` 6, `_rules` 7, `_charts` 5, `_tables`
  4, `_view` 4, `_images` 5, `_excel` 10, `_package` 9, `_links` 4,
  `_outline` 3, `_protect` 3, `_carry` 7, `_carry_sheet` 6, `_arrays` 5,
  `_structured` 6, `_chartsheets` 5, `_corpus` 2 (1 skipped without a
  corpus), `_libre` 7, `_pivot` 12, **`_print` 9, `_whatif` 6, `_kept` 9**:
  143 passed.
- QindaCalc — `tst_calc_window` 12 (1 skipped), `_sample` 3 (8 skipped
  without `QQO_SAMPLE_XLSX`), `_ui` 16, `_rules_ui` 6, `_menu_export` 3,
  `_tools` 4, `_agent` 5, `_features_ui` 7, `_tables_ui` 6, `_pivot_ui` 8,
  **`_whatif_ui` 6, `_print_ui` 7, `_datatools_ui` 8, `_condformat_ui` 6**,
  and `calc_agent_process`: 97 passed.
- Consumers of calc_io — `tst_pptx_charts` 7, `tst_books_io_reports` 11,
  `tst_books_io_orders` 5, `tst_plan_output` 9, `tst_qindabase_interchange`
  6: 38 passed.

The gates, per item (packages are built by hand the way Excel 365 writes
them; every saved package validates against the Transitional XSDs):

- **No rule lost** (`tst_calc_io_kept`, `tst_calc_condformat`,
  `tst_calc_validation`, `tst_calc_io_rules`): a workbook with what the
  model cannot hold (a custom icon per threshold, an x14 rule with a
  cross-sheet formula, a `pivot="1"` block, an unparsable formula) saves
  those `<conditionalFormatting>` blocks, the x14
  `x14:conditionalFormattings` and their dxfs byte for byte, also after an
  edit elsewhere; kept rules follow an inserted row; priorities are kept
  while they describe the rules and renumbered when they do not; changed
  formats get new dxfs after the source's table; Excel's data-bar twin
  (2007 rule + x14 extension by {GUID}) round-trips as one bar; every
  modelled kind (cellIs with numbers, text and cells, the text rules,
  blanks, errors, Top 10 / bottom / percent, above/below average with
  standard deviations, duplicates, uniques, dates occurring, formulas,
  two- and three-colour scales, data bars, icon sets) and every validation
  type, operator and alert (x14 included) round-trips equal. The engine
  evaluates each kind against hand-worked values (over the whole sqref,
  formulas anchored at its first range), precedence and Stop If True
  across kinds, rule formulas through structural edits.
- **Printing** (`tst_calc_pagelayout`, `tst_calc_io_print`,
  `tst_calc_print_ui`): the pagination against hand-worked pages — paper
  and margins, rows and columns cut, Adjust to, Fit to (the largest whole
  percent), manual breaks (ignored under Fit to), print titles repeated,
  hidden rows, headings, page order and first page number, several print
  areas; Excel's Breaks commands; print settings through structural edits;
  the header and footer codes (&P &N &D &T &F &Z &A, fonts, sizes,
  colours; first / odd / even) parsed, filled in and written back, and
  Excel's ready-made list. Every print setting round-trips (`pageSetup`,
  `pageMargins`, `printOptions`, `headerFooter`, `rowBreaks` / `colBreaks`,
  sheetPr `fitToPage`, `_xlnm.Print_Area` / `_xlnm.Print_Titles`), defaults
  write nothing, custom sheet views keep their own settings, a dynamic
  print area is kept, the printer settings part travels alone, header
  pictures travel with their VML.
- **LibreOffice prints a written sheet** (`tst_calc_io_print`
  `libreOfficePrintsTitlesAndFitToWidth`, headless 25.2 to PDF): a 20-column,
  120-row sheet with print titles (row 1) and Fit to 1 page wide comes out
  as 2 Letter pages, all 20 columns on each, the title row repeated on
  page 2 — looked at. QindaCalc's own Export PDF with the same settings
  (`tst_calc_print_ui` `exportPdfHonoursPageSetup`, read back with
  Poppler) was looked at too: the header "Sheet1" / "Quarterly", "Page 1 of
  3" footers, headings, row 1 repeated, Normal margins.
- **What-if** (`tst_calc_whatif`, `tst_calc_datatables`,
  `tst_calc_io_whatif`, `tst_calc_whatif_ui`): Goal Seek on a linear and a
  nonlinear model, no solution (the closest value kept and said), Excel's
  refusals, the formatting kept; scenarios (Excel's problems with inputs,
  Show entering values, the summary giving every cell back, the report's
  layout and widths, structural edits); one-variable column and row tables
  and a two-variable table recalculated with every change, the input
  cell's own formula kept, structural edits, a 20 × 20 table timed; Excel's
  `<scenarios>` and `t="dataTable"` tables read, saved and made here, and
  LibreOffice reopening the written tables with our values. Through the
  window: Goal Seek and its status (OK keeps one undo step, Cancel puts
  the workbook back), the Scenario Manager (add, edit, show, delete,
  summary), Data Table following its formula.
- **Data tools** (`tst_calc_datatools`, `tst_calc_flashfill`,
  `tst_calc_datatools_ui`): Text to Columns (delimited with empty fields,
  qualifiers, consecutive delimiters; fixed width with guessed breaks;
  column formats and skip; the Advanced separators; destination and empty
  lines; the overwrite question), Remove Duplicates (chosen columns,
  Excel's refusals, whole columns meaning their data, the header guess,
  the report), Flash Fill (names, joins, case, digits, initials, e-mail
  parts, first letters, what it inferred, an ambiguity settled by one more
  example or refused, what it cannot infer said plainly; a title row read
  as headers; Excel's current region), Consolidate by position and by
  labels, Circle Invalid Data.
- **Conditional formatting and validation through the window**
  (`tst_calc_condformat_ui`, `tst_calc_rules_ui`): the gallery commands
  painting a bar, a colour and an icon; New Formatting Rule for every kind;
  the Rules Manager (move and delete, one undo step each); Clear Rules; a
  Warning validation's question (No takes the value back); the recovery
  payload carrying every new field.
- **Ribbon and menus**: the ribbon gate (`tst_calc_ui`: every menu command
  on the ribbon, every icon known, every item of every tab inside the
  ribbon at 1280 and 520 px, the Page Layout tab included) and the menu
  export (`tst_calc_menu_export`: every exported id resolves, the 43 new
  ids among them; the Page Layout menu). Page Setup, Page Break Preview,
  Goal Seek, the Scenario Manager, Data Table, Text to Columns, Remove
  Duplicates, Consolidate, New Formatting Rule and the Rules Manager were
  also opened at 520 px.
- **Fixtures** regenerated deliberately (`QQO_UPDATE_FIXTURES=1`): at 1280
  and 520 the only changes are the Page Layout tab button and Home ▸ Styles
  (the Conditional Formatting menu button). **Grabs** looked at: the Page
  Layout tab and Page Break Preview at 1280 and 520, the four Page Setup
  tabs (Header/Footer at 520 too), Goal Seek (and at 520) and its status,
  the Scenario Manager (and at 520), Add Scenario, the Scenario Summary
  sheet, Data Table, the conditional-format gallery painted, New
  Formatting Rule at 1280 and 520, the Rules Manager at 1280 and 520, Text
  to Columns at 1280 and 520, Remove Duplicates, Consolidate (and at 520),
  circled invalid data, Data Validation and its Warning question. The
  looking found and fixed: the Margins tab reading 0.00 (a Qt 6.11
  delegate-lookup quirk, AGENT-GUARD in `PageSetupMarginsTab.qml`), the
  rule dialog's panels not seeing their dialog, clipped labels, the
  Header/Footer lists not showing the chosen entry, the summary's narrow
  columns.
- **Real-workbook gate** (`tst_calc_io_corpus`, which now also counts
  modelled and kept rules, print settings, and fails when a workbook loses
  a rule): over the 482 Excel-written workbooks vendored with QXlsx
  (`data03.xlsx` left out, D-078): 482 read, 0 failed, 482 written and
  re-read, 0 cells or formula texts changed, 271 charts and 48 pictures
  kept, 0 schema-invalid, slowest round trip 237 ms (151 s in all); 47
  sheets with print settings of their own, none changed by the round trip;
  6 validations modelled and 0 kept, no conditional formats in them, 0
  workbooks lost a rule or saw one change kind; the one carried-part
  difference is `IssueTest/test.xlsx`'s empty relationships part, as
  before (M69). The owner's workbooks are the lead's run on the laptop.
- Not verified: Microsoft Excel itself (none here).
- **Desktop check (owner):** in QindaCalc on the desktop, open one of your
  workbooks with conditional formatting: no "skipped rule" warning, the
  bars, scales and icons drawn, Home ▸ Conditional Formatting ▸ Manage
  Rules lists them (and any kept ones, read-only, with why). On a long
  list, Page Layout ▸ Print Titles (rows to repeat) and Scale to Fit ▸
  Width: 1 page, then File ▸ Export PDF: every page carries the title rows
  and the full width. Run Data ▸ What-If Analysis ▸ Goal Seek on a formula.
  Save and open the file in Excel: no repair prompt; File ▸ Print shows
  the same titles, scaling, margins, header and footer; the rules and
  validations are Excel's own, with the kept ones unchanged; the Goal Seek
  result is there. Check the dialogs in dark and light themes.

## M77 Write mailings gates (D-086)

After merging (lead): the full suite on qinda 253/253 at a994c60; the
owner's 590 `.docx` read and round-trip with 0 failures, 0 text/table/
picture changes and 0 schema-invalid packages; page counts against Word
unchanged for all 567 Word-paginated documents (anchored pictures now
float without moving any page).

On qinda (branch `m77-write-mailings`, merged with `m60-office-formats`
4399244, then a57c0ee — M79 changes nothing these targets build, and the
build after it compiled nothing; only office_ooxml, office_docx,
calc_engine and calc_io (workbook recipients), QindaWrite, their tests and
`tst_note_word` built; `QQO_OOXML_SCHEMA_DIR` set, so every package a test
writes is validated against the ECMA-376 Transitional schemas):
`ctest -R "tst_write_|tst_docx_|tst_ooxml|tst_note_word"` **39/39 targets**
— the 31 after M73, M75's `tst_ooxml_entries`, and `tst_docx_mailmerge`,
`tst_docx_envelopes`, `tst_docx_notes`, `tst_docx_floats`,
`tst_write_mailings`, `tst_write_endnotes`, `tst_write_wrap`. QtTest
functions (init/cleanup included): **303 passed, 3 skipped, 0 failed** (the
skips: the corpus without `QQO_DOCX_CORPUS`, two opt-in renders).

**office_docx** (hand-built packages only). `tst_docx_mailmerge` 11/11 —
CSV as Word reads a text data source (comma, tab, semicolon with a BOM,
Latin-1, quoted fields with commas, quotes and line breaks) and written
back quoted where needed; filters with Word's And / Or, three sort keys
(numbers as numbers), Find Duplicates, the query Word writes for them and
read back; the fields as Word evaluates them (MERGEFIELD switches, Address
Block with the country rule and Address 2 joined, Greeting Line with the
no-name greeting, IF with nested fields, SKIPIF, NEXT, NEXTIF, MERGEREC,
MERGESEQ) and the labels a main document shows; a merge copy per record in
its own section (text beside an empty field kept, a line holding only it
removed, no field left), a directory with no section breaks, one copy for
Preview Results; labels running three records across one 5160 sheet (the
rest blank); `w:mailMerge` written as Word writes it (`formLetters`,
`textFile`, the SELECT with WHERE / ORDER BY, the external `file:///`
relationship, `w:odso` field map, QindaWrite's docVars) and gone again for
an ordinary document; Word's own `w:mailMerge` over a workbook kept child
for child; Word's complex fields (IF with a nested field, SKIPIF and NEXT
without a result, an Address Block format with line breaks) read and
written back; LibreOffice renders the merged letter (a page per record).
`tst_docx_envelopes` 8/8 — an envelope as a document (Size 10: the page
is the envelope, landscape, Envelope Address / Envelope Return with Word's
style names) and a DL envelope as the first section before a letter (its
own `w:pgSz` and paper code, the letter's page kept after a page-setup
change); a 5160 sheet as Word's
fixed-layout table (`w:gridCol` 3780 / 180, ten `w:trHeight` 1440 exact
rows that cannot split, nil borders, the sheet's margins with none at the
bottom, no paragraph before the table) read back; **the rows as tall as
the pitch on screen** (every row 1 in apart, the first label centred like
the others although it carries the row's pad, one page; padded again when
the first label grows to three lines); every product fitting its paper
with Avery's figures (5160 thirty at 2 5/8 in, L7163 fourteen at 99.1 mm);
LibreOffice renders a 5163 sheet. `tst_docx_notes` 7/7 — endnotes read as
marks i, ii, iii with their texts; an untouched `endnotes.xml` copied byte
for byte; an edited or added note rewriting the part with each unchanged
note's own markup; the Footnote and Endnote options in settings.xml and
the closing section, read back; new endnotes in a new document.
`tst_docx_floats` 8/8 — `wp:anchor` read as Square, Tight, Top and Bottom
(Qt floats the text flows around) and Behind Text (drawn where its position
puts it); untouched anchors written back as Word wrote them; each wrap
written as Word writes it, schema-valid and read back equal; a moved
picture changing only its position; In Line ↔ Square; LibreOffice renders
the anchored pictures.

**QindaWrite, through the real window.** `tst_write_mailings` 11/11 —
Letters from a CSV (Select Recipients, the twenty Insert Merge Field slots
named after the columns, Address Block, Greeting Line, a field; one undo
step per field), Preview Results (first record, Next, Last, Find Recipient,
First; the body keeps its fields), Finish & Merge ▸ Edit Individual
Documents (3 records, a section each, the values in place, no «), records 2
to 3, Merge to PDF; from an Excel workbook (Hello Edsger, balance 100;
Hello Barbara, balance 200; a two-sheet workbook asking which sheet);
**SKIPIF drops a record** (London's Ada skipped, "To Grace in Virginia"
from the IF, 2 copies); Edit Recipient List (a recipient left out, a
filter, a sort, Find Duplicates); E-mail Messages handed to a fake
QindaMail one recipient at a time (`mailto:` with subject and body, a
recipient without an address left out, the merged document attached with
`--attach`); QindaMail's People as recipients (a contact group's card and raw address, a category, Address Line 2);
Check for Errors; the merge saved as `w:mailMerge` and reopened as a merge
document with its recipients; Envelopes ▸ Add to Document (DL, one undo
step for the text and the paper), Labels ▸ New Document (a full 5160 sheet,
a single L7163 label at row 2, column 2), Start Mail Merge ▸ Labels («Next
Record» before 29 labels, **one page**), Update Labels (one page), the
merged sheet one page. `tst_write_endnotes` 6/6 — Insert Endnote
(Ctrl+Alt+D) asks for the note and marks it i; a note before it renumbers
both; **typing after a mark is text** (the mark stays "i"; Undo takes the
typing alone); editing and removing a note are undo steps; options (A B C
from 3) and their undo; Convert (to endnotes, back, swap); saved
`endnotes.xml` and reopened; thirty three-line notes after the body running
onto a second page. `tst_write_wrap` 7/7 — each Wrap Text style one undo
step, the picture staying where it was and selected, the text beside it,
**no gap left where an earlier float box was** (after Undo, and after an
offset change the text starts at offset + picture + distance); alignment
right at the column's edge, Fix Position on Page keeping its place;
dragging to place (one step; an inline picture is not dragged); saved as
`wp:anchor` with `wp:wrapTight` and read back. `tst_write_ui` 19/19: the
ribbon gate at 1400 and 520 px (the Mailings and References tabs and the
Picture Format contextual tab: every menu command reachable, every icon
known, every item inside the ribbon); the fixtures regenerated on purpose
(`QQO_UPDATE_FIXTURES=1`, 494 → 496 rows each: `ribbonTab_mailings` and
`ribbonTab_references`). `tst_write_menu_export` 3/3 (the Mailings menu
between Review and Tools; every new id resolves in the ActionModel). The
rest unchanged and green: `tst_write_control` 8/8, `tst_write_view` 9/9,
`tst_write_typography` 7/7, `tst_write_review` 13/13, `tst_write_formats`
6/6, `tst_write_probe_pagination` 7/7, `tst_write_tools` 3/3,
`tst_write_docx` 7/7 (2 opt-in skips), `tst_write_pagination` 8/8,
`tst_write_story` 6/6, `tst_write_picture` 5/5, `tst_write_comments` 3/3,
`tst_write_tables` 7/7, `tst_write_formatting` 8/8, `tst_write_controls`
3/3, `tst_write_lists` 8/8, `tst_write_styles` 9/9, `tst_docx_read` 15/15,
`tst_docx_write` 6/6, `tst_docx_restyle` 3/3, `tst_docx_comments` 8/8,
`tst_docx_tables` 8/8, `tst_docx_paragraphs` 8/8, `tst_docx_controls` 7/7,
`tst_docx_lists` 9/9, `tst_docx_styles` 9/9, `tst_docx_corpus` 2/2 (1
skip), `tst_ooxml` 24/24, `tst_ooxml_entries` 4/4, `tst_note_word` 3/3.

**Looked at** (`QQO_GRAB_DIR`, 1280 and 520 px): the Mailings tab (Create,
Start Mail Merge, Write & Insert Fields, Preview Results with the record
box, Finish & Merge; at 520 the groups wrap with every button); a letter
with «AddressBlock», «GreetingLine» and «City» (no spelling squiggles under
fields) and its Preview Results (Ada Lovelace's address, "Dear Lovelace,",
"Your town: London"); Mail Merge Recipients (check boxes, columns, the
buttons wrapping at 520); Insert Address Block with its preview; Envelopes
and Labels (the single-label row and column wrapping together at 520); the
label sheet Start Mail Merge ▸ Labels leaves (thirty labels in rows 1 in
apart, «Next Record» centred in each, one page, the caret in the first
label); a page ending in thirty endnotes under a short rule, numbered i to
xxx, a second page; a Square-wrapped picture 0.42 in into the column with
the text beside it, the Picture Format tab, and Position and Wrapping
(Word's two distance columns). LibreOffice's PDFs: the merged letters (3
pages, the address block and greeting per record), a 5163 sheet (ten labels
on their grid), the anchored pictures (behind, square, top and bottom,
tight). Fixed on the way: the label rows had been padded inside the edit
block that made them, from layouts Qt had not made yet (rows 1.15 in, two
pages); a replaced floating picture left its old box in Qt's float list
(the text kept clear of an empty gap); text typed after a note mark took
the mark's identity and was eaten by the next renumbering.

On the desktop (owner, Microsoft Word): in QindaWrite, Start Mail Merge ▸
Letters, Select Recipients ▸ Use an Existing List on a spreadsheet
(`.xlsx`), Address Block, Greeting Line and a field; Preview Results, then
Finish & Merge ▸ Edit Individual Documents and print one letter; save the
main document. Start Mail Merge ▸ Labels on Avery 5160 with the same list,
Address Block in the first label, Update Labels, Finish & Merge ▸ Print
Documents onto a label sheet — the addresses inside the labels. Open the
main documents in Word: Word asks "Opening this document will run the
following SQL command: SELECT * FROM … Data from your database will be
placed in the document. Do you want to continue?"; Yes asks for the data
source when the path is a Linux one (point it at the same file), and
Mailings ▸ Preview Results shows the same records; the merged letters and
the label sheet open without a repair prompt.

## M79 Plan gates (D-088)

Qualified on qinda (branch `m79-plan-project`, merged with
`m60-office-formats` 4399244) as a targeted build — plan_engine,
plan_output, the QindaPlan app and their tests only (qinda's disk is
shared): **17/17 CTest targets passed, 40.0 s** (`ctest --preset dev -R
"plan"`). QtTest counts (functions incl.
init/cleanup and data rows), none skipped; **new** binaries in bold:

- plan_engine — `tst_plan_calendar` 8, `tst_plan_schedule` 15,
  `tst_plan_edit` 9, `tst_plan_file` 8, `tst_plan_resources` 9,
  `tst_plan_mspdi` 6, `tst_plan_mspdi_keep` 6, **`tst_plan_critical` 7,
  `tst_plan_leveling` 11, `tst_plan_views` 9, `tst_plan_mspdi_m79` 12**.
- plan_output — `tst_plan_output` 9.
- QindaPlan — `tst_qindaplan_service` 11, `tst_qindaplan_menu_export` 4,
  `tst_qindaplan_ui` 8, **`tst_qindaplan_tracking` 11,
  `tst_qindaplan_views` 9**: 152 QtTest functions in all (100 plan_engine,
  9 plan_output, 43 QindaPlan), 0 failed.

The fixtures are hand-built Project-shaped files
(`tests/plan_engine/data/project_m79_sample.xml`: a critical slack limit,
baselines 0, 3 and 10 with Project's Interim / EstimatedDuration / BCWS /
BCWP, the summary task's and the assignments' baselines, leveling delays in
elapsed and working days with the pre-leveled dates, a cost resource) and
the seeded gala; no owner file was opened. Two older fixtures changed with
the semantics, deliberately: the 2016 sample's weekly "Monday stand-up"
(Mondays 09–17) is now scheduled, so Proofing starts Monday 09:00; the M63
keep sample's "Monday review" was moved after its tasks so the dates it was
written with still hold. Existing expectations changed by design: baseline
11 does not exist (10 does), six reports, baselines 4 and 5 modelled
instead of reported.

**Scheduling by hand** (automated: `tst_plan_critical`, `tst_plan_calendar`):

- `linkTypesWithLagAndSlack` — A 4d; B SS+1d → Tue; C FF+1d → Fri; D SF+3d
  → Tue–Wed; A and C critical, B 3 days of total and free slack, D 2.
- `deadlineIsALateFinish` — a Thursday deadline on B (finishing Friday)
  leaves its dates and gives B and its driver A −1 day of slack, critical;
  a later deadline changes nothing; a summary's deadline bounds its subtask.
- `criticalSlackLimit` (3 days of slack: critical at a limit of 3, not 2),
  `multipleCriticalPaths` (the chain ending Wednesday becomes critical).
- `levelingDelayElapsedAndWorking` — 36 elapsed hours from Thu 08:00 land
  on Monday; 1.5 working days on Friday 13:00; a predecessor one day longer
  moves the delayed task one day; a Must Start On task ignores its delay.
- `recurringExceptionsAndWorkWeeks` — every second week on Mondays and
  Fridays (7-day blocks from the first day), 25 December yearly, the fourth
  Thursday of November, "day 31" in April (its last day), the last Friday,
  every third day 10–14 (a Sunday too), a dated half day beating a
  recurrence, summer Fridays off and Monday 07–15 in a work week, a
  resource calendar inheriting the holidays, three days from Wed 23 Dec
  ending Mon 28 Dec 17:00.

**Leveling** (automated: `tst_plan_leveling`): Standard delays the task with
slack by 3 edays (Thursday start, pre-leveled Mon–Tue recorded); ID Only
and Priority, Standard delay the higher ID / lower priority past its slack
(B Wed–Fri, the finish moves to Tue 10 Mar); priority 1000 never moves;
"within slack only" leaves Mon 2 and Tue 3 unresolved; a range after the
clash levels nothing; Level Selection moves only the selected task;
Clear Leveling of one task keeps the other's delay; a new predecessor moves
a delayed task by as much (the delay is relative); delays as text
(`2 edays`, `1.50 edays`, `6 ehrs`, working `2d`).

**Views, reports, baselines** (automated: `tst_plan_views`): the eleven
filters with and without related summary rows on a hand-built plan
(critical, completed, incomplete, milestones, summary, deadlines, using
Ana, a date range, late as of Wed 4 Mar, slipping against baseline 0);
sorts by finish, priority and cost keeping the outline; the Network
Diagram's columns, rows, box positions, size, links only through gaps (no
inner point inside a box) and the summary column; Task Usage by day and
week; Cost and Work Overview (actual $600 of $1,600, 38 %; work variance
+4 h after a slip); cost resources (`Airfare[$450]`, no work, re-typed
names keep the amount, `.qplan` round trip); Baseline 7 for one task with
its assignment's work and cost, variance and clear.

**Microsoft Project XML** (automated: `tst_plan_mspdi_m79`, and the M63
`tst_plan_mspdi`, `tst_plan_mspdi_keep` still green): the fixture reads as
written (delays, pre-leveled dates, baselines 0/3/10, assignment baselines,
the cost resource's $650); every one of its 9 Baseline elements is in the
export as written and re-reading the export writes it byte for byte; a
baseline set here is written from the model (no Interim), one cleared here
is gone, the summary task's untouched baseline stays the file's and the
changed one is rolled up (48 h, $3,050); `LevelingDelay` 28800/format 8,
4800/format 7 and 0/format 8 go back as read, a delay QindaPlan sets is
format 8 and Project's start is reproduced on re-reading; the critical
options both ways; Project's recurrence codes (yearly by day and position,
weekly with DaysOfWeek 34 = Monday and Friday, the last Friday, counted
occurrences, every N days; MonthItem "weekday" refused); a `.qplan` keeps
it all, and an M63–M78 `.qplan` has its kept baseline 4, kept
`CriticalSlackLimit` and kept leveling delay adopted (each written once)
and its leveling floor turned into the equivalent delay. **Schema:** no
MSPDI XSD ships through Portage (MPXJ is in ::guru only as a JPype wheel),
so `writtenShapeFollowsTheSchema` checks every Task and Assignment child
against Project's own order (`mspdi_order.cpp`), every Baseline's children
against the schema's TaskBaseline / AssignmentBaseline sequences, and the
spelling of the values QindaPlan writes (xs:dateTime, xs:duration,
integers); LibreOffice cannot open MSPDI.

**Printed output** (automated: `tst_plan_output`): the Tracking style (done
part solid, baselines, slack bars, a missed deadline) and the Leveling
style (pre-leveled bars and the delay line) paint what they promise, on as
many pages as the plain Gantt; the Network Diagram's PDF has the page count
its layout promises, critical boxes in red, a phases-only diagram on one
page. Pages break between columns and rows of boxes.

**Through the host and the window** (automated: `tst_qindaplan_tracking`,
`tst_qindaplan_views`): the Milestones filter leaves the same 10 rows in the
Gantt model, the sheet (+ the blank row) and the Network Diagram and 6
calendar events; Using Resource… asks first and keeps the check on the
current filter until applied; sort by finish keeps subtasks under their
summary; the Tracking Gantt opens on the Tracking table with % complete
after the bars and baseline bars, Baseline 1 shown once set; the Leveling
Gantt on the Delay table with the pre-leveled bars of the delayed tasks;
each view keeps its table; Slack writes "+… slack" after non-critical bars;
Baseline 10 set (40 tasks), cleared for one (39), and read back from the
saved XML; Mark on Track and Update Tasks are one undo step each (50 %,
then 2 days remaining → 3 days, 33 %, 1 day actual), a refused Update
Tasks changes nothing; leveling options undoable; a range after the clash
refused; Level Selection delays Rent AV equipment past Plan menu with
caterer, saved with `LevelingDelayFormat` 8 and `PreLeveledStart`, and
reopened at the same start; a click on a Network Diagram box selects its
task and a double click opens Task Information (1280 and 520 px); Task
Usage lists 40 tasks + their work assignments; Add Cost Resource and a
$1,200 assignment; PDFs of the Network Diagram and the Tracking Gantt.

**UI gates**: the structural fixtures `qindaplan_{1280,520}.txt` were
regenerated deliberately (`QQO_UPDATE_FIXTURES=1`; the diff is the four new
rail entries, the hidden Network Diagram and Task Usage views, the report
picker as a ComboBox and Task ▸ Mark on Track); the ribbon gate (every menu
command on the ribbon, every icon real, every tab — Gantt Chart Format
forced on — inside the ribbon at 1320 and 520 px) and the panel export's
validator pass with the 44 new commands. Grabs looked at (`QQO_GRAB_DIR`):
`qindaplan_tracking_{1280,520}`, `qindaplan_critical_{1280,520}` (the
Critical filter scrolled to the gala's critical chain),
`qindaplan_leveling_{1280,520}` (Rent AV equipment "2 edays" over its
pre-leveled bar), `qindaplan_network_{1280,520}` and
`…_network_selected_…`, `qindaplan_task_usage_{1280,520}`,
`qindaplan_report_{cost,work}_{1280,520}`, the dialogs
(`qindaplan_leveling_options`, `qindaplan_update_tasks`,
`qindaplan_filter_resource`, `qindaplan_set_baseline`,
`qindaplan_project_info`), the ribbon tabs, and the PDFs the views print
rendered with `pdftoppm` (`qindaplan_tracking_pdf`, `qindaplan_leveling_pdf`,
`qindaplan_network_pdf`) and plan_output's pages (`gantt_tracking_page1`,
`gantt_leveling_page1`, `network_page1`).

**On the desktop (manual, the owner):** in Microsoft Project, save a plan
of yours as XML (File ▸ Save As ▸ XML Format) — ideally one with a yearly
holiday and a cost resource; open it in QindaPlan and check a few dates
against Project's; Project ▸ Set Baseline ▸ Baseline 1 for the whole
project; Resource ▸ Level All; open View ▸ Leveling Gantt and the Network
Diagram and print the diagram to PDF; save as XML and open it in Project —
Baseline 1 is there with the dates QindaPlan showed, the leveled tasks keep
their delays (Leveling Gantt in Project), the holiday and the cost
resource's amounts are as they were, and the rest of the file is unchanged.

## M76 Mail gates (D-085)

Qualified on qinda (branch `m76-mail-pst`, merged with `m60-office-formats`
9b2f438) as a targeted build — `office_mail`, `mail_exchange`, the
QindaMail app and their tests only — with `ctest --preset dev -R mail`, run
in two batches because qinda's shared disk was full (the library and
Exchange programs first; then each QindaMail program built, run and its
~110 MB binary deleted): **29/29 CTest targets passed, 530 QtTest
cases, 0 failed, 0 skipped, 108 s of test time** (init/cleanup included;
bold = new or extended in M76); no build warnings in the M76 sources. The
lead qualifies the whole suite after merging.

- office_mail — `tst_mail_accounts` **39**, `tst_mail_autoconfig` 20,
  `tst_mail_oauth` 18, `tst_mail_messages` 13, `tst_mail_contacts` 14,
  `tst_mail_contact_csv` 8, `tst_mail_contact_store` 15,
  **`tst_mail_contact_groups` 9**, `tst_mail_html` 137, `tst_mail_msg` 49,
  **`tst_mail_pst` 30**, **`tst_mail_carddav` 13** (365).
- mail_exchange — `tst_mail_exchange_mapping` 7, `…_ews` 4,
  `…_ews_writes` 5, `…_graph` 4, `…_graph_writes` 5 (25).
- QindaMail — `tst_qindamail_drafts` 33, `tst_qindamail_service` 8,
  `tst_qindamail_accounts` 18, `tst_qindamail_calendar` 8,
  **`tst_qindamail_host` 10**, `tst_qindamail_flow` 6, **`tst_qindamail_ui`
  16**, `tst_qindamail_files` 11, **`tst_qindamail_people` 8**,
  `tst_qindamail_meetings` 5, **`tst_qindamail_pst` 9**,
  **`tst_qindamail_carddav` 8** (140).

What they check:

- **The PST reader** (`tst_mail_pst`; every file is made by
  `tests/office_mail/pst_builder*.h`, written from MS-PST separately from
  the reader): the encoding tables (mpbbI a permutation, mpbbR its inverse,
  mpbbS an involution, rows as MS-PST prints them), CRC-32 against zlib, the
  header, page and block checksums and signatures; Unicode and ANSI files
  with no, permute and cyclic encoding (6 rows); the folder tree; an `.ost`;
  other files refused; mail with plain, HTML and RTF bodies, recipients,
  attachments and an embedded message; contacts (picture, phones,
  addresses), a contact group (one-off and wrapped members), appointments
  (zone, a weekly recurrence with a deleted occurrence, all-day), tasks,
  a sticky note as "other"; a `.msg` contact group; deep trees (2 000 items,
  400 attachments, a 9 MB stream in an XXBLOCK); truncation at every
  structure, a cyclic B-tree, a bad block size, a bad CRC and 300 random
  corruptions all fail with a message, none crashes; 10 000 messages read
  in 1.2 s, a 10.5 MiB file (bound 20 s).
- **Groups** (`tst_mail_contact_groups`): vCard 4.0 and Apple 3.0 groups
  read and written in both versions, members resolved and expanded through
  nested groups (a cycle, a missing member), export/import keeping members,
  validation.
- **CardDAV** (`tst_mail_carddav`, `fake_carddav_server.h` on 127.0.0.1):
  multistatus parsing (a DTD refused), discovery through
  `/.well-known/carddav`, the principal and the home set, an initial sync
  then a quiet one, changes both ways (create, update, delete on each side),
  a conflict seen in the pull and one met by the PUT (412) — the server's
  version kept, ours copied —, a refused deletion coming back, an expired
  sync token starting over, the ctag fallback without `sync-collection`,
  groups travelling as Apple groups, a 401.
- **The app**: `tst_qindamail_pst` — every kind of item through the
  service, a second import replacing the first (and `Archive.pst` beside
  the local Archive folder landing in "Archive (2)"), progress and Cancel,
  corrupt files failing with a summary, 10 000 messages imported in
  45.6 s (bound 180 s), `.msg` contacts, groups, appointments and tasks
  going to their workspace, the import dialog through the window.
  `tst_qindamail_carddav` — a contacts-only account syncing into People and
  pushing a new contact; a 401 retried once with a fresh keyring read; a
  wrong password ending in `needsSignIn` without the password in
  `lastError`; an IMAP account's address book borrowing its password; a
  conflict announced with the copy kept; People ▸ Connect Address Book
  through the real window (Find address books, test, save, sync, a new
  contact saved to the book). `tst_qindamail_people` — a group made in
  People from a suggestion and a typed address, listed as "Group · 2
  member(s)", inside the window at 520 px, expanding in the composer's To
  field. `tst_qindamail_host` — 44 ids with shipped icons, File ▸ Import,
  the panel export through the desktop's validator. `tst_qindamail_ui` —
  the ribbon gate (coverage, icons, the 520 px squeeze) in Mail, Calendar,
  Tasks and People with the new commands; fixtures
  `qindamail_{1280,520}.txt` regenerated (`QQO_UPDATE_FIXTURES=1`) and the
  diff reviewed: the People detail pane now holds the contact card and the
  group editor, the card has "Save to" and "In the address book of …".
- **Grabs reviewed** (`QQO_GRAB_DIR`, offscreen software renderer):
  `qindamail_pst_summary_{1280,520}`, `qindamail_carddav_setup_{1280,520}`,
  `qindamail_people_group_{1280,520}`, `qindamail_composer_group`,
  `qindamail_contact_save_to_520`, and the existing People, composer and
  mail grabs. Found and fixed while looking: the account dialog's CardDAV
  section stayed collapsed (`Tk.FormGroup`'s header writes `collapsed`
  back, which drops a binding), and the People panes' minimum widths pushed
  both editors 20 px past a 520 px window (the list's minimum is now
  0.8 × `panelMinWidth`).
- Not run: a sanitizer build of the reader (one build tree, a full disk).
  No independent PST implementation exists here to compare with (no libpff
  or libpst in Portage); the owner's own file is the check below.

**Manual, on the desktop** (with the owner): import a real `.pst` (File ▸
Import ▸ Outlook Data File) — folder and item counts against Outlook, a few
messages with attachments and an attached message, contacts with pictures,
a contact group, recurring appointments, tasks — then import it again (no
duplicates); open an older ANSI `.pst` and an `.ost` if there are any; open
a contact and an appointment saved from Outlook as `.msg`; make a group in
People and write to it; connect an iCloud, Fastmail or Nextcloud address
book (People ▸ Connect Address Book), change a contact here and on the
phone, then the same contact in both places (a "Sync conflict" copy and the
notice), add a contact with **Save to**, delete one; turn on contacts for a
Gmail account and sign in again (the `carddav` scope).

## M75 Show design, masters, review and media gates (D-084)

Qualified on qinda (branch `m75-show-design`, merged with
`m60-office-formats` fbb59cf) with
`QQO_OOXML_SCHEMA_DIR=~/scratch/qqo/ecma-xsd`, xmllint and LibreOffice
25.2, as a targeted build (office_ooxml, show_model, the QindaShow app and
their tests only; qinda's disk is shared): **22/22 CTest targets passed,
230.85 s** (`ctest --preset dev -R "show|pptx|fodp|ooxml"`). QtTest counts
(init/cleanup included), none skipped — the schema and LibreOffice steps
ran; every QindaShow test runs with `QQO_SHOW_MEDIA=off`, so nothing is
ever played:

- office_ooxml — `tst_ooxml` 24, **`tst_ooxml_entries` 4**.
- show_model — `tst_show_model` 8, `tst_fodp` 7, `tst_pptx_read` 17,
  `tst_pptx_write` 9, `tst_pptx_tables` 10, `tst_pptx_charts` 7,
  `tst_show_effects` 5, **`tst_pptx_design` 13, `tst_pptx_masters` 10,
  `tst_pptx_review` 12, `tst_pptx_media` 9**.
- QindaShow — `tst_qindashow` 12, `tst_show_ui` 19, `tst_show_design` 11,
  `tst_show_menu_export` 3, `tst_show_tools` 3, `tst_show_table` 8,
  `tst_show_chart_notes` 5, **`tst_show_design_tab` 9, `tst_show_review`
  10**: 215 QtTest functions in all (28 office_ooxml, 107 show_model, 80
  QindaShow), 0 failed, 0 skipped.

The fixtures are hand-built PowerPoint-shaped packages
(`tests/show_model/pptx_fixture*.h`, `pptx_fixture_m75.h`: sections, modern
and legacy comments, a video embedded as PowerPoint 2016 does, tiny MP4 and
WAV files that say how long they play); no owner deck was opened.

**Design** (automated: `tst_pptx_design`, `tst_show_design_tab`):

- `themeIsRead`, `reresolutionIsStable` (an unedited deck re-resolved is
  the same deck), `themeColorsFlowToSlides`, `themeFontsFlowToSlides`
  (theme colours change, explicit ones do not; `+mj-lt` titles take the
  new heading font), `wholeThemeWrittenAsPowerPointDoes` (`a:theme
  name="Meadow"`, `a:extraClrSchemeLst`, `thm15:themeFamily`, Office's
  script fonts and panose; read back equal), `themeFromAnotherFile` (a
  `.potx` and a `.thmx`; a missing file fails cleanly),
  `resizeAsksAsPowerPointDoes`, `slideSizeEnsureFit` (0.75 about the
  top-left and centred: a 24 pt run becomes 18 pt, the master's 44 pt
  title 33 pt; a title with no box of its own still inherits the master's,
  scaled; the table grid and a group's box scaled, its child space not), `slideSizeMaximize`, `backgroundsWritten` (a
  gradient on one slide, a picture at 40 % transparency tiled as a
  texture, Apply to All on the master with the slides' own cleared),
  `generatedDeckTakesATheme` (a deck QindaShow made gets a master, theme
  and layouts and keeps its slides).
- Through the window: `themesAndVariantsAreOneUndoStepEach` (Harbor,
  Ember colours, Bookish fonts — the slides' title follows — Flat
  effects: four steps, four undos back), `slideSizeAsksMaximizeOrEnsureFit`
  (Widescreen → Standard asks; Ensure Fit scales by 0.75, one step, undone
  exactly; Maximize; saved `p:sldSz` reads back 720 × 540),
  `customSlideSizeDialogAnswersInPoints` (the dialog opens on
  Widescreen; a banner asks, a larger size does not),
  `formatBackgroundPaneEditsTheSlide` (solid, transparency, gradient,
  pattern, texture — five steps; Hide Background Graphics; Apply to All;
  Reset Background; the pane follows its command).

**Slide Master view** (automated: `tst_pptx_masters`, `tst_show_design_tab`):

- `mastersCarryPlaceholdersAndStyles`, `uneditedMastersByteForByte` (a
  slide edit leaves master, layout and theme byte for byte; a master edit
  leaves its unedited layout byte for byte), `titleStyleFlowsToSlides`,
  `layoutPlaceholderFlowsToSlides`, `layoutPlaceholderLookInItsListStyle`,
  `layoutOperations` (insert, duplicate right after the original, rename,
  preserve, Title / Footers, placeholders; a layout five slides use cannot
  be deleted; read back with their ids), `masterDecorationsAndBackground`
  (a band behind the placeholders and a picture, drawn on every slide),
  `masterSurvivesFodp`.
- Through the window: `slideMasterViewEditsFlowToSlides` (the view, its
  pane and the Slide Master tab — made current, and the Home tab again on
  closing; insert, rename, delete a layout: three steps; the used layout's
  Delete is off; a picture placeholder, undone),
  `masterViewTextStylesReachTheSlides` (Title 50 pt bold in Text Styles:
  the slides' title follows; undone back to 44),
  `placeholderMovedOnTheLayoutMovesItsSlides` (a canvas move of the
  layout's title is one step after the gesture; the slides move with it).

**Sections and comments** (automated: `tst_pptx_review`, `tst_show_review`):

- `sectionsRead`, `sectionOperations`, `sectionsFollowTheSlides`,
  `sectionsWritten` (`p14:sectionLst` as read while unchanged; a new slide
  joins its section; no sections, no list); `modernCommentsRead` (authors,
  replies, the anchor on a shape, resolved), `unchangedCommentsByteForByte`
  (modern and legacy parts, `authors.xml`, `commentAuthors.xml`),
  `editedCommentsWrittenModern`, `legacyCommentsRoundTrip` (positions in
  1/8 pt, threading, the next index; schema-valid),
  `resolvingMakesThemModern`, `reviewThroughFodp`.
- Through the window: `sectionsShowInTheSorterAndCollapse` (headers with
  counts, collapse as a view state, a slide moved across a header joins
  that section; saved and read back), `sectionCommandsAreOneUndoStepEach`
  (Add asks for the name, Move Up, Remove, Remove All: five steps),
  `commentsPaneThreadsAndRoundTrips` (New Comment opens the pane; on the
  slide and on "TextBox 3"; reply, resolve; saved as modern comments with
  the thread and its reply resolved; delete and undo),
  `deckCommentsWalkWithPreviousAndNext` (modern and legacy threads; Next
  selects the anchored shape, wraps around).

**Audio and video** (automated: `tst_pptx_media`, `tst_show_review`,
`tst_ooxml_entries`):

- `probeKnowsTheContainers`, `powerPointVideoIsRead` (Start
  Automatically, Loop, Hide While Not Playing, the poster),
  `unchangedVideoWrittenVerbatim`, `playbackChangesRewriteTheTiming`,
  `insertedMediaWrittenAsPowerPointEmbeds` (a video and a sound on a
  PowerPoint deck and on a QindaShow deck: one media part named by the
  media and video / audio relationships, `p14:media`, the mediacall, the
  click sequence), `postersAndTheShow`, `libreOfficeConvertsTheDeck` (a
  new size, background, theme, sections, comments and a video: LibreOffice's
  PDF has the 4 shown slides); `entriesReadBackWithoutAZip` (video stored,
  not deflated).
- Through the window: `insertedVideoTakesPlaybackOptions` (Insert ▸ Video
  makes a poster and an On Click step; the Playback tab; Start
  Automatically, Loop, Hide: one step each; Play without Qt Multimedia
  says why and loads nothing; a sound; saved and read back),
  `deckMediaReachesTheShowSilently`, `showPlaysMediaWithTheSlideAndAtItsClick`
  (through a silent stand-in surface: the video plays with the slide, the
  hidden sound at its click, a click on the video pauses and resumes it,
  the next slide stops both), `mediaSurfaceCompilesWhereQtMultimediaIs`
  (compiled, never instantiated).

**UI gates**: the structural fixtures `qindashow_{1280,520}.txt` were
regenerated deliberately (`QQO_UPDATE_FIXTURES=1`; the diff is the new
hidden panes — Comments, Format Background, Text Styles — the master pane
beside the sorter, the editor's media loader and Home ▸ Section); the
ribbon gate (every menu command on the ribbon, every icon real, every tab —
Slide Master and Playback forced on with the others — inside the ribbon at
1280 and 520 px) and the panel export's validator (Design and Review menus;
every theme, colour, font and effect set) pass. Grabs looked at
(`QQO_GRAB_DIR`): `qindashow_m75_theme` (the Design tab; Bookish fonts and
Ember colours on the slides), `qindashow_m75_format_background`,
`qindashow_m75_scale_choice`, `qindashow_m75_slide_size`,
`qindashow_m75_slide_master` (dashed placeholder frames, the master and
its layout in the pane, the Slide Master tab), `qindashow_m75_text_styles`,
`qindashow_m75_sections`, `qindashow_m75_comments` (numbered marks, the
Review tab), `qindashow_m75_video` (the poster, the Playback tab, the
status message), and LibreOffice's pages of the converted deck.

**On the desktop (manual, the owner):** open one of your decks in
QindaShow; on the Design tab pick another theme, then other Colors and
Fonts; change the slide size to 4:3 and choose Ensure Fit; open View ▸
Slide Master, move the title placeholder of a layout and set the master's
title to bold; add a section at slide 3 and rename it; select a shape and
add a comment, reply to it; Insert ▸ Video (an `.mp4` of yours) and set it
to Start Automatically; play the show to the video's slide (it plays) and
press Playback ▸ Play in the editor; save as `.pptx` and open it in
PowerPoint — the theme, size, master edits, section, comment thread and
video (playing automatically in PowerPoint's slide show) are there.

## M74 Calc PivotTables gates (D-083)

Qualified on qinda (branch `m74-calc-pivots`, merged with
`m60-office-formats` 8985fc3) with `QQO_OOXML_SCHEMA_DIR=~/scratch/qqo/ecma-xsd`
and xmllint, as a targeted build (calc_engine, calc_io, office_ooxml,
QindaCalc and their tests, and the calc_io consumers; qinda's disk is
shared): **50/50 CTest targets passed, 202.31 s** (`ctest --preset dev -R
"calc|tst_pptx_charts|tst_books_io_reports|tst_books_io_orders|tst_plan_output|tst_qindabase_interchange"`).
QtTest counts (init/cleanup included):

- calc_engine — `tst_calc_parser` 57, `_functions` 6, `_recalc` 12,
  `_numfmt` 7, `_csv` 8, `_structure` 18, `_rules` 13, `_spill` 11,
  `_features` 10, `_tables` 13, `_arrays` 12, **`_pivot` 25,
  `_pivot_values` 18, `_pivot_edit` 10**: 220 passed.
- calc_io — `tst_calc_io` 9, `_styles` 6, `_rules` 7, `_charts` 5, `_tables`
  4, `_view` 4, `_images` 5, `_excel` 10, `_package` 9, `_links` 4,
  `_outline` 3, `_protect` 3, `_carry` 7, `_carry_sheet` 6, `_arrays` 5,
  `_structured` 6, `_chartsheets` 5, `_corpus` 2 (1 skipped without a
  corpus), **`_libre` 7, `_pivot` 12**: 119 passed.
- QindaCalc — `tst_calc_window` 12 (1 skipped), `_sample` 3 (8 skipped
  without `QQO_SAMPLE_XLSX`), `_ui` 16, `_rules_ui` 6, `_menu_export` 3,
  `_tools` 4, `_agent` 5, `_features_ui` 7, `_tables_ui` 6, **`_pivot_ui`
  8**, and `calc_agent_process`: 70 passed.
- Consumers of calc_io — `tst_pptx_charts` 7, `tst_books_io_reports` 11,
  `tst_books_io_orders` 5, `tst_plan_output` 7, `tst_qindabase_interchange`
  6: 36 passed.

The gates, per item (every package is built by hand the way Excel 365
writes it — `tests/calc_io/pivot_fixtures.h` —, the sales records are
worked by hand in `tests/calc_engine/pivot_fixture.h`, and both the source
and our saved package validate against the Transitional XSDs with every
relationship resolving):

- **Engine** (`tst_calc_pivot`, `tst_calc_pivot_values`,
  `tst_calc_pivot_edit`), each against a hand-worked grid: Excel's
  placeholder; compact form with its indents, outline, tabular; subtotals
  at the top, at the bottom, off and custom; blank rows; column fields and
  both grand totals; Σ Values with two data fields; filter fields above the
  body; values only; the eleven functions and text fields counted; every
  Show Values As over the regions and over a cross table, Index, % Of,
  % of Parent; dates grouped by years, quarters and months, numbers by
  ranges, chosen items; sorting by label, by value and by hand; label,
  value, Top 10 and item filters; Refresh reading the source again (new
  items at the end, settings kept); table sources; GETPIVOTDATA, also after
  a refresh; structural edits and renames moving pivots and sources; Show
  Details; Move, Clear, delete, Change Data Source; the four areas of the
  field list; the styles drawn from their names.
- **Excel's pivots read and written** (`tst_calc_io_pivot`): five
  Excel-shaped workbooks (compact Region × Product; tabular with a Date
  filter and two data fields; dates grouped by Years and months; a table
  source; a calculated field) open as the model with Excel's own cells;
  untouched caches and pivots are saved byte-identical, with
  `refreshOnLoad` added only after their source cells change; edited,
  refreshed and new pivots with every option are written from the model
  and read back equal; a pivot's own Excel formats stay while it is
  untouched and are left out with a save warning once it is rewritten; a
  PivotChart is read (its series shown) and saved as Excel wrote it,
  `c:pivotSource` and `c:pivotFmts` kept, once and only once, before and
  after its pivot changes; the calculated-field pivot stays read-only with
  its note and its parts carried; slicers stay while the cache keeps its
  items; a deleted pivot leaves no part, relationship or content type.
- **LibreOffice imports a written pivot** (`tst_calc_io_libre`
  `writtenPivotTableIsImported`, headless 25.2 to flat ODS): a pivot made
  with the engine (Region on Rows with North hidden, Product on Columns,
  Sum of Sales) and saved comes back as a DataPilot table beside the
  untouched one, and the numbers LibreOffice computes from our definition
  are ours.
- **QindaCalc UI** (`tst_calc_pivot_ui`, the real window): Insert ▸
  PivotTable through its dialog (the source prefilled, a new sheet before
  the active one, Excel's placeholder, the contextual tabs and the
  PivotTable Fields pane shown); fields checked in the pane with the mouse,
  placed through its drop path, and Qty dragged with the mouse onto Values
  (Σ Values onto Columns) — one undo step each; Report Layout ▸ Tabular;
  Value Field Settings ▸ Average; the grid's PivotTable menu; the Filter
  dialog (an item unchecked, Top 1), Grouping by 10, Ungroup and its undo,
  the area menu (Remove Field, Move to Column Labels), PivotTable Options
  (name, grand totals); Refresh after the source changed with GETPIVOTDATA
  following; a write into the output refused with Excel's message; Show
  Details on a new sheet; the recovery payload carrying the cache and the
  pivot; Clear All; Excel's pivot edited in the pane, saved and read back;
  a calculated-field pivot read-only with its note in the status line and
  the pane; Insert PivotTable undone back to one sheet.
- **Ribbon and menus**: the ribbon gate (`tst_calc_ui`: every menu command
  on the ribbon, every icon known, every item of every tab inside the
  ribbon at 1280 and 520 px with the contextual PivotTable Analyze and
  Design tabs forced on) and the menu export (`tst_calc_menu_export`: every
  exported id resolves, the PivotTable ids and styles among them).
- **Fixtures** regenerated deliberately (`QQO_UPDATE_FIXTURES=1`): at 1280 and
  520 the only change is the hidden PivotTable Fields dock panel
  (`dockPanelContent_pivotFields`: the pane, its list, areas, notice and
  search). **Grabs** looked at: the empty pivot with its placeholder, the
  compact Region × Product pivot with the pane at 1280 and 520, the tabular
  form, Value Field Settings at 1280 and 520, Field Settings at 520, the
  Filter and Grouping dialogs, the area menu, PivotTable Options, Excel's
  pivot with two data fields, the read-only note.
- **Real-workbook gate** (`tst_calc_io_corpus`, which now also counts
  PivotTables — how many, how many modelled, and workbooks whose pivots a
  round trip changed): over the 482 Excel-written workbooks vendored with
  QXlsx (`data03.xlsx` left out, D-078): 482 read, 0 failed, 482 written
  and re-read, 0 cells or formula texts changed, 271 charts and 48 pictures
  kept, 0 schema-invalid, slowest round trip 315 ms; they hold no
  PivotTables. The owner's workbooks are the lead's run on the laptop.
- Not verified: Microsoft Excel itself (none here).
- **Desktop check (owner):** in QindaCalc on the desktop, make a table
  (Ctrl+T) and Insert ▸ PivotTable from it; check fields, drag one into
  Columns, set Value Field Settings and a Report Layout; save; open the file
  in Excel: no repair prompt and no refresh needed, the PivotTable shows the
  same numbers and the same areas in Excel's field list, and Refresh in
  Excel keeps them. Open one of your workbooks with PivotTables in
  QindaCalc: the ordinary ones are live (change a source cell, Refresh), a
  read-only one says why; save and open it in Excel again. Check the pane
  and the contextual tabs in dark and light themes.

## M73 Write lists and styles gates (D-082)

After merging (lead): the full suite on qinda 221/221 at f1a2aee; the
owner's 590 `.docx` read and round-trip with 0 failures, 0 text/table/
picture changes and 0 schema-invalid packages; page counts against Word
unchanged for all 567 Word-paginated documents.

On qinda (branch `m73-write-lists`, merged with `m60-office-formats`
6de7b18; only office_ooxml, office_docx, QindaWrite, their tests and
`tst_note_word` built; `QQO_OOXML_SCHEMA_DIR` set, so every package a test
writes is validated against the ECMA-376 Transitional schemas):
`ctest -R "tst_write_|tst_docx_|tst_ooxml|tst_note_word"` **31/31 targets**
— the 27 after M70 plus `tst_docx_lists`, `tst_docx_styles`,
`tst_write_lists` and `tst_write_styles`. QtTest functions (init/cleanup
included): **241 passed, 3 skipped, 0 failed** (the skips: the corpus
without `QQO_DOCX_CORPUS`, two opt-in renders).

**office_docx** (hand-built packages only). `tst_docx_lists` 9/9 — Word's
lists read as Word lists (instance, definition identity, Qt's marker off,
0.25 in hanging; 1. a) 2. 3. 4. •); an edit elsewhere leaves every element
of `numbering.xml` as read and the items' `w:numPr` as Word wrote them, no
`w:ind`; the libraries written and read back equal (• in Symbol, I. II.
right-aligned, a red ➢ in Wingdings, –), one Undo taking the four new lists
away, a `w:nsid` on each new `w:abstractNum`; 1. 1.1. 1.1.1. 1.2. 2. 2.1.
at Word's indents (792 / 432 twips), the same list redefined as 1) a) i)
and as Article I. / Section 1.01 / (a) with legal numbering, the text
after a wide number at the next default tab stop; "Step %1:" from 3,
ordinal and spelled-out numbers ("4th", "Twenty-One", "Twelfth"); Restart
at 1 as a new `w:num` over the same `w:abstractNum` with
`<w:lvlOverride w:ilvl="0"><w:startOverride w:val="1"/>` (no new
definition) and read back 2. 1. 2., Continue Numbering putting every item
back on `w:numId` 1, Set Numbering Value 7. 8. 9.; Tab on an item written
as `w:ilvl="1"` of the same list, a removed item without `w:numPr`;
LibreOffice renders the sample. `tst_docx_styles` 9/9 — the Styles pane's
list (Heading 1 linked and in use, Heading 1 Char and Default Paragraph Font
not listed, Strong a built-in the document lacks; the gallery Normal
first); Heading 1 modified (20 pt, C00000, centred, 18 pt before) restyling
both headings and not Normal, one Undo and Redo, written as the
`Heading1` style with `w:name` "heading 1", `w:basedOn` and `w:next`
Normal, `w:link` Heading1Char, `w:uiPriority` 9 and `w:qFormat` in Word's
order, the paragraphs saying only `<w:pStyle/>` (the one centred by hand
keeps its `w:jc`) and no run colour; a new style from a centred bold paragraph (`Note2`,
`w:customStyle="1"`, based on Normal, next itself, `w:qFormat`) read back
centred and bold; Strong as `w:rStyle` and back, Default Paragraph Font
taking it off; Delete Note (Sub Note based on Normal now, Note's paragraph
falling back), Clear Formatting keeping Heading 1 and dropping a hand
centring and an italic word; a style's numbering (`w:numPr` in the style,
none on the paragraphs, read back numbered); LibreOffice renders the
sample.

**QindaWrite, through the real window.** `tst_write_lists` 8/8 — library
picks on one list (➢, then o, then I. II. III.; three undo steps back to
plain paragraphs), Multilevel 1. 2. 3., the Numbering button turning it
off in one step, `%1.%2.` and `multilevel` in the saved numbering part, a
heading style on an item keeping its number; Tab at an item's start → 1.1.
(no tab typed, Change List Level ▸ Level 2 checked), Shift+Tab back, a tab
typed mid-item, Enter on an empty item ending the list, Backspace at an
item's start taking the number and keeping the indent (Word's 0.1. for a
second level with no first); Restart at 1 (`w:startOverride` saved,
Continue enabled), Continue Numbering, Set Numbering Value 7 and its Undo;
Define New Bullet (★ in red), Define New Number Format (Step 3: Step 4:
Step 5:), Define New Multilevel List (Part I / (a) / Part II), Adjust List
Indents (number at 0, text at 0.75 in, a space after it), each one step,
`upperRoman` "Part %1" saved; Define New Number Format on a 1.1. item
keeping Word's `%1.%2.` (preview 1.b), saved `lowerLetter` "%1.%2)", one
Undo) while a one-level list's second level still reads "%1."; the five
list dialogs and a multilevel list at 1280 and 520 px. `tst_write_styles`
9/9 — the pane's rows (linked, in use, built-in), the gallery
(`writeQuickStyle0` is Normal) applying the document's Note in one step,
Strong joining the document as a character style (Undo takes the run and
the styles part back together), Heading 1 on part of a paragraph applying
Heading 1 Char, the pane opening from its command; Modify Style through
M70's Font and Paragraph on the style (20 pt, C00000, centred) restyling
both Heading 1 paragraphs and not Heading 2, the paragraphs saying only
`w:pStyle`, one Undo; Modify Heading 2 ▸ Numbering (the style numbered,
the paragraphs not; reopened, 3.); New Style from a bold right-aligned
selection (Callout), a linked Aside with Aside Char, Update Callout to
Match Selection (italic) reaching both paragraphs, Delete Callout (back to
Normal; Heading 1 cannot be deleted) and its Undo; Clear Formatting keeping
Heading 1; Enter after a heading giving the document's own Normal; Format
Painter once (one step) and locked until Esc, Ctrl+Shift+C / Ctrl+Shift+V
carrying a paragraph's centring; the Navigation pane (Introduction, Scope,
Plan, Budget, Staffing at levels 1 2 1 2 2), go, collapse, Move Down in one
step with the moved heading still Heading 2, a whole section moved; both
panes and Modify Style at 1280 and 520 px. `tst_write_ui` 19/19: the
ribbon gate at 1400 and 520 px (every menu command reachable, every icon
known, every item inside the ribbon — the Multilevel List and Format
Painter split buttons, the quick-style slots, More styles and Styles Pane
included) and the fixtures regenerated on purpose
(`QQO_UPDATE_FIXTURES=1`, 356 → 494 rows each: the hidden Styles and
Navigation panes with their rows, Format Painter in Write's own Clipboard
group, the Multilevel List button, `writeQuickStyle0`–`3` and Styles Pane
where `writeStyle0`–`3` and `writeStyle8` were — those ids stay, under
More styles and Format ▸ Style). `tst_write_menu_export` 3/3 (every new id
resolves in the ActionModel). The rest unchanged and green:
`tst_write_control` 8/8, `tst_write_view` 9/9, `tst_write_typography` 7/7,
`tst_write_review` 13/13 (Track Changes on Word's Ctrl+Shift+E),
`tst_write_formats` 6/6, `tst_write_formatting` 8/8, `tst_write_tables`
7/7, `tst_write_probe_pagination` 7/7, `tst_write_tools` 3/3,
`tst_write_docx` 7/7 (2 opt-in skips), `tst_write_pagination` 8/8,
`tst_write_story` 6/6, `tst_write_picture` 5/5, `tst_write_comments` 3/3,
`tst_write_controls` 3/3, `tst_docx_read` 15/15, `tst_docx_write` 6/6,
`tst_docx_restyle` 3/3, `tst_docx_comments` 8/8, `tst_docx_controls` 7/7,
`tst_docx_tables` 8/8, `tst_docx_paragraphs` 8/8, `tst_docx_corpus` 2/2 (1
skip), `tst_ooxml` 24/24, `tst_note_word` 3/3.

**Looked at** (`QQO_GRAB_DIR`): the multilevel list at 1280 and 520 px (1.
1.1. 1.1.1. 2. 3. 4. and a ✓ item at Word's indents; Home's Clipboard with
Format Painter and Styles with Normal, No Spacing, Heading 1, Heading 2,
More styles and Styles Pane; at 520 the groups wrap with every button);
Define New Bullet (Word's symbols, any character, font, colour, alignment,
preview), Define New Number Format on a 1.1. item (`%1.%2.`, previews 1.1.
1.2. 1.3.), Define New Multilevel List (levels 1–9, include level, restart
after, legal, alignment, positions, follow with, the nine-level preview),
Set Numbering Value and Adjust List Indents at both widths; the Styles and
Navigation panes together (at 520 both fit, the page a sliver between
them); Modify Style on Heading 1 at both widths; LibreOffice's PDFs of the
two samples (Heading 1 20 pt bold dark red, the centred heading, the note
styles, 1. 1.1. 1.1.1. 2.; 1. 1.1. 1.1.1. 2. 3. and a ➢ bullet —
LibreOffice runs the text into a number wider than its hanging indent,
"1.1.1.Goals", where Word moves it to the next tab stop). In some dialog
grabs the page is scrolled: QindaTK's `Tk.Scroll` reveals the page item by
its whole height when focus returns to it after the previous dialog closes
(M70's dialog loop does the same; a toolkit gap, D-082).

On the desktop (owner, Microsoft Word): in QindaWrite build a multilevel
list (Home ▸ Multilevel List ▸ 1. 1.1. 1.1.1., Tab and Shift+Tab), Restart
at 1 on one item and Continue Numbering on another; modify Heading 1
(Styles pane ▸ Modify: size, colour, centred) and give a word Strong; save,
open in Word — no repair prompt; the numbers, levels and restart as set,
every Heading 1 as modified and Word's own Styles pane showing the change.
Then open an untouched Word document with lists, change a word elsewhere,
save — its numbering as it was.

## M71 payroll gates (D-081)

Qualified on qinda (branch `m71b-general-books` over `m60-office-formats`
f1a2aee — M71 with its M71b amendment: business types, Colorado as a
choice, payroll tax items), books and payroll targets only (qinda's disk is
shared), `ctest --preset dev -R "books|payroll"`: **46 of 46 passed** — the 32
before M71 plus fourteen new ones (seven `tst_payroll_*`,
`tst_books_payroll`, `tst_books_payroll_items`, `tst_books_owner_pay`,
`tst_books_payroll_forms`, `tst_books_io_payroll`, `tst_qindabooks_payroll`,
`tst_qindabooks_payroll_ui`); `tst_books_company` (the M68 migration now
reaches version 5), `tst_books_reports` (39 reports), `tst_qindabooks_host`
(the eighth workspace and the twelve payroll commands),
`tst_qindabooks_menu_export` (the Payroll menu) and the QindaBooks fixtures
changed for it. QtTest functions (init/cleanup and data rows included):
**430 passed, 0 failed, 0 skipped** — `books_payroll` 75 (tables 10, federal 10,
colorado 11, paycheck 14, estimates 12, calendar 9, custom 9);
`books_engine` 140 (payroll 13, payroll items 8, owner pay 9, forms 10);
`books_io` 94 (payroll 7); `books_connect` 21; QindaBooks 100 (payroll
10, payroll UI 8). `TZ=UTC`, generated company files only, every
business, person and item made up, identity numbers made up (EIN
00-0000000, SSN 900-00-0001) and compared without being printed.

- [x] `tst_payroll_tables` — the 2026 file loads with 29 sources and four
      unconfirmed values; every Publication 15-T base is recomputed from the
      row above (the Step 2 single schedule is half the standard one, as
      printed); the standard thresholds are the Form 1040-ES brackets
      shifted by the standard deduction less line 1g ($19,300, $7,500,
      $15,550); 2027 is refused in words; a damaged file names the bad path;
      holidays move due dates; no floating point anywhere in `books_payroll`.
- [x] `tst_payroll_federal` — Pub 15-T's own example (a nonresident alien,
      $31.23 → $31), then by hand: single biweekly $156.15, married monthly
      with a credit $53.34, Step 2 checked $485.29 / $292.08, head of
      household with Step 4 $70.46, 2019-or-earlier W-4s $366.67 / $515.33,
      exempt and credits above the tax → $0, supplemental 22 % and 37 %
      over $1,000,000 ($220.00, $15,500.00).
- [x] `tst_payroll_colorado` — DR 1098 by hand ($79, $180, $200), DR 0004
      line 2 ($50, $44) and a blank line 2, exempt and no-certificate rules,
      the 2019-or-earlier mapping flagged unconfirmed, UI by part (91.50,
      37.66), FAMLI shares (26.40 / 13.20; the employee capped at half),
      each city's threshold (at least, more than, Aurora repealed).
- [x] `tst_payroll_paycheck` — $3,000 biweekly in Denver: 320.38, 186.00,
      43.50, Colorado $123, FAMLI 13.20, OPT 5.75, net **2,308.17**, employer
      356.20; Section 125 and 401(k) (FAMLI on gross, flagged; net
      2,819.37); the social security base crossed mid-check (279.00), the
      Additional Medicare threshold (45.00), FUTA and UI bases, a
      shareholder's health premium, a bonus at 22 %, employer shares on
      running totals (76.55 then 76.53), whole-dollar rounding, refusals
      (another year, negatives, deductions above pay, the deferral limit
      note "$24,500.00"); the same check for a business outside Colorado —
      none of Colorado's taxes or notes, net 2,450.12, employer 247.50 —
      and with three made-up items of its own (27.00 over a wage base,
      10.00, 4 % + $5.00 = 125.00; net 2,315.12, employer 274.50).
- [x] `tst_payroll_custom` — a business's own payroll tax items, by hand:
      2.7 % of $3,000 = 81.00 on gross less Section 125; a $10,000 wage base
      crossed mid-check (27.00, then nothing); an annual limit cutting 30.00
      to the 5.00 left; user-entered withholding on the income tax wages
      (4 % of $2,700 + $5.00 = 113.00; the extra alone 5.00); an exempt
      employee with the worksheet saying why; half-up cents (4.17, 0.01);
      the stored keys.
- [x] `tst_payroll_estimates` — Pub 505's safe-harbor example ($46,839.10,
      "110 % of 2025 tax") and amended installments ($2,175 / $1,025); a
      $80,000 Schedule C: SE 11,303.64, QBI 11,649.64, taxable income
      46,598.54, total 16,647.46, required 14,982.71 in 3,745.68 ×3 +
      3,745.67, Colorado 2,050 → 1,435 in 359/359/359/358, set-aside 24 %;
      outside Colorado federal only (16,647.46, set-aside 21 %, no Colorado
      note); the prior-year harbor; zero and negative profit; annualizing;
      wages sharing the social security base; the $400 and QBI floors; 2027
      refused.
- [x] `tst_payroll_calendar` — Pub 15's semiweekly example, a holiday adding
      a day, a period split at the quarter, monthly, next-day, 941 dates
      (Nov 2, 2026; Feb 1, 2027), Colorado quarterly/monthly/weekly and the
      year-end period.
- [x] `tst_books_payroll` — the accounts once; one paycheck posts what was
      computed (Officer Wages 3,000.00, Payroll Taxes 343.00, each
      liability, bank −2,308.17); year to date (OPT once a month, FUTA
      stops at $7,000); void and adjust restore the year; paycheck rows
      never change (triggers); paychecks numbered through the M68 queue
      (1001); liabilities: federal 779.38 due Nov 16, Colorado Feb 1, FUTA
      to Form 940, a cent of rounding to Payroll Taxes, a partial payment,
      more than owed refused, a void putting the balance back; the SSN never
      in the audit; reports add up; a version-4 file migrates (`.pre-v5.bak`)
      with its employee intact; a sole proprietor or partner refused a
      paycheck, "not sure" allowed.
- [x] `tst_books_payroll_items` — **custom items end to end**: a business
      outside Colorado (Form 940 state TX) with three made-up items — an
      employer unemployment tax (2.7 % up to a $10,000 wage base), an
      employee disability tax (1 % up to a $5,000 wage base) and state
      withholding whose 4 % + $5.00 the employee carries. Bad items refused
      (the same name in other case, no rate, 150 %, a zero wage base, an
      account that is not a liability); each item gets its own account
      under Payroll Liabilities and none of Colorado's is made. Two $3,000
      checks: the disability **crosses its wage base** (30.00, then 20.00),
      unemployment 81.00 and 81.00, withholding 125.00 each; net 2,295.12;
      the accounts owe 50.00, 162.00 and 250.00. **In the liabilities**:
      each item owed to its agency on its own schedule (monthly due the 20th:
      Nov 20; quarterly: Feb 1, 2027; monthly, last day: Nov 30), a payment
      clearing one, the Payroll Summary's rows for them, no Colorado or OPT
      line.
      **On the stub**: the employee's items with the year to date
      (disability 50.00), the employer's after them, no Colorado line. **The
      round trip**: the company file closed and opened again keeps the
      items (2.7 %, $10,000, the agency), the employee's 4 % + $5.00 and
      what each check took (three `paycheck_items`, net 2,295.12). What a
      check took never changes (triggers); a used item's account cannot
      move; an inactive item stops applying.
- [x] `tst_books_owner_pay` — a draw by queued check and by transfer
      (−3,500.00 to Owner Draws), estimated payments as draws ("Federal
      estimated tax 2026, payment 3 of 4"), the set-aside transfer, an
      S corporation refused a draw and paying (and voiding) a distribution,
      a C corporation's dividend from retained earnings (2,500.00) and the
      draw, distribution, set-aside and estimated payment it may not
      record, an S corporation refused a dividend, a nonprofit
      refused every owner payment ("no owners"), "not sure" allowed each,
      a Schedule C owner refused a distribution.
- [x] `tst_books_payroll_forms` — Form 941 over three checks: line 2
      9,000.00, 3 961.14, 5a 1,116.00, 5c 261.00, 6 and 12 2,338.14, line 7
      0, months 1,558.76 / 0 / 779.38, a deposit on line 13; fractions of
      cents (line 7 −0.01, line 12 equal to the books); Schedule B; Form 940
      (3 9,000, 5 2,000, 7 7,000, 8 42.00 = the books); W-2 and W-3 masked
      and, for filing, in full; DR 1094 / DR 1093 369.00; the UI report
      (months "101", premium 274.50 = the books) and FAMLI 39.60; outside
      Colorado, Form 940 line 1a the business's state ("TX"), a W-2 without
      the Colorado boxes saying so, a state name refused; a year without
      tables says so.
- [x] `tst_books_io_payroll` — the paycheck on voucher stock: payee and
      address, `**2,308.17`, "Two thousand three hundred eight and 17/100",
      the stub lines this check and year to date on both stubs, the SSN
      masked; a business's own item on the printed stub (30.00 this check
      and year to date; the Colorado lines 0.00 this check); the Form 941
      PDF; signature PINs (check digit); EFW2 refused with the made-up
      numbers, and written unvalidated with every field at its Publication
      42-007 position.
- [x] `tst_qindabooks_payroll` — `PayrollService`: setup (the EIN in full
      only for the edit field, CDLE's three UI parts, refusals), employees on
      M68's list with a masked SSN, Run Payroll's draft, preview ($2,308.17,
      employer 343.00) and posting, the stub, adjust and void, the federal
      deposit due Apr 15 and paid, payroll reports in the catalog, the W-2
      masked on screen and a filing PDF, EFW2 refused without echoing a
      number; the Schedule C planner (16,647.46, 3,745.68, Colorado 2,050,
      24 %), a draw with its $240.00 set-aside, a queued draw check, the
      installment paid, Colorado's due Apr 15 in `upcoming(30)` and one
      reminder; S corporation refusals; each business type's owner pay (a
      C corporation's dividend, a nonprofit's "no owners", a partner's
      draw); a business outside Colorado with its own items (2.7 % over
      $10,000; an employee's 4 % + $5.00; the preview's Other taxes
      $125.00, net $2,325.12, employer $328.50; the stub and employer lines;
      $81.00 owed to the agency, due Apr 30; no Colorado form offered).
- [x] `tst_qindabooks_payroll_ui` (1280 and 520 px) — the setup dialog, the
      employee editor, Run Payroll's three steps, the paycheck (8 stub lines,
      the Pub 15-T worksheet, queued for Checks to Print), Pay Payroll
      Liabilities (federal first, due Apr 15), Form 941 under Reports, Pay
      Owner turned into a distribution, the tax picture, the planner (4
      installments), an estimated payment, a draw with its set-aside moved,
      the Overview and Owner pay tabs, the Payroll ribbon tab; a partnership
      outside Colorado: the setup with its state and no Colorado section,
      Payroll Tax Items (an employer item over a wage base and a withholding
      item), the employee editor's user-entered 4 % + $5.00, the preview's
      Other taxes ($125.00, net $2,325.12).
- [x] Fixtures — `qindabooks_1280.txt` and `qindabooks_520.txt` regenerated
      with `QQO_UPDATE_FIXTURES=1` and compared: byte-identical to M71's,
      which added the Payroll rail entry, the hidden Payroll workspace and
      the hidden narrow report picker (the new dialogs are popups and the
      Payroll ribbon tab is not the one showing).
- [x] Ribbon gate (`tst_qindabooks_ui`) green at 1320 and 520 px with the
      Payroll tab and its two new commands; menu export
      (`tst_qindabooks_menu_export`) validates the tree with the twelve-item
      Payroll menu and fires every exported command.
- [x] Grabs reviewed (`QQO_GRAB_DIR`, 1280 and 520): setup (Colorado and
      another state), Payroll Tax Items, the employee editor (with
      user-entered withholding) and list, Run Payroll (grid, preview with
      Other taxes, done), the paycheck and the voucher stub PDF, Pay Payroll
      Liabilities, Form 941, Pay Owner (distribution and draw with
      set-aside), the tax picture, Estimated taxes, an estimated payment,
      Overview, Owner pay, the Payroll ribbon tab. At 520 px the dialogs
      drop to one column, wide tables scroll sideways, the Payroll sections
      and the reports come from a list.

**On the desktop** (not done here — nothing is launched into the live
session): open a *new* test company with made-up details, set it up as
"Not sure", then as each business type in turn — S corporation, C
corporation, partnership, sole proprietorship, nonprofit — and check what
Pay Owner offers; add an employee with a made-up SSN; Run Payroll with
Print later, print the paycheck on plain paper from Checks to Print and
hold it against voucher stock; Pay Payroll Liabilities; open Payroll Tax
Forms and export Form 941 as PDF and Excel; switch Colorado off, name
another state, add a payroll tax item and an employee's user-entered
withholding, and run a paycheck; for a sole proprietorship, enter a tax
picture, record a draw and its set-aside; check the panel menu (Payroll),
the Payroll ribbon tab in dark and light themes, and the window at 520 px.
QindaBooks prepares the numbers; a business should confirm how the IRS
taxes it and have a tax professional review its first payroll and its first
estimate.

## M69 Calc gates (D-078)

Qualified on qinda (branch `m69-calc-formulas`, merged with
`m60-office-formats` 48e3074) with `QQO_OOXML_SCHEMA_DIR=~/scratch/qqo/ecma-xsd`
and xmllint, as a targeted build (only the targets below; qinda's disk is
shared): **45/45 CTest targets passed, 124.20 s** (`ctest --preset dev -R`
over every calc target and the calc_io consumers `tst_pptx_charts`,
`tst_books_io_reports`, `tst_books_io_orders`, `tst_plan_output`,
`tst_qindabase_interchange`). QtTest counts (init/cleanup included):

- calc_engine — `tst_calc_parser` 57, `_functions` 6, `_recalc` 12,
  `_numfmt` 7, `_csv` 8, `_structure` 18, `_rules` 13, `_spill` 11,
  `_features` 10, **`_tables` 13, `_arrays` 12**: 167 passed.
- calc_io — `tst_calc_io` 9, `_styles` 6, `_rules` 7, `_charts` 5, `_tables`
  4, `_view` 4, `_images` 5, `_excel` 10, `_package` 9, `_links` 4,
  `_outline` 3, `_protect` 3, `_carry` 7, `_carry_sheet` 6, `_arrays` 5,
  **`_structured` 6, `_chartsheets` 5, `_corpus` 2** (1 skipped without a
  corpus), `_libre` 6: 106 passed.
- QindaCalc — `tst_calc_window` 12 (1 skipped), `_sample` 3 (8 skipped
  without `QQO_SAMPLE_XLSX`), `_ui` 16, `_rules_ui` 6, `_menu_export` 3,
  `_tools` 4, `_agent` 5, `_features_ui` 7, **`_tables_ui` 6**, and
  `calc_agent_process`: 62 passed.
- Consumers of calc_io — `tst_pptx_charts` 7, `tst_books_io_reports` 11,
  `tst_books_io_orders` 5, `tst_plan_output` 7, `tst_qindabase_interchange`
  6: 36 passed.

The gates, per item (every package is built by hand in the test the way
Excel writes it — `excel_package.h`, `m69_fixtures.h` — and both the source
and our saved package validate against the Transitional XSDs):

- **Structured references** (`tst_calc_tables`, `tst_calc_io_structured`):
  every specifier parses and prints in both spellings and resolves
  (`#VALUE!` for `[@…]` outside the data rows, `#REF!` for what is gone);
  references follow their cells; calculated columns fill and follow new
  rows; typing below or beside a table grows it; a retyped header renames
  every reference; inserted and deleted rows and columns, a deleted table;
  the totals row on and off; Insert ▸ Table names blank headers. In the
  file: `Table1[[#This Row],[Sales]]` read as `[@Sales]` inside the table
  and written back qualified, `calculatedColumnFormula`,
  `totalsRowFunction`/`totalsRowLabel`/`totalsRowFormula`, `_xlfn.SINGLE`
  as `@`; an edit (a row inserted in the table, a retyped header) reaches
  the saved table part and every `<f>`.
- **Chart sheets** (`tst_calc_io_chartsheets`): a chart sheet opens in its
  place with its chart; the saved chartsheet, drawing, chart and style parts
  are byte-identical to the source and every relationship resolves; after a
  rename of the data sheet and inserted rows only the chart's `<c:f>`
  references change.
- **Array formulas** (`tst_calc_arrays`, `tst_calc_io_arrays`,
  `tst_calc_io_structured`): array constants; `@`; dynamic formulas lift
  (`LEN(A1:A3)` spills) and legacy ones intersect; legacy blocks fill by
  Excel's rules (`#N/A` past the result), refuse partial edits, move with
  structural edits and are written back as `<f t="array" ref>` without `cm`;
  array-typed parameters in legacy formulas; relative names follow the
  using cell; the array and shaping functions.
- **Functions** (`tst_calc_functions`): 132 new rows in
  `tests/fixtures/functions/functions_m69.tsv`, expected values from headless
  LibreOffice 25.2 (`tools/lo_oracle.py`); the rows where it departs from
  Microsoft's documentation (PERCENTRANK truncation, error kinds, SKEW.P,
  EXPON.DIST below 0) and Excel's comparison semantics, numbers stored as
  text in criteria, are asserted by hand (`m69RulesBeyondTheOracle`,
  `excelRulesBeyondTheOracle`).
- **Sizes** (`tst_calc_io_excel`): only the row with `ht` comes back with
  `customHeight="1"`; widths from `<cols>` and `baseColWidth`; a workbook
  with cells in row 1,048,576 and in column XFD loads and saves in under a
  second.
- **LibreOffice re-opens the outputs** (`tst_calc_io_libre`, headless 25.2.7
  to flat ODS): the edited table workbook with its calculated column, totals
  row and legacy array values; the chart sheet re-opens as a chart sheet in
  its place between the worksheets.
- **QindaCalc UI** (`tst_calc_tables_ui`, the real window): Insert ▸ Table
  over typed data, a column typed beside it joining it, a formula filling a
  calculated column, the Total Row, a retyped header renaming references —
  one undo step each; Ctrl+Shift+Enter's braces over a selection, shown as
  `{=…}`, a partial edit refused; a workbook with a chart sheet showing its
  chart in the grid's place; the Insert tab's Tables group at 1280 and
  520 px (squeeze). The ribbon gate (`tst_calc_ui`) and the menu export
  (`calcInsertTableAction`, `calcTableTotalRowAction` resolve) are green.
- **Fixtures** regenerated deliberately (`QQO_UPDATE_FIXTURES=1`): at 1280 and
  520 the only change is the hidden chart sheet view (`Box#chartSheetView`,
  `ChartItem#chartSheetChart`). **Grabs** looked at: the table with its
  calculated column and totals row, the chart sheet filling the window with
  its legend, and the Insert tab at 1280 and 520 px.
- **Real-workbook gate** (`tst_calc_io_corpus`, M69): reads every
  `.xlsx`/`.xlsm` listed in the file `QQO_XLSX_CORPUS` names (one path per
  line), saves each through `writeXlsxFile` as QindaCalc's Save does, reads
  it again and prints only aggregate counts (sheets, cells, formulas,
  changed cells and formula texts, charts, pictures, tables, notes, carried
  parts; schema errors the save adds when `QQO_OOXML_SCHEMA_DIR` is set).
  Run it as `QQO_XLSX_CORPUS=<list> QQO_OOXML_SCHEMA_DIR=<xsd dir>
  QTEST_FUNCTION_TIMEOUT=3600000 build/dev/tests/calc_io/tst_calc_io_corpus`
  (the one test function has QtTest's 5-minute limit otherwise). On qinda,
  over the 482 Excel-written test workbooks vendored with QXlsx
  (`third_party/QXlsx/**`, libxlsxwriter's reference files): 482 read, 0
  failed, 482 written and re-read, 0 cells or formula texts changed, 271
  charts and 48 pictures kept, 0 schema-invalid, slowest round trip 265 ms;
  one non-Excel package (`IssueTest/test.xlsx`, parts at the root) counts
  one carried part differently (an empty relationships part). `data03.xlsx`
  (cells at XFD1 and XFD1048576) is left out: QXlsx's writer needs about
  half an hour for it (D-078 limits). The first runs found the reader's
  rectangle walk (hung on such cells), the custom row heights and QXlsx's
  quadratic column lookups — fixed (D-078 item 8). The owner's 27
  workbooks (laptop, XSD-validated): 27 read and re-read, 263 sheets,
  185,107 cells, 18,243 formulas, 20 tables, 11 charts, 406 notes, 457
  carried parts; 0 cells or formula texts changed and 0 schema-invalid.
  The first run found 364 text values under merged ranges (hidden by the
  merge, still seen by formulas) blanked in 3 workbooks: QXlsx's
  `mergeCells()` overwrites the covered cells, so the writer now merges
  before it writes cells (`tst_calc_io` `roundTrip` keeps a value under a
  merge and a formula reading it).
- Not verified: Microsoft Excel itself (none here).
- **Desktop check (owner):** in QindaCalc on the desktop, open an Excel
  workbook that has a table with a calculated column and a totals row, a
  chart sheet and an array formula; type a row under the table, retype a
  header, change a number the chart shows; save; open the file in Excel: no
  repair prompt, the table has grown with its formulas and totals, the
  renamed column's formulas still work, the chart sheet shows the edited
  chart, the array formula is still `{=…}`. In QindaCalc, Ctrl+T and the
  Total Row read in dark and light themes.

## M70 Write formatting gates (D-079)

After merging (lead): the full suite on qinda 199/199 at 48e3074; the
owner's 590 `.docx` read and round-trip with 0 failures, 0 text/table/
picture changes and 0 schema-invalid packages (`QQO_DOCX_CORPUS_VALIDATE`);
page counts against Word unchanged by M70 (567 documents: 383 exact, 101
off by one; 156 of the 211 reliable ones exact, 198 within one).

On qinda (only office_ooxml, office_docx, QindaWrite, their tests and
`tst_note_word` built; `QQO_OOXML_SCHEMA_DIR` set, so every package a test
writes is validated against the ECMA-376 Transitional schemas):
`ctest -R "tst_write_|tst_docx_|tst_ooxml|tst_note_word"` 27/27 targets; 206
test functions passed, 3 skipped (the corpus without `QQO_DOCX_CORPUS`, two
opt-in renders).

**office_docx.** `tst_docx_tables` 8/8 — in a Table Grid table read from
Word: a shaded cell (`w:shd w:val="clear" w:color="auto" w:fill="FFF2CC"`),
a double red line under the first row in its cells' `w:tcBorders` and the
second row's top, the third row's cells (a theme fill, a theme-coloured
border: cell, paragraph and run properties) and the table's `w:tblPr` /
`w:tblGrid` identical to the source;
Outside and Inside Vertical on the whole table as `w:tblBorders` with no
cell keeping a side of its own; table properties (80 % wide, centred, fixed
layout, cell margins, a header row), a row 0.5 in exactly that cannot
split, a 2000-twip column and a cell's own margins written and read back
equal; Distribute Columns / Rows and AutoFit Window (`w:tblW` 5000 pct,
`w:tcW` pct), Contents (auto, no `w:tblLayout`) and Fixed; a new table as
Word's Table Grid; a 120 × 6 table from HTML taking Word's model (grey frame
line as `w:tblBorders`, padding as `w:tblCellMar`) and formatted in under
three seconds. `tst_docx_paragraphs` 8/8 — spacing before and after
re-folded exactly as a re-read of the saved file folds it, contextual
spacing taking the gap away; outline level, widow control off, keep with
next, keep lines, page break before, exact line spacing, hanging indent;
tab stops replacing a style's dotted stop (written `w:val="clear"`) and the
default stop in `settings.xml`; a paragraph box and shading, then nil
sides; double underline in red, double strikethrough, small caps, hidden,
2 pt spacing, 150 % scale, a raise, kerning — every one read back equal;
LibreOffice renders the sample. The rest of the Word gates are unchanged
and green: `tst_docx_read` 15/15, `tst_docx_write` 6/6, `tst_docx_restyle`
3/3, `tst_docx_comments` 8/8, `tst_docx_controls` 7/7, `tst_ooxml` 24/24,
`tst_note_word` 3/3.

**QindaWrite, through the real window.** `tst_write_tables` 7/7 — the Table
commands disabled outside a table and Convert Text to Table disabled inside
one, Inside Vertical only in a table; shading the header row, a double red
rule under it (pressed again it goes, Undo brings it back), a dashed
outside border on the whole table, each one undo step with Redo; Align
Bottom Right, AutoFit, Distribute, Repeat Header Rows (checked state follows
the caret), Tab in the last cell adding a row with the grid lines and
margins of the one above (one undo step), Select Column, Delete Table and
its Undo; text to table (no empty paragraph left before what followed) and
back, Sort by a number column descending under a header row (one undo
step), Table Properties (60 %, centred, a header row 0.5 in exactly, one
step); the saved `.docx` carries `w:shd`, `w:tcBorders`, `w:tblBorders`,
`w:tblW`, `w:trHeight w:hRule="exact"`, `w:tblHeader` and no run shading
from typing in a shaded cell; a 70-row table's header row repeats at the
top of page two; HTML export keeps the fill and the double rule.
`tst_write_formatting` 8/8 — the Paragraph dialog's answer (centred,
indents, 12/6 pt, exactly 18 pt, level 2, contextual, widow off) in one step
and its `w:pPr`; keep with next moving a heading to its next paragraph's
page through `KeepRules`; dotted right tabs drawn and written, one step,
the default stop in settings, a PDF kept; Outside Borders on two paragraphs
drawn as one box, shading, the Borders and Shading dialog's double red box
(each one step), No Border; the Font dialog's effects in one step and their
`w:rPr`; Change Case cycling lowercase → UPPERCASE → Capitalize Each Word →
Sentence case → lowercase on Shift+F3, tOGGLE cASE and Undo; each dialog
opening from its command at 1280 and 520 px; the context menu offering Font…
and Paragraph…. `tst_write_ui` 19/19: the ribbon gate at 1400 and 520 px
with every contextual tab forced on (every menu command reachable, every
icon known, every item inside the ribbon), the Word-model Insert Table, and
the structural fixtures regenerated on purpose (`QQO_UPDATE_FIXTURES=1`: +30
rows each, the five new Home items — Change Case, Font…, Shading, Borders,
Paragraph…; the dialogs are popups and add none). `tst_write_menu_export`
3/3 (every new id resolves in the ActionModel). The rest of the suite is
unchanged and green: `tst_write_control` 8/8, `tst_write_view` 9/9,
`tst_write_typography` 7/7 (line spacing now through Word's metrics),
`tst_write_review` 13/13, `tst_write_formats` 6/6,
`tst_write_probe_pagination` 7/7, `tst_write_tools` 3/3, `tst_write_docx`
7/7 (2 opt-in skips), `tst_write_pagination` 8/8, `tst_write_story` 6/6,
`tst_write_picture` 5/5, `tst_write_comments` 3/3, `tst_write_controls` 3/3.

**Looked at** (`QQO_GRAB_DIR`): the shaded, bordered table at 1280 and 520
px (pale and dark blue header rows, the double red rule, the dashed blue
frame; at 520 the ribbon wraps its groups); the Table Design tab (shading
slot, Shading, line style, pen colour, weight, Borders); a 70-row table
with its header row repeated on page two; the Table Properties, Borders and
Shading, Sort, Paragraph, Tabs and Font dialogs at both widths; the dotted
leaders on the page and in the exported PDF; LibreOffice's PDF of the
office_docx sample (dotted leader, double red box over pale yellow, dark
blue header row, red dashed inner lines, thick blue outer frame).

On the desktop (owner, Microsoft Word): open a Word document with a table in
QindaWrite; shade its header row, give it a double bottom border and the
table a thick outside border (Table Design); set right tab stops with dot
leaders on two paragraphs (Format ▸ Tabs); give a paragraph a box and
shading (Borders and Shading) and a word a double red underline (Font);
save, open in Word — no repair prompt; the fill, borders, leaders, box,
underline and table properties as set, every untouched cell as it was.

## M68 Books gates (D-077)

Qualified on qinda (branch `m68-books-orders-time`, merged with
`m60-office-formats` 288cd76), books targets only, `ctest --preset dev -R
books`: **32 of 32 passed** — the 26 before M68 plus six new ones
(`tst_books_orders`, `tst_books_time`, `tst_books_checks`,
`tst_books_io_orders`, `tst_qindabooks_m68`, `tst_qindabooks_m68_dialogs`);
`tst_books_company`, `tst_books_io_checks` and `tst_qindabooks_host` gained a
case. QtTest functions across the 32 binaries, init and cleanup included:
**290 passed, 0 failed**. `TZ=UTC`, "today" 2026-03-31,
generated company files only.

- [x] `tst_books_orders` (5 cases) — a purchase order never posts (journal
      lines unchanged, `txnId` 0), is numbered PO-1001 then PO-1002 (a typed
      duplicate refused), takes the item's cost and expense account, keeps
      ship-to, expected date and the line's customer:job; 6 of 10 received
      on a 170.00 bill (the bill line names the order line; open 150.00 =
      4 × 25.00 + 4 × 12.50, Partially received); 5 more refused by the
      receive and by the bill, another vendor's bill refused; Create Bill
      receives the rest (Closed); voiding that bill reopens it; editing the
      first bill so the stock line is gone puts its 6 back (open 300.00); a
      line closed by hand drops out (270.00 → receivable lines 2), the order
      closes and reopens (4 audit rows); an edit below received or removing
      a received line refused, a received line keeps its id through an edit
      that adds a line (total 405.00), a received order cannot be voided, a
      fresh one can. Open Purchase Orders worked by hand: PO-1001 320.00 /
      150.00, PO-1002 200.00 / 200.00, the received and the closed order
      left out, totals 520.00 / 350.00; as of Mar 5 the Mar 10 bill had not
      come — 320.00 open and the order billed Mar 12 still counts (720.00).
- [x] `tst_books_time` (6 cases) — durations read `1:30`, `0:20`, `1.5`,
      `0.25`, `0.33` (19.8 min → 20), `45m`, `2h` and refuse `1:5`, `1:60`,
      `abc`, `0`, `-1`, `1:30:00`; hours 20 → 0.33, 90 → 1.5, 50 → 0.83;
      the employees list (a case-insensitive duplicate and an empty name
      refused; Lee's 90.00 rate bills his hour, Maya's bills the item's
      120.00; an inactive employee keeps his time and takes no new time;
      a negative rate refused; 2 audit rows); a time entry needs an employee
      or a vendor (a customer, nobody, both refused) and billable time a
      customer:job; billing 1:30 + 0:20 + 2:30 at 120.00 makes a 519.60
      invoice (1.5 h, 0.33 h, 2.5 h), billed time cannot change or go on
      another invoice (Duplicate) nor another customer's (Invalid);
      removing a line un-bills it (480.00), voiding the invoice un-bills
      the rest, a draft holds its time; the weekly timesheet reads 4 rows
      (two entries of one row and day never share a cell), writes 1:30 →
      2:00, adds Thursday, deletes the call, and refuses a whole save that
      touches a billed cell (nothing written) or another week's entry. Time
      by Job (Harbor 4:20, Riverbend 0:45, no customer 1:00, total 6:05),
      Time by Name (Jun 2:30; Maya Harbor 1:50, total 3:35) and Unbilled
      Time by Job (180.00 + 39.60 = 219.60 for 1:50; 90.00; total 2:35 /
      309.60) worked by hand.
- [x] `tst_books_checks` (4 cases) — next number 1001 with no checks, 1043
      after a hand-written 1042; a check to print posts at once without a
      number (a typed 999 cleared), a bill payment to print has no
      reference; a card check, a debit-card expense and a card bill payment
      to print refused; the queue lists both by date; numbered from 1043:
      1043 and 1044 on the documents and on the live transactions, the bank
      balance unchanged, the bill still paid, the first posting voided and
      replaced; a misprint goes back unnumbered with 2002 recorded as a void
      zero check (payee, account, the payment it was for), 2002 refused on
      the reprint, 2003 given; a cancelled run comes back with the next
      number at its first; a used number refuses the whole run (nothing
      changes), the wrong account, no checks and number 0 refused, a cleared
      check and one in a closed period keep their numbers.
- [x] `tst_books_company` — a version-3 file with a bill in it opens as
      version 4 with a `.pre-v4.bak` copy, the bill and its line (id 70)
      intact, `to_print` 0, no ship-to, no links, empty `time_entries` and
      `employees`, the counter giving PO-1001; integrity clean.
- [x] `tst_books_reports` — the catalog has 26 reports.
- [x] `tst_books_io_orders` (3 cases) — the purchase-order form: six columns
      (item, description, customer, quantity, the item's 0.90 cost, 360.00),
      one PDF page with PURCHASE ORDER, PO-1001, the vendor and his address,
      SHIP TO, Expected Mar 16, 2026, the lines, Order total $405.00 and the
      vendor message, no payment instructions (gallery
      `books-purchase-order.png` reviewed); QuickBooks `PURCHORDR`: the
      preview counts 2 orders as documents, maps no "Purchase Orders"
      account, rolls back; the import posts only the bill (2 journal lines),
      PO-77 keeps 12 × 25.00 for Bluebird Bakery, the 45.00 freight, the
      expected date and the three-line ship-to; PO-70 (PAID Y) is closed; a
      second import skips both; an order without a vendor is refused at line
      4. A Time by Job of 1:30 + 4:35 writes `6:05` in the CSV and 365
      minutes as a day fraction under `[h]:mm` in Excel.
- [x] `tst_books_io_checks` (alignment case) — 0.25 in right, 0.5 in down
      is 18 pt / 36 pt; the date, payee, figures, memo and a stub line of a
      check PDF each move by exactly that (Poppler text boxes); −5 mm / −2.5
      mm reads "5 mm left, 2.5 mm up"; 1.01 in, 0.125 in, 25.5 mm, 0.05 mm
      and `abc` refused; the store keeps per printer as typed and a zero
      offset removes the printer; the test page carries the sample check
      (03/31/2026, **1,234.56, the words), the printer and the offset, its
      date moved 18 pt (gallery `books-check-alignment.png` reviewed).
- [x] `tst_qindabooks_m68` (3 cases) — through BooksService: an order saved
      (PO-1001, $270.00 to receive), listed under `orders` not `purchases`,
      the vendor row's On order; 6 received → Partially received, $120.00;
      5 more refused with "at most 4"; Create Bill closes it, its void
      reopens it; a line and the order closed by hand; the order cannot be
      voided; PDF written; e-mail to the vendor ("Purchase Order PO-1001
      from …", no payment instructions); the report's totals 27000 / 10000
      minor units and its Excel export. Employees (duplicate and 12.345
      refused, $90.00), `workers()` keys, a time activity and a bad
      duration, the weekly timesheet to 2:45, three unbilled entries to a
      $420.00 invoice (Lee at his rate), billed then unbilled by the void,
      the time reports (Duration columns, "3:45") exported. The check
      queue: a check (number 77 dropped) and a bill payment queued, 1001 and
      1002, the `"checks"` print source exports, a misprint recorded void
      as 1002, 1003 next and 1002 refused, a run taken back; alignment
      saved, described and refused beyond an inch or without a printer; the
      test page PDF and the `"alignment"` source.
- [x] `tst_qindabooks_host` — the 8 new command ids exist with icons; seven
      workspaces (Time on Ctrl+7); every new command emits its request;
      Create Bill from Order follows a selected order with something to
      receive (not a bill, not a closed order) and asks for that order; an
      order prints through the `"document"` source; a `"checks"` source
      naming an order is cleared.
- [x] `tst_qindabooks_menu_export` — File Edit View Sales Expenses **Time**
      Banking Accounting Reports AI Settings Help; every books command once.
- [x] `tst_qindabooks_ui` — the ribbon gate (coverage, icons, squeeze) at
      1320 and 520 px with the Purchases and Time tabs; fixtures
      `qindabooks_1280/520` regenerated for the reviewed additions (Time
      rail entry and view, the Purchase orders tab and its Create bill
      button, the vendor On order column, the named status segments, the
      ribbon tabs).
- [x] `tst_qindabooks_m68_dialogs` (3 cases × 1280 and 520 px) — the
      purchase-order editor (lines scroll sideways at 520), the bill
      offering the vendor's two open lines, receiving 6 through
      `ReceiveOrderDialog`, the received line badged PO-1001, Create Bill
      from the Purchase orders selection; the timesheet saved to 2:15 (the
      week scrolls sideways at 520), the invoice offering two entries,
      `BillableTimeDialog` adding them ($270.00) and the save billing them,
      the Time workspace, the time activity and employee dialogs; Print
      Checks numbering 1001–1002, the confirmation with one reprint (back in
      the queue, next 1003), the alignment dialog saving "0.25 in right, 0.1
      in up". Grabs reviewed at both widths: `qindabooks_po_editor`,
      `qindabooks_receive`, `qindabooks_bill_from_order`,
      `qindabooks_timesheet`, `qindabooks_billable_time`, `qindabooks_time`,
      `qindabooks_time_activity`, `qindabooks_employee`,
      `qindabooks_print_checks`, `qindabooks_print_checks_confirm`,
      `qindabooks_check_alignment`, `qindabooks_ribbon_purchases`,
      `qindabooks_ribbon_time`.

**On the owner's desktop (manual).** Open a copy of a company: create a
purchase order, print it and e-mail it to a vendor through QindaMail;
receive part of it on a bill and the rest with Create Bill; void a bill and
see the order reopen. Enter a week on the timesheet, invoice the billable
time from a new invoice, void the invoice and see the time unbilled. Save
two checks with Print later, print them on a real check printer from
Checks to Print, tick one as misprinted and reprint it; print the alignment
test page, hold it over the check stock, set the offset and print again.
Check the Time workspace and the dialogs in the dark and light themes and
at comfortable density.

## M67 Show editing gates (D-076)

Qualified on qinda (branch `m67-show-editing`, merged with
`m60-office-formats` 02eb244) with
`QQO_OOXML_SCHEMA_DIR=~/scratch/qqo/ecma-xsd`, xmllint and LibreOffice
25.2, as a targeted build (show_model, calc_io, the QindaShow app and their
tests only; qinda's disk is shared): **14/14 CTest targets passed,
56.01 s** (`ctest --preset dev -R "show|pptx|fodp"`). QtTest counts
(init/cleanup included), none skipped — the schema and LibreOffice steps
ran:

- show_model — `tst_show_model` 8, `tst_fodp` 7, `tst_pptx_read` 17,
  `tst_pptx_write` 9, **`tst_pptx_tables` 10, `tst_pptx_charts` 7,
  `tst_show_effects` 5**.
- QindaShow — `tst_qindashow` 12, `tst_show_ui` 19, `tst_show_design` 11,
  `tst_show_menu_export` 3, `tst_show_tools` 3, **`tst_show_table` 8,
  `tst_show_chart_notes` 5**: 124 QtTest functions in all (63 show_model,
  61 QindaShow), 0 failed, 0 skipped.

**Tables** (automated: `tst_pptx_tables`, `tst_show_table`):

- `rowsAndColumnsAroundMergedBlocks`, `mergeAndSplit`, `bordersAndFills`,
  `styleOptionsRestyleTheHeader`: the model operations — a row inserted
  inside a vertical block grows it, deleting a block's anchor row moves its
  text down, a column inserted inside a horizontal block grows it, a merge
  keeps every cell's text in the anchor and grows to whole blocks, a merged
  block re-divides only into parts that divide it, a single cell split 2×2
  gains grid lines the cells around it span, Outside borders set the facing
  edges of the neighbours, None is an explicit no-line, Header Row off turns
  the header's white bold into the body's look and a row inserted above the
  header takes the header's look.
- `editedTableKeepsUneditedCells`: the fixture's table (merged header,
  PowerPoint's default style) gets a header row and a first column above /
  beside it and a typed cell, is written and read back equal; the cells
  nobody edited ("A", the yellow "B") are their source `a:tc` serialised
  byte for byte at their new places; the old header, moved into the body,
  keeps its source `<a:rPr lang="en-US"/>`; `tableStyleId`, Header Row and
  Banded Rows are kept; an insert undone by a delete writes the source
  table verbatim.
- `newTableIsARealTable` (a PowerPoint deck and a QindaShow deck): a new
  table is an `a:tbl` graphic frame with `tableStyleId`
  {5C22544A-7EE6-4342-B048-85BDC9FD1C3A} and `firstRow="1" bandRow="1"`, no
  `b="1"` (the style carries the header's bold), and reads back equal.
- `libreOfficeConvertsTheEditedDeck`: an inserted row, a vertical merge, all
  borders and edited notes — LibreOffice's PDF has the 4 shown slides.
- Through the window: `insertTableLandsARealTable` (Insert ▸ Table, the
  Table Design / Table Layout context, one undo step),
  `clickIntoACellAndTabThroughIt` (a real click into a cell, typing, Tab /
  Shift+Tab, typed header text in the header's look, Tab in the last cell
  adds a row, each cell edit one undo step),
  `aClickIntoAnUnselectedTableEditsTheCell` (one click selects and edits; a
  click on the frame edge only selects), `commandsActOnTheSelectedCells`
  (insert, merge, split dialog defaults, shading, borders with the pen
  colour, Header Row, distribute, delete — each one step, all undone back
  to the inserted table), `boundaryDragResizesAColumn` (a real drag: +30 pt
  to the left column, the right one gives it up, one step),
  `powerPointTableEditedAndSaved` (a column inserted beside the merged
  header stays outside it; typed text keeps the cell's look; saved `.pptx`
  reads back equal).

**Charts** (automated: `tst_pptx_charts`, `tst_show_chart_notes`):

- `editedDataReachesCachesAndWorkbook` (the fixture's chart given an
  embedded workbook with an Excel table, as PowerPoint embeds it): a changed
  value, a fourth category, a renamed and a new series read back equal; the
  formulas are `Sheet1!$B$1 Sheet1!$A$2:$A$5 Sheet1!$B$2:$B$5 …
  Sheet1!$D$2:$D$5`; one chart part and one embedding in the package (the
  stale ones not carried); the embedded workbook re-read through calc_io
  holds North / South region / East, Q4, 7.5, 9, the blank, 1.25 and 4 where
  the formulas point, the untouched "Quarter" header, and its table over
  A1:D5; shrunk again, the cells the data left are empty and the table is
  A1:C4 again.
- `unchangedChartIsCarriedVerbatim` (a moved chart: part and workbook byte
  for byte), `tableOfAChart` (the sheet, unique Excel-safe series names,
  `parseValue`), `kindChangesRebuildThePlot` (line, pie, scatter, stacked
  bar, doughnut: each validates, reads back equal and has the axes its kind
  needs), `libreOfficeConvertsTheEditedDeck`.
- Through the window, `editDataReachesTheChartAndTheFile`: Edit Chart Data
  lights with a chart, the Chart tab appears, the dialog opens on the
  chart's numbers; an edited value, a new series and Stacked column land as
  one undo step; the saved `.pptx` reads back equal with its workbook.

**Notes and the presenter** (automated: `tst_pptx_tables`,
`tst_show_chart_notes`, `tst_qindashow`):

- `editedNotesKeepTheirNotesSlide`: a line added between two notes lines —
  the notes slide keeps its slide image placeholder and the unchanged lines'
  runs as written; a slide without notes gets a notes slide on the deck's
  own notes master; both read back.
- `notesPaneUnderTheSlide`: the pane is under the slide, typing into it
  sets the notes as one undo step, View ▸ Notes hides and shows it;
  `hostWiresDeckNotesAndUndo` now undoes the notes before the slide.
- `presenterViewOnOneScreen`: Presenter View on the offscreen platform's one
  screen shows the presenter and not the player, the current slide's notes,
  next preview and timer; advancing shows the next notes and "End of the
  show".

**Effects** (automated: `tst_show_effects`, `tst_show_design`):

- `writtenWithPowerPointPresets`: Wipe (22/4, `wipe(up)`), Split (16/37,
  `barn(outVertical)`), Spin (`emph` 8, `animRot by="21600000"`), Grow/Shrink
  (`emph` 6, `by 150000`), `<p:wipe dir="l"/>`, `<p:split orient="vert"
  dir="out"/>`; schema-valid; read back with the same effects, steps,
  durations and transitions; unchanged, the timing is written verbatim.
- `travelsThroughFodp`, `drawnAsTheyPlay` (half a wipe shows the bottom,
  half a split the centre, emphasis shapes are there before their step, a
  spin ends where it began, a grown shape stays grown in the show but not on
  the finished slide); `newTransitionsPlay` (the player plays wipe, split
  and push through the clip and shows the slide whole) and Spin's 2 s.

**UI gates**: the structural fixtures `qindashow_{1280,520}.txt` were
regenerated deliberately (`QQO_UPDATE_FIXTURES=1`; the diff is the notes
pane — `slideNotes` moved from the side panel into `NotesPane` under the
slide in `SlideEditor`'s splitter); the ribbon gate (every menu command on
the ribbon, every icon real, every tab — Table Design, Table Layout and
Chart forced on — inside the ribbon at 1280 and 520 px) and the panel
export's validator (the Table menu; ids once in the tree) pass. Grabs
looked at (`QQO_GRAB_DIR`): `qindashow_1280` (the notes pane under the
slide), `qindashow_table_editing` (Medium Style 2's blue header and bands,
the caret in the added row, the Table Design / Table Layout tabs),
`qindashow_chart_data` (the sheet lettered A–D, the new Series 3, Stacked
column chosen), `qindashow_notes_pane`, `qindashow_presenter` (the current
and next slide, the notes, the timer and counter; offscreen it keeps the
window's declared size).

**On the desktop (manual, the owner):** open one of your decks with a
table and a chart in QindaShow; in the table click into a cell and type,
Tab to the next, insert a row, merge two cells, shade one, drag a column
boundary; on the chart choose Edit Chart Data…, change a number and add a
series; type a speaker note under a slide; save as `.pptx` and open it in
PowerPoint — the table keeps its style and your edits, the chart shows the
new numbers and PowerPoint's own Edit Data opens a workbook with the same
numbers, the notes are on the slide's notes page, and a Wipe / Spin you set
plays in PowerPoint's slide show. Then try Slide Show ▸ Presenter View on
one monitor.

## M66 Calc gaps gates (D-075)

Qualified on qinda (branch `m66-calc-gaps`, merged with `m60-office-formats`
6e3368f) with `QQO_OOXML_SCHEMA_DIR=~/scratch/qqo/ecma-xsd` and xmllint, as a
targeted build (only the targets below; qinda's disk is shared): **43/43
CTest targets passed, 104.24 s** (`ctest --preset dev -R` over every calc
target, `tst_ooxml`, the four `tst_docx_*`, and the calc_io consumers
`tst_books_io_reports`, `tst_plan_output`, `tst_qindabase_service`,
`tst_qindabase_interchange`). QtTest counts (init/cleanup included):

- calc_engine — `tst_calc_parser` 57, `_functions` 5, `_recalc` 12,
  `_numfmt` 7, `_csv` 8, `_structure` 18, `_rules` 13, **`_spill` 11**,
  **`_features` 10**: 141 passed.
- calc_io — `tst_calc_io` 9, `_styles` 6, `_rules` 7, `_charts` 5, `_tables`
  4, `_view` 4, `_images` 5, `_excel` 9, `_package` 9, **`_links` 4,
  `_outline` 3, `_protect` 3, `_carry` 7, `_carry_sheet` 6, `_arrays` 5,
  `_libre` 5**: 91 passed.
- QindaCalc — `tst_calc_window` 12 (1 skipped), `_sample` 3 (8 skipped
  without `QQO_SAMPLE_XLSX`), `_ui` 16, `_rules_ui` 6, `_menu_export` 3,
  `_tools` 4, `_agent` 5, **`_features_ui` 7**, and `calc_agent_process`:
  56 passed.
- `tst_ooxml` 24; `tst_docx_read` 14, `_write` 6, `_restyle` 3, `_corpus` 2
  (1 skipped without a corpus).

The gates, per item (every package below is built by hand in the test —
`excel_package.h`, `carry_fixtures.h` — and both the source fixture and our
saved package validate against the Transitional XSDs; `brokenWiring()`
finds no relationship id that fails to resolve):

- **Links** (`tst_calc_io_links`): an External URL, `mailto:`, a place
  (`'Q1 Sales'!B2`) with no relationship, a range link with a `#fragment`,
  display text and tooltip survive our save and read back equal.
  `tst_calc_features`: ranges and places follow inserted/deleted rows and
  columns and a rename; targets and `HYPERLINK()` resolve.
- **Outlines** (`tst_calc_io_outline`): levels, hidden and collapsed rows and
  columns, `outlineLevelRow/Col`, `summaryBelow/Right="0"`; engine: groups
  collapse and expand (inner collapsed groups stay hidden), levels follow
  structural edits.
- **Protection** (`tst_calc_io_protect`): Excel's SHA-512 hash attributes
  verbatim, the permission flags, `lockStructure`, `locked="0"` /
  `hidden="1"` cell formats; engine: our hash equals Excel's for a known
  salt (cross-checked by an independent script), the legacy verifier,
  locked cells under protection.
- **Carried parts** (`tst_calc_io_carry`, `_carry_sheet`): pivot table +
  cache + records (`refreshOnLoad="1"`, `<pivotCaches>`), slicers,
  timelines and a shape with their caches, `extLst` uris and anchors; the
  pivot's source follows a rename and inserted rows, and goes with a deleted
  data sheet (warned); query table + connection, external link, data model
  + custom XML; threaded comment + reply + persons, a form control (shape
  ids renumbered consistently across control, VML, idmap and drawing),
  printer settings; `.xlsm` keeps the VBA project, its signature and code
  names, and an `.xlsx` save leaves it out with a warning.
- **Dynamic arrays** (`tst_calc_io_arrays`, `tst_calc_spill`): Excel's
  `cm="1"` + XLDAPR read as dynamic, written back with prefixes and
  `xl/metadata.xml`; a blocked spill saved as `#SPILL!`; SEQUENCE, FILTER,
  SORT, SORTBY, UNIQUE, RANDARRAY, dependents of spilled cells, blocking
  and unblocking, spills moved by structural edits, `A1#`.
- **LibreOffice re-opens the outputs** (`tst_calc_io_libre`, headless 25.2.7
  to flat ODS, svp backend, private profile; skips without soffice): links
  (external and `#Locked.B2`), the collapsed row group, the protected sheet,
  `cell-protect` none / formula-hidden, every spilled value; the carried
  pivot table is imported as a data pilot over `'Sales Data'.A3:B6` (the
  range after the rename and two inserted rows) with its total; the
  query-table, sheet-parts and macro workbooks re-open with our edit.
- **QindaCalc UI** (`tst_calc_features_ui`, the real window): Insert ▸ Link
  writes the link and its look; a plain click selects, Ctrl+click follows
  through an injected URL opener (nothing is launched); a place switches
  sheet and cursor; `HYPERLINK()` follows its evaluated target; Remove Link
  takes the look; `javascript:` is refused with a message; Group, Hide
  Detail, the gutter's +/− and level-1 buttons, one undo step; column
  groups; Hide/Unhide Columns and the cursor stepping over them; a locked
  cell refuses input with a status message, an unlocked one accepts it, a
  hidden formula shows its value, Bold and Insert Rows are refused, a wrong
  password keeps the protection; the structure lock refuses a new sheet;
  spills, `#SPILL!` and undo in the grid.
- **Fixtures** regenerated deliberately (`QQO_UPDATE_FIXTURES=1`): at 1280 and
  520 the only change is the Review ribbon tab and the Cells group's Hide &
  unhide button. **Grabs** looked at: the link and protect dialogs, the
  collapsed outline with its gutter, spills with their border beside a link
  and a two-level gutter, and the Review, Data and Insert tabs at 520 px.
  The ribbon gate (`tst_calc_ui`) and the menu export (every exported id
  resolves, the Review menu included) are green.
- Manual cross-checks on qinda (not committed): LibreOffice (UNO) refuses a
  wrong password and accepts the right one on the SHA-512 sheet hash we
  wrote, and its own `.xlsx` export keeps that hash verbatim. LibreOffice
  25.2 imports no workbook structure lock from any `.xlsx` (SHA-512, legacy
  `workbookPassword` or none), so that flag is checked by our own reader.
- Not run: the laptop survey of the owner's workbooks (optional; the laptop
  was under load). Not verified: Microsoft Excel itself (none here).
- **Desktop check (owner):** save, in QindaCalc, an Excel workbook that has
  a pivot table with a slicer, links, a grouped outline, a protected sheet
  and a dynamic-array formula; open it in Excel: the pivot table refreshes
  without a repair prompt and the slicer filters it, links open (a place
  jumps), the outline's +/− and level buttons work, the sheet asks for its
  password and accepts it, the formula spills; an `.xlsm` keeps its macros
  (QindaCalc never runs them). In QindaCalc on the desktop, Ctrl+click a
  link opens the browser, and the outline gutter reads in dark and light
  themes.

## M65 Diagram and Base gates (D-073, D-074)

Qualified on qinda (branch `m65-visio-base`, merged with `m60-office-formats`
1e398a9) with LibreOffice and `pdftotext` present and mdb-tools absent.
Targeted builds only (qinda's disk is nearly full, so the suite was not
rebuilt whole): the 23 CTest targets M65 touches all pass, no warning from
the M65 files. QTest totals (test functions plus init/cleanup):
`tst_ooxml` 23 (1 skipped: the schema helper without
`QQO_OOXML_SCHEMA_DIR`), `tst_launcher` 8, `tst_diagram_model` 12,
`tst_diagram_ops` 13, `tst_diagram_output` 10, `tst_diagram_visio_read` 12,
`tst_diagram_visio_write` 6 (the LibreOffice check ran),
`tst_diagram_visio_roundtrip` 7 with `QQO_VISIO_CORPUS` (6 + 1 skipped
without), `tst_qindadiagram_host` 10, `tst_qindadiagram_menu_export` 4,
`tst_qindadiagram_ui` 9, `tst_base_types` 6, `tst_base_file` 12,
`tst_base_schema` 11, `tst_base_records` 9, `tst_base_query` 9,
`tst_base_io` 7, `tst_base_access` 7, `tst_qindabase_service` 9,
`tst_qindabase_interchange` 6, `tst_qindabase_host` 7,
`tst_qindabase_menu_export` 4, `tst_qindabase_ui` 13.

**Visio (automated)** — on hand-built packages (`visio_fixture.h`):

- `tst_diagram_visio_read`: masters lend cells, rows and text (deleted rows
  stay deleted); style chains; groups flatten with composed transforms;
  connectors glue through `<Connects>` and `PAR(PNT(…))`/`_WALKGLUE`; text
  runs, block and fields; every geometry row kind becomes a path; pictures
  keep their bytes; page names, sizes and scale; themed colours; the
  2003–2010 formats refused with the message.
- `tst_diagram_visio_write`: a fresh drawing's package (content types,
  properties with `RecalcDocument`, the six standard style sheets, explicit
  geometry, text, glued connectors with `<Connects>`, pictures, page size;
  cells before sections), template and macro kinds, DrawingDocument open /
  save / crash recovery, and **LibreOffice**: the fresh and the edited
  export converted to PDF headless, every label found by `pdftotext`.
- `tst_diagram_visio_roundtrip`: an unchanged drawing writes every shape
  element as read; an edit rewrites only what changed; a moved group moves
  as one; a resized page keeps shapes in place. Corpus (`QQO_VISIO_CORPUS`,
  run locally on two public Microsoft Visio 2013 sample files, never
  committed): **2 files, 2 pages, 41 shapes, 14 connectors, 0 failures**
  (read, write, re-read, compare).
- `tst_qindadiagram_host` `visioDrawingsOpenAndSave` (open, edit, save,
  reopen, the status-bar warnings) and `tst_qindadiagram_ui`
  `visioDrawingRenders`.
- Looked at: `qindadiagram_visio_1320` (the fixture in the window),
  LibreOffice's renders of the fresh and the edited export and of the two
  sample drawings after a round trip.

**Base (automated)**:

- `tst_base_types` `fileFieldsKnowWhatTheyHold` (the type row, signatures,
  summaries, sizes, names, the 32 MB bound) and `tst_base_records`
  `fileFieldsPersistUndoAndStayOutOfReads` (FILE columns, BLOB storage,
  reads that summarise, undo, refusals, filter by presence, a rebuild, no
  conversions, the form mirror leaves them out).
- `tst_base_access` over hand-written captures of mdbtools 1.0's output
  (`mdb-schema … postgres`, `mdb-export -b hex/-b strip`, `mdb-queries`):
  the schema parser (types, required, descriptions, keys, indexes,
  enforced and unenforced relationships), the query conversion (criteria,
  TOP, sorts, expressions, Between, aliases for renamed tables, and every
  refusal with its reason), a whole import through fake mdb-tools programs
  with the real command lines (design, AutoNumber values, Currency vs
  sub-cent decimals, dates, GUIDs, OLE bytes as a file field, a multi-field
  index, the cascade relationship, four converted queries that compile and
  run, five reported ones and the hidden `~sq_` one skipped, a one-step
  undo), and the no-schema fallback.
- `tst_qindabase_interchange`: Excel format codes and serials; an Excel
  sheet (a cover sheet first, a blank row, every cell kind) proposes the
  `id` key, Short text (a leading-zero code too), Date, Date & time,
  Currency, Decimal number, Yes/No, Long text and a mixed column as text,
  and imports as one step; `.xls` refused; a table of
  every type exported to `.xlsx` and imported again has the same types and
  values; file fields through the service (insert, preview, save, remove,
  undo, the 32 MB refusal, the datasheet's text, icon and filter, CSV
  export).
- `tst_qindabase_ui` `excelAccessAndFilesRender`; the ribbon gate (every
  new command on the ribbon) and `tst_qindabase_menu_export` (56 commands,
  each once, each triggering).
- Fixtures `qindabase_1280/520.txt` regenerated deliberately
  (`QQO_UPDATE_FIXTURES=1`): the hidden datasheet file panel and form file
  strip, the Home tab's File field group, three large Home buttons squeezed
  one step at 1280 px, three fewer grid rows at 520 px under the taller
  ribbon.
- Looked at: `qindabase_excelimport_1280` (sheet chooser, cell-typed
  columns, first rows), `qindabase_import_1280` (CSV with the preview),
  `qindabase_accessreport_1280`, `qindabase_filefield_1280` (icon in the
  cell, thumbnail panel, File field group enabled) and
  `qindabase_formfiles_1280`.

**Desktop checks (owner, not run here)**: open an exported `.vsdx` (fresh
and edited) in Microsoft Visio — no repair prompt, shapes, text, glue and
pictures as shown; open a `.vsdm` and check its macros are still there;
double-click a `.vsdx` in the file manager (MIME → QindaDiagram); with
`app-office/mdbtools` installed, import a real `.accdb` and an old `.mdb`
and read the report; open QindaBase's `.xlsx` export in Excel (dates are
dates, money shows its symbol); insert a large photo into a file field and
check the thumbnail and Save File As in the dark and the light theme.

## M64 Mail essentials gates (D-072)

Qualified on qinda (branch `m64-mail-essentials` over `m60-office-formats`):
the mail and launcher targets only (`ctest --preset dev -R "mail|launcher"`,
the lead qualifies the whole suite after merging): **25/25 CTest targets
passed (43.8 s), 468 QtTest cases, 0 failed** (counts include init/cleanup).
New M64 programs: `tst_mail_messages` 13, `tst_mail_contacts` 14,
`tst_mail_contact_csv` 8, `tst_mail_contact_store` 15, `tst_mail_msg` 49,
`tst_mail_html` 137, `tst_qindamail_files` 11, `tst_qindamail_people` 7,
`tst_qindamail_meetings` 5; extended: `tst_qindamail_host` 10,
`tst_qindamail_ui` 16, `tst_launcher` 8; unchanged and green: the M43/M44
mail, Exchange and QindaMail programs. The M64 programs passed five
repeated runs without a flake. Build warnings: none.

- **Library** (`tests/office_mail`, no network, every fixture written by the
  test): `tst_mail_messages` — the RFC 5322 reader (headers, encoded words,
  alternative/related structure, Content-ID, `start`, a calendar part, an
  attached message, garbage and 40-level nesting without a crash) numbers
  every part exactly as `QindaTK::Mime::parse` does; the writer is
  deterministic, CRLF-only and reads back through both readers (inline
  parts, attached messages, Exchange-only names as empty groups); mbox
  separators, `>From` unescaping, oversized and counted limits; the renderer
  resolves `cid:` pictures, blocks remote ones until allowed, shows attached
  pictures below and escapes and links plain text. `tst_mail_html` — the
  sanitizer against a hostile corpus (scripts, handlers in every quoting,
  obfuscated `javascript:`, CSS `url()`/`expression()`, `base`, `meta`,
  forms, SVG, tracking pixels, hidden preheaders), each output loaded into a
  `QTextDocument` whose resource requests are recorded: no http(s), file or
  script URL is ever asked for unless pictures are allowed. `tst_mail_msg` —
  MS-CFB v3/v4 (mini stream, DIFAT, every corruption and truncation failing
  cleanly), MS-OXMSG mapping, MS-OXRTFCP (the specification's vectors, CRC
  and bounds), MS-OXRTFEX de-encapsulation. `tst_mail_contacts` — vCard 2.1
  (Outlook: QUOTED-PRINTABLE, CHARSET, base64 photo), 3.0, 4.0, folding,
  round trips, unknown properties, Outlook/Google CSV, the store's bounds,
  merge, search and persistence.
- **App** (`tests/qindamail`): `tst_qindamail_files` — `.eml` kept with its
  source (formatted body, cid picture, attachments read from the source,
  same file = same message, survives a restart), Save Message As writes the
  original bytes (and a source-less POP3 message from its record), Save All
  with unique names and without in-body pictures, an mbox into its own
  folder (and "(2)" for a second one), pictures fetched only after Show
  pictures (an injected fetcher; no network) and "always for this sender"
  kept, links only for http(s), an IMAP message downloaded whole once
  (`RFC822.SIZE`, then `BODY.PEEK[]`) from a local IMAP server and its
  attachments then read from the kept source, an Outlook `.msg` (built by
  the CFB writer) opened as an ordinary message — formatted body, cid
  picture, attached message, the same file twice = one message, saved as
  `.eml` and read back, a truncated file refused with a notice — and the
  selected message printed to PDF. `tst_qindamail_people` — contacts beside the mail
  store, Add Sender (once), suggestions (contacts first, then mail, one entry
  per address, the TokenField's later-turn contract), a `.vcf` handed to the
  app opens People, the People workspace selects, edits, saves and starts a
  new contact in the real window, and typing "tur" in the composer's To
  field offers "Alan Turing <alan@example.org>", which a click turns into a
  recipient (`qindamail_composer_suggestions`). `tst_qindamail_meetings` — an invitation
  over IMAP: Accept puts it in the calendar and sends METHOD:REPLY with
  PARTSTAT=ACCEPTED through SMTP (local fakes), Tentative keeps one event,
  Decline removes it; an invitation opened from a file updates the calendar
  only, and its later CANCEL removes the meeting without sending anything; an event with invitees goes out as METHOD:REQUEST (organizer,
  RSVP attendees, SEQUENCE 0) and as "Updated invitation" with SEQUENCE 1
  the second time. `tst_qindamail_host` — 41 command ids with shipped icons, unique
  shortcuts (Ctrl+4, Ctrl+Shift+C, F12), print enabled by a selection, the
  People menu in the panel export (the desktop's validator accepts it, every
  id resolves). `tst_qindamail_ui` — HTML mail renders formatted on paper
  with the cid picture, the pictures bar blocks the remote banner until Show
  pictures is clicked (1280 and 520 px); an invitation shows its meeting
  card (the calendar part is not listed as an attachment) and Accept puts it
  in the calendar (`qindamail_meeting_1280`); the ribbon gate (coverage, icons,
  520 px squeeze) holds in Mail, Calendar, Tasks and People; fixtures
  `qindamail_{1280,520}.txt` regenerated (`QQO_UPDATE_FIXTURES=1`) and the
  diff reviewed.
- **Grabs reviewed** (`QQO_GRAB_DIR`, qinda, offscreen software renderer):
  `qindamail_html_blocked_{1280,520}` (HTML on paper: heading, bold,
  italic, the inline cid picture, the blocked banner's alt text, list, link;
  the pictures bar), `qindamail_html_pictures_{1280,520}` (the banner after
  Show pictures, the paper still wrapping the body), `qindamail_people_{1280,520}`
  (list with initials, the card with typed e-mail rows), and the existing
  mail/calendar/tasks/composer/account grabs. At 520 px the mail panes now
  stack (folders · list · reader) so the reader and its bar stay inside the
  window. Found and fixed while looking: Tk.Flex sizes children from their
  implicit size (paper, avatar, photo used `height:` and collapsed).
- **Owner's files** (laptop, parsed in place by a throw-away CLI built from
  the parser sources only, aggregate counts only): 23 `.eml` — 23 parsed,
  0 failures; 17 with an HTML body, 5 text only, 1 without a body; 6 with
  inline pictures, 9 inline parts, all 9 `cid:` pictures resolved; 2 with
  attachments (3); remote content blocked in 15; part numbering identical to
  `QindaTK::Mime::parse` in all 23; the RFC 5322 writer round trip identical
  (subject, bodies, attachments) in all 23; slowest sanitize 1 ms. The one
  `.msg` file there is neither an Outlook compound file nor a mail message,
  so the Outlook path is covered by the generated files of `tst_mail_msg`
  and `tst_qindamail_files` only.

**Manual, on the desktop** (with the owner): open an Outlook `.msg` from
the file manager (body, attachments, an attached message); import a vCard
exported from Outlook (2.1, with a photo) and an Outlook CSV; open an HTML
newsletter (pictures blocked, Show pictures, Always show from this sender,
then Stop); click a link (browser) and a `mailto:` link (composer); type two
letters of a contact in To and pick the suggestion; Print Preview and print
a message with an inline picture; Export as PDF; Save Message As, then open
the `.eml` in Outlook; import a Thunderbird mbox; accept a meeting invitation
from a real account and check the organizer's calendar; invite a colleague
from the event dialog and accept on their side.

## M62 PowerPoint interchange gates (D-070)

Qualified on qinda (branch `m62-powerpoint-interchange`, rebased onto
`m60-office-formats` 4c066e3) with `QQO_OOXML_SCHEMA_DIR=~/scratch/qqo/ecma-xsd`
and xmllint: **152/153 CTest targets passed, 369.50 s** (full
`cmake --build --preset dev`, then `ctest --preset dev`; no warning from
the M62 files). The one failure is not M62's: `tst_write_pagination`
`breaksStayOutOfTheFiles` (a reopened `.docx` lays out 0 keep-with-next
breaks where 1 is expected) fails the same way on 4c066e3 alone in the
same build tree. On 906a9f3, before that commit, the branch passed
152/152 (372.39 s). QTest totals (test functions plus init/cleanup), none
skipped — LibreOffice and the schema step ran: `tst_fodp` 7,
`tst_show_model` 8, `tst_pptx_read` 17, `tst_pptx_write` 9, `tst_ooxml` 21,
`tst_qindashow` 12, `tst_show_ui` 19, `tst_show_design` 10,
`tst_show_menu_export` 3, `tst_show_tools` 3, `tst_launcher` 8. Each step
commit below was also built on its own and passed these suites as they
stood at that step.

**Step 1 — `.fodp`** (automated: `tst_fodp`, `tst_show_model`):

- `roundTripIsLossless`: a deck with rotated shapes, lines and arrows in all
  four directions, alpha fills, invalid colours, spaces/tabs/line breaks,
  five alignments, three outline levels of bullets, an un-bulleted level,
  empty paragraphs and runs, builds, groups, extras and a master whose id
  starts with a digit reads back `==` the model, and writing it again
  reproduces the file byte for byte.
- `writesValidOdf`: every `draw:style-name` / `text:style-name` /
  `text:list` style / marker / master page the body names is defined; no
  `fo:` attribute on `text:span` / `text:p`; every `svg:` length has a unit;
  a rotated shape has `rotate … translate` and no `svg:x`.
- `readsPreM62Files` (unit-less cm read as cm, the unlinked style adopted,
  the old clockwise rotation kept) and `readsLibreOfficeStyles` (parent
  chains, `rotate(π/6) translate(5cm 5cm)` = 330° clockwise centred at
  (7.232 cm, 4.866 cm), a start-only marker, list levels without a label,
  `draw:g`, `text:s` in notes).
- `shippedTemplatesLoadAtSize`: both templates are 720×405 pt with every
  shape inside the slide and every length carrying a unit.
- `fodpConvertsToPptx` (LibreOffice live): after `.fodp → .pptx` the title
  box is at (40, 30) pt and the rectangle at (60, 140) pt with its fill.
- Looked at: LibreOffice's PDF of a regenerated template, and of a deck
  with a 30° clockwise rectangle, both arrow directions and filled shapes.

**Step 2 — the model and the renderer** (exercised through step 3's
fixture; the pre-M62 suites stay green with true point sizes):

- `rendersEverySlide`: every fixture slide draws on the master's ivory
  background with the master's logo, none blank; the grabs
  (`pptx_read_slide1..5.png`, `QQO_GRAB_DIR`) were looked at: placeholder
  text at the master's and layout's sizes, bullets and numbering, the merged
  table in the default style, the cropped picture, the nested group, the
  chart from cached values, the gradient rounded rectangle and the dashed
  connector.

**Step 3 — the native reader** (automated: `tst_pptx_read`, a package
built by hand in `pptx_fixture*.h`: master, layout, theme, five slides,
notes, a picture, a chart part, an unknown frame):

- `placeholdersInheritFromLayoutAndMaster`: a title takes the master's
  position and 44 pt, a body the layout's position and its 20 pt accent2
  level-1 style, `normAutofit` scale kept.
- `themeColoursWithLumMod` (accent1 at 75 % luminance through the colour
  map), `bulletsAndAutoNumbering` (`arabicPeriod`, `alphaLcParenR` from 3,
  bullet characters per level, a line break, superscript),
  `tableWithMerge` (grid span and `hMerge`, PowerPoint's default style
  supplied when only named), `croppedPicture`, `nestedGroup` (child
  transforms two levels deep), `chartFromCachedValues` (categories, two
  series, colours), `unknownFrameIsPreserved` (fragment and part kept),
  `styleMatrixConnectorAndHyperlink` (`p:style` fill/line/font references,
  connection sites, dash, tail end, a click hyperlink),
  `notesHiddenTransitionsBuilds`, `readsDeckAndMasters`,
  `refusesWhatIsNotAPresentation`.

**Step 4 — the native writer** (automated: `tst_pptx_write`, `tst_ooxml`):

- `roundTripIsEqual`: fixture → model → `.pptx` → model is `==`, twice.
- `unknownFrameComesBackByteForByte`: the unknown graphic frame is written
  as it was read.
- `editsAreWrittenAndTheRestKept`: a moved text box, a retitled placeholder
  (still a placeholder, still 44 pt from the master), a recoloured group
  member, an edited table cell, a deleted and an added slide — the edits
  read back, everything else `==`, the hidden slide untouched.
- `generatedDeckReadsBack`: a QindaShow deck (no source package) gets a
  generated master, layouts, theme and notes master and reads back.
- `packagesValidate` (`QQO_OOXML_SCHEMA_DIR`): the round trip, the edited
  deck, the generated deck and the fixture through `.fodp` validate against
  the ECMA-376 Transitional schemas (Markup Compatibility processed).
- `powerPointRules`: `sldId` ≥ 256, unique `sldMasterId`/`sldLayoutId` ≥
  2147483648, one layout relationship per slide, unique shape ids per
  slide, notes slides → notes master, a content-type override per part —
  for the fixture, an empty deck and the fixture through `.fodp`.
- `libreOfficeConvertsToPdf` (LibreOffice live): our `.pptx` of the fixture
  gives 4 pages (the hidden slide left out), the generated deck 2, and the
  fixture's `.fodp` 4.
- `tst_ooxml`: `keepsBracedGuidAttributes`, `copierResolvesMappedParts`.

**Step 5 — QindaShow** (automated: `tst_qindashow`, `tst_show_ui`,
`tst_launcher`):

- `documentPptxSave`: an untitled deck saves as a real `.pptx` (`PK`),
  reopens with its notes and hidden slide, and saves again carrying what it
  was opened from.
- `recoveryAndFiltersPreferPptx`: the journal is a `.pptx` under the
  journal's binary bound, a pre-M62 `.fodp` journal still restores, `.pptx`
  is the first save filter and `.ppt` opens.
- `controllerSkipsHiddenSlides`; `textBridgeKeepsRuns` (an edit keeps
  bullets, numbering, spacing, indents, baseline, underline, links).
- `powerPointDeckOnTheCanvas`: the fixture opens in the real window (5
  slides), slides 1, 2 and 4 grabbed show the ivory master; the title edits
  in place inside its 7.2/3.6 pt insets and an unchanged edit leaves the
  document clean; the table is not edited as text.
- `tst_launcher`: `.ppt` opens QindaShow.

**`.fodp` keeps the extended model** (automated: `tst_show_model`,
`tst_pptx_read`, `tst_fodp`):

- `clipboardCarriesEveryShape`: the clipboard codec that `qq:shape` uses is
  total for the M62 model — each of the fixture's 10 shapes (table, chart,
  group, preserved frame, connector included) pastes back `==` but for its
  identity.
- `fodpCarriesTheOfficeModel`: an Office arrow with adjust values, flip,
  gradient, dashed outline and rich text, a merged table, a hidden slide
  with its own background, a master with a gradient and a decoration, a
  layout — read back `==` and re-written byte for byte; LibreOffice sees a
  `right-arrow` and a hidden page.
- `savedAsFodpLooksTheSame`: every fixture slide saved as `.fodp` draws
  pixel for pixel as before, the file re-writes byte for byte, and the
  `.pptx` written from it keeps the master's logo and background.
- `readsLibreOfficeStyles`: LibreOffice's `right-arrow` and `ooxml-chevron`
  read as those presets; `presentation:visibility="hidden"` hides a slide.
- Looked at: LibreOffice's PDF of the fixture's `.fodp` (master background
  and logo on every page, the table, group and chart as pictures, the
  rotated rounded rectangle), and of every mapped ODF shape type.

**Real decks** (a laptop-only probe; the decks never leave the laptop and
only counts are recorded): the owner's 18 decks — 333 slides, 7834 shapes
(4312 text boxes, 1240 preset shapes, 816 ellipses, 794 rectangles, 584
pictures, 66 lines, 22 tables) — all read without a warning, round-trip to
an equal model and write packages with 0 schema errors; saved as `.fodp`,
333 of 333 slides draw pixel for pixel the same, all 18 re-write byte for
byte, and the `.pptx` written from the `.fodp` reads back and validates for
all 18. Seven sample decks (139 slides, 1336 shapes, 16 charts, 22 tables):
all read, round-trip equal and draw the same through `.fodp` (139 of 139);
5 of their written packages report schema errors (3, 6, 3, 2, 2), all in
chart parts carried verbatim, which fail identically in the samples
themselves (`c15:leaderLines` in a chart extension).

## M61 Excel interchange gates (D-069)

Qualified on qinda (branch `m61-excel-interchange`, merged with
`m60-office-formats` 2d47dfa) with `QQO_OOXML_SCHEMA_DIR=~/scratch/qqo/ecma-xsd`
and xmllint: **143/143 CTest targets passed, 342.37 s** (full
`cmake --build --preset dev`, then `ctest --preset dev`). The calc gates:
`tst_calc_io_excel` 9/9 and `tst_calc_io_package` 9/9 (7 test functions
each plus init/cleanup), the seven older calc_io programs with the schema
step on every package, `tst_calc_parser` 57, `tst_calc_structure` 18,
`tst_calc_functions` 5 (519 fixture rows), and the eight QindaCalc app
targets (`tst_calc_window`, `_sample` — skipped without `QQO_SAMPLE_XLSX` —,
`_ui`, `_rules_ui`, `_menu_export`, `_tools`, `_agent`, `calc_agent_process`).

- **Schema gate, every calc_io test.** `QQO_VERIFY_XLSX_SCHEMA(path)` follows
  each of the **35** package writes across the nine calc_io test programs;
  every part with an ECMA-376 root validates against the Transitional XSDs
  after Markup Compatibility preprocessing (`tests/calc_io/calc_io_schema.h`).
  One documented allowance: `xml:space` on SpreadsheetML `<t>`, which Excel
  writes and `sml.xsd` does not declare. Only the schema step skips without
  the XSDs or xmllint.
- `tst_calc_io_excel` (**7 functions**, packages built by hand the way Excel
  writes them, `excel_package.h`): untyped numbers, shared strings with rich
  and phonetic runs, multi-run inline strings, `t="b"/"e"/"str"/"d"`,
  `_x000D_`, typed cached results written back (`t="str"/"b"/"e"`); `_xlfn.`,
  `_xlfn._xlws.` and `_xlpm.` stripped and restored, an unknown prefixed
  function verbatim, typed formulas prefixed, no `;` in any saved formula;
  text starting with `=`, URLs, HTML and control characters stay text; a
  structured reference and intersection formulas (shared, token-shifted)
  stay formulas; `$A:$A` evaluates; shared formulas keep their parentheses;
  a formula on an earlier sheet depends on a later one; the spelling
  transforms both ways (nested LET, LAMBDA calls, structured references,
  array constants).
- `tst_calc_io_package` (**7 functions**): the source theme and properties
  survive (no "Qt Xlsx Library", Application QindaCalc); seven defined names
  keep scope, hidden, comment and body and evaluate (sheet-scoped,
  constant, formula, `_xlfn.` in a name); `'2024'`, `'Q1 Sales'`, `'It''s'`
  quoted in print areas, titles and names; table column names from their
  header cells (`name2`, `2024`, `Column4`); long and comma lists written as
  ranges, a range list on a later sheet kept live; comment VML with
  `<legacyDrawing>`, 1500 notes taking two shape-id blocks; a dialog chart
  plus a picture make a well-formed drawing.
- Engine: `tst_calc_parser` (printing keeps grouping — 25 data rows —,
  anchored whole columns/rows, sheet-name quoting), `tst_calc_structure`
  (quoted-sheet references follow inserts and renames; defined names
  evaluate and follow inserts, moves and removal), `tst_calc_functions`
  (**121** new LibreOffice-oracle rows in `functions_m61.tsv`, 519 rows in
  all; `excelRulesBeyondTheOracle` for TEXTBEFORE/TEXTAFTER and the cases
  where LibreOffice 25.2 departs from Excel's documented answer).
- QindaCalc: the undo snapshot and the recovery payload carry the defined
  names, the source theme and properties, and validation list sources; the
  QindaCalc app tests stay green.
- LibreOffice cross-check (qinda, manual, not committed): every package the
  two new tests save converts with headless LibreOffice 25.2.7 to CSV with
  the values the engine computed (names 6/60/0.07/3/1, shared formulas
  14/22/−5/−1723, quoted names, table headers, text kept as text).
- Laptop survey (optional gate; the owner's 29 `.xlsx`, read in place,
  aggregate counts only, `calc_io_survey`): before — 0 load failures, 15
  `#NAME?` cells, 8,261 text cells that read as numbers, 54–61 error cells
  varying by run; after — 0, 0, 2,880 (all stored as text by Excel itself),
  12 (all `=NA()`), identical on every run.
- Not verified: opening the saved packages in Microsoft Excel itself (none
  available here). On the desktop: open an Excel-made workbook, save, reopen
  in Excel and LibreOffice; check notes show, a long dropdown offers its
  items, the theme fonts and the title/author in File ▸ Info.
## M60 Word interchange gates (D-068)

Laptop (incremental, against Portage-installed QindaTK): `tst_ooxml` 18/18,
`tst_docx_read` 13/13, `tst_docx_write` 6/6 with every written package
validated against the ECMA-376 Transitional XSDs (`QQO_OOXML_SCHEMA_DIR`),
`tst_write_docx` 7/7 (+1 opt-in render), the QindaWrite suite 9/9.

**Real documents** (`tst_docx_corpus` over the owner's 590 `.docx`, 96 %
written by Microsoft Word; counts only, content never copied): 590 read, 0
failures, ~1 s per document worst case; 135,604 paragraphs, 8,792 tables, 545
pictures, 12,470 list items, 505 preserved objects. Every document written
and re-read with identical plain text, table count and picture count.

**Visual review** (`QQO_WRITE_RENDER_DOCX`, compared page by page with
LibreOffice's rendering of the original): a developer spec, a developer
brief, a 25-page training guide and a 14-page forms packet. Page counts
match on three; the guide differs by keep-with-next (known limit). Fixed on
the way: lost cell shading/merges when a cell's first paragraph format was
set, prefixed OPC package parts LibreOffice refused, first-block spacing,
collapsed empty paragraphs after tables, row heights, paragraph borders,
header overlap, cover-page headers, PDF page size (px passed as points).

**Headers and footers in place:** `tst_write_story` 4/4 — Edit Header
switches the editing control onto the default header, typing and PAGE /
NUMPAGES fields land there (the body untouched), Close returns, the saved
`.docx` reopens with "Acme — page {page} of {pages}"; the first page edits
its own slot when different-first-page is on; a double-click on the top
band opens the header, Esc closes, the bottom band opens the footer and a
double-click on the text returns; Page Setup replacing the header closes
the editor first (the control stays alive on the body). Looked at: the page
with the header open (header text, dashed boundary, "Header" tab, the body
washed out). Desktop check (owner): double-click a footer in a real
document, edit it, save, open in Word.

**Document styles:** `tst_docx_restyle` 3/3 — the document's own Heading 1
(16 pt, its theme colour, keep-with-next) replaces the paragraph's direct
centring, the run's own bold stays, the next paragraph's folded spacing
follows, the output says `<w:pStyle w:val="Heading1"/>` only and validates,
and it reads back as Heading 1. `tst_write_review` checks that a style
applied to a written line restyles the text itself (it used to change only
the paragraph mark).

**Pictures:** `tst_write_picture` 3/3 — hit test and selection, a corner
handle scales in proportion and a side handle stretches, each drag one
undo step; a click selects through the page item and a double-click asks
for the Picture dialog; size and alt text land in the saved `.docx`
(`descr`, `cx`); a Word picture resized keeps its crop and name with both
extents patched. `tst_write_ui` adds the Picture command (enabled only with
a picture selected, the dialog opens, `applyPicture` resizes). Looked at:
the dialog over a selected picture (handles, no selection tint).

**Comments:** `tst_docx_comments` 8/8 (XSD-validated on qinda) — ranges
over two paragraphs, reference marks, a reply and its resolved state read;
an untouched set copied byte for byte; an edited, resolved or new comment
written from the model; a comment whose text and mark were deleted dropped;
a comment marked only in the header kept through a rewrite.
`tst_write_comments` 3/3 through the real window — a Word document's
comment listed with its author and quoted text, Show Comments opens the
pane with its card, New Comment enabled only with a selection, a new
comment, a reply, a resolve and an edit land in the saved `.docx` (three
comments, the reply's parent, the resolved flag), Delete removes the thread
and keeps the text. The fixtures gain the hidden Comments dock (+7 rows
each) and `tst_write_menu_export` resolves the five new Review ids. Looked
at: the pane beside the page (the Word comment's card with its quote, the
new card, the commented text shaded). Desktop check (owner): open a
reviewed Word document, reply to a comment and resolve another, save, open
in Word — the thread, the reply and the resolved state as written.

**Word forms (D-080):** `tst_docx_controls` 7/7 — a block-level control
around two paragraphs and a table (the table tagged, its cell not), inline
check box, drop-down, date and bound plain-text controls read with kinds,
symbols, items, formats and text; an unchanged save writes every `w:sdtPr`
back identically and keeps the block control around the table; a ticked
box, a chosen item, a date and new text write `w14:checked="1"`,
`w:lastValue`, `w:fullDate` and drop `w:showingPlcHdr`/`w:dataBinding`; a
copied check box is written twice with one `w:id`; `controlAt` finds each
span. `tst_write_controls` 3/3 through the real window — a click beside the
check box does nothing, one on its symbol ticks it and Undo clears it; the
list opens at the click with its three items and an item replaces the
placeholder; the calendar opens and a day lands as `10/8/2026`; a click on
a text placeholder selects it and typing replaces it in ordinary ink; the
saved file carries every state. The fixtures gain `FormFieldPopup` (+1 row
each). LibreOffice renders the edited form (☒, Green, 10/8/2026). The
owner's 590 `.docx` (8 with content controls) read and round-trip with 0
failures, 0 text/table/picture changes and 0 schema-invalid packages
(`QQO_DOCX_CORPUS_VALIDATE`); qinda: 189/189 targets at 1d629a3. Looked
at: the list menu at the click; the calendar popover. Desktop check
(owner): open a Word form, tick a box, pick from a list and a date, save,
open in Word — the boxes, choices and date as set, no repair prompt.

**HTML autospacing:** `tst_docx_read` `autoSpacingFollowsHtmlRules` — 14 pt
between auto-spaced paragraphs (the larger of two, not the sum), none
between items of one list, none at a table cell's top and bottom. The
owner's worst-paginated document, a Word file converted from HTML (Word: 25
pages), went from 37 pages in Write to 24. Over the 567 documents: 383
exact / 101 off by one / 47 shorter by 2+ / 36 longer by 2+ (3,630 pages;
Word 3,666); on the 211 whose rendered page breaks agree with Word's count,
156 exact and 198 within one (were 141 and 186).

**Line metrics:** `tst_docx_read` `linesFollowWordsFontMetrics` — a laid-out
line pitch equals Word's single line for the drawn font × the paragraph's
own multiple, and the saved paragraph carries no spacing it did not have.
Page counts against Word's own (`QQO_WRITE_PAGES_CORPUS`, 567 documents):
before 369 exact / 94 off by one / 44 shorter by 2+ / 60 longer by 2+
(3,951 pages); with Word's line metrics 354 / 106 / 47 / 60 (3,910; Word
3,666).

**Fonts:** `media-fonts/crosextrafonts-carlito` and `-caladea` (metric
clones of Calibri and Cambria) are installed on both machines through
Portage; with them the 25-page guide lays out on 25 pages, as in Word.

**Pagination (keep rules):** `tst_write_pagination` 8/8 — a keep-with-next
paragraph, a run of them, an orphaned first line, widow control switched
off, a table split after its keep-with-next title row, no break in the
`.docx` or HTML, a reopened file laid out again, one Undo taking back an
edit together with its breaks and Redo intact, 3,000 paragraphs (75 pages)
in under 0.1 s. Against the page counts Word itself recorded in the four
review documents (`docProps/app.xml`: 5, 4, 25, 15) Write now lays out 5, 4,
23 and 14; LibreOffice 5, 4, 25, 14. The guide's first eight pages break
exactly where LibreOffice's do (they did not before); the rest of the gap
is line metrics: Calibri is not installed on either machine and its
substitute sets lines about 5 % shorter (11 pt: 17.0 px vs Word's 17.9 px).

**QindaNote Word export (M65):** `tst_note_word` 3/3 (XSD-validated; the
page's title, Heading 2, list, typed text, checklist, picture and handwriting
read back), the Note suite 16/16 with the ribbon/squeeze gate and the
`sessionExportWord` fixture row. Looked at: the exported page rendered by
LibreOffice (title, blue Heading 2 at 16.5 pt, bullets, ☑ line, picture,
italic "Handwriting" caption and the ink picture).

On the desktop (owner, Microsoft Word): open a `.docx` saved by QindaWrite
in Word — no repair prompt; styles, lists, headers with logo, page numbers,
footnotes and tracked changes as written. Open a QindaNote page exported as
Word: headings in the navigation pane, picture and handwriting present.

## M59 QindaNote AI gates (D-065)

Qualified on qinda with Portage-installed QindaTK r14 (the r13 agent SDK):
**134/134 full-suite targets passed, 374.70 s**. After the model-prompt and UI
refinements, **14/14 Note/live-notes targets passed, 55.77 s**. Reviewed the
1280x800 and 520x800 follow-up PNGs: preview, kind picker and Accept/Discard
fit; the narrow view preserves page space by hiding the other side panels.
Geometry evidence: `TextArea#sessionDraftPreview at 968,334 304x140.625`
in the 1280 px window; `at 212,411 300x140.625` in the 520 px window.
Final optional-capture cleanup passed the three live/session/follow-up targets
(22.40 s); the two geometry cases passed separately with QML warning failures
enabled.

Five synthetic workflows ran through the actual Note/model path using Ornith
on qinda; planning/coaching were rechecked after grounding refinements.
[Recorded inputs, outputs and observations](verification/qindanote-ai-20260929.json)
include the initial failures. The final planning sample retains the undated
promise, leaves the signing-fix owner unknown and preserves the proposed date
as a proposal. Models still sometimes add unrequested recap/boilerplate;
these examples do not establish a universal accuracy or latency guarantee.

- `tst_note_followup`: real Note window and HTTP provider; read-only questions
  include stored speech; bounded evidence retains head/tail and marks gaps;
  no mutation before review, source preserved, no duplicate Accept;
  human edits/navigation/cancel discard stale replies; missing/empty model
  output releases busy state; task preview precedes file creation, uses the
  recorded session date, and never launches Mail in the headless gate.
  Wide/narrow preview grabs and 520 px bounds are checked.
- `tst_note_agent`: native grants, typed snapshot including viewport/speech,
  read-only refusal, atomic valid/invalid batches, title/content undo together,
  replay deduplication, stale edit/undo ABA, human-edit protection, unfinished
  input refusal, preservation of recording/transcript/images through rewrite.
- `note_agent_process`: actual offscreen `qindanote` executable in isolated
  XDG state with no live D-Bus; Off/Read/Edit, CLI edit/receipt/retry/undo,
  atomic refusal and stale revision; MCP reads the live page.
- `tst_live_notes_edits`: ambiguous prefix deletion refused; `=== END` is a
  successful no-change final pass with one request and no retry/error.
- `tst_live_notes_extras`: malformed dates retain unscheduled commitments,
  unknown date anchors stay undated, long evidence marks omissions, and
  carriage-return text cannot introduce an iCalendar component.
- Existing Note live/session/markdown/input/UI/ribbon/menu gates remain.
  New follow-up controls are persistent actions; menu/ribbon reachability and
  structural fixtures at wide/narrow widths cover them.

Opt-in model review: `tst_note_followup realModelWorkflowReview` with
`QQO_NOTE_EVAL_BASE`, `_MODEL`, `_KEYREF`, optional `_BODY` and `_DIR`. It uses
synthetic design-review, planning, incident, coaching and task evidence,
records outputs/timing, and asserts generation leaves source pages unchanged.
Assess factual grounding separately from deterministic application behavior.
No microphones, real meeting recordings or personal calendar contents enter
this review. Heavy builds and model inference stay on qinda.
`QQO_NOTE_EVAL_KINDS=plan,questions` limits a follow-up review to changed kinds.

## M58 live-agent gates (D-064)

Qualified 2026-09-29 in a clean qinda build against Portage-installed QindaTK
r13: **129/129 CTest targets passed** (296.87 s). Heavy qualification moved off
the laptop at the owner's request to leave resources for video playback.

- `tst_calc_agent`: real Calc QtQuick scene, Unix socket + subprocess CLI;
  budget edit/recalculation/receipt/retry/named undo; human stale revision,
  validation rejects the whole batch, unfinished input blocks the action.
- `calc_agent_process`: actual **offscreen** `qindacalc` executable, isolated
  XDG directories and no live session bus; default Off, read-only refusal,
  Edit grant, CLI → formula result 7,632 → 9,882 → undo 7,632, MCP live read.
- `tst_assistant_edits`: delayed model response after human/local edits or
  editing revoked; no mutation; Undo change refuses a newer human edit.
- `tst_calc_tools`: built-in batch validation and bounds before any mutation.
- Existing Calc UI structural fixtures/grabs, command search/ribbon coverage,
  and panel-menu validator still pass. Grant commands are intentional shared
  session menu-only entries, not additional ribbon buttons.

The Mail, Books, Plan and Base structural fixtures were refreshed for the
current toolkit: NavigationView icon children and DataTable horizontal-scroll
containment. Calendar fixture names normalize dates; behavior tests still use
real dated targets. Reviewed Calc, Mail, Books, Plan and Base captures at wide
and 520 px widths. Books retains a pre-existing narrow dashboard header
overlap, outside the agent interface; M58 changes no QML geometry.

On-desktop follow-up: choose Off/Read/Edit from AI and the panel menu,
confirm checked state/status and immediate revoke; finish/cancel a formula
draft before retry; Edit → Undo and agent undo share native history. Desktop
launch remains explicit user consent, not part of the headless gates.

## On-desktop manual checklist (run inside a QindaQt session)

From the M0 acceptance criteria. **Verified 2026-09-14** on the live QindaQt
session (compositor queried over `org.qindaqt.Compositor1`; evidence in git
history):

- [x] Windows map as ordinary top-levels with the right identity:
      `applicationId=org.qindaqt.QindaWrite`, title `Untitled — QindaWrite`.
- [x] One process owns `org.qindaqt.QindaWrite` on the session bus; a second
      launch hands off over D-Bus and (with no paths) opens a second
      ordinary window in the primary process.
- [x] Global menu: each window exports a live `com.canonical.dbusmenu`
      endpoint at `/org/qindaqt/QindaOffice/QindaWrite/Menu/<n>` on the
      app's bus connection (identical announcement mechanism to QQTerm).
- [x] `gtk-launch org.qindaqt.QindaWrite` launches the Portage-installed
      binary (launcher path end-to-end).
- [x] Packaging: `emerge -1 gui-apps/qindaoffice` from the `qindaqt` overlay
      builds and installs all four apps + desktop files + icons + MIME
      (M10 acceptance; +charts USE flag drives QQO_WITH_CHARTS and pulls
      dev-qt/qtcharts).
- [x] M10 gates: 385-row function oracle green; chart part lands in the
      xlsx package (series range + title in chart XML); the paged view
      answers QAccessible queries (Document role, cursor/selection);
      TemplateLoader surfaces the bundled starters and a picked template
      opens detached from its path.

Still interactive-only (pointer/focus on a busy live desktop; the
app-side requirements above are the parts the suite owns):

- [ ] Meta+Shift-drag the two windows together — they group as **tabs**;
      drag a tab to a screen edge for a **split** (compositor-side; the
      desktop's own `compositor.hybrid-pointer-nested` harness covers the
      gesture).
- [ ] Eyeball the panel menu against the focused window, and the launcher
      Office category with the suite icons.
- [ ] Dirty a document, `Ctrl+W` — Save/Discard/Cancel consent; kill -9
      mid-edit and relaunch — the Recover dialog offers the journal entry.

## Milestone-specific gates

### M63 gates (QuickBooks essentials and Project XML preservation; D-071)

Automated on the desktop (`ctest --preset dev -R 'qindabooks|books_|plan'`),
`TZ=UTC`, "today" 2026-03-31, generated company files only.

- [x] `tst_qindabooks_essentials` — list import takes `customer` and
      `customers` (and `vendor`, `items`, `accounts`); a second import skips
      what is there; refused rows come back as `row 3: …`, `row 4: …` next
      to the rows that landed; an empty or missing file is refused with its
      reason; export takes the same keys.
- [x] `tst_qindabooks_dialogs` — Import Lists opens `listsDialog`; choosing
      Vendors puts the rows in the vendor list (not the customers); the
      result notice says added / skipped, turns `warning` with the refused
      row listed; Export Lists writes the chosen list. Grabs
      `qindabooks_lists_import`, `qindabooks_lists_refused` reviewed.
- [x] `tst_qindabooks_essentials` (step 2) — a PNG logo is stored, previewed
      as a `data:` URL and carried by the printable invoice; a text file is
      refused without touching the stored one; removal clears it. A
      statement for Feb–Mar shows balance forward 1,000.00, a −400.00
      payment and a 250.00 invoice, amount due 850.00, five aging buckets;
      an open period is the fiscal year to date; a reversed period and no
      customer are refused; the PDF is written; e-mail hands QindaMail
      `--attach <pdf> mailto:ap@acme.test?subject=Statement from …` with
      $850.00 in the body. A monthly schedule from Jan 31 makes 3 invoices;
      a name/amount edit keeps start and count; a weekly schedule from
      Mar 15 is refused (last invoice Mar 31); from Apr 6 it re-bases (3 due
      by Apr 20); paused → 0 due, "Paused"; resumed → 6 invoices; deleted →
      the 6 invoices stay, the audit has `delete`. A 1,000.00 year splits
      into twelve months that add up exactly; 12.345 is refused; saved
      budgets show in Budget vs. Actual (budget 1,000.00, actual 400.00);
      one bad month saves nothing. A 10 % rate on 100.00 owes 10.00 by
      Mar 31 (0 by Feb 28); paying from an expense account is refused;
      paying from Checking leaves 0 owed.
- [x] `tst_qindabooks_dialogs` (step 2) — each command opens its dialog
      (`logoDialog`, `statementDialog`, `recurringDialog` +
      `recurringEditor`, `budgetDialog`, `salesTaxPaymentDialog`); the logo
      preview loads; the statement shows one line and 1,200.00 due, mails
      through the launcher and its Preview makes the statement the print
      source with Print Preview enabled; a schedule made in the editor lists
      with its customer and next date, pauses, resumes and is deleted; a
      24,000 year spreads to 2,000.00 a month and saves; Pay Sales Tax offers
      the 40.00 owed and records it. Grabs `qindabooks_logo`,
      `qindabooks_statement`, `qindabooks_recurring_editor`,
      `qindabooks_recurring_list`, `qindabooks_budget`,
      `qindabooks_sales_tax` reviewed.
- [x] `tst_books_io_iif` (step 3, 7 cases) — the reader resolves quoted
      fields with doubled quotes, M/D/YY and MM/DD/YYYY, a redefined
      header, Windows-1252 bytes, a block without ENDTRNS and an SPL
      outside one (`line 7:`); a QuickBooks-shaped studio file (16 accounts
      incl. a sub-account, a hidden and a non-posting one, 2 customers, 2
      vendors, 4 items, a class, 13 transactions) previews without changing
      the company and is refused when committed strictly; imported with the
      refusals left out: 9 accounts added, 6 matched (A/R, A/P, Undeposited
      Funds, Sales Tax Payable, Interest Income, Opening Bal Equity), the
      non-posting and the discount item left out, the hidden account
      inactive, the tax agency on the invoice's tax split not made a
      customer; 11 posted — 10 documents (2 invoices, payment, deposit, bill,
      bill payment, check, card charge, credit memo, transfer) and 1 journal
      entry — and 2 refused with their lines (unknown "Petty Cash"; "do not
      balance"); every balance to the cent (checking 7,418.85, A/R 300.00,
      Undeposited Funds 0, A/P 0, Sales Tax Payable 81.25 …), invoice 1001
      paid, 1002 open 300.00 after the credit memo, the deposit emptied the
      undeposited queue, the bill paid; mapping "Petty Cash" posts the 12th;
      a second import posts 0 (11 already in the books); the Northwind
      fixture's own IIF export imports into a fresh company with every
      account balance and the account, customer and vendor list CSVs
      identical (a hidden account included), items intact, PART written,
      and re-imports as nothing; QuickBooks Online CSVs: accounts with
      "Accounts receivable (A/R)" skipped as the company's own, "Other
      Current Liabilities" and "Long Term Liabilities" typed, customers with
      "Full Name" as contact and "Phone Numbers", Street/City/State/ZIP
      joined, "Inventory" products as non-inventory.
- [x] `tst_books_io_export` — the ACCNT rows end with EXTRA and HIDDEN.
- [x] `tst_qindabooks_essentials` / `tst_qindabooks_dialogs` (step 3) — the
      preview posts nothing and lists the unmapped account; a strict import
      with a refusal imports nothing; mapped, the import makes a backup,
      posts 2 ($520.00 of debits), notifies once, and a second run posts 0.
      The dialog previews, shows the refusal and the account to map, maps it
      (0 refused, 2 to post), imports and says so. Grabs
      `qindabooks_iif_preview`, `qindabooks_iif_done` reviewed.
- [x] `tst_books_io_reports` (step 4) — the March P&L as `.xlsx`, read back
      with QXlsx: company and title in A1/A2, a bold header row, "Net
      Income" a bold double equal to the report's total under
      `"$"#,##0.00;-"$"#,##0.00`, "4000 Project Fees" a double and indented;
      Sales by Customer's share is the number 1.0 under `0.0%`; the General
      Ledger's dates are dates under `yyyy-mm-dd`.
- [x] `tst_qindabooks_essentials` (step 4) — every report of the catalog
      but the reconciliation report exports through
      `exportReport(…, "xlsx")` as a zip package.
- [x] `tst_plan_mspdi_keep` (step 5, new, 4 cases) — a Project-shaped file
      (`tests/plan_engine/data/project_keep_sample.xml`) reads priority 900
      / 100 and the deadline into the model, flags the task that finishes
      after its deadline, edits both and refuses priority 1200; the
      recurring exception, the work weeks and baseline 4 are reported; the
      export keeps Subject, Author, the project GUID, `HonorConstraints 0`,
      `CurrencySymbol €`, the `ExtendedAttributes` definition and an
      unknown project element in place, the calendar's GUID, its recurring
      exception inside `<Exceptions>` and its work weeks, the summary task's
      custom field, the task's Type 1 and FixedCostAccrual 1 (not our
      constants), contact, an unknown element (with its attribute) right
      after Contact, hyperlinks (escaped), custom fields, baselines 0 and 4,
      timephased data, the resource's notes, custom field and rate tables,
      the assignment's contour and delay — every Task child in Project's
      order; re-reading the export writes it byte for byte; a `.qplan` save
      and load writes it byte for byte; after a duration change the task's
      timephased data and remaining duration are dropped (and the
      assignment's), the user's own fields and the rate tables stay, and a
      changed rate drops the rate tables.
- [x] `tst_plan_mspdi` — unchanged expectations except two counts and one
      check the feature changes by design: the export holds 4 baselines and
      4 exceptions (baseline 5 and the recurring exception are kept), and
      re-reading our export may only repeat the original import's warnings.
- [x] `tst_plan_output` (step 5) — the task sheet as `.xlsx`, read back with
      QXlsx: a bold "Task Name" header; "Shortlist venues" indented, 3.0
      days, its start a date-time serial under `yyyy-mm-dd hh:mm`, 60 % as
      0.6 under `0%`, its cost a number under `"$"#,##0.00…`, 24 hours of
      work, priority 800, "Ana Ruiz".
- [x] `tst_qindaplan_service` (step 5) — Task Information saves priority 950
      and a deadline, refuses "high", clears the deadline with NA; Export
      Task Sheet as Excel writes a package; the sample opened through the
      host and exported as XML still carries its custom-field definition and
      values, priority, deadline, rate tables and recurring exception.
      `tst_qindaplan_menu_export` and `tst_qindaplan_ui` (ribbon gate with
      `planExportXlsxAction`) green; Plan fixtures unchanged.
- [x] `tst_qindabooks_ui`, `tst_qindabooks_host`, `tst_qindabooks_menu_export`
      — the new commands exist with icons, sit once in the menu tree and on
      the ribbon; the ribbon gate holds at 1320 and 520 px (grabs
      `qindabooks_ribbon_1320/520` reviewed); fixtures
      `qindabooks_1280/520` regenerated for the new ribbon slots and view
      buttons (`salesRecurring`, `salesStatements`, `accountsBudgets`,
      `accountsPayTax`, and step 4's `reportExcel`); grab
      `qindabooks_reports_1320` reviewed (the option bar wraps PDF/CSV/Excel
      onto a second line at 1320 px, as the strips do).
- [x] `tst_books_io_checks` (step 6, new, 6 cases) — the amount in words
      for 10 amounts (1,234.56 → "One thousand two hundred thirty-four and
      56/100", 0.05 → "Zero and 05/100", 21.00 hyphenated, empty thousands
      skipped, JPY without a fraction, KWD over 1000, a negative amount
      empty) and for the largest qint64 ("Ninety-two quadrillion …
      and 07/100"); a written check gives number 1042, 03/09/2026, the
      payee and its address block, `**449.99`, "Four hundred forty-nine and
      99/100", the printed note as memo (never the internal memo), "1000
      Checking", the two account lines; a bill payment with reference 1043
      prints as check 1043 for `**1,400.00` with both bills (date, number,
      bill amount, paid 1,200.00 and 200.00); a debit-card expense, an
      invoice, a missing id, a credit-card bill payment and a voided check
      are refused with their reason and no PDF is written; two checks make a
      two-page PDF whose text, read back with Poppler by band, has the date
      top right, payee and figures on one line, the words starred to the
      line's end, the address block, the memo line, and both stubs complete;
      a 30-line check's stubs say how many lines they left out. Gallery
      grab `books-check-voucher.png` reviewed.
- [x] `tst_qindabooks_host` (step 6) — Print Check is disabled with no
      selection and for a debit-card expense, enabled for a check; it emits
      the print request with the `"check"` source, a print job is created
      and Export PDF writes it; `exportDocumentPdf` (the editor's Save
      PDF…) writes the check and still refuses the expense; a `"document"`
      source naming the check becomes `"check"`, a `"check"` source naming the expense is cleared;
      voiding the selected check disables the command. Fixtures
      `qindabooks_1280/520` regenerated for the one new ribbon slot
      (`ribbonItem_booksPrintCheckAction`); grabs
      `qindabooks_ribbon_1320/520` reviewed (the Document group holds four
      commands at 520 px).
- [x] Full suite on qinda at `594590b` (`cmake --build --preset dev`, then
      `ctest --preset dev`): **142 of 142 passed** — the 137 before M63
      plus `tst_qindabooks_essentials`, `tst_qindabooks_dialogs`,
      `tst_books_io_iif`, `tst_books_io_checks` and `tst_plan_mspdi_keep`.
      QtTest totals of the M63 binaries (functions incl. init/cleanup and
      data rows): `tst_books_io_checks` 17, `tst_books_io_iif` 9,
      `tst_books_io_reports` 11, `tst_books_io_export` 7,
      `tst_qindabooks_essentials` 10, `tst_qindabooks_dialogs` 9,
      `tst_qindabooks_host` 11, `tst_qindabooks_ui` 7,
      `tst_qindabooks_menu_export` 4, `tst_plan_mspdi_keep` 6,
      `tst_plan_mspdi` 6, `tst_plan_output` 7, `tst_qindaplan_service` 11,
      `tst_qindaplan_ui` 8, `tst_qindaplan_menu_export` 4 — all passed.

### M57 gates (organised, typeset notes; D-063)

- `tst_live_notes_edits`:
  - the edit script parses (ops, targets, bodies, `=== END`, whole notes
    are not a script);
  - APPEND lands in a section opened long ago, above its subsections;
  - NEW UNDER re-levels to `###`, NEW (at end) stays above Timeline,
    Definitions and Action items;
  - REPLACE keeps the original level (or heading), DELETE takes
    subsections along, MOVE re-levels and refuses a move into itself;
  - SUMMARY, TITLE, TIMELINE and ACTIONS; notes grow from empty;
  - missing targets keep their content;
  - every layout has its own brief, and the ids are pinned;
  - the engine files an edit script, treats `=== END` as nothing new and
    refuses prose;
  - the final pass is one edit script (no FULL TRANSCRIPT), and `=== END`
    finishes it.
- `tst_live_notes`: the system prompt carries the layout, the style guide
  and the edit protocol; the plain style has no callouts; the M52
  final-revision case runs with `editMode = false`.
- `tst_note_markdown`: the markup is gone from the plain text and the
  typesetting is in the HTML; `C++` and `code` stay literal; a callout inside
  a bullet still becomes a box; the sample paints its callout tint. The grab
  `note_typeset.png` was checked: highlights in six colours, underline,
  sub/superscript, stand-out red, the AI aside, grey timestamps, labelled
  boxes, a ruled table.
- `tst_note_live` setup grab: Organize, Also keep / Your sections, Look and
  the timeline switch.
- Manual: `realPipelineEndToEnd` on the laptop's Qwen3.5-4B (run with
  `QTEST_FUNCTION_TIMEOUT=900000`; the harness now logs every status change
  and engine failure).

### Offline notes gates (D-062)

- `tst_ai_providers`: a bare key path is stored as `{file:…}`; a literal
  key and `{env:…}` are left alone.
- Manual, run 2026-09-27: `NoteLiveTest::realPipelineEndToEnd` with
  `QQO_LIVE_E2E_BASE=http://127.0.0.1:8080/v1 QQO_LIVE_E2E_MODEL=qwen3.5-4b`
  against the installed `sci-ml/qinda-notes-llm` passed (252 s, three
  revisions; numbers in live-notes.md). The service loaded from cold on the
  first request and unloaded when its proxy stopped.

### M56 gates (flag, prep, recording, review, hand-offs; D-061)

- `tst_live_notes_extras`:
  - key terms and action items parse;
  - action items become .ics (a VTODO each, a VEVENT only for dated
    items, escaping);
  - split by topic keeps the index's summary, definitions and actions;
  - Anki cards come only from Front/Back tables;
  - unclear spots with and without times;
  - section times;
  - the prompt's ‼, named speakers, `[[ai:]]`, reference material and
    earlier sessions;
  - the engine: flags on the heard and the next line, two screens per
    update, usage, a speaker-names restyle, the glossary deduplicated.
- `tst_office_speech::wavRecorderWritesAPlayableFile`: the header is
  patched mid-session, and the data is exact.
- `tst_qindamail_calendar::icsTasksBecomeTasks`: VTODO parsing (folded
  lines, escapes, priority), then tasks with due dates in the store.
- `tst_note_session`:
  - **duringASession:** F9 flags; speaker names reach the engine; usage;
    silence auto-pause and resume; the recording kept and exposed as
    `audioUrl`; grab `qindanote_live_session_m56`.
  - **reviewAndPageCommands:** sections and unclear spots from the notes;
    a Ctrl+click target on `[01:30]`; the transcript in the assistant's
    snapshot; fix an unclear spot; export Markdown; Anki refused without
    cards; a study page from the model placed after the notes; Anki
    export; split by topic (+2 pages, index); grab
    `qindanote_session_panel`.
  - **prepMaterialAndSeriesMemory:** .md and PDF prep read; earlier
    section notes; both reach the engine context; terms learned from them.
  - **movingAPageKeepsTheViewOnIt:** the Move Page regression.
- The QindaNote fixtures, ribbon squeeze and panel export include the new
  commands.

### M55 gates (speaker labels, D-060)

- `tst_office_speech::speakersStitchAcrossWindows`:
  - two windows against a local server; the second window's diarization
    numbers the speakers the other way round, and the one speaker who was
    silent in the overlap is still recognised through the voice samples;
  - the output is "Speaker 1: Hello there", "Speaker 2: hi",
    "Speaker 1: how are you", with nothing repeated;
  - requests carry `diarize=true`, `pcm_s16le_16` and the key header.
- `tst_live_notes`:
  - `[mm:ss] Speaker 2: …` lines;
  - the speaker rule in the prompt;
  - Laya's `noul` field parsed.

### M54 gates (live-notes briefing, D-059)

- `tst_live_notes::briefingShapesThePrompt`:
  - the default prompt keeps timestamps and action items and has no
    briefing;
  - a meeting briefing with focus, skip and custom text and the switches
    off/on changes the rules and appends SESSION BRIEFING;
  - the map round-trips;
  - six scenarios;
  - the engine sends the briefing.
- `tst_note_live::sessionWritesAndRevisesOneBlock`: Start opens the setup
  dialog (`liveNotesSetupRequested`, state still idle; grab
  `qindanote_live_setup`); the setup persists; with the prompt off, Start
  starts.
- The QindaNote fixtures gain only `IconButton#liveSetup`.

### M53 gates (the assistant edits documents; live-notes detail, D-058)

- `tst_assistant_edits`:
  - the ```qinda-edits parse (object, bare array, plain answer, cut-off
    block);
  - edit mode against a scripted SSE model (the snapshot goes out, the
    block is applied, the conversation shows the change and not the JSON,
    Undo);
  - with edit mode off, nothing is applied.
- `tst_write_tools`: `replace_text`, `replace_section` (the next section
  survives, and the heading stays a heading), `insert` at the end,
  refusals, one undo step, `replace_document`.
- `tst_calc_tools`: the snapshot shows formulas → results; `set_range`,
  `set_cells` (live `=SUM`), `clear`, a bad address refused, one undo step.
- `tst_show_tools`: `set_text`, `add_slide` with bullets and notes,
  `set_notes`, a missing box refused, one `SlideListCommand`, undo.
- `tst_note_live::assistantEditsThePage`: the snapshot numbering, rewrite
  plus insert plus rename, blocks reflowed without overlap, one undo step,
  `replace_page`.
- `tst_note_ui`: a reply inserted with no editor open is a rendered
  markdown block. The grab `qindanote_assistant` shows the **Edit the
  document** switch.
- `tst_live_notes::detailLevelsShapeThePromptAndRestyle`: level briefs in
  the system prompt; moving the slider rewrites with no new speech, and a
  large shrink is accepted.
- Fixtures for Note, Write, Calc and Show re-recorded. The diff is only
  `assistantEditMode`, `assistantUndoEdit`, `liveDetail` and
  `liveDetailName`.

### M52 gates (live notes, D-057)

Automated:

- `tst_office_speech` (15 cases). It covers:
  - the mixer (sum, saturation, a lagging stream treated as silence);
  - the segmenter (onset with pre-roll, 700 ms tail, clicks dropped, 20 s
    monologue cuts);
  - the WAV header;
  - capture through a fake `pw-record` (arguments for the sink monitor,
    100 ms chunks, pause keeps the meter);
  - a missing recorder;
  - ElevenLabs realtime against a local WebSocket server (query, key
    header, buffering before `session_started`, partial/committed, the
    final commit), a fatal `auth_error`, and no key at all;
  - the Whisper helper protocol with a fake helper (glossary prompt on
    every clip);
  - the real helper refusing a missing model;
  - HTTP transcription against a local server.
- `tst_live_notes` (13 cases) and `tst_ai_providers` (4). They cover:
  - the prompt (notes, context, ★/⤷ marks, glossary);
  - reply clean-up;
  - the TAIL splice (untouched middle, kept action items);
  - the plausibility guard;
  - the engine's cadence, never two runs at once, user edits winning,
    retry while the editor holds the block, and the final full revision;
  - the gate against a local System One server (filler not counted, a
    new important topic marked and triggering), and the gate failing open;
  - System One parsing;
  - key references, env and OpenCode's `auth.json`;
  - presets from the resource;
  - catalog round trip (a literal key refused);
  - `opencode.json(c)` import with a relative `{file:}`.
- `tst_note_live` (4 + 1 manual). It covers:
  - markdown blocks laid out and printed, with the highlight painted;
  - a whole session in the real window against a local SSE model
    (page titled from the topic, placeholder not treated as notes, a
    revision as an undo step, no write under the open editor, Stop with
    the final revision and the transcript stored on the block, action
    enablement);
  - the panel from AI ▸ Live Notes, with its grabs.
- `tst_note_ui` fixtures and the ribbon squeeze gate include the Live tab
  and the hidden panel. `tst_note_menu_export` validates the new AI-menu
  ids.

Manual, real pipeline:

- `QQO_LIVE_E2E_PCM=<16 kHz mono s16le> QQO_LIVE_E2E_BASE=… QQO_LIVE_E2E_MODEL=…
  QQO_LIVE_E2E_KEYREF='{file:…}' QQO_LIVE_E2E_BODY='{…}' tst_note_live
  realPipelineEndToEnd`.
- Run on 2026-09-27 with four minutes of podcast speech, local
  `distil-small.en` and Ornith on qinda. It passed (see live-notes.md).

On the desktop (not run yet, asks first):

- [ ] Microphone lecture.
- [ ] Desktop audio from a browser video.
- [ ] Both during a call.
- [ ] ElevenLabs with Gabbee's key found automatically.
- [ ] Pause/Resume.
- [ ] Edit the notes mid-session (your edit is kept).
- [ ] Stop (final revision).
- [ ] Export PDF shows the formatted notes.
- [ ] AI ▸ AI Providers… import from OpenCode.

### M40 gates (the ribbon, D-041)

- **Ribbon gate** (`tests/support/ribbon_gate.h`, one test per app,
  `ribbonReachesEveryCommandAndSqueezes`) at a desktop width and at 520 px:
  every command of the menu tree is reachable from the ribbon — a button
  or a dropdown entry — unless the app lists it as menu-only with a reason
  (Quit, Find Next/Previous, About, Restore Previous, and the colour
  dialogs the colour buttons open); every icon name the layout asks for
  exists in QindaTK; every item of every tab, contextual tabs forced on,
  is visible and inside the ribbon. This replaces the strips' squeeze
  tests: the ribbon squeezes (large → small → icon) and then wraps, it
  never scrolls or hides a command (QindaTK D-297).
- **Live binding**: Write's Bold button toggles the entry and shows its
  state; Calc's Undo follows the entry's enabled state; Note's tools stay
  one radio group; Write's Table and Show's Shape tabs appear only in
  their context.
- **Shell**: `tst_office_window` builds a ribbon from ids (an unknown id is
  skipped, never drawn), flips View ▸ Compact Ribbon, and opens Help ▸
  Search Commands… (Alt+Q) — the palette lists the menu tree's commands by
  section and activates by id.
- **Pixels reviewed**: all four apps at 1280 and 520, dark preset
  (validation gallery, `M40-*`).
- `--list-commands` on every app prints id, label, shortcut, icon and menu
  path — the inventory the ribbon layouts were written against.

Added per milestone in the milestone commit (formula tables, xlsx
round-trips, fodp→pptx conversion, provider smoke tests, pen-input checks,
presenter-view-on-second-screen, reduced-motion, packaging).

### M22 pen gates (automated: `tst_stroke_edit`, `tst_note_input`, `tst_note_ui`)

- office_ink: a pen outline follows its pressure width with round caps;
  the highlighter outline ignores pressure (constant width, flat caps);
  the stroke-mode eraser removes whole strokes and reports misses (no
  phantom undo step); the partial eraser splits a stroke at the gap and
  drops fragments under two samples; a pen stroke crossing a highlighter
  reads as the pen colour (highlighter under ink, one translucent fill).
- App: the eraser acts DURING the drag (stroke gone before release); one
  undo step per eraser gesture and none for an empty swipe; a held barrel
  MiddleButton borrows the eraser and reverts on release; a 20-sample
  stroke repaints only segment-sized rects (never the whole page); the
  page stays white under a dark palette (D-004 pin); P/H/E switch tools
  and type into a focused find field instead of switching; three quick
  edits coalesce into one debounced page write; the strip is icon-only
  for the shipped glyphs and keeps every command visible squeezed to a
  third of the window width.

Manual (QindaQt desktop, tablet):

- [ ] Pressure looks right (thin at a light touch, swelling under
      pressure); Settings ▸ Preferences ▸ Notes ▸ "Pen pressure changes
      width" off → uniform width; smoothing Off/Light/Strong felt.
- [ ] No lag at 5 000 strokes; with Draw with Finger OFF a palm resting
      on the screen does nothing and one finger scrolls the page.
- [ ] Touchscreen (D-053): one finger inks with Pen/Highlighter/Eraser;
      two fingers pinch-zoom about the fingers and pan, leaving no dot
      where the first finger landed; with the Text tool a finger tap opens
      or places a block and a drag scrolls; a touchpad pinch zooms.
- [ ] Recovered documents (D-055): kill an app with unsaved edits in two
      windows, relaunch — ONE dialog lists both with a line of text; untick
      one, Recover Selected opens the other; relaunch again — the unticked
      one is not offered. Closing the dialog discards everything listed.
- [ ] Global menu (D-054), in every Office app: click a panel menu — it
      stays open, items are clickable, and it still opens after copying
      text in another app and after editing a note block.
- [ ] Typing in a text or checklist block on a DARK theme: dark ink on the
      page with a thin outline, text does not jump when the block opens
      or closes, selection readable.
- [ ] Highlighter sits under pen ink; the eraser ring cursor tracks
      radius × zoom; the stylus eraser end and the barrel button erase
      while held and revert on release.
- [ ] Dark theme: the page is white, ink readable; strip icons legible at
      16 px on light and dark toolbars.
- [ ] Single-letter shortcuts switch tools; with the navigator TREE
      focused a letter switches tools instead of keyboard-searching (the
      tree does not take ShortcutOverride — accepted, D-026); Esc returns
      to Pen; Ctrl+wheel and the zoom combo agree.

### M11 UI completeness (automated: `tst_write_ui`)

- Main + formatting toolbars exist with persistent named actions
  (objectNames from the shell's `ActionId` table); Format/Insert menus
  exist after `finalizeAppMenuHooks()` and share the same action objects.
- Bold/italic/underline/strikethrough toggle and re-read from the cursor;
  font family/size combos apply and sync; alignment, bullet/numbered
  lists (toggle + convert), indent clamp at 0.
- Insert Table (2x3 bordered) and Insert Columns (1xN borderless) land as
  real `QTextTable`s; find wraps and reports, replace-all counts.
- Edit actions follow control availability; a pristine document has zero
  undo steps (Qt `setPageSize` undo quirk cleared); zoom actions move the
  view; the paper palette stays white-on-dark under any theme.

### M15 additions (automated: `tst_qindanote`)

- Pen width (1-24 px) and pen color flow into newly inked strokes
  (mouse-fallback inking verified stroke width/color).
- Page background choice (blank/ruled/grid/dotted) edits the envelope and
  reports pageEdited.
- Zoom (50-200%) scales the page rect and repositions text blocks while
  inked coordinates stay in page space (identical samples at 1x and 2x).

### M14 additions (automated: `tst_write_ui`, `tst_write_view`)

- Table menu + toolbar section: row/column insert+delete, merge, split -
  all persistent named actions enabled only inside a table; deletion keeps
  the cursor in the table.
- Page Setup dialog edits header/footer ({page}/{pages} tokens); the
  exported PDF carries header and per-page footer text on every page
  (poppler-verified); HTML save/reload round-trips page size, margin and
  header/footer metas.

### M13 additions (automated: `tst_show_ui`, `tst_show_model`)

- Shapes toolbar + Insert/Shape menus share persistent named actions
  (objectNames from the shell ActionId table).
- Bold/italic/fill/stroke mutate through the canvas with undoable
  before/after payloads; two undos walk a fill then a bold back.
- The shape clipboard round-trips through the JSON codec with a fresh id
  and a +12 pt offset; cut removes the source; paste selects the new shape.
- Insert actions land shapes through the normal undo path; editing actions
  follow selection and clipboard shape; Select All selects every shape.

### M12 additions (automated: `tst_calc_ui`)

- Undo/redo restores values AND re-evaluates formulas (dependency index
  rebuilt by the snapshot restore); sheet insert is undoable and the tab
  bar follows `structureChanged`.
- Rich clipboard round-trips formulas exactly; plain TSV pastes numbers,
  booleans, text and formulas; cut clears in one undo step.
- Bold/italic/underline, alignment, font family/size, text/fill colors and
  the number-format combo write `CellStyle`s through one-undo-step
  `StylePatch`es; the UI state re-reads the cursor cell.
- The find bar walks matches row-major with wrap; F3/Shift+F3 drive it.

### M11 on-desktop checklist (interactive)

- [ ] Under the QindaQt dark theme a .docx opens as a white page with dark
      text (no "white boxes on dark"), matching PDF export.
- [ ] Toolbar icons resolve from the Breeze theme (offscreen runs show the
      text fallback by design); `Ctrl+F` opens the find bar, Esc closes it.

### M1 additions (automated)

- `tst_single_instance` — two helper processes over a private session bus:
  primary acquires, secondary hands off and exits 0. Skips with an explicit
  message when the environment cannot spawn a bus or denies Qt name
  ownership (some sandboxed/elevated contexts).
- `tst_libre_office_converter` — live txt→pdf conversion against the
  installed soffice; skipped when the conversion pipeline is unavailable.
  Every soffice child — the converter's and the ones tests start through
  `tests/support/soffice_env.h` — runs with `SAL_USE_VCLPLUGIN=svp` and
  without `QT_QPA_PLATFORM`: a QindaQt session exports
  `SAL_USE_VCLPLUGIN=qt6`, and with the tests' offscreen platform soffice
  aborted before converting, which turned the live cases into failures or
  silent skips. Layout probes compare against laid-out line heights, never
  a literal, because the session's platform theme (`qindaqt`) picks the
  default font even under `offscreen`.
- `tst_office_application` — canonical-path uniqueness (duplicate open
  activates), pristine-untitled reuse, recents bookkeeping, 32-window bound.
- `tst_recovery_journal` / `tst_restore_inventory` / `tst_recent_files` /
  `tst_atomic_file_store` / `tst_plain_text_document` — store bounds,
  debounce, round trips, optimistic-revision inputs.

### M1 manual checklist (live desktop)

- [ ] Open a file from the file manager: it lands in a new ordinary window
      (or a pristine untitled one); opening the same file twice activates
      the existing window.
- [ ] Edit, close: Save/Discard/Cancel consent appears; Discard clears the
      recovery entry; Save clears it after writing.
- [ ] Kill the app mid-edit; relaunch: a Recover dialog offers the unsaved
      document; Restore brings it back dirty, Discard forgets it.
- [ ] Settings ▸ Restore Previous Documents (off by default); with it on,
      the previous session's paths reopen at launch.
- [ ] Second launch (`qindawrite file`) from a terminal while one instance
      runs: paths hand off over D-Bus; `--new-instance` bypasses.

### M16 shell-reachability audit

Automated by `tst_document_window`, `tst_calc_window`, `tst_recovery_journal`
and `tst_office_ai`.

Rationale: the milestone suites drive documents directly, so a command can
be fully wired and still be unreachable from the UI. This pass dumps every
window-scoped `QAction` of the four real windows under
`QT_QPA_PLATFORM=offscreen` (enabled state, objectName, shortcut) and
asserts the reachability contract. See D-011.

- A document installed through `setDocumentHost()` enables Save and Save
  As; before this pass they were disabled in all four apps, so File ▸ Save,
  the toolbar Save button and Ctrl+S did nothing.
- Close Window is `Ctrl+W` and Quit is `Ctrl+Q` (AGENTS.md rule 1), asserted
  as literal chords — `QKeySequence::Close`/`::Quit` resolve to Ctrl+F4 and
  the "Exit" media key under the keyboard scheme the qindaqt platform theme
  yields.
- Every menu action in QindaWrite/QindaCalc/QindaShow/QindaNote carries a
  non-empty objectName (rule 5); the QindaNote tool strip has the toolbar
  objectName `QMainWindow::saveState()` requires.
- QindaWrite has exactly one `&AI` menu (the inline actions live in the
  shell's AI menu next to Assistant…, as in QindaShow).
- An empty `recoverySnapshot()` is not written as a journal entry, so the
  stub engines (QindaCalc, QindaNote) cannot produce a Recover prompt whose
  restore always fails.
- `ModelCatalog::configFor()` resolves every id `modelIds()` hands out, and
  a corrupt `providers.json` is kept and reported instead of being replaced
  by the seed.
- QindaCalc: undo back to the saved position clears the dirty mark (dirty
  follows the `QUndoStack` clean index); chart insert is one undo command.

### M17 capability completeness

Automated by `tst_qindanote`, `tst_calc_window`, `tst_calc_io` and
`tst_office_ai`. Rationale in D-012: a declared capability that is a stub is
a defect, and the stubs were hiding a data-loss bug. Live-LibreOffice cases
skip with a message where `soffice` is unavailable.

- QindaNote: saving a notebook after opening ONE page leaves every other
  page's file intact (`save()` writes only loaded pages; Save As
  materialises unloaded ones from the source first).
- QindaNote: Edit ▸ Redo replays an undone stroke, follows the view's real
  history depth, and a fresh edit ends the redo branch.
- QindaNote: `recoverySnapshot()` round-trips sections, page titles, ink and
  page background; an untitled notebook recovers entirely from memory, a
  saved one re-attaches to its directory so unopened pages stay on disk.
- QindaCalc: `recoverySnapshot()` round-trips formulas (re-parsed and
  recomputed), typed values (the text `007` stays text), styles set on EMPTY
  cells, extra sheets, named ranges and chart specs.
- QindaCalc: an `.ods` saves and reopens through the LibreOffice bridge with
  its formula recomputed; `mimeTypes()` matches the `.desktop` MimeType list.
- calc_io: a named range survives the xlsx round trip, and `=SUM(NAME)` still
  evaluates after import (names are read before the cells, so the dependency
  index sees them).
- office_ai: `configFor()` resolves every id `modelIds()` hands out; a
  corrupt `providers.json` is moved to `.corrupt` and the picker still works.

### M44 gates (QindaMail core — `apps/qindamail` C++)

- **UI** (`tst_qindamail_ui`): the real `MailWindow.qml` over a seeded store —
  the inbox lists the messages with day headings, a click fills the
  reading pane (subject, attachment chip), the ribbon gate holds in the
  Mail, Calendar and Tasks workspaces at 1280 and 520 px (a command counts
  as reachable when some workspace's ribbon reaches it; Save/Save As and
  the edit commands are menu-only in a document-less window), the
  composer window and the account dialog open, structural fixtures
  `qindamail_{1280,520}.txt`. Grabs reviewed: `M44-iter4-*` in the
  validation gallery (inbox, calendar week with the now line, tasks,
  composer, account kinds, 520 px).
  `accountSignInUsesCredentialDialog` clicks the named `needsSignIn`
  account button with settled geometry and observed `clicked` delivery at
  1280/520 px. IMAP and saved Gmail app-password accounts open their usable
  password field; Google accounts display the actual missing-client error.
  A configured synthetic OAuth client reaches an intercepted browser adapter,
  then a private-flow cancellation proves that the correlated rejection stays
  visible in the same dialog. A second real window shares the service but
  receives neither the account-dialog intent nor its problem. Fixtures use
  private XDG data, an in-memory keyring and a private D-Bus session; no browser
  or external authentication/network operation runs.

Automated by `tst_qindamail_drafts`, `tst_qindamail_service`,
`tst_qindamail_accounts`, `tst_qindamail_calendar`, `tst_qindamail_host` and
`tst_qindamail_flow` (`ctest -R qindamail`). Each test runs a `MailService`
over its own temp tree with an in-memory keyring, `autoSync` off and the
network watcher off; the only servers are the tests' own POP3/SMTP fakes on
127.0.0.1. Rationale in D-042; reference in [mail.md](mail.md#qindamail-app).

- [x] Drafts: address lists, Re:/Fwd: rules (Re, RE, Re[2], AW / Fwd, FW),
      quoting, reply / reply-all (own addresses in any case and duplicates
      removed; a reply to one's own message goes to its recipients), forward
      header block, In-Reply-To and References.
- [x] `mailto:` — every example of RFC 6068 §6 (percent-encoded `%`, `?`,
      `&`, quotes, UTF-8 subject, IDN domain to ACE, `to=` merged with the
      path, `+` kept), other schemes refused.
- [x] Message list rules: dateText (time today, weekday this week, date
      before), day groups, multi-word search, unread / flagged / attachment
      filters.
- [x] The local account and its folders exist with no account; folder
      counts (per folder, all inboxes, `unreadTotal`); collapse/expand;
      account headers not selectable; conversations, filters and search
      through the service; the conversations setting survives a restart.
- [x] Selecting an unread message marks it read after `markReadDelayMs`,
      and not when the selection moves on first; `selectedMessage` carries
      `accountId`, `to`, `bodyTruncated`, `attachments`.
- [x] Local actions (flag, archive, move, delete → Trash → gone) answer
      `operationFinished` on a later turn; cross-account moves and unknown
      ids are refused.
- [x] Reply / forward / mailto drafts from the service; a forward owns
      copies of the attachment bytes (discarding it never deletes the
      message's); drafts persist; sending from the local account is refused
      and keeps the draft.
- [x] An opened `.eml` lands once in the local Inbox with its attachment
      bytes; opening an attachment writes only store bytes to a private file.
- [x] Accounts: add writes the password to the keyring only (never to
      `accounts.json`); remove wipes every secret, purges the account's
      cached messages/events and keeps its drafts; secret-named fields are
      refused.
- [x] Protocol objects per kind (gmail, imap preset, microsoft365, pop3,
      exchange): host, port, security, user, mechanism, the secret key SMTP
      shares, the calendar provider type and URL, the OAuth resource, the
      sent-mail rule; one IMAP provider per mailbox.
- [x] Credentials before every request: a stored password reaches the
      provider (a closed loopback port answers `offline`); no stored password
      is `needsSignIn` without a connection; the auth-rejection
      classification (IMAP, POP3, SMTP 535, HTTP 401, not TLS policy).
- [x] A Gmail app-password account is mail only (D-112,
      `gmailAppPasswordIsMailOnly`): the preset's kept Google calendar
      builds no provider and no OAuth session, the account starts `idle`
      without a client ID, and an unreachable server reports `offline`, not
      `needsSignIn`; the saved calendar settings stay in `accounts.json`;
      the dialog's Test and save runs the IMAP step only.
- [x] Dialogs that stay up after accept reopen on the next turn (D-113,
      `tst_qindamail_account_dialog`): an existing browser-sign-in Gmail
      account switched to an app password through real clicks stays open
      on the test step, Save writes `plain` and the keyring secret, and a
      sync is accepted (1280 and 520). Automatic Replies shows again while
      the server answers (`tst_qindamail_organizer_ui`).
- [x] No dialog in the suite reopens itself with a bare `open()` inside its
      own accepted/rejected handler or a function that handler calls
      (D-113, `tst_dialog_reopen_lint`, a source lint over apps/ and libs/).
- [x] Google Calendar REST v3 two-way sync, multi-calendar list discovery,
      recurrence/exception/override writes, If-Match conflict resolution,
      401/403-scope/403-disabled/429 error classification, and token redaction
      (D-158, `tst_mail_google_calendar`).
- [x] End-to-end Gmail (IMAP/SMTP XOAUTH2, token refresh + single retry,
      localized `\All` archive, server-filed Sent Mail) and Google Calendar
      (multi-calendar discovery, secondary calendar writes, read-only guard,
      consent-gap notice isolation, Workspace/legacy-CalDAV `AccountDialog`
      handling, and `cancelSignIn`) (D-158, `tst_qindamail_google`).
- [x] Calendar: create / update / delete (series, occurrence, following),
      the projection of a weekly rule with an exception clipped to the
      requested days, grid `shift-local` / `resize-local` in occurrence,
      series and following scopes (a second split included), refusals,
      visibility (persisted), recurrence preview, `.ics` export → import
      round trip (rule and EXDATE kept, re-import idempotent).
- [x] Tasks: add, move between columns, update, delete, persisted.
- [x] Host: 30 command ids with shipped Lucide icons, unique shortcuts, the
      `mailView` and `calendarMode` radio groups, enabled state from view and
      selection, the panel export accepted by the desktop's validator with
      every exported id resolving and every command in a menu, `mailto:` and
      `.ics` paths handed to the window, `MailWindow.qml` instantiates.
- [x] Flow against local servers: POP3 sync with the keyring password, a
      reply sent over SMTP and filed in the local Sent folder (draft gone),
      a wrong password retried once and then `needsSignIn` (cleared by a new
      password), an unreachable SMTP server leaves the message in the
      Outbox; no password in results, `store.json` or `accounts.json`.
- [ ] Lead lane: QindaMail fixtures and grabs (1280/520), ribbon squeeze,
      the launcher card.
- [ ] On the desktop: a real IMAP account (and Gmail/Microsoft 365 with a
      registered client ID, WP-089/WP-090), `qindamail mailto:…` from a
      browser, a `webcal:` link, the panel menu.

### M43 gates (mail accounts, autoconfig, OAuth, secrets — `office_mail`)

Automated by `tst_mail_accounts`, `tst_mail_autoconfig` and `tst_mail_oauth`
(`ctest -R mail`). Offline: every server is a `FakeHttpServer` on
127.0.0.1 and the keyring is in memory (`QQO_MAIL_SECRET_BACKEND=memory` in
the ctest environment). Rationale in D-043; reference in `docs/mail.md`.

Native imported Password compatibility (D-067) additionally runs
`tst_imported_password_codec` and `tst_imported_password_backend`. The latter
uses its own private D-Bus provider, including actual QtKeychain/libsecret
lookup precedence. These gates cover bounded QString framing, KWallet 6's
UTF-8 Password bytes (D-111: `utf8RoundTrip`, the strict `utf8-*` rejection
rows, `kwallet6Utf8RecordAfterPrompt` through a locked import and its
prompt), exact import attributes, absent native-provider compatibility, owner
changes, locked and cancelled prompts, resource cleanup and preserved-original
removal errors.
`tst_qindamail_accounts` verifies that incomplete cleanup removes the account
durably and emits the existing visible warning; successful cleanup emits no
warning. Synthetic results do not prove real wallet unlock or server login.

The live gate D-067 left open was run on 2026-10-15 (D-111) against the
owner's native keyring after a provider restart had relocked it: the standard
prompt appeared and unlocked the login collection; each imported record was
then read structurally only (content type, byte length, framing, never the
value) by a probe outside the app. With the D-111 build, headless against
copies of the owner's data (`BODY.PEEK`, nothing marked read or moved), all
three imported Hostinger accounts listed their folders and synced INBOX
(the installed p20261010-r3 build made no connection at all). A
scratch probe through `MailService::loadSource`/`contentOf`/`renderBody`
then downloaded 24 of the newest real messages and rendered every one as
HTML, including the HTML-only ones, in at most ~0.2 s of layout each. It
printed sizes and timings only, never content.

- [x] `jsonRoundTripKeepsUnknownFields`: unknown keys at the root, in an
      account, in `incoming` and in a calendar entry survive load → update →
      save; the typed fields round-trip exactly.
- [x] `validation` (12 rows): kind, address, host, port, clear text to a
      non-loopback host, `xoauth2` without a provider, a calendar on POP3,
      `http:` CalDAV, Microsoft with a password, sync interval, and a
      secret-named key nested or at the top — each refused with its field
      path, and nothing written.
- [x] `noSecretOnDisk`: with a password in the (in-memory) keyring, the
      written `accounts.json` contains neither the password nor the word.
- [x] `removeWipesSecrets`: removing an account removes every service's
      secret for it and leaves another account's alone.
- [x] `corruptFileIsMovedAside`, `newerSchemaIsReadOnly`: never overwrite
      what cannot be read or what a newer build wrote.
- [x] `presets` (14 rows) and `everyPresetMakesAValidAccount`; `draftFor`.
- [x] `clientRegistryOrder`: account → user file → system file; a
      secret borrowed for a matching ID; a broken file reported; the
      "no client ID" text with the Gmail app-password hint.
- [x] `secretsInMemory`: `check` never returns the value, `applySecret`
      reaches `setSecret`, unknown services and bad ids refused, a missing
      secret service reported (`unavailable`) with nothing stored.
- [x] `qmlTypesRegistered`: `import QindaOffice.Mail` creates all four
      types and wires them.
- [x] `parseGmail` / `parseOutlook` / `parseFastmail` /
      `parsePlaceholdersAndSkipPlainText` over ISPDB-shaped fixtures
      (`tests/office_mail/fixtures`), `parseRejectsGarbage` (5 rows).
- [x] `presetNeedsNoNetwork`, `fallbackOrder` (preset → autoconfig →
      well-known → ISPDB, the address sent only to step 2),
      `firstSourceWins`, `invalidDocumentFallsThrough`, `nothingFound`,
      `unreachableIsOffline`, `httpsOnly`, `oversizedAndSlowAnswers`,
      `cancelAndBadInput`.
- [x] `pkceMatchesRfc7636AppendixB` (the RFC's verifier → challenge
      vector) and verifier/state shape.
- [x] `authorizationRequest`, `fullFlowMicrosoft`,
      `googleOneTokenAndClientSecret`: the test plays the browser; the
      fake token server checks code, verifier against the challenge,
      redirect URI and client; the refresh token lands in the keyring and
      the loopback port closes.
- [x] `secondResourceSameRefreshToken`: the Graph token comes from a
      refresh-token grant with `offline_access Calendars.ReadWrite` and the
      same refresh token (`+/=` intact); a rotated refresh token is stored.
- [x] `stateMismatchRejected` (no code exchange), `deniedConsent` (nothing
      reflected into the page), `refreshFromKeyringThenCached`,
      `concurrentRefreshesShareOneGrant`, `invalidGrantNeedsReauthorization`
      (token forgotten and wiped), `serverTroubleIsOffline`,
      `timeoutAndCancel`, `applyAccessToken`, `configureFromRegistry`,
      `xoauth2Format` (Google's published example).
- [x] `tokensNeverLogged`: every message of a full flow with all debug
      categories enabled, and every result, is free of the tokens.
- [ ] On the desktop (needs a registered client ID; QindaTK WP-089/WP-090):
      sign in to a real Gmail and Microsoft 365 account from the account
      dialog (M44), confirm the browser page, the keyring entry (service
      `qindaoffice-mail` in Seahorse or KWalletManager) and a mail sync
      with the token.

### M43 gates (Exchange)

Automated by `tst_mail_exchange_mapping`, `tst_mail_exchange_ews`,
`tst_mail_exchange_ews_writes`, `tst_mail_exchange_graph` and
`tst_mail_exchange_graph_writes` (`ctest -R exchange`), against in-process
EWS and Graph endpoints on 127.0.0.1 — no real network. Rationale in D-044;
behaviour in [mail.md](mail.md#exchange-and-microsoft-365-calendars).

- [x] Initial sync maps a single meeting (organizer, attendees, join URL),
      a read-only all-day event, a weekly Denver series across the 8 March
      2026 DST change with one deleted and one moved occurrence, and a
      second-Tuesday series (`recurrenceRaw`); the toolkit projection puts
      the series at 16:00Z, then 15:00Z, the moved instance at its new time
      and nothing on the deleted day (EWS and Graph).
- [x] A second sync, and a sync after reloading the store file into a new
      store and adapter, fetches and writes nothing.
- [x] Graph pages every collection through `@odata.nextLink`; an exception
      moved outside the window is an override, not a deletion.
- [x] A local edit is written with the stored `ChangeKey` /
      `If-Match: <etag>` and only the changed field; a server edit plus a
      local edit is a conflict with nothing overwritten; `resolveConflict`
      `local` writes over the recorded version (a further server edit gives
      412 and a fresh conflict), `remote` adopts the server copy.
- [x] Local create (EWS `CreateItem` / Graph `POST` with `transactionId`)
      in Europe/Zurich sends the Windows zone and keeps the record's zone;
      `removeRemote` deletes conditionally; a server deletion removes the
      record, or makes a conflict when it was edited here.
- [x] Occurrence edits: a moved occurrence is `UpdateItem` on
      `OccurrenceItemId` `InstanceIndex` 4 / `PATCH` of the instance; an
      exclusion is `DeleteItem` #5 / `DELETE` of the instance; restoring a
      deleted occurrence is a conflict with a reason.
- [x] 401 → `rejected` with `authRejected`; 429/503 `Retry-After` and EWS
      `BackOffMilliseconds` → `offline`, `retryable`, `retryAfterSeconds`;
      refused connection → `offline`; plain `http:` to a non-loopback host
      and a foreign `@odata.nextLink` → `rejected` before the token is sent.
- [x] The password, `user:password` base64 and the tokens appear in no
      result, transcript, captured log line (Qt network categories and the
      adapter's own category enabled) or saved store/recovery file.
- [x] Windows↔IANA mapping (preferred zone kept), DST wall times, pattern
      mapping incl. Exchange's month-end semantics, Retry-After forms, XML
      DTD/depth refusal (`tst_mail_exchange_mapping`).
- [ ] Against a real Exchange 2016+/Exchange Online mailbox (WP-089/WP-090):
      `InstanceIndex` addressing, the Graph `$filter`, all-day events created
      in Outlook, attendee notifications from Graph edits.

### M48 gates (Mercury and Stripe connections)

Automated by `ctest -R 'books_connect|qindabooks_connections'` against a
fake Mercury + Stripe API on 127.0.0.1 (`tests/books_connect/
fake_bank_api.h`, the documented response shapes; the fake checks the
Bearer credential and echoes a refused key in its error, as Stripe does),
an in-memory keyring, `TZ=UTC`, "today" 2026-03-31. No real network.
Rationale in D-048; the model in
[books.md](books.md#bank-and-payment-connections-mercury-stripe).

- [x] `tst_books_connect_mercury`: v3 storage — the company uuid is
      stable, `Connections::save` refuses token-shaped values and unknown
      providers, a payment link is current only at the open balance; a
      refused token (401) is not stored and not echoed; the accepted one
      is stored under `<uuid>/mercury`, sent as `Bearer`, never in the
      file; linking creates "Mercury Checking ••1234" or reuses a bank
      account (not an expense account), unlinks; sync over three pages
      (offset paging, `start` 90 days back, `order=asc`) imports the
      three `sent` transactions and skips pending/failed, dates on
      `postedAt`, payee/memo/FITID/cents exact; a second sync imports 0
      and starts from the cursor; the pending one imports once when it
      posts; rules suggest on synced lines; http to a non-loopback host
      is refused before any request; disconnect removes the token and
      keeps the feed; a lost token reports "needs its API token again";
      no token in captured logs.
- [x] `tst_books_connect_stripe`: a refused key is not stored and the
      echoed key is redacted; connect creates "Stripe (USD)" (bank) and
      "Merchant Fees" (expense), payouts default to the Mercury-linked
      account, reconnecting creates nothing new; a six-transaction
      history over three pages (`starting_after`, `expand[]=data.source`):
      charge with invoice metadata → invoice Paid and the gross line
      matched, fees categorized to Merchant Fees (3.20 + 1.75 + 15.00 +
      0.05), a plain sale, refund and dispute left New, the payout booked
      as a transfer and matched, the Mercury "STRIPE TRANSFER" deposit
      matched to it — **Mercury first and Stripe first** — never income;
      re-sync imports and applies nothing; after reviewing the rest the
      clearing account = Stripe available + pending (35.00) and the trial
      balance balances with no integrity problems; another company's
      invoice metadata is left for review with a note; a payment link
      sends `unit_amount` = open balance, `currency`, `product_data[name]`,
      metadata and `payment_intent_data[metadata]` (invoice, company uuid,
      number), `restrictions[completed_sessions][limit]=1`, form-encoded,
      with Idempotency-Keys per invoice + amount; a second request for the
      same amount reuses the link without a request; after a partial
      payment a new link for the new balance with a new key.
- [x] `tst_books_io_forms::payOnlineLinkIsPrinted`: a stale link is not
      printed; a current one prints "Pay online: <url>" under PAYMENT
      INSTRUCTIONS (PDF text via Poppler).
- [x] `tst_qindabooks_connections`: the QML API end to end —
      `connections()` states, `connectMercury` (refused, then accounts
      with `balanceText`), `linkMercuryAccount`/`mercuryLinks`,
      `connectStripe`/`stripeSettings`/`saveStripeSettings` (a non-bank
      clearing account refused), `createPaymentLink` →
      `paymentLinkFinished` and `document(id).paymentLinkUrl`,
      `emailDocument` launches `qindamail --attach <pdf> mailto:…` with
      "Pay online: <url>" in the body, `syncConnections` →
      `connectionSyncFinished` (status `syncing` meanwhile; a second
      request fails fast with its own id), `disconnect` removes the
      keyring entry; no token in any result, log or the company file; a
      company without connections never asks the keyring.
- [x] `tst_qindabooks_host`: `booksSyncBankAction` (F5, `refresh-cw`,
      "Sync Mercury & Stripe") and `booksConnectionsAction` (`link`,
      emits `connectionsRequested`) exist, first in the Banking menu;
      `tst_qindabooks_menu_export` passes the validator with them.
- [x] `tst_qindamail_host::attachHandOff`: `--attach` (both spellings,
      repeatable, relative paths made absolute) folds into one
      `qindamail-compose:` token; the draft has the mailto: fields and the
      files imported into the attachment store (a PDF's bytes and MIME
      type); a missing file is named in `missingAttachments`; a mailto:
      `attach=` is ignored.

Remaining for the lead: `ConnectionsDialog.qml` (a registered stub), the
two commands on the ribbon's Banking tab (the ribbon gate exempts them
until then — remove the exemption in `tst_qindabooks_ui` with that
change), and the on-desktop checks: connect a real read-only Mercury token
and a Stripe test-mode restricted key, sync, pay a test-mode payment link
with Stripe's test card and see the invoice turn Paid on the next sync.

### M50 gates (QindaDiagram, D-050)

Automated by `ctest -R diagram` (headless, temp dirs and XDG dirs).
Rationale in D-050; the model and API in [diagram.md](diagram.md).
QindaDiagram builds against a QindaTK prefix that has D-302
(`ShapePalette` tiles, category menu, drag reports — QindaTK branch
`work/diagram-shape-palette`).

- [x] `tst_diagram_model` (12): ids never reused (a hand-edited file's
      next id is skipped); the catalogue has every stencil the brief names
      in seven categories, each with a non-empty outline and a thumbnail;
      paper names both ways; case-insensitive shape data; the `.qdiagram`
      round trip keeps every field and unknown members on the root, a page
      and a shape (written back out); newer, foreign, malformed and
      page-less files refused; atomic save/load (a missing directory
      fails with a message); clipboard fragments carry connectors between
      copied shapes only; `DrawingDocument` — one undo step per real edit,
      no step for a no-op, merged nudges, dirty follows the clean state,
      recovery is exact and dirty; save/load resets the stack; themes
      restyle colours and fonts, keep widths and label sizes.
- [x] `tst_diagram_ops` (13): deleting a shape frees its connectors in
      place; a lane carries the shape inside it and a free end follows
      its shape, locked shapes stay; align/distribute (equal gaps,
      outermost stay); rotate/flip about the selection; z-order in both
      directions; one-level groups expand selections; duplicate and paste
      re-glue copies (ports kept) and free foreign ends; shape/text/
      connector patches, format painter, data; find (text and data) and
      replace; pages (add, duplicate with fresh ids, move, rename, the
      last page stays) and fit-to-contents; glue picks a port, then the
      outline, else free.
- [x] `tst_diagram_output` (10): orthogonal routes are Manhattan, leave
      along their port and detour round a blocker; dynamic glue faces the
      other end; straight meets the outline; curved is a cubic; line jumps
      hop the later connector only; layered layout ranks a flowchart with
      a loop down one axis and re-glues bottom → top, left-to-right too;
      the org chart from CSV (quoted names, data columns, an unknown
      manager reported, a hanging team of four); draw.io import (lane
      children in page coordinates, HTML labels, `UserObject` data, edge
      style/dash/labels, a free end; compressed and non-draw.io files
      refused); PNG (page size, selection with transparency), SVG, the
      paged print painter, bounds including icon captions; the stencil
      sheet grab.
- [x] `tst_qindadiagram_host` (9): 101 `diagram…` commands with labels
      and icons, no shared shortcut; enablement and the Shape/Connector
      ribbon contexts follow the selection; the tool radio group mirrors
      the service; pages, paper and orientation checks, themes; styles,
      grow font, format painter (refused without a source), data; the
      canvas adapter's proxies, a move and a resize each one undo step,
      stale edits refused; copy in one window, paste in another (glue
      kept), Copy as Picture; CSV and draw.io import through the service;
      PNG/SVG export; the print callback's PDF; save and reopen.
- [x] `tst_qindadiagram_menu_export` (2): the exported tree — File Edit
      View Insert Format Arrange Design AI Settings Help — passes the
      desktop's validator with and without a selection; every `diagram…`
      command appears exactly once and every exported id resolves and
      fires (90+ pulled).
- [x] `tst_qindadiagram_ui` (6): the real `DiagramWindow.qml` over three
      seeded drawings — a volunteer-onboarding flowchart across three
      swimlanes, a nonprofit's org chart built from CSV, an office network
      in a container — at 1320 and 520 px (drawers below 900 px, minimap
      over the network page); a decision's inspector (geometry, fill,
      line, effects, quick styles) and a server's shape data; typed search
      across stencils; a panel drop lands (centre-snapped) where released;
      the connector tool glues both ends; arrow-key nudges merge and undo;
      F2 edits text in place and Escape stores it; the ribbon gate at 1320
      and 520 (the assistant menu-only: nothing to offer a drawing yet);
      structural fixtures `qindadiagram_{1280,520}.txt`.
      Grabs reviewed: `M50-iter1…4-*` (flowchart, org chart, network at
      1320/520, inspector, shape data, stencil search and the Network
      stencil, new drawing, text editing, ribbons, the stencil sheet).

Remaining for the lead: the launcher card; the on-desktop checklist
(drag shapes with a real pointer and tablet, print a page and preview
it, open two drawings side by side and paste between them, the panel
menu, dark and light themes).
### M51 gates (QindaPlan)

Automated by `ctest -R "plan"` (headless; the app tests pin "today" to
Monday 30 March 2026 and seed the "Spring fundraiser gala": 4 phases, 36
subtasks, 7 milestones, 6 resources with one overallocation, a baseline
and three days of slippage). Rationale in D-051; the model in
[plan.md](plan.md).

- [x] `tst_plan_calendar` (7): working-time arithmetic on the standard
      calendar (a day ends 17:00 the same day, lunch, weekends, negative
      spans), exceptions and a resource calendar over its base (holidays
      inherited, a working Sunday, a vacation), degenerate calendars;
      duration, date and money text both ways.
- [x] `tst_plan_schedule` (15): hand-computed dates for FS chains, parallel
      paths with slack, SS/FF/SF with lag, lead and 50% lag, all eight
      constraints (an FNLT conflict reported and honoured, negative slack
      upstream), ALAP by free slack, summaries and summary links, milestones,
      inactive/manual/started tasks, cycles and dangling links ignored with
      issues, the link checks, resource calendars, work and integer cost;
      2,000 tasks schedule in ~30 ms (< 1 s gate).
- [x] `tst_plan_edit` (9): sheet fields as text with Project's typing
      semantics, the predecessor and resource-name languages, outline
      edits, link/unlink, % complete and actuals, manual/auto, respect
      links, Gantt moves, Update Project, assignments.
- [x] `tst_plan_file` (8): byte-identical `.qplan` round trip, unknown
      fields kept at every level, newer version refused, repairs with
      warnings, atomic save, the task clipboard, CSV.
- [x] `tst_plan_resources` (9): per-day overallocation and the usage table
      (days and weeks), leveling within slack (finish unmoved) and beyond
      it, started and pinned tasks untouched, baselines and variances, the
      four reports (late vs slipped).
- [x] `tst_plan_mspdi` (6): a Project 2016-shaped file imported field by
      field and scheduled (both exception forms, all link types with lag,
      lead and %, a resource calendar, material, baseline, manual and
      inactive tasks), export → import identical, well-formed schema order,
      malformed input refused with a line number.
- [x] `tst_plan_output` (6): Gantt pagination (pages wide × row pages,
      hidden subtasks), Gantt and report PDFs, a report table that repeats
      its header across pages, the Timeline PNG.
- [x] `tst_qindaplan_service` (10): the gala schedules as documented
      (gala night Thu 14 May, three days behind its baseline, inside its
      Finish No Later Than; Marcus overallocated from 7 April); sheet edits
      and the blank-row commit as single undo steps with dirty tracking;
      ribbon operations; assign/level/clear; calendars, baselines, Update
      Project, reports; `.qplan`, MSPDI, CSV, PNG and PDF out and back; the
      Gantt/sheet/calendar/usage projections; a Gantt drag previewed and
      committed through the engine and undone.
- [x] `tst_qindaplan_menu_export` (4): the panel export passes the
      desktop's validator with and without a project; every `plan…Action`
      appears exactly once and every exported command resolves and fires.
- [x] `tst_qindaplan_ui` (7): the real `PlanWindow.qml` at 1280 and 520 px
      — Gantt (critical bars, summaries, milestones, baselines, today and
      status markers, the Timeline strip), in-place sheet editing committed
      through the engine, resource sheet, usage with the overallocation
      banner, calendar, overview report; Task Information opens on the
      selected task; the ribbon gate at 1320 and 520 px (no menu-only
      commands beyond the shared ones); structural fixtures
      `qindaplan_{1280,520}.txt`.
- [x] Grabs looked at (validation gallery, `M51-*`): the Gantt with the
      critical path and baselines, sheet editing, resource sheet, usage
      with the overallocation, calendar, overview report and Task
      Information at 1280 and 520; the printed Gantt, reports and Timeline
      (`M51-iter*-output-*`); the toolkit's Gantt example (`M51-tk-*`).
- [ ] On the desktop: print the Gantt two pages wide to a real printer;
      open an exported `.xml` in Microsoft Project and in ProjectLibre;
      import a real Project-saved XML with resource calendars.

### M49 gates (QindaBase — `libs/base_engine`, `apps/qindabase`)

Automated by `ctest -R "base_|qindabase"` (headless; temp dirs and XDG
dirs per test, so backups never touch the user's). Rationale in D-049;
the file, types and API in [qindabase.md](qindabase.md).

- [x] `tst_base_types` (3): type ids and declared types round-trip; foreign
      affinities map; currency parses and prints exactly (grouping,
      parentheses, too many decimals refused, INT64_MIN, 0.10 + 0.20 =
      $0.30, QML doubles, zero-decimal currencies); every type parses what
      people type and refuses the rest with a reason.
- [x] `tst_base_file` (10): the `.qbase` identity (application_id at
      offset 68 = "QBAS", journal DELETE); a plain SQLite file opens
      byte-for-byte untouched until consent, then keeps its user_version;
      non-databases refused; orphans reported by the integrity check;
      backups never over a file, automatic backups named and kept; compact;
      settings and unknown keys survive; captured changes undo and redo a
      cascaded delete exactly; a changed record refuses a stale undo;
      whole-database images restore; statement splitting.
- [x] `tst_base_schema` (9): create/read back (captions, defaults, Date(),
      indexes); refused designs (clashes, reserved names, two AutoNumbers,
      bad defaults, dropping a referenced table); a table rename keeps
      relationships; renames and added fields by plain ALTER; type changes
      through the rebuild convert exactly (REAL 19.99 → 1999 cents, text
      that does not fit kept and counted in the preview, date-time → date
      backed up) and undo/redo as images; required/unique checked against
      the data; dropping a field backs up and keeps enforcement; a
      relationship refused while an orphan exists, then SET NULL works;
      a foreign file's declared types survive a rebuild without adding
      system tables.
- [x] `tst_base_records` (6): sort, filter (every operator, OR filters via
      the app), truncation; typed cell edits with named refusals, lookups
      by display name, multi-cell steps; required fields on new records;
      delete impact (blocked / cascades) and undo of a cascade; tab-separated
      paste (quotes, updates + appends, one step, bad cell names its row);
      exact totals (sum $158.46, average $39.62, count, max date).
- [x] `tst_base_query` (7): criteria convert by type (> 20 on currency =
      2000), Between/In/Like/Is Null/Not, bare words, quotes stay literal;
      Or rows and cross-field criteria; joins + totals + Where + HAVING,
      money expressions in minor units; parameters typed by their field;
      hand-written SQL inspected (DDL and PRAGMA refused); update/delete/
      append previewed, refused on a changed count, run and undone;
      unknown design members round-trip.
- [x] `tst_base_io` (5): saved objects (case-blind clash, rename, delete +
      undo, a table rename rewrites their sources); CSV detection (`;`,
      BOM, quoted delimiters, leading-zero codes, currency, dates, Yes/No)
      and all-or-nothing import, skip-bad-rows, keyed ids, no half-imported
      table; every template builds and its queries run; form mirror and
      report snapshot shapes; Access import through fake mdb-tools, and
      the message when they are missing.
- [x] `tst_qindabase_service` (7): templates and navigation; table design
      plan (readable SQL, bookkeeping summarised) → apply → undo/redo; a new
      table and a relationship; renames carry forms and reports along;
      queries (select into the datasheet, parameters asked, update with a
      confirmed count and undo, saved drafts, SQL console); forms and
      reports open as toolkit design files (DocumentManager), records saved
      through the form exactly, wizards; CSV import as one step, CSV and
      XLSX export of what is shown; maintenance; plain SQLite consent.
- [x] `tst_qindabase_host` (5): 52 command ids with icons and labels, no
      shared shortcut, all disabled without a database; enablement follows
      the view and selection, contextual tabs; Undo/Redo over recorded
      steps with the text of the step, a stale step clears the history
      with a message, the designer's history while one is open; a dirty
      design dirties the window and Save flushes it; Save As copies and
      switches; a report is the print source (PDF export), leaving it
      clears the source.
- [x] `tst_qindabase_menu_export` (2): the exported tree passes the
      desktop's validator with and without a database — File Edit View
      Records Create External Data Design Database Tools AI Settings Help —
      every `base` command appears exactly once, every exported id resolves
      and fires.
- [x] `tst_qindabase_ui` (10): the real `BaseWindow.qml` over the Donors &
      Donations starter seeded with 40 donors, 4 campaigns and 120
      donations: the start gallery and an untitled database; the datasheet
      (lookup names, totals row, an edit undone from the Edit menu, filter by
      selection, the PivotTable); the table designer with the relationship
      and a pending plan; the query designer with a join and totals, run;
      a form over 120 records; a report (120 rows, printable, PDF); the
      relationships diagram and the SQL console; the plan dialog, CSV import
      proposal, report wizard; the ribbon gate at 1280 and 520 px (Replace
      menu-only); structural fixtures `qindabase_{1280,520}.txt`.
      Grabs reviewed: `M49-iter*` (start, home, datasheet, pivot, table
      design, query design and result, form, report and design,
      relationships, SQL, plan dialog, import, report wizard; 1280 and
      520). `M49-iter3-tkbranch-*` are the same run against QindaTK
      `work/base-db-controls` (money in reports, aligned form labels, the
      schema badge as a file name).
- [ ] When QindaTK `work/base-db-controls` lands: rerun
      `tst_qindabase_ui` with `QQO_UPDATE_FIXTURES=1` — the toolkit adds
      `formStatus`, `formType_*` and `schemaDatabase` object names, so
      `qindabase_1280.txt` changes at its FormDesigner lines (every other
      QindaBase gate already passes against that branch).

Still on the desktop: open a real Access file with mdb-tools installed;
print a report to a real printer; two databases side by side.

### M47 gates (the QindaBooks app)

- **UI** (`tst_qindabooks_ui`): the real `BooksWindow.qml` over a seeded
  company (customers, products, four invoices — one overdue, one paid —
  a bill, an expense, an imported bank statement): the dashboard's
  figures, every workspace renders, the invoice editor opens with totals
  the service computed, the ribbon gate at 1320 and 520 px (edit commands
  and Save As menu-only), structural fixtures `qindabooks_{1280,520}.txt`.
  Grabs reviewed: `M47-iter2-*` (dashboard, sales, expenses, banking
  review feed, accounting, reports, invoice editor).

Automated by `ctest -R qindabooks` (headless, temp dirs and XDG dirs,
"today" pinned to 2026-03-31). Rationale in D-047; the API in
[books.md](books.md#qindabooks-app).

- [x] `tst_qindabooks_service`: create from a template (one company per
      window: a second create is refused), templates and currencies;
      settings round trip incl. fiscal July, cash basis, prefixes, notes,
      accent (bad month/currency refused); money text both ways (locale
      form, parentheses, excess decimals refused); customers/vendors
      (address, deactivate), items (`price` text, `type`), a bank account
      with an opening balance, payment/expense/income account lists,
      system accounts cannot be deactivated, classes, tax rates reusing
      their agency; an invoice with a 10% discount and 10% tax on the
      taxable line (900.00 − 90.00 + 36.00 = 846.00, due date from Net
      30, one totals entry per input row) saved as INV-1001, read back,
      listed/filtered/searched, edited in place (940.00); drafts only for
      invoices, draft → posted, estimate → invoice (estimate closed), void
      (zero balance, audit rows); bills (overdue status), an expense on
      the card (edit refused), two bills paid in one run (one payment per
      vendor, 50.00 left); a payment across two invoices (paid +
      partial, 200.00 open); unbalanced journal entry refused with the
      difference, balanced posted; transfer; deposit from Undeposited
      Funds; lock date refuses an earlier invoice; `changed()` fires on a
      commit and not on a refusal.
- [x] `tst_qindabooks_banking`: CSV import (3 lines, re-import 0 + 3
      duplicates), categorize, exclude/restore, a rule applied and
      accepted, rule edit replaces, a recorded payment offered and
      accepted as a match; OFX card statement; a CSV the detector cannot
      read returns `needsMapping` with its header, and imports with an
      explicit mapping; reconciliation refuses to finish at 800.00
      difference, finishes at zero, register shows reconciled lines with
      deposit/payment text and running balance, report, undo; P&L map
      (section/account/total rows, `total:net_income`, cash basis, month
      columns) with account drill-down to the invoice, Balance Sheet
      balances, A/R aging `party:<id>` drill-down, unknown report and
      reversed period refused; range presets for a calendar and a July
      fiscal year (two different "todays"); KPIs equal the P&L, trends
      with `…Chart` doubles, expense mix, 7 ratios (net margin 73.3%);
      report PDF/CSV, invoice PDF, IIF, journal CSV, customer list CSV
      imported into another company; timestamped backup and Backup…
      never over a file; e-mail launches `qindamail --attach <pdf>
      mailto:` with the subject (M48: the PDF is attached); monthly recurring from
      Jan 31 generates 3 invoices once.
- [x] `tst_qindabooks_host`: all 40 command ids (38 + the two M48 ones) exist with icons and
      labels, Ctrl+I and Ctrl+1…6, New reads "New Company…"; no shortcut
      is shared; commands disabled until a company exists and the setup
      request fires once; the workspace radio group keeps exactly one
      checked from the menu and from `currentView`; every command emits
      its request; Save As switches the window and the service to the
      copy (original untouched) and Save is a successful no-op; report
      and document print sources export PDFs (twelve month columns
      prefer landscape), clearing disables Print, Print Document prints
      the selection; the (stub) `BooksWindow.qml` instantiates.
- [x] `tst_qindabooks_menu_export`: the exported tree (with and without a
      company) passes the desktop's validator — File Edit View Sales
      Expenses Banking Accounting Reports AI Settings Help — every books
      command appears exactly once, every exported id resolves and fires.

Remaining for the lead's QML merge: fixtures and grabs of the real
window at 1280/520, the ribbon over these ids (squeeze), the launcher
card, and the on-desktop checklist (open two companies side by side,
print an invoice and a report, e-mail an invoice into QindaMail).

### M45/M46 gates (bookkeeping engine and I/O)

Automated by `ctest -R books` (headless, temp dirs). Rationale in D-045
and D-046; the worked example is in [books.md](books.md).

M45 — `books_engine`, `books_document`:

- [x] `tst_books_money`: 0.1 + 0.2 = 0.30 exactly; overflow detected
      (never wraps); INT64_MIN prints; JPY/KWD exponents; half-up vs
      half-even vs toward/away from zero; allocation sums exactly and each
      part is within one minor unit; locale parse (grouping, symbol,
      parentheses, trailing minus, German decimal comma) refuses excess
      fraction digits; **no `double`/`float`/`qreal` in the engine
      sources** (scanned).
- [x] `tst_books_company`: create/reopen (one file, no `-wal`); refuse a
      foreign file, a newer schema ("newer version"), a missing file;
      migrate a v1 file to v2 with a `.pre-v2.bak` copy and an audit row;
      `VACUUM INTO` backup never overwrites; settings, counters, logo;
      currency fixed once posted; all four templates name every system
      role and balance (also with opening balances); nonprofit functional
      groups; chart rules (duplicate, cross-class parent, delete with
      postings refused, deactivate only at zero balance, inactive account
      refused).
- [x] `tst_books_ledger`: balanced/unbalanced/one-line/unknown-account/
      currency-mismatch; lock date refused, override without reason
      refused, with reason stored + audited; void = zero effect with lines
      and trail kept; edit = void + repost with the same document id and a
      failed edit changing nothing; triggers refuse UPDATE/DELETE of
      posted lines, un-void and audit edits; opening balances.
- [x] `tst_books_sales`: estimate → invoice (10% discount, 6% + 1.25%
      two-agency tax on 1,800.00 = 130.50, total 2,065.50) → partial
      payment → over-applications refused → overpayment credit → credit
      applied → taxed credit memo → two refunds: A/R 0, Sales Tax Payable
      123.25 (State 102.00, City 21.25), statement of 7 lines closing at 0;
      drafts, edits under payments, voided payment reopens the invoice;
      sales receipt to Undeposited Funds; recurring Jan 31 monthly → Feb 28,
      Mar 31, Apr 30, re-run creates nothing.
- [x] `tst_books_purchases`: bills with vendor terms, vendor credit
      applied, two bills paid in one run (one payment per vendor), card
      charge and check, edit below payments refused.
- [x] `tst_books_banking`: transfers and registers (bank and card sign);
      deposits from Undeposited Funds, no double deposit, void returns
      them; bank feed dedup (hash + occurrence keeps two identical
      coffees, FITID beats text), rules by priority/direction/amount,
      accept suggestions, match suggestions ranked by date and payee,
      exclude/restore/categorize as Check; reconciliation refuses to
      finish at a non-zero difference, report numbers, reconciled lines
      block void, next session starts at the reconciled balance, undo.
- [x] `tst_books_reports` (fixture Q1 2026): P&L accrual (net −200.00)
      and cash (−720.00); months, classes, prior year and prior period
      with % change; Balance Sheet balances on both bases at four dates;
      net income rolls into Retained Earnings next year; cash flow ties to
      the change in cash on both bases and for February alone; trial
      balance debits = credits (11,720.00); aging exactly 30 days late in
      1–30, 31 in 31–60, 91 in 91+; balances, open invoices/unpaid bills
      as of dates; sales by customer/item on both bases; expenses by
      vendor/category; sales tax liability; budget vs actual; GL, journal,
      transaction list; cash recognition of a 3-way split payment is exact.
- [x] `tst_books_analysis`: the seven ratios against hand arithmetic,
      unavailable ratios, expense mix, monthly trends with month-end cash,
      trailing-average forecast.
- [x] `tst_books_perf`: 50,000 journal lines; P&L and Balance Sheet each
      < 1 s (measured ~0.5 s and ~0.07 s in a Debug build).
- [x] `tst_books_document`: never dirty, own commits refresh the byte
      revision, Save no-op, Save As copies and switches (and replaces an
      existing target), recovery refused, untitled scratch company dirty
      until saved.

M46 — `books_io`: see the list below (tests `tst_books_io_*`).

- [x] `tst_books_io_forms` (8): invoice PDF is one page and its Poppler
      text holds company, number, customer, address, total, balance due,
      discount/tax labels and "Page 1 of 1"; an 80-line invoice runs to 5
      pages with the header repeated and every line printed once;
      estimate, sales receipt, credit memo, statement (aging strip); void
      refused; a QPrinter through `asPrintCallback` paints the same page.
- [x] `tst_books_io_reports` (10): P&L PDF text; CSV round trip of P&L,
      Balance Sheet, Trial Balance, A/R aging detail to the minor unit;
      12-month P&L goes landscape; multi-page journal repeats its header;
      CSV quoting and delimiter detection.
- [x] `tst_books_io_bank_import` (28): amount edge cases, date-format
      detection (day > 12, month names, 2-digit years), both CSV fixtures,
      explicit mapping with `invertSign`, per-row errors, OFX 1.x SGML,
      QFX 2.x XML credit card, QIF; each fixture imported twice through
      `Banking::importLines` adds nothing the second time.
- [x] `tst_books_io_export` (7): journal CSV balances; list CSV
      export → import round trip; IIF headers, account types and every
      TRNS…ENDTRNS block summing to zero; timestamped backups keep the
      newest N and each opens clean.
- [x] Grabs looked at (validation gallery inbox, `M46-books-*.png`):
      invoice, invoice page 2, statement, Profit and Loss, Balance Sheet.

- [ ] On the desktop (M47 app lane): print an invoice to a real printer
      and compare with its PDF; open an IIF export in an accountant's
      QuickBooks.

### M39 gates (floating images) and the parity close-out

Automated by `tst_calc_io_images`, `tst_calc_window` and `tst_calc_sample`.
Rationale in D-040.

- [x] `imagesRoundTrip`: a real JPEG survives byte-for-byte (the point of
      not using QXlsx's insertImage), with its format, anchor and extent;
      the media part, the content-type default, the drawing relationship
      and the `<xdr:pic>` anchor are package-inspected.
- [x] `picturesAndChartsShareOneDrawing`: a sheet with both gets one
      drawing part holding both anchors, and both come back on re-read.
- [x] `imagesFollowStructuralEdits`: anchors move with inserted rows and
      columns, ignore edits on other sheets, and go with a removed sheet.
- [x] `imagesInsertPaintAndRecover`: Insert ▸ Image… lands a picture at
      the cursor as ONE undo step, the grid paints it (the pixel inside
      its rect is the image's own colour), and the recovery payload
      brings the bytes back.

The close-out for the whole parity run (M32–M39), sample-gated:

- [x] `sampleSurvivesOurOwnSaveAndReopen`: the author's workbook, saved by
      us and read back, is still the author's workbook — all 11 sheets,
      106,464 cells, 106,402 styles, 8 conditional formats, 9 validations,
      6 tables, 4 charts, 6 series, the frozen panes, the print areas, the
      active tab and the recomputed Forecast value, with zero error cells
      on both sides. This gate is what caught the blank-but-styled cells
      the writer had been dropping (2,114 of them).
- [x] `whatWeWriteOpensInLibreOffice`: our package converted by headless
      LibreOffice and read back — the external judge that our own reader
      and writer do not merely share a bug.
- [ ] On the desktop, with real Excel: open the saved file and confirm the
      look. The one check no test here can make.

### M38 gates (array arithmetic)

Automated by `tst_calc_functions` and `tst_calc_window`. Rationale in D-038.

- [x] `arrayArithmeticBroadcasts`: the sample's own shape
      (`SUMPRODUCT(A1:A5,(1+0.1)^A1:A5)`), every operator broadcasting a
      scalar against a range and a range against a range, the
      `--(A1:A5>2)` coercion idiom, row-against-column stretching, and
      `TEXTJOIN` over a computed array.
- [x] Same gate, negative half: a shape mismatch is `#VALUE!`, an array in
      scalar position is `#VALUE!` unless it is 1x1, and an error element
      is the whole aggregate's answer.
- [x] `fixtureRows` stays green — the 300+ LibreOffice oracle rows are the
      check that broadcasting did not change any scalar answer.
- [x] `opensARealExcelWorkbook`: the sample workbook now reports **zero**
      error cells across all eleven sheets (was 12, pinned since M32).
- [ ] On the desktop: open the sample, read Forecast B26:C28 against the
      values Excel shows.

Recalculation cost (D-039), same milestone:

- [x] `orderingTheDirtySetStaysCheap`: 3000 formulas packed into one row
      band, all reading ranges that cover it — the shape where the sort
      used to rebuild the same candidate set once per dirty cell. Budget
      3s; measured 10.5s before the fix and ~1.1s after, so the gate
      separates the two worlds with room on both sides.
- [x] `undoBackToTheSavedStateClearsDirty`: undo and redo each land the
      right cell value, which is what makes skipping the push-time redo
      safe.
- [x] `sampleRulesEnforceAndImport` (sample-gated): one edit to
      `Controls!B5` in the 106k-cell workbook, start to finish, in 7.8s
      of test — it used to trip QtTest's 300-second watchdog.

### M37 gates (view & print state)

Automated by `tst_calc_io_view` and `tst_calc_window`. Rationale in D-037.

- [x] `viewStateRoundTrips`: frozen panes (`state="frozen"`, xSplit/
      ySplit), hidden sheets (`state="hidden"`), the active tab, the
      selection cell and page setup (landscape/fitToWidth) survive.
- [x] `printNamesAreLocalDefinedNames`: `_xlnm.Print_Area/Titles` write
      with `localSheetId`, read into per-sheet fields, and never enter
      the formula name table.
- [x] `freezeToggleIsUndoableAndRecovered`: the freeze toggle lands on
      the sheet (undo clears, redo restores) and the recovery payload
      carries it.
- [x] `hiddenSheetsLeaveTheTabStrip`: a hidden sheet drops out of the
      strip, activating a view index reaches the right engine sheet, and
      hiding the active sheet activates a visible one.
- [x] `printHonorsThePrintArea`: the exported PDF (read back through
      Poppler) contains rows inside the area and none outside it.
- [ ] On the desktop: freeze row 1, hide a sheet, save, reopen — the
      pane, the tab and the print layout come back as left.

### M36 gates (Excel tables + the custom chart renderer)

Automated by `tst_calc_io_tables`, `tst_calc_structure` and
`tst_calc_window`. Rationale in D-036.

- [x] `tablesRoundTrip`: the table part, content-types, rels and the
      `<tableParts>` element are package-inspected; the reimported table
      keeps name, range, style, header and column names.
- [x] `tablesFollowStructuralEdits`: row insert above/inside moves and
      grows a table; removing its span drops it.
- [x] `sampleTablesImportAndBand` (QQO_SAMPLE_XLSX): six tables import by
      name; the Orders header paints dark and a stripe row differs from
      its unbanded neighbour on screen.
- [x] `chartWindowsRender` (QQO_SAMPLE_XLSX): a chart window paints real
      series pixels (several distinct colours in the plot area) — the
      QtCharts ChartView path segfaulted under QGuiApplication before the
      custom ChartItem existed.
- [ ] On the desktop: insert a chart through the dialog (its preview is
      the same ChartItem) and open the sample — four chart windows render
      live data and stay put on edits.

### M35 gates (chart import + StackedBar export)

Automated by `tst_calc_io_charts`, `tst_calc_structure` and
`tst_calc_window`. Rationale in D-035.

- [x] `chartImportReadsKindsAndGrouping`: a StackedBar chart part reads
      back as StackedBar with title, anchor and both series' cat/val refs.
- [x] `stackedBarExportWritesGrouping`: the rangeText path's package
      carries `<c:grouping val="stacked"/>` (post-pass).
- [x] `chartsSurviveRoundTrip`: a series-authored chart generates its
      part + drawing anchor (content-types, rels, `<drawing r:id>`
      inspected) and reimports with kind, title and series intact.
- [x] `chartSeriesFollowTheEdit`: row insert moves series refs and the
      anchor; removing the data band drops the series and then the chart.
- [x] `sampleChartsImport` (QQO_SAMPLE_XLSX): four charts land — two on
      Dashboard, two on Forecast — with titles and six series; the host
      exposes all four for the chart windows.
- [ ] On the desktop: the Dashboard and Forecast chart windows render
      their series live (ChartView over the imported refs).

### M34 gates (rules & annotations round-trip)

Automated by `tst_calc_io_rules`, `tst_calc_rules` and `tst_calc_window`.
Rationale in D-034.

- [x] `condFormatsRoundTrip`: a cellIs rule with a dxf survives
      (package-inspected dxf fill as `bgColor`), evaluates after reimport,
      and keeps stopIfTrue.
- [x] `expressionAndDataBarSurvive`: the formula text round-trips, reparses
      and evaluates shifted; the bar colour and live fraction survive.
- [x] `validationsRoundTrip`: list (with message) and whole-number rules
      enforce after the round trip; unmappable operators/styles are
      skipped with a count, never approximated. *(Superseded by M78,
      D-087: every operator and alert style is modelled, and what the
      model cannot hold is kept as Excel wrote it.)*
- [x] `autoFilterRoundTrip`: the element lands after `</sheetData>`,
      re-imports active with its allowed values, and hides the same rows.
- [x] `commentsRoundTrip`: the comments part, rels and content-type
      override exist; author/text return at the right cells.
- [x] Engine: expression rules shift per cell, data bars scale over the
      range, stopIfTrue truncates, merge is first-wins-per-field (the M21
      later-wins test flipped, D-034).
- [x] `sampleRulesEnforceAndImport` (QQO_SAMPLE_XLSX): 8 conditional
      formats and 9 validations arrive; Controls!B5 rejects "Bogus" with a
      reason and accepts "Upside"; the Monthly data bar measures live.
- [ ] On the desktop: data bars paint on Monthly/Product Analysis/
      Customer Analysis; the "REORDER"/"FOLLOW UP" rows colour; a comment
      hover shows the imported text.

### M33 gates (full style round-trip)

Automated by `tst_calc_io_styles` and `tst_calc_window`. Rationale in D-033.

- [x] `fullStyleRoundTripsOnValueFormulaAndEmptyCells`: every CellStyle
      field (custom number format, bold/italic/underline/strikeout, font
      size/family, fg/bg, H+V alignment, wrap, border mask) survives on
      all three cell kinds; the package carries the fill as `fgColor`
      (the colour external consumers paint).
- [x] `customNumberFormatsRoundTrip`: the sample workbook's own codes
      (`0.0%;[Red](0.0%);–`, `$#,##0.00;[Red]($#,##0.00);–`) serialize.
- [x] `themeColorsResolveToRgb`: a `theme="4" tint="-0.25"` colour
      resolves through the package's own palette.
- [x] `tst_calc_window::sampleDashboardKeepsItsDarkTitle` is GREEN (was
      red by design at M32): the sample's navy banner fill imports.
- [x] `recoverySnapshotRoundTripsTheWholeWorkbook` covers strikeout and
      vAlign; old payloads decode vAlign as centre.
- [x] `largeSheetStaysResponsive` stays green with workbook-wide style
      dedup (`formatKey()`) and the hoisted format cache.
- [ ] On the desktop: the sample workbook shows fills, wraps and banner
      colours on every sheet (visual pass over the M32 state).

### M32 gates (sheet tabs render; worker-thread loads)
Automated by `tst_calc_window` (QindaOffice) and QindaTK's
`qindatk_qml::ControlsStructure`. Rationale in D-032.

- [x] QindaTK `test_tab_strip_accepts_cpp_sequence_model`: a C++
      `QStringList` sequence (`Qt.application.arguments`) yields tab
      delegates — fails without the QindaTK 7fdc60c fix, passes with it;
      QindaTK `ctest --preset dev` stays 14/14.
- [x] `tst_calc_window::allTabsReachableAtSmallWidths`: 13 long-named
      sheets at 900 px — the strip overflows, and every tab scrolls into
      the viewport when activated.
- [x] `tst_calc_window::windowResponsiveAfterSampleLoad`
      (`QQO_SAMPLE_XLSX`): the window retitles, shows one tab per sheet
      (11), and paints (grab pixel check) after an awaited worker-thread
      load; wall time logged.
- [x] `tst_calc_window::opensARealExcelWorkbook` counts error cells by
      `isErr` (the literal text cell `#` is not an error) and pins the 12
      known array-arithmetic `#VALUE!` cells until M38 tightens it to 0.
- [x] `tst_calc_window::sampleDashboardKeepsItsDarkTitle`: red by design
      (QEXPECT_FAIL) until M33 lands cell fills — Dashboard!A1:P2 is a
      navy merged banner whose fill the importer drops today.
- [x] The structural fixtures `qindacalc_{1280,520}.txt` record
      `QQuickTabButton#tab_0` — the first fixture with a visible tab.
- [ ] On the QindaQt desktop with the packaged QindaTK: the installed
      `qindacalc` opens the sample workbook with all eleven tabs shown
      and responsive while loading (needs the `dev-libs/qindatk` rebuild
      carrying 7fdc60c).

### M31 gates (launcher, Widgets removal, packaging, rules)

- [x] `tests/qindalauncher/tst_launcher`: the catalog (four distinct apps
      with role and blurb, which app owns a suffix, the four recent lists
      merged newest-first with missing files skipped and an unparsable list
      survived without being rewritten), the controller's published apps
      and recents, and the real `LauncherWindow.qml` — a card per app whose
      accessible name a screen reader can read, the recent row present, the
      empty state hidden, the Open button there. `QQO_GRAB_DIR` saves the
      window (reviewed: four mascot cards, the recent document, the Open
      button).
- [x] `ctest --preset dev` green (45 tests) with no Qt Widgets UI in the
      suite: no `Qt6::Widgets` link outside `third_party`, and
      `grep -rn QApplication apps libs tests` is empty. `libQt6Widgets.so`
      is still loaded because QtPrintSupport links it (D-031).
- [x] `libs/office_shell` and `tests/office_shell` deleted; the
      `QQO_WIDGETS_APPS` option, the `QQO_WIDGETS_AI` define, the Widgets
      assistant panel and the Widgets proposal dialog gone with them.
- [x] `AGENTS.md` rewritten for the QtQuick suite (rules 3, 4, 8 restated;
      the QML rules and the headless-first verification section added).
- [x] The INSTALLED binaries run, not just the build tree: every executable
      over `office_quick` carries an RPATH to the QindaQt.Tokens backing
      library (`$ORIGIN`-relative first, as the desktop's own QML apps are
      linked, then the absolute directory). `objdump -x /usr/bin/qindacalc |
      grep RUNPATH` must name it, and `<prefix>/bin/<app> --version` must
      answer instead of dying on a missing `libqindaqt_tokens_qml.so`.
- [ ] Packaging (operator, needs root and a clean tree):
      `tools/make-dist.sh 0.1.0_p<date>-r5 /var/cache/distfiles`, then
      `ebuild qindaoffice-0.1.0_p<date>-r5.ebuild manifest` in the overlay
      and `emerge -1 dev-libs/qindatk gui-apps/qindaoffice`; all five
      binaries (`qindawrite`, `qindacalc`, `qindashow`, `qindanote`,
      `qindaoffice`), their desktop files and the QindaTK QML module
      installed.
- [ ] On the QindaQt desktop, the whole suite: the panel menu drives each
      app end to end; portal file dialogs open; the tablet inks in
      QindaNote; the QindaShow player takes the second screen; light and
      dark themes and comfortable density all read correctly.

### M30 gates (QindaShow on QindaTK)

- [x] `tests/qindashow`: `tst_qindashow` (fodp round trip, pptx through
      LibreOffice when present, the canvas item mutating the model with
      its undo payloads and topmost-first hit-testing, the host wiring
      deck / notes / transition / undo and reopening a saved deck, the
      controller revealing builds before slides and reporting the build
      duration, outline parsing, deck PDF, the text bridge),
      `tst_show_ui` (named strips and menus, styling undoable, the shape
      clipboard, insert commands, edit commands following the selection,
      find across titles / shapes / notes with case sensitivity, the
      canvas painting the page from a window grab, align against the
      slide, bring-to-front in one step, move slide, Replace sweeping the
      deck in one step, a sorter thumbnail per slide, the player window
      advancing through the shared controller and the editor landing on
      the slide the show ended on, pristine host, structural fixtures at
      1280 and 520), `tst_show_design` (masters paint and supply default
      type only, a build animation changes what is drawn mid-reveal,
      snapping pulls an edge to the slide centre and the toggle follows
      the canvas, grouping survives the fodp round trip, a multi-shape
      gesture is one undo step, masters round-trip through the dialog
      seam, animation entries follow the selection), `tst_show_menu_export`
      (validator accepts the ten menus; every command resolves; one AI
      menu with the inline actions, deck generation and the seven
      animation entries).
- [x] `QQO_GRAB_DIR=<dir> tst_show_ui` saves 1280×800 and 520×700 PNGs;
      reviewed before the commit (sorter thumbnail, page centred on the
      canvas, both strips, notes panel, "Slide 1 of 1   Shapes: 1").
- [ ] On the QindaQt desktop: the panel menu drives QindaShow end to end;
      F5 opens the player on this screen and the presenter view on the
      second one; Escape ends both.

### M29 gates (QindaWrite on QindaTK)

- [x] `tests/qindawrite`: `tst_write_control` (the editing engine on its
      own: keys, mouse hit and drag, Shift-select, clipboard round trip,
      undo, input-method preedit/commit, pinned format), `tst_write_view`
      (3-page document paginates identically on screen and in the PDF
      through Poppler; typing through the window reaches the document;
      zoom is the viewport's transform; styles survive HTML; accessible
      text over the item; header/footer in the PDF), `tst_write_ui`
      (named strips, menu tree, char/paragraph formatting through the
      entries, font combos, tables and columns, find/replace with wrap and
      one-step undo, edit commands follow the control, paper palette
      pinned and white in a window grab, zoom commands, table operations,
      page setup round trip, the 29-command strip wraps at 560 px, pristine
      host, structural fixtures at 1280 and 520), `tst_write_typography`,
      `tst_write_review` (footnotes, TOC, tracked changes through the
      window's key path, ruler markers through the host and `Tk.Ruler`,
      footnote dialog round trip), `tst_write_menu_export` (validator
      accepts the twelve menus; every command resolves; one AI menu with
      the inline actions), `tst_write_formats` and the pagination probe on
      `QGuiApplication`.
- [x] `QQO_GRAB_DIR=<dir> tst_write_ui` saves 1280×800 and 520×700 PNGs;
      reviewed before the commit (ruler numbered from the text column,
      markers on the margins, paper white, strip wrapped in three rows).
- [x] QindaTK `tst_qml`: `test_ruler_markers_drag_and_tabs`.
- [ ] On the QindaQt desktop: the panel menu drives QindaWrite end to end;
      Wayland text-input composes into the page (preedit visible).

### M28 gates (QindaCalc on QindaTK)

- [x] `tests/qindacalc`: `tst_calc_window` (document, host, recovery, ods
      bridge, pristine host; `QQO_SAMPLE_XLSX=<path>` runs the real-workbook
      diagnostic), `tst_calc_ui` (named strips, undo/redo recalculates,
      clipboard, formatting through the entries, find/replace with wrap,
      the cursor outline on the cursor cell from a window grab, the strip
      wraps at 560 px, D-015 grid commands, sheets, freeze panes,
      structural fixtures at 1280 and 520), `tst_calc_rules_ui`
      (validation through the dialog seam, conditional formatting as one
      undo step, autofilter hides rows, comments survive undo and
      recovery), `tst_calc_menu_export` (validator accepts the ten menus;
      every command resolves; the template ids are in the tree).
- [x] `tests/calc_io`: `absolutePartNamesStillOpen` (a package rewritten
      to absolute targets opens with its styles); `tests/calc_engine`
      fixture rows for `SUMIFS`, `RANK.EQ`, `FORECAST.LINEAR`, `SUBTOTAL`,
      `LET`.
- [x] `Northstar_Excel_Demo.xlsx` (11 sheets, 95 k cells, 10 k formulas)
      opens in ~10 s with 12 `#VALUE!` cells (array arithmetic in
      `SUMPRODUCT`, D-028 limitation); it did not open before.
- [ ] On the QindaQt desktop: the panel menu drives QindaCalc end to end;
      a wheel over the grid scrolls, Ctrl+wheel zooms.

### M27 gates (QindaTK conversion, foundation + QindaNote)

Build with the QindaTK checkout on the prefix path:

```
cmake --preset dev -DCMAKE_PREFIX_PATH=<QindaTK>/install
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

QtQuick tests run under `QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software`
(pinned via ctest `ENVIRONMENT`).

- [x] `tests/office_quick`: `tst_action_model` (entries, radio groups,
      trigger by id), `tst_menu_export` (the desktop's validator accepts the
      exported tree; every exported command resolves and fires in the
      model), `tst_document_host` (async open/save/close flows), `tst_office_window`
      (the real `OfficeWindow.qml` over a host: bands, menu bar from the
      tree, tool strip buttons follow their entries, View ▸ Show Menu Bar),
      `tst_print_service` (PDF from the render callback, Poppler preview of
      the same PDF, printer model).
- [x] `tests/qindanote`: `tst_qindanote` (engine + host: reopen, lazy pages
      never blanked, recovery, structure commands through the host, find
      across unopened pages, replace all), `tst_note_blocks` (layout,
      placed blocks, checklist state and nesting, merged typing undo, image
      bytes, tap-to-type), `tst_note_input` (pen through
      `QWindowSystemInterface`: inks with pressure in document units, a
      finger inks only with Draw with Finger on, two fingers zoom with no
      ink, a Text-tool tap opens a block, undo/redo, live eraser as one undo step, barrel-button
      eraser, zoom is a view transform, tool shortcuts lose to a text
      field, paper white under the dark preset, debounced page writes),
      `tst_note_ui` (icon-only addressable strip, slots follow the tool,
      wrap instead of hide, navigator opens pages, assistant panel follows
      AI ▸ Assistant…, structural fixtures at 1280 and 520),
      `tst_note_menu_export` (hard-asserts V5).
- [x] `tests/office_ai`: `assistantControllerSendsAndStreams` over the mock
      SSE server (no Widgets).
- [x] The three Widgets apps still build and pass behind `QQO_WIDGETS_APPS=ON`.
- [x] **Verified 2026-09-17 on the live QindaQt session (desktop host):**
      QindaNote from the build tree exports
      `/org/qindaqt/QindaOffice/QindaNote/Menu/1` on the session bus with
      all 8 menus (98 items, radio states correct); `busctl --user call
      org.qindaqt.QindaNote <path> com.canonical.dbusmenu Event isvu -- <id>
      clicked s "" 0` toggles Show Navigator (toggle-state 1→0), New Page
      enables Move Page Up, and Quit on a pristine window exits the process
      (V5 fixed end to end). The desktop reports `appearance.theme =
      qinda-dusk`; `DesktopAppearance` publishes it (log line
      "QindaQt tokens applied").
- [ ] Manual, needs a tablet at the desk: pen with pressure and tilt, palm
      ignored, barrel button erases; paper white under the dark theme
      (offscreen: `NoteInputTest::pageIsPaperUnderTheDarkPreset`).

Fixtures: `tests/qml_fixtures/qindanote_{1280,520}.txt` are structural
dumps (named items and visibility, no text or geometry);
`QQO_UPDATE_FIXTURES=1 ctest -R tst_note_ui` rewrites them after an
intentional chrome change.

### M21 the next tier, and the suite's launcher

Automated by `tst_calc_rules`, `tst_calc_rules_ui`, `tst_write_review`,
`tst_show_design`, `tst_note_blocks`, `tst_launcher` and the pristine-window
cases now in all four app suites. Rationale in D-018b (open reuse), D-019
(Calc rules), D-020 (Write document features), D-021 (Show design layer),
D-022 (Note blocks) and D-023 (the launcher).

**Opening.** A freshly created window of every app is pristine, so File ▸
Open replaces its blank document instead of opening beside it; the window
the Open came FROM is preferred; a window that has been typed into is never
displaced.

**QindaCalc.** A blank cell satisfies no comparison and an empty input is
never refused. Two conditional formats compose field by field. A refused
value emits `inputRejected` rather than vanishing. A filtered row leaves
the grid entirely (the row below moves up into its place) and the header
row is never hidden. Comments survive undo AND the recovery payload. All
four rule kinds follow an inserted row.

**QindaWrite.** Footnote markers number by document order and renumber when
one is inserted in the middle; a note prints on its marker's page; an
orphaned note is pruned. The contents lists headings with the page numbers
the view paints, never lists itself, and Update replaces the table in
place. A tracked insertion is rejectable and a tracked deletion is
acceptable, exactly inverse. The ruler's markers describe the cursor's
paragraph. Enter after a heading starts body text, and a Heading 1 at the
very start does not push a blank page ahead of itself.

**QindaShow.** A master really paints the background and supplies defaults
only to runs that never chose. A half-played animation draws something that
is neither the background nor the final fill. Snapping takes a candidate
inside the threshold and nothing outside it, and does nothing when off. A
group survives the fodp round trip. A multi-shape gesture is one undo step.

**QindaNote.** Three kinds of block stack without overlapping, each as tall
as its kind needs. A checklist item's text and tick reach the envelope. An
image block carries its bytes, not a path.

**Launcher.** Four distinct apps with distinct binaries and desktop ids;
every suffix routes to the app that opens it and a suffix-less path to
QindaNote; recents merge the four lists, skip files that are gone, and
survive a `recent.json` that is not JSON without rewriting it; each card
carries an accessible name and description.

### M21 packaging gate (Gentoo)

The ebuild is the only supported install path, and it must build with no
network access at all — Portage's default `FEATURES` include
`network-sandbox`. Verify before tagging a snapshot:

- [ ] `tools/make-dist.sh <version> <distdir>` exits non-zero on a dirty
      tree. A tarball that matches no commit is a tarball nobody can
      reproduce.
- [ ] The tarball contains `third_party/QXlsx/QXlsx/CMakeLists.txt`. The
      submodule must be VENDORED, not referenced: `src_unpack` cannot fetch
      it under `network-sandbox`.
- [ ] `ebuild <ebuild> clean unpack` leaves the tree at `${WORKDIR}/${P}`
      and its `.dist-commit` names the commit the archive was cut from.
- [ ] `emerge -1 gui-apps/qindaoffice` runs with **no** `MAKEOPTS` or `-j`
      override; Portage's configured job and load limits are the limits.
- [ ] After merge, all five binaries exist (`qindawrite`, `qindacalc`,
      `qindashow`, `qindanote`, `qindaoffice`), and the five desktop files
      and the hicolor SVGs are installed.
- [ ] `packaging/gentoo/gui-apps/qindaoffice/` and the `qindaqt` overlay
      hold the SAME ebuild. The in-repo copy is the source; a drift means
      the overlay is packaging something the tree does not describe.
- [ ] The install image contains **no** `.a`, `.so*`, `.h` or `.cmake`
      files (D-025). Check against an eclass-like configure, not the dev
      preset — `cmake.eclass` forces `BUILD_SHARED_LIBS=ON`, so a build
      that is static locally can still ship a shared library under
      Portage:

      ```
      cmake -S . -B /tmp/ic -G Ninja -DCMAKE_BUILD_TYPE=Release \
            -DBUILD_TESTING=OFF -DBUILD_SHARED_LIBS=ON \
            -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBDIR=lib64
      cmake --build /tmp/ic && DESTDIR=/tmp/img cmake --install /tmp/ic
      find /tmp/img \( -name '*.a' -o -name '*.so*' -o -name '*.h' \
                     -o -name '*.cmake' \) | wc -l     # must be 0
      ```
- [ ] `ldd` on the installed `qindacalc` names no `libQXlsxQt6`: the
      vendored copy must be linked in, not planted in `/usr/lib64`.
- [ ] Two machines cutting the SAME commit produce byte-identical
      archives. The Manifest pins one hash and `pkg_nofetch` tells the
      operator to run `make-dist.sh`, so a non-reproducible tarball means
      the second machine's own archive is rejected as a Manifest
      mismatch:

      ```
      sha512sum <distdir>/qindaoffice-<pvr>.tar.xz          # on each host
      grep SHA512 .../gui-apps/qindaoffice/Manifest
      ```

      A plain `tar -cJf` does NOT satisfy this — readdir order, the
      creation times of `.dist-commit` and the staging directories, the
      embedded uid/gid, and multi-threaded xz all vary per machine.

### M21 manual checklist (live desktop)

- [ ] `gtk-launch org.qindaqt.QindaOffice` opens the launcher with four
      mascots; clicking a card starts that app, and closing the launcher
      leaves it running.
- [ ] QindaCalc: colour a range by rule, put a list validation on a column
      and try to type something else, filter a header row, hover a
      commented cell.
- [ ] QindaWrite: insert two footnotes and check the numbers on the page
      and in the PDF; build a contents list and re-paginate; record a few
      changes and accept half of them; drag the ruler's indent markers.
- [ ] QindaShow: give the deck a master, animate a bullet and play it,
      drag a shape near the slide centre and watch the guide, group two
      shapes and move them.
- [ ] QindaNote: add a checklist and an image, then print — the page prints
      what the screen showed, in the same places.

### M20 office-suite completeness

Automated by `tst_preferences`, `tst_calc_structure`, `tst_calc_ui`,
`tst_write_ui`, `tst_write_typography`, `tst_show_ui` and `tst_qindanote`. Rationale in D-014
(settings, status bar, dead entries), D-015 (QindaCalc structure), D-016
(QindaShow canvas and arrange), D-017 (QindaNote structure and layout) and
D-018 (QindaWrite typography).

**Shell.** Settings ▸ Preferences… is enabled and opens a dialog whose OK
writes through and whose Cancel does not; the `Preferences` store bounds
what it reads back and survives a reopen. Every window has a status bar from
construction with a PERMANENT right-hand field a transient `showMessage()`
cannot displace. View ▸ Show Toolbars / Show Status Bar apply and persist.
The File menu ends with Quit however many app entries were inserted.
Auto-save is off by default and, when on, skips (with a status message)
rather than putting a dialog on screen for a document with no path or a file
changed on disk.

**calc_engine.** Inserting rows moves cells AND rewrites every formula that
points at them — including cross-sheet ones that name the edited sheet — and
a straddling range grows with the insert; deleting turns a reference into
the gap into `#REF!` while a straddling range shrinks; styles on EMPTY
cells, explicit geometry, merges, named ranges and chart anchors all follow.
Renaming a sheet requalifies every reference to it; deleting one breaks only
its own references and leaves the rest working after the index rebuild; the
last sheet cannot be deleted. Sort moves rows with their formulas (relative
references shift by the row delta), keeps the header row and sinks blanks in
both directions. `recalcAll()` refreshes cells off the diagonal (it used to
read the packed key transposed and skip them).

**QindaCalc.** The grid starts on A1, not on a default-constructed
`{-1,-1}`; the status field reads the address, Sum, Average and Count of the
selection. Delete clears the selection in one undo step. A header click
selects the whole row or column bounded by the used range. Insert/Delete
Rows are one undo step each and the dependents re-evaluate. Sort Ascending
keeps a text header on top. AutoSum totals the contiguous run above the
cursor. Merge works from the selection and Unmerge from any cell the merge
covers. A sheet rename keeps cross-sheet formulas working. With a pane
frozen, row 1 stays visible after scrolling to the bottom and still
hit-tests as row 1 — painting and clicking walk the same band lists.

**QindaWrite.** The font-size combo is never blank. Superscript reaches the
selection's char format; line spacing writes `ProportionalHeight` and the
menu's check mark re-reads it from the document. The word count follows the
document and narrows to the selection, and appears in the status field.
Insert Date puts text in and Insert Horizontal Rule leaves a block carrying
`BlockTrailingHorizontalRulerWidth` (so it survives the HTML round trip).

**QindaShow.** The canvas paints a white page (an empty slide used to render
as a flat dark-grey view). Align Centre with one shape selected centres it
on the SLIDE and is one undo step. Bring to Front is one command whatever
the distance. Move Slide Up reorders the deck and follows the selection.
A deck-wide Replace is one undo step however many slides it touched.

**QindaNote.** A fresh window opens on a real, writable page and says so in
the status field. The page view no longer forces the window tall — a 900x500
window stays 900x500. Deleting a page removes its file as well as its index
entry. Move Page reorders within the section and refuses past either end.

### M19 the rest of the standard commands

Automated by `tst_calc_ui`, `tst_show_ui` and `tst_qindanote`. Print,
Print Preview, View ▸ Zoom and Edit ▸ Find/Replace were created disabled by
`createStandardActions()` and wired only in QindaWrite, so in the other three
apps they were menu entries the app did not implement.

- QindaShow prints through the same pure `renderSlide` the PDF export uses;
  QindaNote through `note_page_render.cpp`, a page renderer with no widget or
  palette in it, covering the whole notebook (pages never opened are read
  from disk first); QindaCalc paginates its used range by rows, never
  splitting a row across pages.
- Zoom works in all four and is presentation state only — it never touches
  stored column widths, row heights or the slide model, so it cannot dirty a
  document. QindaCalc's grid geometry and hit-testing both go through
  `colWidthPx()`/`rowHeightPx()`, which is what keeps painting and clicking
  agreeing at any zoom.
- QindaCalc's find bar gained Replace and Replace All. Replace edits the
  cell INPUT, never the formatted display text, and a whole Replace All
  sweep is ONE undo step however many cells it touched.
- QindaShow's find searches slide titles, shape text and speaker notes and
  selects the matching slide. QindaNote's searches page titles and typed
  text blocks, reading pages that were never opened first — a search that
  skipped them would report "not found" for text that is really there.

### M18 toolbar reachability

Automated by `tst_calc_ui` and `tst_write_ui`. Rationale in D-013: a command
behind an extension chevron is a command the user never sees.

- Squeezing the window to a third of its width grows the format strip a row
  instead of dropping commands; every strip command still has a visible
  button inside the strip (QindaCalc: 8 commands; QindaWrite: 16+).
- Every strip command carries a non-empty objectName.
- The cursor outline is painted on the cursor cell, not one header offset
  down and to the right of it.

### M20 manual checklist (live desktop)

- [ ] Settings ▸ Preferences…: set a document font and a default zoom; a
      newly opened window of the same app uses both. Turn off Show Toolbars
      and open a second window — its toolbars are off too.
- [ ] Turn auto-save on at 1 minute, edit a saved document and wait: the
      status bar reports the auto-save and the window title loses its dirty
      mark, with no dialog at any point.
- [ ] QindaCalc: right-click the grid and the sheet tab; drag a column
      boundary and double-click it; freeze at B2 and scroll — the first row
      and column stay put; select a numeric block and read Sum/Average/Count.
- [ ] QindaShow: the slide is a white page centred in the canvas at any
      window size, and the current slide's thumbnail shows the slide (not a
      blue rectangle).
- [ ] QindaNote: shrink the window to half the screen height — the page
      scrolls instead of the window refusing to shrink.
- [ ] Panel global menu: activate the new commands by objectName (Insert
      Rows, Sort Ascending, Bring to Front, New Section, Word Count).

### M16 manual checklist (live desktop)

- [ ] `Ctrl+S` saves in each of the four apps; `Ctrl+W` closes the window
      and `Ctrl+Q` closes the current window only.
- [ ] Panel global menu: activate *New from Template*, *Export PDF*,
      *Bring forward* and the AI inline actions from the panel — each
      resolves by objectName instead of being inert.
- [ ] Launcher and task switcher show the suite icons (the hicolor SVGs are
      installed by `make install` / the ebuild) — four mascots, one family.
- [ ] QindaCalc: type a name into the Name Box with a range selected — it
      defines the name; typing it again jumps back to that range; Ctrl+Z
      removes the definition.
- [ ] QindaNote: open a multi-page notebook, view one page, Ctrl+S, reopen —
      the pages you never opened still have their ink.
- [ ] Formatting strips show ICONS, not words: the suite's own
      hicolor/scalable/actions set resolves under the QindaQt icon theme
      (which inherits hicolor and carries none of the format family).
- [ ] Narrow any app window until the strip wraps — no "»" chevron appears
      and no command disappears.
- [ ] QindaCalc with a chart open: type into cells — the chart re-renders
      in place; its window does not disappear, move or jump to the front.

## M92b equation app gates (D-107)

`tst_write_equations` and `tst_show_equations` instantiate the real windows
and shared equation dialog. They cover draft cancellation, one-step document
undo/redo, all 23 templates, native import/edit/save/reopen, unknown OMML,
keyboard slot navigation, conversion history, adjacent equations and typed text,
and exact double-click dispatch when a graphic immediately follows an equation,
including ordinary text immediately before an equation,
with the mouse event placed in each object's exact painted hit area,
graphic replacement by equation through DOCX save/reopen,
math baseline metrics, cloned
stories, DOCX/PPTX schemas, shape clipboard/FODP, and PDF output. Editor and
page grabs at 1280 and 520 px must be inspected. Show's compact canvas must
retain at least 300 logical pixels of width and show glyph ink in addition to
fraction rules. Math tests also construct layouts on a worker thread, then
paint them on the GUI thread after the worker exits, and verify enlarged glyphs.
`tst_docx_import_layout` reuses the 80-row mixed-section native save/reopen
case with a 30-second timeout; it caught repeated whole-table layout after
the equation adapter installed its layout early. Import now suspends layout
through the final Word metric/list passes and restores caller policy.
Existing app menu-export, ribbon/squeeze and structural-fixture tests remain required.

Qualification on qinda, 2026-10-10, Qt 6.11.1 and frozen QindaTK
`e6837dc5` (build-tree package, no installation): **73/73 CTest targets,
714 Qt checks passed, 0 failed, 2 skipped**, 1195.03 seconds. This covers
every public DOCX, equation-library, Write, Show and slide-model target plus
the bounded import gate. The skips are the two optional owner-document
render/page-count probes in `tst_write_docx`; no private corpus was opened.
The import gate completed in 1.61 seconds. `tst_show_layouts_ui` passed but
logged twelve menu-reset warnings (Review/AI/Settings/Help, three scene
resets); the normal UI and menu-export targets logged none.

That broad pass preceded the final assembled-glyph winding-fill and visible
error-message refinements. The new bracket regression demonstrably failed
before the fix and passed afterward: every image row through each tall square
bracket now has ink. The four library and both app equation targets, plus
both UI/fixture/squeeze and menu-export targets, were relinked and rerun for
those final refinements: **10/10 CTest, 206 Qt checks passed, 0 failed or
skipped**, 312.87 seconds, with no QML warnings. A subsequent test-only
addition covers the DrawingML-styled 28-point plus that the old renderer
lost at 2×; the full math-layout target passed **9 Qt checks**, including
explicit ink checks at DPR 1, 2 and 3. No app or renderer source changed
after the ten-target pass.

Reviewed: math sample sheets at 1×/2×, the styled PowerPoint expression at
1×/2×/3×, and both apps' equation editors and document pages at 1280/520.
The final ten sheet/app captures are byte-identical to the inspected images.
Evidence is on qinda under
`/mnt/archive/qindaoffice-validation-20261010/m92b/resume/`:
`ctest.log` (broad), `final-ctest.log`, `powerpoint-dpi-ctest.log`, and
`final-grabs/`. Synthetic DOCX/PPTX checks used the ECMA Transitional
schemas through `QQO_OOXML_SCHEMA_DIR` and `xmllint`; generated PDFs were
rendered and their ink checked.

Manual checks remain: real Word/PowerPoint open/edit/save, desktop panel
activation, print dialogs, dark/light themes, and non-Latin input methods.
Never launch into the owner's live desktop without permission.

## D-114 Google Drive gates

Headless, on qinda through `qq-build` (offscreen, software Quick, a fake
Drive server on 127.0.0.1, in-memory keyring; no real Google request):

- `tst_cloud_client`, `tst_cloud_session`, `tst_cloud_cache` (office_cloud),
  `tst_drive_flow` (the real `DocumentHost`), `tst_drive_dialog_ui`
  (`DriveDialog.qml` in the real `OfficeWindow`, open / save / download in
  progress / four notices, at 1280 and 520 px; `QQO_GRAB_DIR` saves
  `drive_*.png`). Details in [drive.md](drive.md#gates).
- Full suite: 365 tests, 364 passed. The one failure,
  `tst_imported_password_backend` (`nativeAliasOwnerMismatchRefusesAccess`,
  office_mail's native secret-service bridge), does not touch Drive code.
- The structural fixtures hold no action ids, so they needed no change; the
  ribbon gate (every menu command reachable from the ribbon, 520 px squeeze)
  passes with the new *Google Drive* group in every app's File tab and with
  the two commands menu-only in QindaMail.
- Grabs were read with the image viewer: both dialogs at both widths, the
  download progress bar with Cancel, and the no-account, sign-in, consent and
  offline notices; the 520 px search field wraps to its own row and nothing
  clips.

Manual live checklist: [drive.md](drive.md#gates) (eight steps, real account).

## M101 statistics gates (D-117)

Headless, on qinda: `cmake --build --preset dev … -- -j24 -l24` (the configured
`MAKEOPTS`), offscreen, software Quick,
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`. There is no Excel
here, so the references are Microsoft's printed examples, hand-worked values,
exact arithmetic and LibreOffice 25.2; no live session was touched.

- `tst_calc_functions`: `functions_m101.tsv`, 587 expressions evaluated by
  LibreOffice 25.2 through `tools/lo_oracle.py` (the 64 new functions bar
  `BINOM.DIST.RANGE` and `FORECAST.ETS*`, which LibreOffice cannot answer;
  edge and error rows included), all agree at 1e-9 relative. The rows where
  LibreOffice departs from Microsoft's help are left out and asserted by hand
  (listed in the fixture header).
- `tst_calc_stats` (10 cases): Microsoft's printed example for every
  distribution and test; `BINOM.DIST.RANGE` (documentation values and the
  identities with `BINOM.DIST`); the legacy names' own rules; degenerate
  arguments; the tests' error rules; inverses 1e-9 deep in the tails put back
  through their distribution; degrees of freedom to 10^10 against 60-digit
  Decimal references (T, chi-square, gamma, beta, binomial range); `MODE.MULT`
  and the population deviations; lifting and spilling in a workbook; the
  formula bar's argument names.
- `tst_calc_regression` (9 cases): Microsoft's LINEST example (all 25 printed
  numbers), the five-point regression worked by hand, no intercept, collinear
  and constant columns, LOGEST and GROWTH (months 11 to 16, then 17 and 18),
  every shape and error, spills in the sheet and the legacy first element.
- `tst_calc_forecast` (10 cases): exact series continued exactly (line, line
  plus a repeating pattern, 36 months), season detection (4, 7, 12, 2, none),
  timelines (unsorted, weekly, half steps, monthly / quarterly / yearly
  dates, month ends), gaps and data completion, the seven aggregations, the
  statistics against their definitions computed independently, the interval
  formula, every documented error, spilled targets. Checked against
  LibreOffice 25.2: 43, 42, 52 (seasonal) and 27, 31 (line) agree.
- `tst_calc_io_stats` (4 cases): every `_xlfn.` name loads, evaluates and is
  written back with its prefix; the older names without; a typed
  `=TDIST(…)` stays plain and `=T.DIST.2T(…)` gets `_xlfn.`; a spilled
  `TREND` and a `LINEST` block saved as dynamic arrays and reopened; the
  `FORECAST.ETS` family; every package valid against ECMA-376.
- Outside the suite (not committed): 508 random arguments across the
  distribution families compared with LibreOffice: one difference
  (`F.DIST(5.2005,400,3,FALSE)`, which LibreOffice answers `#NUM!`); 28000
  random quantile problems (df to 2e6, shapes to 5e3, probabilities from 1e-300
  to 1 - 1e-16) put back through their distribution: none inaccurate; of
  400000 lower-tail problems every one that returned no value is a quantile
  below 1e-290, beyond double range; season detection over 40 synthetic
  series per case: every period of 3 to 24 found in noise-free series of
  three cycles or more, 92 to 98 % at five cycles with noise at 30 % of the
  amplitude, and 5 to 6 % false positives on white noise, random walks and
  trend plus noise.
- Whole calc suite, `ctest --preset dev -R tst_calc -j24`: **79 of 79 targets
  passed** (72 s), engine, calc_io with the schema gate, and every
  `qindacalc` UI, ribbon-squeeze, menu-export and completion test. An earlier
  run at the same functions had `tst_calc_recalc`'s 3000-formula timing test
  at 4.5 s against its 3 s budget while 24 jobs and other lanes' builds shared
  the machine (load average 24); it passes alone in 1.6 to 2.8 s and in the
  final run.
- Other users of the calc libraries (`tst_pptx_charts`, `tst_pptx_chart_combo`,
  `tst_plan_output*`, `tst_books_io_reports`, `tst_books_io_export`, and the
  QindaBase and QindaWrite executables): 6 of 6 tests passed, both executables
  link.
- Not applicable: no UI changed, so no grabs and no fixture regeneration;
  the ribbon, menu-export and completion UI gates ran in the suite unchanged.

Limit: `FORECAST.ETS` numbers on noisy data are the engine's own, exact only
where the series is fitted exactly (docs/qindacalc.md, "M101 statistics").

## M102 gates (D-118)

Headless on qinda, in the `feat/xl-lambda` worktree, offscreen with software
Quick; every build used the configured `-j24 -l24`. No software was
installed and no app was launched into a live session. The ECMA-376 schema
gate was active (`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`).

- **Engine, hand-worked from Microsoft's documentation:** `tst_calc_lambda`
  (19 cases: parse and print round trips, immediate and curried application,
  `#CALC!` for an uncalled LAMBDA, optional parameters and ISOMITTED, LET
  closures, arity errors, every helper and its errors, eta-reduced names,
  defined-name LAMBDAs with recursion, the recursion limit — also in a thread
  with a 6 MB stack for three body shapes —, dependencies when a named
  LAMBDA's cells or definition change, structural edits through bodies and
  names, spills that resize, completion), `tst_calc_refops` (12: union as a
  multi-area reference, AREAS and INDEX's area number, every function that
  takes a union checked against the same cells as one range and the three
  that read one rectangle refused, intersection incl. names and unions, the
  trim operators and TRIMRANGE on references and arrays, trimmed ranges that
  follow their data, fills), `tst_calc_text_m102` (14: TEXTSPLIT, REGEX*,
  ARRAYTOTEXT, VALUETOTEXT, ENCODEURL, the byte functions without and with a
  Japanese, Korean and Chinese locale, ASC / JIS / DBCS, BAHTTEXT),
  `tst_calc_info_m102` (13: every CELL type and format code, INFO, EUROCONVERT,
  FILTERXML over axes, predicates, functions, namespaces, refusals and depth
  limits), `tst_calc_groupby` (13: every GROUPBY and PIVOTBY argument,
  PERCENTOF and relative_to, spills following the data).
- **LibreOffice oracle:** `functions_m102.tsv`, 89 rows from LibreOffice
  25.2.7 (`tools/lo_oracle.py exprs_m102.txt functions_m102.tsv`) for the byte
  functions, ASC / JIS, BAHTTEXT, ENCODEURL, EUROCONVERT, FILTERXML, AREAS and
  CELL / INFO, run by `tst_calc_functions`. The rows where LibreOffice departs
  from Excel's documentation (BAHTTEXT 101, the `.` and `~` of ENCODEURL, a
  space in ASC / JIS, EUROCONVERT's triangulation digits and its `#NUM!`,
  FILTERXML finding nothing, CELL("format") of General, INFO("system")) are
  hand-worked in the tests instead and named in the fixture's header.
- **calc_io:** `tst_calc_io_lambda` (6): the spelling table in both directions
  for every new function, `_xlpm.` parameters and `[_xlpm.y]`, the trim
  calls, then a hand-built Excel package (a named LAMBDA with a `comment`,
  LAMBDA applied, LET with a LAMBDA, MAP as an array formula, REDUCE, BYROW,
  an optional parameter, a trimmed range) read, evaluated, saved schema-valid,
  its `<f>` and `definedName` text asserted exactly as Excel writes it, and
  read back equal; a named LAMBDA redefined and recalculated.
- **Real window:** `tst_calc_lambda_ui` through `CalcWindow.qml` at 1280 and
  520 px: MAP, a named LAMBDA with and without its optional argument, an
  uncalled LAMBDA, GROUPBY and TEXTSPLIT typed into the formula bar and
  spilled, undo and redo, Save then `CELL("filename")` and `INFO("directory")`,
  Open reading the Excel-spelled file back to the same formulas, and the
  formula bar's completion of LAMBDA and of a name holding one. Grabs were
  read with the image viewer (spills, `#CALC!`, the `#N/A` pad, the completion
  row with its parameters; nothing clips at 520 px) and are in the validation
  gallery as `M102-lambda-formulas-{1280,520}.png` and
  `M102-lambda-completion-1280.png`.
- **A fixture that changed:** `kept_fixtures.h` used the space intersection
  operator as its example of a formula the engine cannot parse; it parses now
  (D-118), so the fixture uses an external-workbook index (`[1]Sheet1!`),
  which the lexer still refuses on purpose.
- **Suite:** `ctest --preset dev -R tst_calc -j24`: 82 targets (33
  calc_engine, 28 calc_io, 21 QindaCalc windows — one of each new) passed
  **82/82 in 71 s**. An earlier run, while other builds were swapping the
  machine (load average 40+), failed only `tst_calc_io`'s 30-second
  large-sheet bound (108 s that time; 2.8 s alone, 5.3 s through ctest).
- **Public QXlsx corpus** (`tst_calc_io_corpus`, `QQO_XLSX_CORPUS` naming the
  482 vendored workbooks, `data03.xlsx` left out as in D-078): **482/482**
  read, written and re-read in 144 s with zero changed cells or formula
  texts, zero lost charts (271) or pictures (48), print settings (47 sheets)
  or rules, zero schema-invalid outputs — the same figures as M90's gate; the
  corpus holds only 25 formulas, so it proves the lexer's new space operator
  and the formula transforms disturb nothing, not that they are right (the
  tests above do that). One earlier run of it, started while the machine was
  swapping, ended in a fatal-signal stack trace; two reruns of the same
  binary passed and nothing in the code path was found to explain it.
Limits that stay: the trim operators on whole rows and function results,
WEBSERVICE, XPath variables / `id()` / namespace axes, and the stored spelling
of the trim operators (`_xlfn._TRO_*`), which is the engine's own convention
and round-trips with itself.

## M104 gates (D-121)

Excel's Formulas tab in QindaCalc. Headless on qinda, in the `feat/xl-formulas`
worktree, offscreen with software Quick; every build used the configured
`-j24 -l24` and every test the schema gate
(`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`). No software was
installed and no app was launched into a live session. No Microsoft Excel (D-120):
the evidence is hand-worked expectations, hand-built Excel-shaped packages and
the engine's own evaluator.

```
cmake --build --preset dev --target <the tst_calc targets> -- -j24 -l24
ctest --preset dev -R 'tst_calc' -j24 --output-on-failure
```

- **Engine** (`tests/calc_engine`, hand-worked expectations): `tst_calc_catalogue`
  (5: every registered function has a catalogue line and no line describes a
  function that is not registered; each entry complete, in one of Excel's
  categories and in exactly one; the category of sample functions as Excel files
  them; the arguments parsed from the signature lines with their optional and
  repeating groups and the names of the ones a longer call adds; the search
  ranking names before descriptions); `tst_calc_evalsteps` (7: a corpus of about
  forty formulas — arithmetic, comparison, text, lookups, LET, LAMBDA and named
  LAMBDAs, MAP, arrays, errors, Legacy intersection — stepped to the end with the
  last step equal to the cell's value; the underlined part and worked-out parts
  becoming values; IF working out only the branch it returns; LET's names and a
  LAMBDA as one part; Step In and Step Out through reference cells; values shown
  the way Excel shows them); `tst_calc_calcmodes` (9: manual mode leaves the
  dependents of an edit stale until Calculate Now; Calculate Sheet works out only
  the active sheet; going back to automatic calculates what is stale; Automatic
  Except for Data Tables leaves the tables to Calculate Now; with iteration off a
  cycle is an error and is listed; a self-referencing interest calculation
  converges to the hand-worked value; a cell stops at Maximum Change; a counter
  steps by the iteration count; precision as displayed on fixed, percent and date
  formats); `tst_calc_audit` (5: precedents through ranges, names and other
  sheets; dependents; tracing one level further each time with the depth queries;
  red arrows and Trace Error's chain; the ignored errors and watches moving with
  inserted rows); `tst_calc_errorrules` (7: error values and their messages;
  number stored as text and two-digit years; the formula that differs from both
  neighbours; the range that stops short of numbers beside it; unlocked formulas
  and references to empty cells; the table rules; Ignore Error and the rules
  switched off); `tst_calc_names` (6: Excel's rules for a name; New / Edit with a
  rename following into formulas and other names, and Delete; scopes, LAMBDAs and
  plain names; names with errors and relative references from the active cell;
  Create from Selection on every side; the name box's lookup).
- **calc_io** (`tst_calc_io_formulas`, 5, each package schema-valid): `<calcPr>`
  read from a hand-built Excel package (calcMode, iterate, iterateCount,
  iterateDelta, fullPrecision, calcOnSave, and the attributes it does not model
  kept), written back and read equal; a circular workbook that opens settled when
  iteration is on; `showFormulas`, `<ignoredErrors>` (every attribute, a
  multi-area `sqref`) and `<cellWatches>` round trip with every element in the
  schema's place; defined names with `comment` round trip.
- **Real window** (`tst_calc_formulas_{library,names,audit,errors,calc}_ui`,
  24 cases): the tab between Page Layout and Data with every
  one of the 505 function commands on the ribbon and none on the panel, the
  shortcuts (Shift+F3, Ctrl+F3, F3, Ctrl+Shift+F3, Ctrl+`, F9, Shift+F9, Find Next
  moved to Shift+F4); Insert Function (search, categories, the list, the recent
  list) into Function Arguments (fields, values, result, one undo step, a call
  that does not parse refused); an existing call found by the caret and reopened;
  a reference picked from the grid on the formula's sheet and on another, Cancel
  keeping the field; the category drop-downs, the panel's Function Library
  entries and AutoSum's variants; Name Manager (New, Edit, Delete, Filter,
  Refers-to, each one undo step, Excel's refusals shown in the dialog), a
  LAMBDA name with its comment and a sheet scope carried by the recovery payload,
  Create from Selection, Paste Names, Paste List, a name's reference picked from
  the grid; trace arrows level by level (pixels of the arrow colour), Remove
  Arrows, red error arrows, the worksheet icon for another sheet, arrows dropped
  when their cell is edited or moved; Show Formulas (with undo) and the green
  indicators (pixels) with background checking switched off; Error Checking's
  walk with Help, each rule's fix as one undo step, Ignore Error, Previous / Next,
  Show Calculation Steps and Edit in Formula Bar; Evaluate Formula through its
  dialog with Step In and Step Out; the Watch Window (a window of its own,
  following recalculation, Add / Delete Watch, hidden and shown again); Manual
  mode with "Calculate" in the status bar, F9 and Shift+F9 by key, Formula Options
  (iteration, precision as displayed with its warning, Excel's refusal of a bad
  count, Reset Ignored Errors); the circular-reference warning once per session
  and the menu of cells; the recovery payload carrying the settings, Show
  Formulas, the ignored errors and the watches.
- **Panel export** (`tst_calc_menu_export`): the tree with "Formulas" between
  Page Layout and Data passes the desktop's validator (ids unique tree-wide, at
  most 1,024 items, asserted), and every exported id resolves.
- **Ribbon gate** (`tst_calc_ui::ribbonReachesEveryCommandAndSqueezes`) at 1280
  and 520 px with the new tab, and `theTabAtBothWidthsKeepsEveryCommandInsideTheRibbon`:
  every item of the tab visible and inside the ribbon at both widths.
- **Fixtures:** `tests/qml_fixtures/qindacalc_{1280,520}.txt` regenerated with
  `QQO_UPDATE_FIXTURES=1` after the diff was reviewed: two lines each, the `fx`
  button (`Button#insertFunctionButton`) at the head of the formula bar and the
  Formulas tab's button (`QQuickTabButton#ribbonTab_formulas`); the tab's own
  items are not in the fixtures.
- **Grabs** looked at with the image viewer and published to the validation
  gallery (`M104-*.png`): the Formulas tab at 1280 and 520, Insert Function and
  Function Arguments at both widths, the pick bar, Name Manager at both widths,
  Create from Selection, Paste Names, trace arrows (one level, three
  levels, an error arrow), Show Formulas, Error Checking, Evaluate Formula, the
  Watch Window, the manual-mode status bar and Formula Options.
- **Suite:** `ctest --preset dev -R 'tst_calc|tst_dialog_reopen_lint' -j24`:
  **102/102 passed in 98 s** — 101 `tst_calc` targets, twelve of them new in this
  lane (six calc_engine, one calc_io, five QindaCalc windows), and the dialog
  reopen lint (D-113) over the new dialogs. The QindaCalc window tests ran
  against the installed QindaTK r18 (`/usr`).
- **Load:** the machine was shared with the other Excel-parity lanes (load average
  25 to 40); a test that fails on a wall-clock bound under that load is run
  alone before it is counted.

Limits that stay: R1C1 reference style (the workbook's `refMode` is kept as
read), Apply Names, Excel's smart tag beside an error cell (the Error Checking
dialog stands in), Excel's per-argument help text (the function's description is
shown), Evaluate Formula stepping into a LAMBDA's body, Show Formulas widening the
columns or printing, and precision as displayed on General, scientific, time and
fraction formats; Error Checking's inconsistent-formula rule needs formulas on both
sides of the cell.

## M105 chart gates (D-122)

Headless on qinda (offscreen, software Quick, `QQO_OOXML_SCHEMA_DIR` for the
ECMA gate, headless LibreOffice for the re-open and PDF gate); nothing is
launched into the owner's desktop and no Microsoft Office check is asked for.

- `tests/office_chart` — `tst_chart_kinds` and `tst_chart_doc`: every kind of
  the catalogue (49) is generated, validated against `dml-chart.xsd`, read back as
  itself and painted non-blank; every edit operation (Add Chart Element,
  axes, series and point formatting, Change Chart Type incl. combos and the
  secondary axis, Select Data, Quick Layout, Change Colors, Chart Styles) leaves a
  schema-valid part and is refused where Excel refuses it (a trendline on a stacked
  series, a label position the kind does not allow, a stock chart without three or
  four series).
- `tests/calc_io` — `tst_calc_io_xlcharts` (11 hand-built Excel-shaped charts:
  combo with secondary axis, doughnut, scatter with trendline and custom error
  bars, bubbles, filled radar, open-high-low-close stock, 3-D column, contour,
  bar of pie, areas on a date axis, labelled lines): read; saved untouched, every
  chart part, style and colour part, anchor and relationship comes back byte for
  byte; a row insertion rewrites only references; a changed cell refreshes only
  the caches that show it; an edited chart is a patched copy; a new chart is
  written as Excel writes one; Move Chart onto a chart sheet and back; chart
  sheets are editable; every saved package validates and every relationship
  resolves; LibreOffice re-opens and renders the charts to PDF.
  `tst_calc_io_charts` and `tst_calc_io_chartsheets` (the earlier chart gates)
  are unchanged and green.
- QindaShow and QindaWrite read and paint through the same library:
  `tst_pptx_charts`, `tst_pptx_chart_combo`, `tst_pptx_read`, `tst_pptx_write`,
  `tst_docx_graphics`, `tst_show_chart_notes`, `tst_write_graphics` unchanged and
  green.
- `tests/qindacalc` — `tst_calc_charts_ui` (real window; 7 functions, 8 cases): Insert ▸ Chart through
  its dialog at 1280 and 520 px (kind picked with the mouse, headers guessed,
  preview, OK, undo and redo, live data); all 52 kinds (49 and Excel's three
  combo presets) insert, paint and validate; Select Data (dialog, bad reference
  refused, hidden and empty cells, Switch Row/Column); Change Chart Type
  (dialog, Combo with a secondary axis); Add Chart Element, Quick Layout, Change
  Colors and Chart Styles are one undo step each and leave a valid part; Move
  Chart to a chart sheet and back with undo; the Format pane's changes.
  `tst_calc_charts_sheet` (7 functions, 11 cases): the chart paints over the cells and follows them;
  select, move, resize, Delete and Escape with the mouse and keyboard, one undo
  step each; a protected sheet keeps its charts; crash recovery keeps the tree
  as edited; the contextual tabs follow the selection at 1280 and 520 px; the
  Chart Tools menu stays under its budget; the gallery of every family.
  `tst_calc_ui` (ribbon gate: every menu command on the ribbon, icons known,
  every item of the new tabs drawn inside the strip at the test widths),
  `tst_calc_menu_export` (the validator accepts the tree, every exported id
  resolves) and the structural fixtures cover the new commands.
- Whole suite: `ctest --preset dev -R 'tst_calc' -j24` — 78 tests, all passed; with
  `tst_chart_kinds`, `tst_chart_doc` and the Show and Write chart suites listed above,
  87 of 87 (245 s on a loaded machine).
- Grabs read with the image viewer and published to the validation gallery as
  `M105-…png`: the Insert Chart dialog (both widths), Select Data, Change Chart
  Type, Move Chart, the Chart Design and Format tabs (1280 and 520), the Format
  pane, a chart sheet, a sheet with one chart of every family at 1280 and 520 px
  in the light and the dark theme.

Not covered, and said so: 3-D rendering (3-D kinds draw flat, a surface draws
as its contour), clicking an element inside a chart to select it, per-point
formatting in the UI, printing charts from QindaCalc's own print path, and the
ChartEx kinds (M110) and PivotChart creation (M112), whose parts only need to
survive a save byte for byte.

## M106 everyday editing gates (D-123)

Headless on qinda, in the `feat/xl-editing` worktree, offscreen with software
Quick; every build used the configured `-j24 -l24`. No software was installed
and no app was launched into a live session. The ECMA-376 schema gate was
active (`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`).

- **Engine:** `tst_calc_fill` (21 cases: every fill kind — numbers with a
  step and the least-squares line of two or more, Growth, dates by day /
  weekday / month / year and the unit read from the format, times, text with
  numbers, leading zeros, ordinals, day and month names with their case, custom
  lists, wrap-around, backwards fills —, Series maths for Linear / Growth /
  Date / AutoFill with Trend, Step and Stop, and the custom-list store),
  `tst_calc_cells` (11: partial-range shifts with Excel's reference rule —
  a range follows only when wholly inside the stripe, otherwise it is cut into
  pieces —, names, conditional formats, validation, merges, notes, links and
  tables carried, and every refusal in Excel's words before anything changes:
  merges of unequal size, part of a table or an array, nonblank cells off the
  sheet), `tst_calc_find_select` (11: all fifteen Go To Special kinds with
  their type and level options, rectangles for the multi-area selection, find
  options, `?` `*` `~` wildcards, Match case and entire cell, Look in
  Formulas / Values / Notes, find and replace by format, Replace All edits).
- **Clipboard:** `tst_calc_paste_ui` (10) and `tst_calc_clip_html_ui` (5):
  every Paste Special mode and operation, Skip blanks, Transpose and Paste
  Link; what a copy carries (notes, validation, conditional formats, widths,
  heights, merges, links); the HTML a copy puts on the clipboard, read back,
  and HTML hand-written in LibreOffice's and Excel's shapes (`<style>` rules,
  classes, conditional comments, `display:none` rows) and a browser's table;
  quoted tab-separated text.
- **Real window:** `tst_calc_fill_ui` (10: the fill handle dragged with
  synthetic mouse events in every direction, Ctrl at the drop, double-click to
  the end of the data, AutoFill Options, the Fill menu, Series, custom lists
  that outlive the window, and the Options buttons staying gone after an undo
  and another edit), `tst_calc_edit_ui` (9: Insert / Delete Cells,
  Insert Copied Cells, the selection dragged by its border to move, copy
  (Ctrl) and insert (Shift), Ctrl+click and Ctrl+drag areas, the name box and
  status bar over several areas, formatting and clearing every area in one
  step, Copy and Cut refusing, Add to Selection, Go To, Go To Special),
  `tst_calc_group_ui` (7: the Find and Replace dialog with Find All and
  Replace All, the six Clear commands, Ctrl and Shift clicks on the sheet tabs,
  typing / formatting / clearing / rows / fills across the group as one undo
  step each and a redo that stays on the sheet on show, the group saved and
  reloaded, a lone selected tab loading as no group, crash recovery) — each
  with undo. `tst_calc_ui` (14) keeps its find test (now the dialog, F3 and
  Replace All's single step), the ribbon gate at 1280 and 520 px (every menu
  command reachable, every item inside the strip) and the fixtures;
  `tst_calc_menu_export` (1) asserts the dialogs reach the panel, that the options
  of the ribbon dropdowns do not (the exported tree's item budget), that no id
  is exported twice and that the tree stays under 1024 items.
- **calc_io:** `tst_calc_io_view` (3) gained the group: `sheetView@tabSelected`
  written on exactly the selected sheets, schema-valid, read back equal; a lone
  selected tab written and read as it is.
- **Pixels:** `tst_calc_edit_grabs` takes the Paste gallery, Paste Special,
  AutoFill Options (button and menu), Series, Go To Special (dialog and result),
  Find All and grouped sheets at 1280 and 520 px in the dark and the light
  chrome. They were read with the image viewer (the gallery's labels with their
  `&`, the radio lists and checkboxes in both themes, the Find All columns,
  nothing clipped at 520 px, the Home tab on one row at 1280 px, the group marks
  on the tabs) and are in the validation gallery as
  `M106-<screen>-{dark,light}-{1280,520}.png`.
- **Fixtures:** `tests/qml_fixtures/qindacalc_{1280,520}.txt` were regenerated
  deliberately — the ribbon's Insert cells / Delete cells, Fill, Clear and
  Find & Select entries (replacing the Editing group's five direct buttons), the
  Paste split button's chevron, the floating Paste Options and AutoFill Options
  buttons, the sheet tabs' group marks and the shell's empty find-bar slot.
- **Deliberate changes to existing behaviour:** Delete now clears contents only
  (Excel's); Insert Rows / Delete Rows give up Ctrl+Shift+= and Ctrl+-, Zoom
  Out in QindaCalc is Ctrl+Shift+- and Find Next is F3 (see D-123); the find
  bar is gone from QindaCalc (the dialog replaced it, and the host's plain
  search with it).
- **The whole calc suite:** `ctest --preset dev -R tst_calc -j24` with the schema
  gate on: 104 of 104 passed (111 s). The three engine suites and `tst_calc_io_view`
  were also run alone; `tst_calc_edit_grabs` is the four-row data test whose
  assertions are that each screen is on screen.

## M106 pending Cut follow-up gates (D-135)

Headless on qinda, 2026-11-03, installed QindaTK and the unchanged system build
configuration. No live desktop window was launched.

- `tst_calc_paste_ui`: Cut preserves its source without an undo entry; Paste
  moves a formula and makes formulas on this and another worksheet follow;
  the clipboard move is single-use; Undo/Redo restores the whole move.
- A merge-splitting paste and Paste Special refuse without consuming Cut;
  Escape, a later source edit and replacement by an external clipboard cancel
  it. A cancelled snapshot cannot remove later source edits. Insert Cut Cells
  uses the chosen shift direction and rewrites dependent references in one step.
- `tst_calc_cells`: moving live DrawingML chart data rewrites the chart's source
  formulas and keeps its values live after subsequent edits.
- Grabs inspected: `cut-pending-sloom-{dark,light}-{1280,520}.png` under
  `/home/cabewse/scratch/qqo/xl/codex-followup`. The source outline stays visible
  after the cursor moves to the destination; the ribbon wraps at 520 pixels.
- Existing `tst_calc_ui`, `tst_calc_edit_ui`, `tst_calc_menu_export` and the
  clipboard suite pass. Structural fixtures are unchanged.

Cross-worksheet/workbook moves and grouped-sheet Cut remain open; refusals
preserve the source and the capability. No hardware or Microsoft Excel gate.

## M105 native chart printing follow-up gates (D-136)

Headless on qinda, 2026-11-03; schemas enabled with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`.

- `tst_calc_print_ui::chartsPrintAcrossPageBreaksAndOnChartSheets`: render a
  chart across two column bands and two row bands; compare against the same
  PDF without the chart, checking all four pages have chart pixels and that
  repeated title rows are identical. A chart sheet prints one page, Black and
  White is grayscale, and a subsequent cell edit changes its printed labels.
- Inspect `chart-print-page-{1,2,3,4}.png` in
  `/home/cabewse/scratch/qqo/xl/codex-followup`: each chart fragment stays inside
  its body rectangle and joins the fragments on adjacent pages.
- `tst_calc_pagelayout`: anchor offsets and hidden columns extend the object's
  printed used range. Existing print settings, page titles, headers and layout
  tests remain green.
- `tst_chart_kinds::everyKindPreservesCallerClip`: every classic chart kind
  paints inside a small supplied clip and leaves every pixel outside it intact.
  The catalogue/schema and chart edit-operation tests pass as well.
- `tst_pptx_charts` and `tst_pptx_chart_combo`: existing shared chart consumers
  pass with the stricter clip contract.

The existing limits on 3-D and ChartEx rendering remain. No live desktop launch
or Microsoft Excel check was required.

## M108 selection-filter follow-up gates (D-137)

Headless on qinda, 2026-11-04, with the ECMA-376 schemas enabled.

- `tst_calc_data_ui::selectedCellFiltersUseTheCorrectRangeAndUndoTogether`:
  create AutoFilter from the selected cell's current region and filter in one
  undo step; Undo restores the inactive filter and row visibility. Conditional
  fills, No Fill, font color and No Cell Icon select the expected records.
  A protected sheet refuses filter creation without changing the undo stack.
- Each value/fill/font/icon result is written to an actual workbook, schema
  checked and read back with the same criteria and hidden rows. No Cell Icon
  uses the specified absent `iconId` spelling.
- `selectedCellFilterBelongsToItsTable`: two tables using the same columns at
  different rows retain distinct criteria; the selected table alone changes,
  no worksheet filter is created, and Undo restores it.
- `tst_calc_filter`, `tst_calc_io_filter` and `tst_calc_menu_export` cover the
  evaluator, saved filter markup and all persistent command identities.
- Existing window fixtures and ribbon squeeze checks pass with the commands
  in Home ▸ Sort & Filter; no extra strip space is required. `selectionFilterMenu`
  opens the actual dropdown, checks all four entries, and activates the value
  filter by mouse at 1280 and 520 pixels in dark and light chrome. Grabs inspected:
  `selection-filter-sloom-{dark,light}-{1280,520}.png` in the follow-up grab directory.

## M111 comment-thread component gates (D-128)

Headless on qinda, with the installed QindaTK, system build parallelism
unchanged, `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`, and
grabs in `/home/cabewse/scratch/qqo/xl/review`. All **13 selected suites passed**
across the component and shared-regression runs; the native extension schema
gate was enabled. Reviewed the Review strip, conversations and resolved state
at 1280/520 in sloom-dark/light, plus the native PDF annotation page. Existing
main-window structural fixtures remain unchanged.

- `tst_calc_threads`: thread lifecycle, author/message identity integrity,
  graph refusals, reply deletion with descendant reparenting, preserved JSON,
  whole/partial cell moves, sorting and fresh identities on sheet copies.
- `tst_calc_io_threads`: create/reply/resolve/save/read/delete, native OPC
  relationships and people, Xstring escaping, unchanged bytes, optional reply
  anchors, preserved unknown extensions after editing/moving, and malformed
  read-only parts coexisting with newly authored native conversations.
  The native extension XSD gate follows MS-XLSX 5.23, importing ECMA shared
  types; the usual Transitional gate covers the surrounding workbook parts.
- `tst_calc_review_ui`: real dialog keyboard posting, replies across active
  sheets, stale IDs after undo, recovery and pre-M111 recovery hydration,
  protected edits/clear, malformed-comment sheet-copy refusal, workbook-wide
  note conversion, reply/thread deletion,
  rich clipboard serialization, tiled and transposed copies with independent
  IDs, Values-only preservation, malformed clipboard refusal and paste undo.
  Review strip buttons remain inside the strip at 1280 and 520 px. Inspect
  `M111-review-*`, `M111-comments-*` and `M111-resolved-*` for sloom-dark/light.
- `tst_calc_m90_ui`: current native root/replies print once beside legacy notes,
  with no compatibility placeholder; existing long-note pagination remains.
  Inspect `M111-comments-print.png` from the produced PDF.
- Shared regression coverage: `tst_calc_ui` (structural fixtures and all-tab
  squeeze), `tst_calc_menu_export` (desktop validator and IDs),
  `tst_calc_rules_ui`, `tst_calc_paste_ui`, `tst_calc_clip_html_ui`,
  `tst_calc_fill_ui`, `tst_calc_print_ui`, `tst_calc_io_carry_sheet`,
  and `tst_calc_cells`.

LibreOffice reopened `M111-native-comments.xlsx` headlessly and wrote an XLSX
without load errors. That LibreOffice output drops native threaded-comment
parts, so it is a package-opening check, not a conversation oracle.

The full M111 gate remains open for the remaining proofing dependencies,
accessibility checking, Workbook Statistics and Allow Edit Ranges. Live panel/keyboard/portal checks
remain manual and no app was launched into the user's desktop session.

## M111 spelling component gates (D-128)

All **five selected suites passed** across the proofing and regression runs on
2026-11-04. Builds inherited configured parallelism unchanged; tests were
offscreen/software. Reviewed the spelling and completion PNGs at 1280/520 in
sloom-dark/light, including the keyboard-focused replacement field. The existing
main-window fixtures remain unchanged. No live desktop app was launched.

`tst_calc_spelling_ui` covers the real Sonnet en_US dictionary, Unicode word
boundaries, URL/email and header-code masking, rich runs and phonetic offsets,
literal-string preservation, selection/formula/spill exclusions, chart-tree
immutability, grouped-cell selection, workbook Change All with one-step Undo
Last, later-sheet protection or validation refusing the whole batch, outside-edit invalidation, Ignore Once/All,
language-scoped personal words across workbook windows, uppercase/number
options (including words with leading digits), and F7 in selected formula
text and an uncommitted in-cell draft. Return and actual button clicks correct
a worksheet at 1280/520 in sloom-dark/light; inspect `M111-spelling-*` and
`M111-spelling-complete-*` in `/home/cabewse/scratch/qqo/xl/review`.

`tst_calc_review_ui` also checks that disabled/stale dialog commands report a
refusal. `tst_calc_ui` retains the structural-fixture/all-tab squeeze gates;
`tst_calc_menu_export` validates the expanded Review menu through the desktop
validator. `tst_calc_window` checks the common document/window/recovery paths.
The test harness now uses the application's real organization/name inside its
temporary XDG directories, so personal-word persistence is actually exercised.

The complete M111 milestone and Excel parity program remain open. Opaque
object text, AutoCorrect and advanced proofing settings are tracked with their
drawing-object/Options dependencies; live desktop validation remains manual.

## M111 Workbook Statistics component gates (D-128)

All **eight selected suites passed** on 2026-11-04 with offscreen/software UI
and the ECMA schema directory enabled for package tests. Builds inherited the
configured parallelism unchanged (`portageq envvar MAKEOPTS`: `-j24 -l24`);
parallel tests used the corresponding job/load limits. No installation or live
desktop launch was performed.

- `tst_calc_io_inventory`: sparse data/formula/spill counts, explicit cell and
  whole-column formatting, merges/table/PivotTable extents, native drawings,
  conversations versus replies and compatibility notes, control identities
  joined across worksheet/VML/DrawingML, moved/deleted retained anchors,
  grouped pictures preserved whole through schema-checked save/reopen, one
  AlternateContent representation, VML groups, current/deleted connection
  ownership, and unreadable/unknown metadata reported as incomplete.
- `tst_calc_statistics_ui`: current sheet and workbook totals, hidden and chart
  sheets, no active-sheet/undo/recovery changes from inspection, edit/undo/redo
  updates, static public-Sub counts without execution, compile-error lower
  bounds, unreadable VBA as Unknown, Ctrl+Shift+G, selector and action reopening.
- `tst_calc_io_images`, `tst_calc_io_xlcharts`, `tst_calc_io_chartsheets` and
  `tst_calc_io_carry_sheet`: image/native-chart and retained-part regressions.
- `tst_calc_menu_export` and `tst_calc_ui`: desktop tree validator, resolved
  action IDs, existing structural fixtures and all-tab ribbon reachability at
  1280/520, including the new Statistics button.

Inspected `M111-statistics-*` and `M111-statistics-definitions-*` PNGs in
`/home/cabewse/scratch/qqo/xl/review` at 1280/520 in sloom-dark/light. Checked
column alignment, wrapped labels/definitions, scrolling, the incomplete-count
explanation and the Close button. The main-window fixtures are unchanged.
Run logs: `/tmp/qindacalc-statistics-gates.log` (7/7) and
`/tmp/qindacalc-statistics-ui-regression.log` (1/1).

Statistics is complete as a Review component. At this checkpoint the
accessibility checker and Allow Edit Ranges remained required work; the
checker/editor gates below record the subsequent implementation. The inventory
does not establish that a workbook is accessible.

## M111 drawing accessibility metadata gates (D-128)

All **ten selected suites passed** on 2026-11-04, offscreen/software, with
the ECMA package schemas enabled. Builds inherited MAKEOPTS unchanged;
`portageq envvar MAKEOPTS` returned `-j24 -l24`, and parallel tests used those
job/load limits. No installation, live desktop app, voice or model worker was
used. This component changes persistence; it adds no checker/editor screen.

`tst_calc_io_accessibility` checks native picture/chart title, description and
decorative flags; XML escaping and Unicode; encoded picture bytes; source
identities; metadata through structural edits; chart-sheet and worksheet
metadata edits; preservation of unrelated chart anchor extensions and original
chart-part bytes; metadata on charts moved between sheet kinds; and schema
validation after every save. It also checks that a malformed group cannot
borrow its first member's metadata, old records hydrate after source anchor
mapping, known edits win, and ambiguous image matches stay unknown with a
warning. Inventory reads live native metadata before save.

`tst_calc_accessibility_ui` exercises the real window/document's metadata
undo/redo and native recovery, an old journal with the new fields removed,
source hydration after row insertion without a second anchor shift, and an
explicit blank/decorative edit winning over stale retained descriptions.

The regression suites are `tst_calc_io_inventory`, `tst_calc_io_images`,
`tst_calc_io_xlcharts`, `tst_calc_io_chartsheets`, `tst_calc_io_pivot`,
`tst_calc_review_ui`, `tst_calc_statistics_ui` and `tst_calc_window`. The final
run is `/tmp/qindacalc-accessibility-model-gates.log` (10/10). No QML layout or
fixture changes were needed. The checker/editor and worksheet accessibility
rules were the next component, recorded below. Allow Edit Ranges and the rest
of Excel parity remain open.

## M111 accessibility checker/editor gates (D-128)

The checker/editor and its regression gates passed on 2026-11-04. Builds used
the configured parallelism unchanged (`portageq envvar MAKEOPTS`: `-j24 -l24`);
parallel tests used the corresponding job/load limits. All UI runs were
offscreen/software; package gates enabled the ECMA schemas. No installation,
live desktop app, voice or model worker was used.

- `tst_calc_accessibility_scan`: supported worksheet/object rules, deterministic
  pages with full counts, an unchanged workbook snapshot, unrounded contrast
  boundaries, large/bold/rich text, table styles, patterns/gradients,
  conditional-format precedence, signed number formats and a macro provider
  receiving zero queries or calls during inspection.
- `tst_calc_accessibility_ui`: actual window/controller and button clicks,
  hidden-sheet index mapping, stale refusals and automatic refresh, all fix
  modes, protection, blank-sheet deletion constraints, exact one-step Undo of
  rich/conditional colors, saved descriptions displayed in All Drawing Objects,
  empty states, 2,006 findings reachable across pages, metadata recovery and
  the existing native/old-journal persistence cases.
- `tst_calc_style_model`: changing or clearing rich text detaches the cell map
  before writing; shared snapshots retain their original text/font data.
- `tst_calc_io_accessibility`: native and retained metadata, atomic
  AlternateContent edits across Choice/Fallback, malformed fallback refusal,
  byte-identical unrelated source parts, VML protection/decorative refusal,
  schema-checked save/reopen of arbitrary-prefix self-closing shapes and whole
  legacy groups, group-member ID remapping when merged with notes, unchanged
  descriptions/opaque attributes, and embedded image relationships/bytes.
- `tst_calc_review_ui`: comment navigation past hidden tabs and a hidden
  conversation retaining the visible sheet, plus existing threaded-comment,
  stale-command, recovery and save/carry regressions.
- `tst_calc_ui` and `tst_calc_menu_export`: existing structural fixtures,
  Review ribbon reachability at 1280/520, valid icons and desktop-validated
  menu/action IDs. Other selected regression suites cover Statistics, spelling,
  document windows, formatting, inventory, images, chart sheets, charts and the
  common package/carry paths.

The initial broad run passed 16 suites; the new core snapshot test's expected
color was corrected to match its fixture (the fixture already has a theme
color). The focused rerun passed all five suites including that test and the
real-window rich Undo test: `/tmp/qindacalc-accessibility-fix-gates.log` (5/5).
The latest UI/scan run is
`/tmp/qindacalc-accessibility-editor-final-gates.log` (2/2). Final legacy carry,
inventory, package and Review gates are
`/tmp/qindacalc-accessibility-vml-final-gates.log` (6/6); the final identity and
opaque-attribute carry cases are in
`/tmp/qindacalc-accessibility-vml-identity-gates.log` (5/5).

Inspected `M111-accessibility-*`, `M111-accessibility-alt-*`,
`M111-accessibility-number-*` and `M111-accessibility-contrast-*` PNGs in
`/home/cabewse/scratch/qqo/xl/review` at 1280/520 in sloom-dark/light, plus
the empty and paged captures. Checked labels, populated editor fields, wrapping,
number previews, the conditional-format explanation, paging and reachable
Apply/Close buttons. Existing main-window fixtures remain unchanged.

The checker states its coverage and manual review needs (drawing text, images
of text, IRM permissions and color-only meaning). It does not certify workbook
accessibility. Allow Edit Ranges, opaque drawing authoring/proofing and the
remaining parity milestones/follow-ups are still required work.

## M111 Allow Edit Ranges persistence gates (D-128, in progress)

All ten selected suites passed on 2026-11-04 with offscreen/software UI and
the ECMA schema directory enabled for package tests. Builds inherited the
configured parallelism unchanged (`-j24 -l24`); parallel tests used matching
job/load limits. No installation, live desktop launch, voice or model worker
was used. This component adds no screen or action; the Allow Edit Ranges
manager, password prompts and permission-aware edit guards remain required.

- `tst_calc_protected_ranges`: independent ISO SHA-512 password vectors,
  leading-BOM handling, the ISO-hashed legacy-verifier variant, legacy/zero
  verifiers, fresh salts, malformed hashes and iteration bounds; title syntax,
  multi-area membership, opaque/denied references, serialized definitions with
  no plaintext password or session grant, band insert/delete and split block
  moves preserving the definition's verifier/descriptor.
- `tst_calc_io_protected_ranges`: Excel-shaped standard and x14 definitions,
  migration to standard SpreadsheetML without a stale extension copy, strong
  and legacy passwords, descriptor attributes and children, multiple areas,
  definitions surviving unprotect, explicit deletion winning over source data,
  and schema-checked saves/reopens. Unknown reference lists remain unreadable
  and cannot identify an editable cell.
- `tst_calc_protected_ranges_ui`: document Undo/Redo and native recovery; an
  old journal hydrates from the source and maps inserted rows exactly once;
  a known deletion wins; sheet copies retain independent definitions; and an
  unreadable old source warns, remains unknown after a row edit, refuses a
  sheet copy and refuses save without changing an existing destination.
- `tst_calc_features`, `tst_calc_io_protect`, `tst_calc_features_ui`,
  `tst_calc_structure`, `tst_calc_cells`, `tst_calc_accessibility_ui` and
  `tst_calc_window`: existing protection, structural editing, recovery,
  accessibility and document-window regressions.

Run logs: `/tmp/qindacalc-edit-ranges-persistence-gates.log` (10/10) and
`/tmp/qindacalc-edit-ranges-copy-gates.log` (2/2, final sheet-copy/refusal cases).
No QML layout, fixture or pixel changes were needed. Definitions are now
retained safely; they do not yet grant edits to locked cells. The complete
M111 milestone and Excel parity program remain open.

## M111 editable-range manager and session-access gates (D-128, in progress)

Fourteen selected suites passed across the recorded runs on 2026-11-04. Builds
kept the configured MAKEOPTS unchanged (`-j24 -l24`); parallel ctest used the
same job/load limits. All window tests ran offscreen/software. No installation,
live desktop launch, voice or model worker was used.

- `tst_calc_protected_ranges`: exact sparse physical-lock queries, including
  whole sheets, whole columns, row-over-column defaults, explicit locked/unlocked
  empty cells and overlapping exceptions. Mixed small rectangles are compared
  against individual `isCellLocked` results. Duplicate/unreadable definitions
  cannot grant access. Existing verifier/persistence tests still pass.
- `tst_calc_protected_ranges_ui`: the manager's validation, password retention,
  Undo, stale refusal, deletion and protected-definition guards; session grants
  leave Locked formatting, undo history and recovery bytes unchanged; recovery,
  definition changes, relocking and protection cycles do not resurrect grants.
  Prompted input resumes, cancel/stale input stays unapplied, a canceled batch
  cannot write earlier authorized cells, and Clear Formats restores rich runs
  exactly with Undo. Detached asynchronous checks cannot grant after cancellation
  or an intervening document edit. The suite waits for those worker handles to
  finish, rather than assuming that canceling the dialog stopped a check.
- The same suite clicks New/Save and the actual wrong/correct password buttons
  at 1280/520 in sloom-dark/light. It checks cleared password fields, visible
  error feedback, the resumed original input and retained sheet protection.
  Local unions, whole columns, quoting and reference round trips are checked;
  external, other-sheet, out-of-bounds and executable formulas are refused.
- `tst_calc_vba`: passwordless definitions without an application callback;
  application-authorized content writes; denied direct formatting/ClearFormats;
  protection-cycle invalidation inside one macro; and explicitly allowed cell
  formatting. Existing VBA object-model tests also pass.
- `tst_calc_ui`, `tst_calc_menu_export`, `tst_calc_features_ui`,
  `tst_calc_spelling_ui`, `tst_calc_format_ui`, `tst_calc_macros_ui`,
  `tst_calc_paste_ui`, `tst_calc_edit_ui`, `tst_calc_group_ui`,
  `tst_calc_format_data_ui` and `tst_calc_format_paint_ui`: ribbon squeeze,
  existing structural fixtures, desktop menu validation, native protection,
  spelling, macros and shared editing/formatting regressions.

Run logs: `/tmp/qindacalc-edit-ranges-dialog-gates.log` (8/8),
`/tmp/qindacalc-edit-ranges-final-gates.log` (7/7),
`/tmp/qindacalc-edit-ranges-command-gates.log` (7/7),
`/tmp/qindacalc-edit-ranges-async-gates.log` (8/8), and the final focused
`/tmp/qindacalc-edit-ranges-ui-final-gates.log` (3/3). The initial UI run caught
incorrect toolkit type names; the final dialogs use the installed `Tk.Button`
and `Tk.Notice` types. Existing main-window structural fixtures are unchanged.

Inspected `M111-edit-ranges-{empty,new,unlocked}-*`,
`M111-edit-range-unlock-*` and `M111-edit-range-password-error-*` PNGs in
`/home/cabewse/scratch/qqo/xl/review`. Checked both themes/widths, wrapped text
and buttons, populated reference/password fields, masked/cleared passwords,
wrong-password feedback and protected-sheet status. The manager remains usable
at 520 pixels and all Review strip commands remain reachable.

The subsequent checkpoint below adds Windows permission editing and identity
access. Group-wide cancellation/preflight
is a separate M106 follow-up: these gates prove single-document batches and
existing grouped-edit regressions, not atomic rollback across a group after a
later refusal. M111 and the complete Excel parity program remain open.

## M111 Windows range-permission gates (D-128, in progress)

Seven selected suites passed across the 2026-11-04 runs, including the final
four-suite permission/dialog/menu run. Builds inherited the configured
MAKEOPTS unchanged (`-j24 -l24`); parallel tests used matching job/load limits.
All window tests used offscreen/software. No installation, live desktop launch,
voice or model worker was used.

- `tst_calc_range_permissions`: the vendor Excel-shaped A/D CC descriptors;
  source-order access checks, group and deny-only SIDs, restricting sets,
  inherit-only ACEs, empty versus null DACLs, numeric/combined rights and SID
  validation. Malformed, conditional, object-specific, generic-mapped and
  integrity restrictions cannot grant access. Authoring preserves other
  descriptor components and unrelated ACE order; unsupported edits leave the
  original descriptor unchanged.
- `tst_calc_range_permissions_ui`: the exact UID/SID/reverse-UID/full-token
  Winbind protocol through a detached fake query seam, with failures, partial
  tokens, unrelated Unix identities, principal resolution and deleted accounts.
  Account-based edits retain physical Locked formatting and do not create
  workbook history or recovery state. Group revocation removes that access;
  password relock does not remove a legitimate account permission. Denied or
  unsupported rules and ignored descriptor children retain password fallback.
- The same suite verifies real 30-second cache expiry and its UI notification,
  bounded failure caching, canceled/stale worker completions, a document edit
  during awaited lookup, and a group change during a password prompt canceling
  the whole pending input batch. Explicit worker gates make the outside-edit
  interleaving deterministic. Permission drafts cancel cleanly, save with the
  range in one Undo, retain original source XML and cannot apply a late canceled
  name-check result. The actual Allow button and Escape cancellation work in
  both themes and widths, with inline errors and reachable actions.
- `tst_calc_protected_ranges_ui`, `tst_calc_menu_export` and `tst_calc_ui`:
  existing password/session/definition behavior, structural fixtures, desktop
  menu validation and ribbon squeeze. `tst_calc_vba` and
  `tst_calc_io_protected_ranges`: existing macro guards and descriptor/package
  persistence regressions.

Logs: `/tmp/qindacalc-permissions-gates.log` (7/7),
`/tmp/qindacalc-permissions-revocation-gates.log` (3/3),
`/tmp/qindacalc-permissions-final-gates.log` (4/4), and
`/tmp/qindacalc-permissions-interleaving-gate.log` (focused outside-edit case).
Inspected `M111-range-permissions-*` and `M111-range-permissions-error-*` PNGs
in `/home/cabewse/scratch/qqo/xl/review`: 1280/520, sloom-dark/light, selected
principal/count, wrapped labels and buttons, error text and Done/Cancel. Main
window fixtures remain unchanged. Winbind is absent on this machine; identity
protocol and revocation were verified offline, without claiming a live domain
login test.

The next checkpoint adds the range-permissions VBA objects. Advanced Windows
rules, mention/cloud notification authoring and drawing/proofing dependencies remain open.
Group-wide rollback after a later refusal remains a required M106 follow-up.
The complete Excel parity program remains open.

## M111 VBA protection/range/user object gates (D-128, in progress)

All seven selected suites passed on 2026-11-04 in
`/tmp/qindacalc-vba-protection-final-gates.log`. Builds inherited the configured
MAKEOPTS unchanged (`-j24 -l24`); parallel ctest used matching job/load limits.
All window verification ran offscreen/software. No installation, live desktop
launch, voice or model worker was used.

- `tst_calc_vba_protection`: real macros exercise Protection, AllowEditRanges,
  AllowEditRange, UserAccessList and UserAccess; named Add and Item arguments,
  Count and For Each; title/password changes, deletion, range lookup and user
  allow/deny/name changes. Aliases follow renames and become invalid after
  deletion/recreation; range objects survive a collection-index shift and row
  insertion. Duplicate/invalid titles, unknown accounts, protected metadata
  edits and incorrect passwords refuse. Omitted passwords prompt through the
  host seam. Unlocking does not change the definition or sheet protection;
  protection cycles expire standalone grants. Host-owned unlocks distinguish
  omitted from explicit passwords and resolve/display principal names. The
  file's locked-action flags become read-only positive Protection properties.
  A separate final focused run also checks that worksheet functions cannot
  add/rename definitions, edit user lists or call the host's unlock callback.
- `tst_calc_macros_ui`: the new range/user definitions make one macro Undo step;
  wrong passwords report a run-time error without granting; explicit unlock
  changes neither Undo history nor recovery bytes. A real password-dialog
  button works through the macro input filter, and the next macro can edit the
  range while physical Locked formatting stays true. Stop closes an omitted-
  password prompt and invalidates an explicit detached check, with no late
  grant. Recovery keeps the internal definition UUID and discards access;
  Undo/Redo retains the UUID without reviving grants. Existing macro security,
  editor, save/reopen, event, dialog and Stop tests also passed.
- `tst_calc_protected_ranges`: native identity round trips, structural edits
  preserving identity, and a same-metadata replacement receiving a distinct
  authentication key, alongside existing password/sparse-guard/model tests.
- `tst_calc_range_permissions_ui`: existing Windows identity/permission tests
  plus bounded SID-to-name reply parsing, including spaces and invalid types.
  `tst_calc_vba`, `tst_calc_io_protected_ranges` and
  `tst_calc_protected_ranges_ui`: existing object-model, file, password,
  definition, cache, undo and recovery regressions.

The focused macro integration also passed in
`/tmp/qindacalc-vba-range-prompt-gate.log`; final worksheet-function guards
passed in `/tmp/qindacalc-vba-protection-udf-gate.log`. The package suite was
also run with the ECMA-376 schema directory explicitly enabled, recorded in
`/tmp/qindacalc-vba-protection-schema-gate.log`. The final API/object-model
run passed 2/2 in `/tmp/qindacalc-vba-protection-api-final-gates.log`.
Inspected the final
`M111-vba-range-unlock-1280.png` in `/home/cabewse/scratch/qqo/xl/review`:
range/sheet labels, account-integration explanation, password focus and
reachable Unlock/Cancel controls. Existing manager/password/error and macro
captures still cover 1280/520 in sloom-dark/light. This checkpoint adds no QML
layout, action ID or menu-tree change; existing structural fixtures remain
unchanged.

Multi-area VBA Range objects and full Worksheet.Protect named options,
including UserInterfaceOnly, remain required M114 work. Native multi-area
definitions remain intact; their VBA Range getter currently refuses explicitly.
M111's advanced Windows rules, mentions/notifications and drawing/proofing
dependencies, M106 grouped rollback and the rest of the Excel parity program
remain open.

## M114 Protect options and session mode gates (D-138)

The fifteen selected protection/formatting/VBA/package suites passed on
2026-11-04 in `/tmp/qindacalc-protection-options-gates.log`. Builds inherited
MAKEOPTS unchanged (`-j24 -l24`); ctest used matching job/load limits. All window
checks ran offscreen/software. No software installation, live desktop launch,
voice or model worker was used.

- `tst_calc_vba_protection` and `tst_calc_vba`: all sixteen Protect arguments,
  native defaults, independent targets, correct-old-password enforcement,
  masked-prompt callback routing, read-only getters, mode-only reapplication,
  code reload and stale protection-mode expiry; ordinary macro restrictions
  versus trusted interface-only content/format/Locked/row operations. Workbook
  target defaults, Windows protection and refusal without the old password.
  Sorting accepts authorized Allow Edit Range cells while retaining its command
  permission; formatting cannot bypass its permission through unlocked cells.
- `tst_calc_features` and schema-enabled `tst_calc_io_protect`: malformed and
  partial verifiers, no downgrade, strict base64 with XML whitespace, legacy
  zero handling, unsupported algorithms/counters, uint32 counter preservation,
  independent target flags and native partial-metadata Save/read-back.
- `tst_calc_sheet_protection_ui`: UI edits remain protected during a trusted
  macro; held Range and mode survive rebuilt-sheet cell Undo; an observed
  external Unprotect followed by Undo cannot revive the mode. Recovery retains
  sheet identity without recovering authorization. Drawing-only protection
  keeps contents editable, guards annotations/definitions and enables the
  correct Protect/Unprotect actions. Actual masked-prompt buttons unprotect and
  clear the password at 1280/520 in both themes.
- `tst_calc_features_ui`, `tst_calc_format_ui`, `tst_calc_macros_ui`,
  `tst_calc_protected_ranges_ui`, `tst_calc_range_permissions_ui`,
  `tst_calc_format_paint_ui`, `tst_calc_styles_ui`, `tst_calc_table_styles_ui`,
  `tst_calc_paste_ui` and `tst_calc_format_data_ui`: existing user permissions,
  cache/Undo/recovery, formatting, paste, macro Stop and dialog regressions.

Inspected all four final `M114-worksheet-password-{sloom-dark,sloom-light}-`
`{1280,520}.png` files in `/home/cabewse/scratch/qqo/xl/review`: masked field,
focus, plain-text prompt, wrapped content and reachable Unprotect/Cancel.
No menu action or main-window strip layout changed.

The final four-suite run passed in
`/tmp/qindacalc-protection-final-gates.log`: the expanded protection UI suite,
`tst_calc_whatif_ui`, `tst_calc_ui` and `tst_calc_menu_export`. It additionally
checks fresh copied-sheet identities without inherited modes, duplicate-ID
recovery refusal, scenario-only hidden/locked behavior, editable unlocked
scenarios and contents-only protection. The first copy test exposed a fixture
which read the compressed journal as plain JSON; correcting the fixture made
the intended corruption check effective. Existing main-window structural
fixtures, ribbon squeeze and desktop menu validation pass unchanged.

Multi-area VBA ranges, remaining macro/runtime/Developer features, M111 advanced
Windows rules and mentions/cloud notifications, M106 group-wide rollback and
the rest of the Excel parity program remain required work.

## M114 Multi-area reference and write gates (D-139)

The six selected suites passed on 2026-11-04 in
`/tmp/qindacalc-vba-areas-final-gates2.log`. The final three-suite API run also
passed in `/tmp/qindacalc-vba-areas-api-gates.log`, including alphabetic column
Item indexing and native Count overflow. Builds inherited MAKEOPTS unchanged
(`-j24 -l24`); ctest used matching job/load limits. All window checks used
offscreen/software. No installation, live desktop launch, voice or model worker
was used.

- `tst_calc_vba_areas`: address strings, Areas Count/Item/default/For Each,
  single-area object identity, cell iteration across all areas, first-area
  Rows/Columns and Item indexing, out-of-range collection errors; scalar values,
  A1/R1C1 formulas, first-area array reads, formatting, clears, dimension writes,
  hidden lines, Find, worksheet functions and Evaluate. Tests check gaps,
  overlapping unions by cell coverage/count, exact contiguous unions, empty
  intersections and reference names. CountLarge handles the whole sheet;
  Count overflows. HasFormula distinguishes all/none/mixed. Protected-range
  Add/Range and session unlocking retain all areas. A later protected cell or
  partial legacy array refuses before earlier cells change, including a sparse
  200,000-cell clear. Unsupported array assignment, Copy and Delete refuse.
- `tst_calc_vba_areas_ui`: the real window prompts for two distinct password
  ranges. Granting the first and canceling the second changes neither cells,
  recovery bytes nor Undo history. The first grant stays session-only; retrying
  needs only the second password and commits both areas in one Undo step.
  Undo restores both original values. A separate value/format run changes
  A1 and C1:D1, leaves B1 empty, and shares one Undo/Redo step.
- `tst_calc_vba`, `tst_calc_vba_protection`, `tst_calc_macros_ui` and
  `tst_calc_sheet_protection_ui`: existing object model, macro security/events,
  UDFs, Stop/prompts, protection targets/options, stable identity, Undo/recovery
  and masked-dialog regressions.

The focused final cell-render/Undo capture is recorded in
`/tmp/qindacalc-vba-areas-grab-final-gate.log`. Inspected
`M114-vba-multiple-areas-1280.png` in `/home/cabewse/scratch/qqo/xl/review`:
bold 7s in A1/C1/D1, the empty B1 gap, formula bar and normal window chrome.
This component adds no QML, action or menu layout; the D-138 structural/menu
fixtures remain applicable.

VBA multi-area selection, copy/paste, structural operations and name authoring still
refuse. Exact complex-overlap topology/order, mixed getters, whole-line style
inheritance and structural tracking of held coordinates remain required work,
along with the other M114 follow-ups and the full Excel parity program.

## M114 Multi-area selection gates (D-140)

All eight selected suites passed on 2026-11-04 in
`/tmp/qindacalc-vba-selection-complete-gates.log`. The focused Stop-handler test
also passed in `/tmp/qindacalc-vba-selection-stop-gate.log`. The gates ran real
VBA and the real QtQuick window offscreen/software. Builds inherited MAKEOPTS
unchanged (`-j24 -l24`); parallel ctest used matching job/load limits. No
installation, live desktop launch, voice or model worker was used.

- `tst_calc_vba_areas` and `tst_calc_vba`: Select returns all areas; Activate
  accepts an included single cell and refuses an outside cell without changing
  the selection. E5 sits inside D4:F6 in the regression case. Selection memory
  survives worksheet switches, including ScreenUpdating=False, and deleting
  the active sheet restores the remaining sheet's view. Worksheet and workbook
  selection events receive the complete Target, honor EnableEvents, propagate
  errors and share a single mutation snapshot. Worksheet.Paste without an
  explicit destination refuses multiple selected areas before writing.
- `tst_calc_vba_areas_ui`: the grid and session preserve A1:B2,D4:F6 with E5
  active in both directions. Selection-only macros change neither recovery
  bytes nor Undo history. The grid's selection event invokes both handlers
  once with the complete Target; active-cell changes alone do not repeat it.
  Ctrl+click adds the gap as another area; Delete clears every selected area
  while retaining the gap, and Undo restores the values. Plain arrow navigation
  returns to a single cell. Multi-area fill gestures remain disabled. Invalid
  selection-state input leaves the prior view intact.
- `tst_calc_macros_ui`, `tst_calc_edit_ui`, `tst_calc_views_ui`, `tst_calc_ui`
  and `tst_calc_menu_export` retain macro, editing gesture, split/frozen/view,
  main-window structural fixture, ribbon squeeze and desktop menu coverage.

Initial value checks passed, but pixel inspection exposed overscrolling when
QML supplied a zero or intermediate viewport size. Imported selections now
scroll during polish after layout, and tests assert that the entire active
cell lies inside the visible cell viewport. The selection grabs are
`M114-vba-selection-{sloom-dark,sloom-light}-{1280,520}.png` in
`/home/cabewse/scratch/qqo/xl/review`. Inspected all four final captures: area
boundaries, the interior E5 cursor, untouched C3 gap, name box, absent multi-area
fill handle and narrow-window scrolling.
Main-window structural fixtures and action/menu identities remain unchanged.

Multi-area copy/paste, structural operations, name authoring and the other
D-139 follow-ups remain required, alongside the full Excel parity program.

## M106/M114 Shared transfer gates (D-141)

Fourteen selected suites passed across the broad and focused 2026-11-04 runs.
The broad run is `/tmp/qindacalc-transfer-full-gates.log`; its two outdated
expectations were corrected and both affected suites passed in
`/tmp/qindacalc-transfer-ui-final-gates.log`. The final six-suite copy/paste/API
run passed in `/tmp/qindacalc-transfer-final-gates.log`, and the final four-suite
API run passed in `/tmp/qindacalc-transfer-api-final-gates.log` after adding
pending-cut sheet identity and worksheet-function clipboard checks.

Builds inherited MAKEOPTS unchanged (`-j24 -l24`); parallel tests used matching
job/load limits. All windows ran offscreen/software. No installation, live
session launch, voice or model worker was used. The standalone VBA transfer
test's link line contains calc_vba, calc_transfer, calc_engine, office_chart,
office_ooxml and vba_runtime archives; its Qt libraries are Test/Core/Gui and
Gui's DBus dependency, with no Quick or desktop archive dependency.

- `tst_calc_vba_transfer`: Microsoft's nonadjacent 2-by-2 example, invalid
  hole-shaped copies, detached values after a source edit, per-cell formula
  offsets, all twelve named Paste types, Add/Subtract/Multiply/Divide,
  SkipBlanks, Transpose and overlapping source/destination copies. Comments,
  formatting, number-format-only modes, column widths and validation use the
  shared model. Partial arrays refuse before history; trusted UI-only macros
  can paste comments. Same-sheet Cut moves formulas referencing its source
  and the source annotation. UDF clipboard writes refuse. A cut cannot retarget
  a deleted/recreated sheet.
- `tst_calc_copy_areas_ui`: the real Copy action publishes a compact rich,
  HTML and display-text block. Formatted 4.00 remains display text, while
  formulas, note/style metadata, validation/conditional-format formulas and
  Paste Link use original source coordinates. Paste and Undo preserve the
  unselected gap. Source-map order/length errors refuse; versions 3/4 still
  read. VBA Copy publishes to the system clipboard, UI Paste consumes it,
  and VBA Paste reads replacement clipboard text in one macro Undo step.
- `tst_calc_paste_ui`, `tst_calc_clip_html_ui`, `tst_calc_fill_ui`,
  `tst_calc_edit_ui`, `tst_calc_group_ui` and `tst_calc_review_ui`: existing
  Paste Special, rich/HTML/text, fill, block edits, grouped edits and comment
  regressions after extracting the shared engine. The old comment test now
  checks that object-only protection persists until Unprotect. Comment-dialog
  tests fail on ReferenceError and verify reply deletion after its delegate
  disappears.
- `tst_calc_vba`, `tst_calc_vba_areas`, `tst_calc_vba_protection`,
  `tst_calc_macros_ui`, `tst_calc_ui` and `tst_calc_menu_export`: existing
  runtime, areas, protection, macro-consent/Stop, structural fixtures, squeeze
  and desktop menu validation.

Inspected `M106-multi-area-copy-1280.png` and the final narrow/light resolved
comment capture in `/home/cabewse/scratch/qqo/xl/review`: compacted destination,
retained source/gap, copied fill/border/number format/note indicator, formula
recalculation, comment state and reachable controls. Existing comment captures
and tests cover both themes and widths. No action ID or ribbon layout changed.

Multi-area destination paste, cross-sheet/workbook Cut, pending system-cut
consumption from VBA, sparse whole-line transfer, filtered-copy visibility,
D-142 supplies structural range tracking; the remaining parity milestones stay open.


## M114 Live Range and Insert/Delete gates (D-142)

- `tst_calc_vba_structure`: held Range, Areas and Font through new-sheet engine
  row/column edits; shrinking/deleted areas; cell shifts and same-sheet Cut;
  pending native Cut coordinates and deleted-source refusal; FindNext scope
  movement; all explicit Shift
  directions and named CopyOrigin; sparse whole-row format inheritance;
  invalid arguments, occupied-edge and partial-array refusal before history;
  unrelated incarnation refusal; UDFs see new coordinates during recalculation;
  forward/backward branch resolution, whole-line bounds and release of 100,000
  revision nodes without recursive stack growth.
- `tst_calc_macros_ui::heldReferencesFollowDocumentUndo`: real document edits,
  Undo/Redo, references created after the snapshot, deletion/revival and a new
  Undo branch. Error 1004 is visible and dismissible through the window dialog.
- Existing `tst_calc_vba`, `_areas`, `_transfer`, `_protection`, plus
  `tst_calc_macros_ui`, `tst_calc_edit_ui`, `tst_calc_paste_ui` cover the affected
  runtime, permissions, clipboard, structural editing and Undo paths.

Passed the eight runtime/window suites above; after the FindNext update, all
five native VBA suites plus `tst_calc_structure` and `tst_calc_cells` passed,
as did the focused real-window Undo test. Inspected offscreen/software captures
`M114-deleted-range-1280.png` (visible error and End button) and
`M114-range-undo-1280.png` (correct D3 selection after branching Undo) in
`/home/cabewse/scratch/qqo/xl/review`. No chrome,
action identity or structural fixture changes. Full Excel parity is still open;
see the [program tracker](plans/excel-parity.md) for the remaining scope.


## M106/M114 Cross-sheet Cut gates (D-143)

- `tst_calc_cross_move`: source/destination reference rewrites, conflicting
  sheet-local names, named LAMBDA and lexical LET/LAMBDA bindings, qualified-name
  dependencies and sheet renames; kept-rule formula XML; notes/thread identities,
  inherited styles, merges, validation/CF, links, editable-range identities and
  watches; object protection with explicit UIOnly exemptions; dynamic spill
  anchors move while independent children refuse; sheet-isolated
  row/column edits and reverse cross-sheet history resolution.
- `tst_calc_vba_transfer`: held Range/Font and FindNext survive a cross-sheet Cut,
  later destination edits and deletion of the original sheet; both sheet-change
  events receive their correct affected ranges. Existing transfer/array checks
  remain required.
- `tst_calc_copy_areas_ui::cutAcrossSheetsAndVbaConsumeOneCapability`: desktop
  Cut consumed by VBA, desktop cross-sheet Cut, native Cut published to the
  desktop, one Undo step for both sheets, Undo/Redo and one-time consumption;
  save/reopen/move/save/reopen retains notes, comment IDs and tables.
- `tst_calc_copy_areas_ui::insertCutPreflightsWithoutCallingUdfs`: a target UDF
  spill remains protected during detached planning, refusal performs no UDF
  calls or mutation, and a valid cross-sheet Insert Cut Cells is one Undo step.
- `tst_calc_copy_areas_ui::replacingCutDuringAuthorizationAborts`: both desktop
  and VBA paths preserve source/target and history when a password prompt
  replaces the clipboard; the replacement clipboard survives. The fixture also
  checks teardown with a heap-allocated prompt callback, which exposed and
  now guards the Review-controller/document destruction-order bug.
- Existing parser/recalc, structural/block-move, VBA areas/protection/runtime,
  paste and macro window suites cover the shared model and Undo changes.

Passed the ten native parser/recalc/structure/block/VBA suites and the paste
window suite. The expanded clipboard suite exposed the teardown bug; after
repair, clipboard, macro and Review UI suites all passed. The final cross-sheet
round-trip test and native move suite also passed. Inspected the 1280 px
`M106-cross-sheet-cut-1280.png` under `/home/cabewse/scratch/qqo/xl/review`:
source cells cleared, the table and formulas at B9:B10, dependent value 14 at
F1, and the Table Design context. No new chrome, action IDs or fixture changes.
Full parity remains open; cross-workbook Cut, grouped transactions, scenario
relocation, unsupported block metadata and sparse large transfers remain in scope.

## M106/M114 Nonadjacent line-edit gates (D-144)

Headless on qinda, 2026-11-04. The configured `MAKEOPTS` was read as
`-j24 -l24` and left unchanged; direct builds used the dev preset with no job
or load override. No software installation, model workers, or live-session
application launch was used.

- `tst_calc_line_edits`: duplicate/overlapping bands edited once, descending
  original coordinates, held-formula references, CopyOrigin sparse defaults and
  explicit overrides, selection geometry, nested bulk operations with exactly
  one UDF recalculation, cumulative overflow and later-array preflight, explicit
  edge formats, #REF!/clipped trailing references, whole-sheet sparse formatting
  and default-style callback coordinates.
- `tst_calc_vba_structure`: Union row deletion and column insertion, one complete
  change-event Target, held Range coordinates, entire-row/column and whole-sheet
  format writes including future blanks, protected deletion of all selected
  lines before Undo, and explicit refusal of partial disjoint shifts/oversized
  format expansion.
- Native regressions: `tst_calc_structure`, `tst_calc_recalc`, `tst_calc_tables`,
  `tst_calc_cells`, `tst_calc_cross_move`, `tst_calc_vba_areas`,
  `tst_calc_vba_protection`, `tst_calc_vba_transfer`, and
  `tst_calc_table_styles_m107`.
- `tst_calc_group_ui`: real persistent action entries, separated row/column
  selections and grouped worksheets, generic Insert/Delete Cells routes,
  one-step Undo/Redo, a later protected-sheet refusal leaving earlier sheets
  unchanged, and blank locked cells preventing protected row deletion.
- `tst_calc_io_styles_made_m107` and `tst_calc_io_styles_m107`: explicit Normal
  row/column defaults (including literal XML style zero versus absent style),
  two successive save/reopen cycles, opposite-axis precedence on blank cells,
  existing named/default styles, and the existing LibreOffice headless render.
  `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` was set: ECMA-376
  validation was active. The new Normal-default test first failed on the
  pre-repair writer/reader; both paths now preserve explicit defaults.
- UI regressions: `tst_calc_window` (unchanged structural fixtures),
  `tst_calc_menu_export`, `tst_calc_edit_ui`, and `tst_calc_paste_ui`.

The final native cases are in `/tmp/qindacalc-lines-final-gates.log` (11 native
suites passed). That invocation started while UI executables were still linking,
so its five UI entries did not run; the completed-build rerun is
`/tmp/qindacalc-lines-ui-gates.log`. The repaired XLSX suites are in
`/tmp/qindacalc-lines-io-gates.log` (2/2 passed).

Inspected `M106-nonadjacent-rows-{1280,520}.png` under
`/home/cabewse/scratch/qqo/xl/review`: inserted rows 2 and 6 remain separated,
the interior D2 active cell is preserved, original values shift correctly, the
sheet tabs retain the group, and the narrow strip wraps with visible commands.
The narrow refusal capture retains both selected cells and the original value.
No QML tree/menu changes required fixture regeneration.

Partial multi-area cell shifts, exact mixed header/cell selection topology,
multi-area destination paste, grouped Cut and other grouped transaction
rollback, sparse transfers, name authoring and the remaining parity milestones
remain required work. These gates do not close the Excel parity program.

## M106 Grouped content/format transaction gates (D-145)

Headless on qinda, 2026-11-04; configured `MAKEOPTS` read as `-j24 -l24`
and unchanged. Dev builds used no parallelism override. No model workers,
software installation or application launch in the live session was used.

`/tmp/qindacalc-group-final-gates.log`: **10/10 suites passed** using
`ctest --preset dev -j24 --test-load 24 --output-on-failure` with the listed
suite filter and `QQO_GRAB_DIR=/home/cabewse/scratch/qqo/xl/review`:

- `tst_calc_group_transactions`: late-sheet refusals across typing, batch input,
  Clear Contents/All/Notes, multi-area styles/borders and row/column sizing leave
  the recovery snapshot, dirty flag and history unchanged. Later password
  cancellation preserves earlier session grants but no cell changes; success
  gives one content notification and one Undo/Redo step. Intervening edits and
  group changes abort only the pending plan. Stop validation and partial arrays
  refuse before writes. A UDF observes the complete group once during typing
  and deletion of whole PivotTable reports. Whole-line formats reach far blank
  cells; a whole-grid Clear All removes sparse far-corner data and default
  formats, and Undo restores them.
- `tst_calc_group_ui`, `tst_calc_sheet_protection_ui`,
  `tst_calc_protected_ranges_ui`, `tst_calc_format_ui`,
  `tst_calc_vba_areas_ui`, `tst_calc_rules_ui`: existing real-window grouping,
  selection, style, permission, password and validation regressions.
- `tst_calc_pivot`, `tst_calc_pivot_edit`, `tst_calc_recalc`: native regression
  gates for PivotTable deletion joining the outer calculation batch.

The first grouped-transaction run detected two content notifications on commit:
`pushUndo` already notified through the snapshot command. The transaction's
redundant signal was removed; the final count test passes. Its initial compile
fixture issues were also corrected before the final run.

Inspected `M106-group-cancel-{1280,520}.png`: the active Sheet1 and both grouped
tabs stay visible, A1 and the formula bar retain 10 after the later password was
cancelled, the cancellation message is readable, and the narrow toolbar wraps
with its commands visible. There are no new QML items or action IDs; structural
fixtures and menu tree are unchanged.

This closes the transaction gap for the commands listed above. Grouped Paste,
Fill/Series/Justify, block Insert/Delete/Move, Fill Across Worksheets, grouped Cut
and all other tracked Excel parity requirements remain open. The legacy replay
call sites are explicitly retained in `calc_group_ops.cpp`, `calc_paste_ops.cpp`,
`calc_fill_ops.cpp` and `calc_cells_ops.cpp` for the next migration.

## M106 Prepared grouped Paste/Fill gates (D-146)

Headless on qinda, 2026-11-04. `portageq envvar MAKEOPTS` returned
`-j24 -l24`; it was left unchanged. Builds used the dev preset with no
parallelism override. No model workers, installation or live-session application
launch was used.

Eight suites passed across the two recorded runs, using
`ctest --preset dev -j24 --test-load 24 --output-on-failure`:

- `/tmp/qindacalc-group-transfer-regressions.log`: **6/6** —
  `tst_calc_vba_transfer`, `tst_calc_paste_ui`, `tst_calc_fill_ui`,
  `tst_calc_group_ui`, `tst_calc_group_transactions`, `tst_calc_copy_areas_ui`.
  These retain the existing native Paste Special, nonadjacent copy, clipboard/
  cross-sheet Cut, fill-handle/directional/series and grouping regressions.
- `/tmp/qindacalc-group-transfer-new-gates.log`: **2/2** —
  `tst_calc_prepared_paste` and `tst_calc_group_transfers`.
  The native test proves preparation leaves values, styles, reference revision
  and UDF calls unchanged; disjoint prepared tiles retain each other's new
  threads and outside identities; copied roots/replies have fresh identities;
  the final batch invokes a dependent UDF only after all targets are written;
  pasting blanks respects manual calculation and marks dependents stale.
  The document/window test proves late protected-sheet refusal for Paste,
  AutoFill, directional Fill, Series, Justify and Fill Across Worksheets;
  later merge/source failures; password cancellation preserving earlier grants;
  stale prompts preserving an intervening edit; locked source reads into
  authorized destinations; format-only fills without value access; per-sheet
  series, one-step Undo/Redo; partial-tile comment retention; and grouped
  conversation identities through saves and Undo.

The new document run used
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`. Both saves in its
conversation case were schema-validated; the first was reopened and checked,
and Undo after the second restored the earlier message identities. No native
Excel instance was used: the transaction assertions do not independently prove
every mixed-source or complex-selection grouped-fill edge case.

Inspected `M106-group-fill-{1280,520}.png` in
`/home/cabewse/scratch/qqo/xl/review`: A1:A5 contains 1,3,5,7,9, the original
source values and B2=50 remain intact, both sheet tabs stay grouped, the active
sheet stays in place, and the narrow toolbar wraps with commands visible.
The selection status shows sum 25/average 5/count 5. No QML items, action IDs,
menu structure or structural fixtures changed.

Only block Insert/Delete/Move still calls `replayOnGroup`. Its transaction
migration, grouped/cross-workbook Cut, sparse/filtered transfers, remaining
multi-area operations, exact mixed-source fill comparison and the rest of the
Excel parity program remain open.

## M106 Block transaction and planning-copy gates (D-147)

Headless on qinda, 2026-11-04. Configured `MAKEOPTS` was read as
`-j24 -l24` and inherited unchanged; dev builds used no limiting flags.
No model workers, software installation or live-session application launch ran.

`/tmp/qindacalc-block-final-gates.log`: **10/10 suites passed**, using
`ctest --preset dev -j24 --test-load 24 --output-on-failure` with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` and
`QQO_GRAB_DIR=/home/cabewse/scratch/qqo/xl/review`:

- `tst_calc_block_transactions`: late-sheet refusals for Insert/Delete Cells,
  inserted copies, ordinary/inserted moves and copy drags preserve the recovery
  snapshot, revision, dirty flag and history. A later post-shift author conflict
  refuses without UDF calls or earlier writes. Planning copies retain a deliberately
  stale built-in formula cache and never calculate during shifts. Successful
  grouped moves update references, calculate once after the complete group, check
  the Cut callback once and create one Undo/Redo step. Copy drags use each sheet's
  source; blank/text insertion inherits adjacent formats. Inserted copies require
  destination access before shifting and preserve all targets on password
  cancellation. Sources inside the inserted stripe follow their original cells.
  Dynamic spill anchors can move, while independent inserted child overwrites
  refuse. Password and changed-token refusals create no writes. Cross-sheet
  Insert Cut consumes the pending Cut once, saves a schema-valid XLSX, reopens
  with correct references and restores both sheets through Undo/Redo.
- `tst_calc_edit_ui`, `tst_calc_copy_areas_ui`, `tst_calc_group_transactions`,
  `tst_calc_group_ui`, `tst_calc_group_transfers`: existing real-window editing,
  clipboard/Cut, permission, grouping, prepared fill and Undo regressions.
- `tst_calc_cells`, `tst_calc_cross_move`, `tst_calc_vba_structure`,
  `tst_calc_vba_transfer`: native structural/reference and VBA transfer gates.

The initial eight-suite run passed, then final tests were rerun after adding
plain-text insertion inheritance and destination authorization for inserted
copies. The disposable planning restore is separate from ordinary Undo/recovery
restoration: the latter still rebuilds dependencies and calculates normally.

Inspected `M106-group-block-{1280,520}.png`: A1 is cleared, selected B2 contains
10, the displaced value is B3=30, F1/G1 show 20/90 at the wide size, and grouped
tabs remain visible. The narrow toolbar wraps with its commands visible, the
formula bar shows 10, and the active sheet stays Sheet1. No QML items, action
IDs or structural fixtures changed.

`replayOnGroup` and its state/child-Undo machinery are gone. This proves the
transaction migration for the former replay paths, not full grouped-command
coverage. Active-only `editFormats`, named-style and tab-color routes still need
propagation/permission work. Grouped/cross-workbook clipboard Cut, sparse/filtered/
whole-line transfers, protected insertion edge comparisons, selection fidelity
and the remaining Excel milestones stay open.


## M106/M107 Grouped formatting and sparse export gates (D-148)

Validated on qinda, 2026-11-04, on `feat/xl-review`. The actual configured
`MAKEOPTS` was read as `-j24 -l24` and left unchanged. Dev builds used plain
`cmake --build --preset dev --target ...`; tests used `ctest --preset dev -j24
--test-load 24 --output-on-failure`, offscreen Qt and software Quick rendering.
No model workers, installations or live-session application launches ran.

**15 targeted suites passed across the final runs:**

- `/tmp/qindacalc-sparse-io-gates.log`: **5/5** — `tst_calc_io_sparse`,
  `tst_calc_io`, `tst_calc_io_styles`, `tst_calc_io_styles_m107`,
  `tst_calc_io_format`. The new sparse edge test completed in **3.67 seconds**,
  including two schema-validated saves/reopens with A1 and XFD1048576. It checks
  ordered rows/cells, span boundaries at rows 16/17, explicit blank-cell styles,
  a row carrying only format/height, and retained row defaults.
- `/tmp/qindacalc-group-format-final-gates.log`: the nine existing UI suites
  passed — `tst_calc_format_dialog_ui`, `tst_calc_format_number_ui`,
  `tst_calc_styles_ui`, `tst_calc_format_ui`, `tst_calc_format_data_ui`,
  `tst_calc_group_transactions`, `tst_calc_group_ui`, `tst_calc_ui`,
  `tst_calc_menu_export`. The new suite initially expected an empty default
  number-format label after Undo; the model's canonical label is `General`.
  Only that test expectation changed after this run.
- `/tmp/qindacalc-group-format-new-gates.log`: corrected
  `tst_calc_group_formats` passed in full (**1/1 suite**, 18 QtTest results).
  It covers later-sheet protection/expansion refusals without changes/history,
  a combined fields/borders/merge dialog across two areas and two sheets,
  Unmerge enabled for a merge only on another selected sheet, per-sheet decimal
  values, overlap adjustments applied once, sparse whole-sheet defaults,
  two schema-valid saves and a reopen, permitted Font-only styles with retained
  locks, new/first-use named styles, group tab colours and explicit unselected
  tab targeting, plus Undo/Redo.

The schema gate used `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`.
The first stress run exposed QXlsx's known dense row-span scan (D-078). A
parent-run debugger identified `WorksheetPrivate::calculateSpans` inside the
writer. That run was stopped; the sparse writer patch then passed the native
edge gate and the full formatting suite. The build compiles
`build/dev/qxlsx-patched/xlsxworksheet.cpp`; the upstream submodule is clean.
A repeated configure completed successfully and preserved the generated compile
input's timestamp (`/tmp/qindacalc-sparse-reconfigure.log`).

Inspected `M107-group-format-{1280,520}.png` under
`/home/cabewse/scratch/qqo/xl/review`: the name box lists A1:B1 and C3:D3,
merged cells show bold 1.25 and 4.00 with top borders, both grouped tabs are
marked, and the third sheet remains separate. At 520 px the toolbar wraps and
its commands remain visible; the two selected ranges and formula bar stay
usable. QML object names, action IDs and structural fixtures did not change.

Format Painter and Default Width still have active-only application paths.
Large sparse borders, mixed row/column selection details, merge overwrite/
conflict behavior and exact native mixed-value/protected-style comparisons
remain open along with the other Excel parity milestones.


## M106/M107 Sparse painter and default-width gates (D-149)

Validated on qinda, 2026-11-04, on `feat/xl-review`. The configured `MAKEOPTS`
was read as `-j24 -l24` and inherited unchanged; direct builds used plain
`cmake --build --preset dev --target ...`. CTest used `-j24 --test-load 24`,
with offscreen Qt and software Quick rendering. No model workers, installations
or live-session application launches ran.

`/tmp/qindacalc-painter-gates.log`: **9/9 suites passed**:

- `tst_calc_format_brush`: detached source formats; distant row/column own
  formats; source/target default precedence; preserved formulas, values, notes
  and validation without UDF calls; clipped expression/threshold formulas;
  re-anchored outside target rules; one whole-sheet statistical rule and sparse
  defaults; complete merge tiles and bounds refusals; exact protected
  Locked/Hidden comparisons including an explicit override hiding a differing
  default. Two additional edge cases were then added and passed in
  `/tmp/qindacalc-brush-edge-gates.log`: explicit Normal masks other-axis
  defaults, source default geometry replaces old overrides, and a full-sheet
  brush copies sparse layers while preserving data and geometry.
- `tst_calc_painter_transactions`: eight later-target refusals (cell/row/column
  formatting permission, Default Width permission, protection-flag change,
  partial merge, opaque rule and crossing expansion) leave all sheets, recovery
  snapshot, dirty state and Undo history unchanged. Real-window strokes paint
  two areas on both grouped sheets with one Undo/Redo step; note/validation
  content remains, the locked brush survives Undo, and Esc clears it. Default
  Width reads the real default, handles the group and explicit widths, rejects
  non-finite input and round-trips. A held named-style brush survives definition
  Undo and index reuse, then saves/reopens with the correct parent style.
- `tst_calc_prepared_paste`, `tst_calc_vba_transfer`: shared copy-formula
  translation and prepared-transfer regression gates.
- `tst_calc_styles_ui`, `tst_calc_group_formats`, `tst_calc_group_transfers`,
  `tst_calc_group_transactions`, `tst_calc_menu_export`: existing controls,
  grouped edits, formatting, transfer and panel-export regressions.

After correcting the checkable painter button's state on source-capture
refusal, `/tmp/qindacalc-painter-final-gates.log` passed **2/2**
(`tst_calc_painter_transactions`, `tst_calc_styles_ui`). The new control case
confirms a rejected multi-area source leaves the button unchecked, the brush
unarmed and the workbook unchanged. No other behavior changed after the
nine-suite run. The expanded native brush suite passed in **0.19 seconds**.

Package tests used `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`.
Both new UI save paths validated their XLSX packages and reopened them with
correct grouped default widths or named-style parent references.

Inspected `M107-group-painter-{1280,520}.png` under
`/home/cabewse/scratch/qqo/xl/review`: the yellow merged source says “Brush”;
the two painted selections are A4:B5 and C7:D8, their merged anchors retain
7 and 9, and the note marker remains. Both group tabs are marked and the third
sheet is separate. The 520 px toolbar wraps with commands visible. Existing
QML object names, action IDs and structural fixtures did not change.

These gates prove QindaCalc's implemented contracts, not every native Excel
edge case. Nonadjacent source patterns, overlapping/cross-window painting,
opaque conditional rules, rich-run font propagation, exact mixed-kind/grouped
source behavior, width rounding/zero-width behavior and native comparison of
validation/comment treatment remain in the parity tracker. Other milestone
follow-ups remain required work.


## M109 Picture fidelity gates (D-150)

On qinda, 2026-11-04, `feat/xl-review`. The configured `MAKEOPTS` was read as
`-j24 -l24`; direct builds used plain `cmake --build --preset dev --target ...`.
CTest used `-j24 --test-load 24`, offscreen Qt and software Quick. No model
workers, installations or live-session application launches ran.

`/tmp/qindacalc-picture-native-gates.log`: **11/11 suites passed**:

- `tst_calc_images`: sparse position arithmetic through hidden/filter rows;
  fixed, moving and resizing placement; finite/bounds validation; whole-line
  and block edits, deletion of an endpoint, same-sheet and cross-sheet Cut,
  and endpoint-overflow refusals; crop, flips, rotation and transparent source
  extension checked against known pixels.
- `tst_calc_io_pictures`: handcrafted packages use arbitrary namespace prefixes
  and part paths, all three anchors and every `editAs`, fractional EMU offsets,
  crops, rotation/flips, locks and print flags. Two save/read cycles retain
  effects, other picture locks, extension content, hyperlink targets and exact
  media bytes. Geometry edits update the transform. Moved, deleted and new
  pictures retain order and independent media even when the source shares a
  media part. Changed column widths exercise all placement modes. A default
  width and an explicit XFD override round-trip without expanding defaults
  into per-column overrides.
- `tst_calc_cells`, `tst_calc_cross_move`, `tst_calc_line_edits`: existing block,
  cross-sheet and whole-line structural behavior.
- `tst_calc_io_images`, `tst_calc_io_accessibility`, `tst_calc_io_inventory`,
  `tst_calc_io_styles_m107`, `tst_calc_io_sparse`, `tst_calc_io_package`: previous
  picture/chart coexistence, metadata, opaque-object inventory, styles and
  sparse package regressions.

Packages used `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` and
passed the ECMA-376 schema checks. The new picture fixture validates both its
input package and the saved outputs.

The real-window and PDF gates also passed, for **13/13 suites across the
final runs**. `tst_calc_print_ui` passed in
`/tmp/qindacalc-picture-ui-gates.log`; `tst_calc_pictures_ui` passed in
`/tmp/qindacalc-picture-recovery-final.log` after correcting its legacy-payload
fixture to use the JSON serializer rather than interpreting the compressed
recovery envelope as JSON. No production changes followed the print-suite run.
The new window case checks offset/crop/flip/rotation pixels at 150% zoom in
1280- and 520-pixel windows, then recovery of picture geometry and identity,
including defaults for older payloads. The PDF case checks all four pages of
a rotated picture spanning row and column page breaks, repeated-title clipping,
print/hidden flags, grayscale pixels and retained transparency. The previous
print suite covers charts, chart sheets and Page Setup controls.

Inspected `M109-picture-{1280,520}.png` and `M109-picture-print-{1,4}.png` in
`/home/cabewse/scratch/qqo/xl/review`: the cropped blue/yellow picture is rotated
and zoomed, the narrow strip wraps, and the picture continues on the far PDF
page without painting over repeated title strips. No QML controls, menu ids
or structural fixtures changed in this component.

This starts M109; it does not close it. Picture selection/editing controls,
advanced effect/custom-geometry rendering, mixed-object stacking, drawing
sheet copies, linked pictures and the other drawing/ink/in-cell features
remain open. Native Excel is not a required gate (D-120).


## M109 Picture editing gates (D-151)

Validated on qinda, 2026-11-04, on `feat/xl-review`. `MAKEOPTS` was read as
`-j24 -l24` and preserved; direct builds used plain `cmake --build --preset dev
--target ...`. The application and six test executables built. CTest used
`-j24 --test-load 24`, with offscreen Qt and software Quick. No installation,
model worker or live-session application launch ran.

**6/6 suites passed across final runs:**

- `/tmp/qindacalc-picture-controls-gates.log`: `tst_calc_ui`,
  `tst_calc_menu_export`, `tst_calc_window`, `tst_calc_pictures_ui` and
  `tst_calc_charts_sheet` passed. These cover the unchanged main-window
  structural fixtures, ordinary grid editing, panel validation and action
  resolution, document windows, D-150's picture rendering/recovery/PDF checks,
  and chart selection/manipulation and gallery rendering.
- `/tmp/qindacalc-picture-bindings-gates.log`: the final
  `tst_calc_picture_edit_ui` passed all nine QtTest results with no skips.
  It checks mouse selection/move/resize, rotated-axis resizing with the
  opposite corner fixed, rotation handles, 150% zoom with frozen/scrolled
  panes, keyboard nudging and Tab selection, Escape/Delete and preserved cells
  under a selected object. Delete of an earlier picture preserves selection
  by UUID. Bad size/crop, locked protected objects, stale drags and stale
  dialogs (including changed column geometry) refuse without overwriting work.
  Unlocked objects remain editable under object protection. Picture insertion
  on chart sheets refuses before mutation, since that authoring path cannot
  yet retain the new object. The real dialog checks cm-to-pixel conversion,
  aspect coupling, displayed size/crop values, a combined format change as one
  Undo step, quick rotation/flip/reset commands and schema-valid save/reopen.

The first visual review caught zero-valued size fields despite successful
command tests. The final dialog binds its Repeater components to its owning
context; assertions now check the actual NumberField values and fail on dialog
binding warnings. A test fixture also stopped retaining a Sheet reference
across Undo, which replaces sheet instances. These corrections are included
in the final run; the existing five regression suites required no changes.

XLSX checks used `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`.
Inspected all eight `M109-picture-{tools,size,crop,properties}-{1280,520}.png`
captures under `/home/cabewse/scratch/qqo/xl/review`. The selection has eight
resize handles and a round rotation handle. All seven ribbon commands remain
visible at 520 pixels. Size shows 6.350 × 3.969 cm for the 240 × 150 px draft,
crop shows 12.50%, and the properties page and dialog footer fit both widths.
The main-window structural fixtures passed without regeneration.

M109 remains in progress. D-152 below adds picture clipboard. Multi-selection, arrange and
mixed-object stacking, visual crop/Fit/Fill, other DrawingML locks, advanced
effects/custom geometry, drawing sheet copies and chart-sheet picture
authoring remain open, along with the other drawing/ink/in-cell features.
Native Excel is not a required gate (D-120).

## M109 Picture clipboard gates (D-152)

The native fragment gate `tst_calc_picture_package` exercises an imported
picture with crop, rotation, hyperlink, shadow, extra lock attributes and an
unknown extension. It proves the clipboard excludes unrelated cells/custom
data, preserves destination properties, and survives two separate imports,
XLSX schema validation and save/reopen. Internal document references refuse
without changing the destination. The theme case checks inherited fills,
partial line overrides and effects, including a theme-media relationship id
deliberately colliding with a different image in the source drawing.

`tst_calc_picture_clipboard` exercises detached Copy, same-workbook Cut across
sheets, cross-window Cut with both Undo histories recorded before observers
run, independent Undo/Redo, protected targets, stale identities, tampered and
foreign Cut tokens, source-edit cancellation, Escape, foreign raster data,
recovery, schema-checked file saves and the real menu commands at 1280/520.
It asserts that picture commands leave underlying cells intact and reject
cell-only Paste Special operations. Visual captures are
`M109-picture-clipboard-{1280,520}.png` under the shared review directory.

The existing `tst_calc_io_pictures`, `tst_calc_picture_edit_ui`, `tst_calc_ui`
and `tst_calc_menu_export` cover picture fidelity, gestures/dialogs, unchanged
structural fixtures and command export. The carry suites cover the source
theme-asset retention used by the fragment importer. All tests run headlessly;
package gates use `QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd`.

Verification completed on 2026-11-04: all eight named suites passed. The final
four native gates passed together in 11.29 seconds; the final clipboard gate
passed in 28.85 seconds, including foreign HTML-table/image priority and both
window widths. Earlier UI/menu/picture-editing regressions passed without
fixture regeneration. Logs are `/tmp/qindacalc-picture-native-final-tests.log`,
`/tmp/qindacalc-picture-clipboard-final-tests.log` and
`/tmp/qindacalc-picture-clipboard-tests.log`. The final `qindacalc` executable
built with no new compiler warnings. Both clipboard captures were inspected:
three distinct pictures remain after Copy and cancelled Cut, the pasted
picture retains rotation/crop and selection handles, and the strips wrap at
520 pixels. No live desktop application was launched.

Cell-range Paste Picture/Linked Picture, multiple-object selection,
arranging, advanced drawing rendering and the remaining M109 objects stay
open. A cross-window cut uses each document's independent Undo history;
it does not introduce a process-wide coupled Undo command.

## M113 worksheet display/statistics component (D-130)

`tst_calc_display_ui` exercises native View actions through the real window:
painted zeros and gridlines, hidden-heading hit testing, undo, Custom Views,
XLSX schema/reopen, crash recovery, shared formula-bar preferences, sparse and
overlapping selection statistics, and Zoom to Selection. `QQO_GRAB_DIR` saves
`M113_views_1280.png` and `M113_views_520.png` for visual inspection. Run this
alongside `tst_calc_views_ui`, `tst_calc_ui`, and `tst_calc_menu_export`.

Verified on 2026-11-04: `tst_calc_display_ui` passed all six feature cases
(eight QtTest results including setup/cleanup), with the ECMA schema directory
enabled. The existing `tst_calc_ui`, `tst_calc_views_ui`, and
`tst_calc_menu_export` suites passed too; structural fixtures stayed unchanged.
The `M113_views_1280.png` and `M113_views_520.png` captures were inspected:
all View commands retain visible buttons at both widths, the narrow ribbon
wraps, and the formula bar, grid and status bar remain usable. Builds used the
configured `-j24 -l24` limits, without changing MAKEOPTS; no live desktop window
was launched.

## M112 recommendation, report-page and PivotChart gates (D-129, in progress)

`tst_calc_pivot_workflows` checks data-derived recommendations and their
hand-computed previews; text-only Count recommendations; report-filter
selection, hidden items, unique sheet/pivot names, no mutation on invalid
fields, shared-cache refresh and resulting totals. PivotChart cases exclude
subtotals/grand totals, retain hierarchical category captions, update after
filtering, refresh, relocation, sheet rename and line insertion, preserve
chart styles and keep static displayed data after deleting the source.

`tst_calc_io_pivot_m112` writes a native PivotChart and report pages, validates
the complete package against the ECMA-376 schemas, reopens it, filters the
pivot, edits the chart's style, saves/reopens again and verifies chart deletion
removes its drawing part. `tst_calc_io_pivot` retains its imported, untouched
PivotChart byte-preservation gate and verifies edited PivotCharts stay linked.

`tst_calc_pivot_m112_ui` uses the real window at 1280 and 520 pixels. It opens
Recommended PivotTables and Report Filter Pages from persistent actions,
checks actual summary values, creates pages and a PivotChart, tests Undo/Redo
and crash recovery and checks the PivotChart's data-range commands stay
unavailable. With `QQO_GRAB_DIR`, inspect
`qindacalc_m112_{recommended,pages,chart_dialog,chart}_{1280,520}.png`.
`tst_calc_ui` checks the baseline structural fixtures and
`tst_calc_menu_export` validates every exported action against the desktop's
menu validator. The native XLSX artifact is `pivot-edited.xlsx` in the grab
directory for a headless LibreOffice interoperability check.

Verified for the first component: ten relevant suites passed across the
pivot engine, native PivotChart/report-page IO, carry/chart regressions,
menu export and real-window UI, including `tst_calc_io_new_chartsheets` from
the shared chart-sheet fix. The baseline `qindacalc_{1280,520}` structural
fixtures were unchanged. Inspected recommendation, report-page, PivotChart
dialog and chart captures at both widths in
`/home/cabewse/scratch/qqo/xl/m112`; narrow-window insertion reveals the chart
inside the scrollable document viewport with the field pane open. The UI
gate also moves a PivotChart onto a chart sheet, renames its source pivot,
undoes that rename, saves/reopens native XLSX and restores crash recovery.

LibreOffice 25.2.7.2 opened `pivot-edited.xlsx` headlessly and exported its
six-page PDF; pages 2–3 were inspected. The bars retained values 18 and 30.
The floating chart crossed the default portrait page break, and LibreOffice
omitted the literal category labels in its PDF even though the XLSX contains
them and QindaCalc displays them. This consumer difference is recorded;
native Excel is not a gate under D-120.

`tst_calc_pivot_protection` checks shared-cache refresh/group/calculated-field
refusal against a protected report page, including an unchanged recovery
snapshot (cache, all report output and linked chart). It checks explicit
PivotTable permission on protected sheets, read-only use of a protected data
source, partial Refresh All with an independent cache, one Undo/Redo, and
refusal observers seeing the completed permitted transaction. Empty or wholly
failed Refresh All does not dirty the document. Local commands authorize their
actual target sheet; Move also authorizes its destination. A report used as
another cache's data source refreshes in the existing stored-cache order even
when its dependent worksheet moves before it. This follow-up
changes the document contract, with no new screen or structural fixture.
The protection follow-up passed all 18 focused cases plus the existing
`tst_calc_pivot_ui`, `tst_calc_pivot_m112_ui`, `tst_calc_m90_ui` and
`tst_calc_pivot_workflows` suites offscreen with the software backend.

### Calculated-item component

`tst_calc_pivot_item_formula` checks pivot names/quotes, intersections,
positions, scalar functions and invalid worksheet/array expressions.
`tst_calc_pivot_items` uses hand-computed source values for six summary
functions, fractional counts, hidden named inputs, member/value-field scoped
rules, solve order, sorting/filtering positions, source refresh, dependencies,
rename/delete and atomic shared-report collision refusal.
`tst_calc_io_pivot_items` reads an Excel-shaped native cache/table fixture,
checks untouched part bytes, authors/edits/deletes native rules, validates
ECMA schemas and reopens the resulting values. `authored-items.xlsx` is saved
in `QQO_GRAB_DIR` when configured.

`tst_calc_pivot_items_ui` exercises the real editor, direct cell formulas,
multi-cell overrides, solve order, List Formulas, Undo/Redo, recovery and native
save/reopen at 1280 and 520 pixels. Its captures are
`qindacalc_m112_{item_ribbon,item_editor,item_cells,solve_order,formula_list}_{1280,520}.png`.
The protection suite also covers item add/delete against connected protected
reports. Six engine suites, three native IO suites with ECMA schemas and seven
app suites passed: the new formula/item engine and native tests; existing
pivot, values, edit, workflows and IO gates; item editor, shared-cache
protection, prior pivot/workflow/M90 UI, baseline structure and menu export.
All ten new 1280/520 captures were inspected. Commands remain visible in the
wrapped narrow ribbon, both dialogs fit, and the selected cell scope and
solve-order results are readable. Pixel review prompted the formula list to
open at A1 and store its order as numeric cells. The four affected suites passed again after those changes (57 QtTest cases),
including insertion at the formula caret and quoted reserved item/field names;
the six changed dialog/list captures were inspected again. The baseline
structural fixtures remain unchanged.

LibreOffice 25.2.7.2 accepted the authored XLSX and exported a two-page PDF
headlessly. The inspected pivot page omitted the calculated member and showed
the source-only grand total 80 instead of the authored total 165. This is an
external-consumer limitation, not a successful calculated-item semantic gate.
The native schema/round-trip and hand-calculated value checks remain separate.

### Slicer and timeline component

`tst_calc_selectors` checks typed item selection, unplotted-field filtering,
calculated-item operands, atomic connected reports, table AutoFilters, grouped
date reports, a distinct timeline cache, overlapping-cache synchronization,
manual report filters, refresh/new/missing items, calculated-item rename/delete,
source/report identity changes and sheet-copy lifecycle. `tst_calc_selector_paint`
checks calendar hit regions, native styles and detached 1280/520 rendering.

`tst_calc_io_selectors` uses an independently constructed Excel-shaped fixture
with nonmatching native/workbook cache IDs, stable native identities, unknown
sibling views and drawing relationships. It checks authored slicers, table
column identities, distinct timeline caches, manual noncontiguous and relative
date filters, filtering after reopen, untouched native part bytes, edited
caption/settings merges, and deletion without resurrecting a retained view.

The optional extension schema fixture is reproducible with
`python3 tests/support/prepare_selector_schemas.py <ECMA-directory>`. It derives
selector declarations and their type closure from Microsoft's published
MS-XLSX 5.2/5.3/5.4/5.7 schemas; it only resolves schema imports and the shared
ECMA string/GUID types. Set `QQO_OOXML_SCHEMA_DIR` to that directory. The gate
validates native cache/view roots and embedded drawing references before the
ordinary MC fallback/ECMA validation. The directory can also contain the
ChartEx schema for combined-suite verification.

`tst_calc_selectors_ui` exercises the real field chooser, on-sheet filtering,
settings and Report Connections at 1280 and 520 pixels, plus Undo/Redo, native
save/reopen, recovery identities, timeline filtering/PDF output and protected
connected-report refusal. Selected-object guards cover Copy/Cut, cell Paste,
Paste Special, Quick Analysis and Delete without changing latent cells; native
picture paste clears selector selection. Movement, mixed-object picking and
sheet duplication exercise both ordinary and Page Layout views; copies receive
new view/report identities while their shared slicer filters both reports.
The field pane hides during selector selection without changing its preference.
Captures use `qindacalc_selector_{insert,settings,connections}_{1280,520}.png`,
`qindacalc_slicer_{1280,520}.png`, `qindacalc_timeline_{1280,520}.png` and
`qindacalc_selector_stack_{normal,page}.png`.

The component passed 22 suites across the final runs: the three new selector
engine/painter/native suites; nine existing engine suites (pivot, values, edit,
items, M90, tables, structure, filter and drawing order); five existing native
pivot/item/M112/carry/carry-sheet suites; and selector UI, full Calc UI, menu
export, pivot protection and mixed drawing-order UI. The new selector UI suite
passed all nine QtTest cases after the final coordinate repair. Native IO used
the combined ECMA/Microsoft selector schema directory. Builds inherited the
freshly read system limits as `-j24 -l24`; tests used offscreen/software with
`ctest -j24`.

All twelve final real-window captures were inspected: field chooser, settings,
connections, slicer and timeline at 1280/520, plus ordinary and Page Layout
mixed-stack scenes. The two detached painter captures were also inspected.
Dialogs fit, contextual commands remain visible at 520, selector captions are
unobscured, and the narrow timeline shows several readable periods. Baseline
structural fixtures are unchanged. Page Layout emitted existing ruler-binding
warnings on this branch's base; the integration branch carries their separate
M113 notification repair.

Ordinary captions/collapse, scoped formatting, additional item areas/group-
scope conversion and calculated-field deletion remain outside this
installation cutoff. These component gates do not close M112 or Excel parity.

## Native chart sheets without a source package (M112 follow-up)

`tst_calc_io_new_chartsheets` checks a chart sheet created in a brand-new
workbook with no retained input package: schema-valid XLSX, a real chart-sheet
relationship, chart values after reopen and exact picture bytes. Its prepared
drawing fixture adds a text shape and an external hyperlink, then verifies
that all three objects, their order, unique IDs and every relationship survive
the worksheet-to-chart-sheet conversion. `tst_calc_io_xlcharts` remains the
regression gate for imported/edited chart sheets and headless LibreOffice
rendering. Run both with `QQO_OOXML_SCHEMA_DIR` set to the Transitional schemas.


### M110 native ChartEx checkpoint (D-127)

- `tst_chart_modern`: independently specified histogram boundaries, odd-sample
  quartiles, 1.5-IQR outliers, Pareto aggregation and cumulative shares,
  waterfall totals, hierarchy area/angle conservation; sparse source-shaped
  ChartEx, formulas/cache refresh, native edits and kind conversion; a rendered
  seven-family contact sheet under `QQO_GRAB_DIR`.
- `tst_calc_io_modern_charts`: all seven native kinds saved/reopened, correct
  ChartEx content types and relationship targets, multi-level categories,
  untouched-byte carry, cache refresh, imported edits and classic/ChartEx
  conversion. `QQO_OOXML_SCHEMA_DIR` may include `chartEx.xsd` in addition to
  ECMA schemas; the native schema imports `dml-main.xsd` and
  `shared-relationshipReference.xsd`.
- `tst_calc_charts_ui`: modern histogram/total controls at 1280 and 520 pixels,
  recommendations from selected observations and one-step undo/redo; existing
  Insert/Change Chart Type tests exercise the extended catalogue.
- Inspect the modern chart contact sheet and wide/narrow Format pane grabs.
  Shared-reader support alone does not close Show/Write's native-chart editing
  gate, and older-consumer fallback rendering remains a separate check.


M110 checkpoint verified on 2026-11-04: `tst_chart_kinds`, `tst_chart_doc`,
`tst_chart_modern`, `tst_calc_io_modern_charts`, `tst_calc_io_new_chartsheets`,
`tst_calc_io_xlcharts`, `tst_calc_charts_ui`, `tst_calc_ui` and
`tst_calc_menu_export` passed. The affected modern UI rows were repeated after
final rendering/interchange repairs. Native and ECMA schema validation was
enabled; the legacy IO suite also ran its headless LibreOffice gate. Reviewed
the seven-family gallery, Insert Chart at 1280/520 and histogram/waterfall
Format panes at 1280/520. Automatic category numbering, explicit-axis clipping,
raw observation filtering and chart-sheet picture retention have regressions.
No initial-window fixture changed. This verifies the checkpoint, not the
remaining M110 capabilities listed in `qindacalc.md`.


### Chart copies and related assets (D-127)

- `tst_calc_chart_copy` checks classic and native independent trees, quoted
  sheet names and unions, unqualified references, external references,
  untouched source charts, copied/noncopied PivotChart bindings and source
  anchor ownership.
- `tst_calc_io_chart_copy` saves and reopens copied classic/native charts on
  worksheets and newly created chart sheets. Both source and copy retain a
  linked PNG and implicit chart-style part byte for byte; every relationship
  resolves, package schemas validate, and only the copied source cells change
  the duplicate's live values.


### M110 grouped samples and native formatting

- `tst_chart_modern` checks grouped box medians and distinct hierarchy paths,
  per-series quartiles, preservation of producer layout extensions, short
  hierarchy leaves and direct-parent residual weights. It validates all
  fourteen native style variants and eleven layouts, and captures style and
  grouped/ragged contact sheets.
- `tst_calc_io_modern_charts::perSeriesFormattingRoundTrip` saves/reopens
  independent series settings and native gradients, retaining live values.
- `tst_calc_charts_ui::modernFormattingPreservesSeriesOptions` exercises
  fill-only edits, selected-series visibility, undo/redo and the Format pane
  at 1280 and 520 pixels. Inspect both grabs before committing.

The grouped-sample/native-format component passed nine core/IO suites with
ChartEx/ECMA schemas and the legacy LibreOffice gate. The real-window modern
controls, selected-series option preservation and classic element/style
regressions passed seven QtTest cases with no skips. Reviewed the 1280/520
box-options panes, grouped/ragged and seven-family contact sheets, fourteen
styles, and the layout with minor grids. Pixel review caught the vertical
axis-title clipping; the corrected title was rendered and inspected again.

## Shared native drawing placement (D-153 prerequisite)

`ImageSpec` now uses `DrawingAnchor`; its public picture geometry adapters keep
positive-size validation and the existing picture behavior. Verify with
`tst_calc_io_pictures`, `tst_calc_io_carry`, `tst_calc_io_carry_sheet` and native
chart-sheet/ChartEx/PivotChart IO suites with `QQO_OOXML_SCHEMA_DIR` set. The
ongoing native shape gate also exercises zero-height connectors, cross-sheet
cell moves, sheet insertion/move/removal and placement policy. These checks
verify the common contract, not completion of native drawing authoring or
Excel parity. This prerequisite changes no window chrome or fixture.
## M113 workbook appearance and metadata component (D-130)

`tst_calc_io_themes` checks linked colors/fonts/rich text, explicit formatting,
conditional scale/bar/dxf colors, saved color criteria, independently imported
effects and their separate assets, asset-bearing theme
XLSX/THMX round trips, missing resources and replacement-theme isolation.
`tst_calc_io_background` checks multiple native backgrounds, deletion after
reopen, older recovery hydration and invalid media names. Generated files run
through the ECMA-376 schema gate.

`tst_calc_workbook_ui` exercises staged properties, undo/save/recovery, document
font changes without altering app defaults, background painting and nonprinting,
editor drafts across display geometry changes, and real dialogs/ribbon at 1280
and 520 pixels. Capture names begin `M113_layout_`, `M113_properties_`,
`M113_theme_colors_`, `M113_theme_fonts_` and `M113_file_`. Run it with the existing display,
structural, menu-export, print, formatting-data and conditional/filter IO suites.
Verified on 2026-11-04: all 13 selected suites passed across the final runs:
`tst_calc_io_themes`, `tst_calc_io_background`, `tst_calc_io_styles`,
`tst_calc_io_rules`, `tst_calc_io_filter`, `tst_calc_io_kept`,
`tst_calc_workbook_ui`, `tst_calc_display_ui`, `tst_calc_ui`,
`tst_calc_menu_export`, `tst_calc_format_data_ui`, `tst_calc_print_ui`,
and `tst_calc_clip_html_ui`. The final UI/workbook rerun passed 2/2 in
128.31 seconds; its workbook suite passed eight feature cases (10 QtTest
results including setup/cleanup). The theme IO suite covers seven feature
cases and the background IO suite four. ECMA schemas were enabled. The
structural fixtures remained unchanged, and the ribbon/menu gate verifies
that every new command is reachable, including Properties on the File ribbon.

Inspected all 12 captures at 1280/520: File, Page Layout, View, Properties,
Theme Colors and Theme Fonts. Buttons remain visible in the narrow ribbons,
the palette and font fields fit their dialogs, and the existing Show group
is now distinct from Worksheet Display. All builds used the actual configured
`-j24 -l24` limits. The installed ccache launcher uses its existing settings;
no software was installed and no window was launched into the live session.

### M110 native labels and point styling

- `tst_chart_modern_labels` reads an independent source-shaped label
  collection with a hidden point, inherited text color and per-point format;
  checks preservation during edits/hide/show; validates native schemas; and
  compares visible/hidden output for six layouts. Its contact sheet is
  `modern-labels.png`. The box stroke gate checks that a point fill retains
  the series outline and that whiskers follow the chosen stroke.
- `tst_calc_io_modern_charts::nativeLabelsRoundTrip` saves/reopens label
  content, separators, formats and hidden points, then hides the collection
  and checks the second reopen.
- `tst_calc_charts_ui::nativeLabelControls` clicks the real show checkbox,
  checks undo/redo and the hierarchy defaults, and captures label options at
  1280/520. Native controls omit the unsupported classic legend-key option.

Native labels/point styling passed five core/native IO suites with ChartEx
and ECMA schemas. Final wide/narrow native-label and per-series-option UI
rows passed six QtTest cases; the classic element/style UI regression also
passed. The label test now checks that Hide keeps the editor selected and
undo/redo updates the visible checkbox. Reviewed the 1280/520 label panes,
box formatting, the six-layout visible/hidden contact sheet and corrected
multiline treemap banner/full-circle sunburst output.

## Shared mixed drawing stack (D-156)

- `tst_calc_drawing_order`: mixed source ordinals, hidden-object inventory,
  sheet isolation, new-object ordering, recovery and independent provenance.
- `tst_calc_io_shapes`: reordered shapes/pictures/new chart, then a carried
  chart reordered on the second schema-validated save; connector endpoints
  retain IDs. A boundary fixture preserves picture ID 4294967294.
- `tst_calc_drawing_order_ui`: intersecting picture/chart/shape surfaces use the
  same screen pixel, click and PDF order at 1280/520 in Normal and Page Layout.
- Existing chart-source/anchor/primary-sheet, native drawing, view/template,
  Quick Analysis, window fixture and menu suites gate the combined source.

All 22 combined engine/IO/window suites passed with native schemas enabled.
The full chart UI gate completed in 457.16 seconds; a sampled stack showed Qt
QML garbage collection rather than a blocked worker. The legacy-rank follow-up
passed four engine/IO suites, the final affected stack/clipboard UI pair, and
the added schema regression for unspecified legacy type order. Reviewed all
four Normal/Page Layout 1280/520 stack captures and the green/red PDF pages;
screen picking and printed surfaces agree. Base-window fixtures and panel
export passed. Build commands retained configured -j24 -l24 equivalents.

## Preset geometry and shape transfer (D-154/D-155)

- `tst_ooxml_geometry`: all 187 presets at three aspect ratios; independent
  coordinate/arc endpoints, adjustment defaults, text bounds, holes, layer
  flags and invalid-guide fallback.
- `tst_drawing_doc`: schema-valid native presets, four rendered contact sheets,
  literal tint/shade colors, shared gradient coordinates and strokes above
  later background fills. Both shared geometry suites passed after the final
  stroke-order fix. All four contact sheets were inspected; marker details
  on chartPlus/chartStar/chartX were rechecked after that fix.
- `tst_calc_shape_package`: native rich-text/locks/language/assets, no unrelated
  workbook content, legacy alt text, source font/color defaults and alpha,
  connector detachment, malformed-fragment refusal and repeated XLSX schemas.
- `tst_calc_shape_clipboard`: copy/move UUIDs, source/destination Undo with an
  observer edit, protected/out-of-bounds/stale/forged cuts, cancellation and
  source destruction, native noMove, raster-preview precedence and actual
  1280/520 menu/text/ribbon interaction. Pixel comparisons verify that horizontal,
  vertical and combined flips preserve native text direction at two rotations.
- Picture package/clipboard regression gates cover the shared theme-fragment
  and cross-window history extraction. Calc anchor, shape/editor, template,
  Quick Analysis and pivot-item gates cover the integrated checkpoint;
  Show/PPTX and Word drawing gates cover shared-library consumers.

The combined pass found omitted native lock attributes were being read as true;
the shared default is now false and independent flags are tested directly.
Visual review then caught mirrored native text after a shape flip; geometry and
text transforms are now separate. All 24 named suites passed across the combined
and final affected reruns with ECMA schemas enabled. The final four-suite pass
covered the native drawing renderer, shape clipboard, shape editor and drawing
printing; all passed in 42.33 seconds. Reviewed all four catalogue contact
sheets, readable flipped text at 1280/520, narrow rich-text editing, template
gallery and Quick Analysis, shared Word drawing output and first/last clipped
print pages. No live desktop launch or installation occurred. These entries do
not describe a completed M109 milestone.

## Native shape/text-box component (D-153)

The component adds native `sp`/`cxnSp` storage/editing, shared DrawingML text
and painting, mouse/keyboard editing, inline rich text, structural edits,
Undo/recovery, accessibility metadata and printing. It does not finish M109.

- `tst_drawing_doc`: immutable native edits, retained theme/run properties,
  ranges, invalid XML text refusal, ordinary open shapes versus connectors,
  missing imported text bodies and ECMA validation.
- `tst_calc_io_shapes`: independent source XML, connector IDs across source
  moves/deletion/new objects, relationships, repeat saves, structural remaps,
  accessibility inventory and alt-text edit/reload/hydration.
- `tst_calc_shapes`: atomic commands/refusals, native locks, Undo/recovery,
  duplicate-sheet identity/remaps and text AutoFit in one edit.
- `tst_calc_shape_edit_ui`: 1280/520 insertion, actual double-click editing,
  range formatting/local Undo, Save while focused, stale draft/dialog guards,
  soft breaks, move/resize/nudge/delete and all four Format Shape tabs.
- `tst_calc_pictures_ui`: rotated native shapes across four printed pages,
  repeated-title clipping, print/hidden flags, monochrome and PDF text.
- Existing picture clipboard/editor, spelling, UI fixtures/menu export,
  native picture/carry/ChartEx/accessibility/inventory and Show/PPTX suites
  are the integration gates. The picture-package regression additionally
  tests a theme asset ID colliding with the old drawing package's ID.

The updated 1280/520 structural fixtures add the hidden native text editor.
The input test waits for the insertion dialog to become invisible; `opened`
becomes false before its modal closing transition has ended. A native
connector now follows shared live placement after row deletion (both markers
land on the first surviving row), while fully deleted opaque source anchors
are removed by carry. Exact Excel full-anchor deletion semantics remain a
conformance follow-up; the native save/reload gate verifies no duplication.

### D-153 shared PDF text-extraction issue — open

On installed Qt 6.11.1, requested Calibri resolves to Carlito. PDF glyphs paint
correctly, but Poppler extracts `Native shape label` as `Na ve shape label`.
This reproduces with plain `QPainter::drawText` and three independent
`QTextLayout` configurations, without any Office library. The diagnostic is
`tests/manual/qt_pdf_text_probe.cpp`; compile it against Qt6Gui/Qt6Core, pass an
existing scratch directory, and inspect each PDF with `pdftotext -raw`.
This remains unresolved, including for other apps using that Qt/font route.
The print integration gate requests Sans Serif explicitly when asserting
searchable PDF text; it does not count the Calibri-substitution defect as fixed.

The November 5 follow-up diagnostic reproduces all four failures with default
font features and extracts the full text in all four modes when optional
`liga`/`clig` features are disabled. This isolates a ligature-to-Unicode issue;
no production font-policy workaround has been applied or counted as a fix.

Final component validation passed all 20 named integration suites across the
final runs (the corrected inventory case and explicit-font print case were
rerun separately), with ECMA schemas enabled. The last 1280/520 dialog pass
also covered the alt-description accessible label. Inspected insertion,
inline text, rotation and all four Format Shape tabs at both widths; checked
the updated base-window fixtures and printed clipping/repeated-title images.
All build commands inherited the actual configured `-j24 -l24` equivalents;
no live desktop window or software installation was used. The remaining
`office_docx` consumer rebuild belongs to M110's upcoming Show/Write integration.

### M110 chart placement and drawing identity

- `tst_calc_chart_anchors`: moving, resizing and absolute placement, one-pass
  row/block/cross-sheet geometry remaps, end-marker overflow refusal, absolute
  cut positions after grid changes, unlocked-object protection, copied UUIDs
  and complete/legacy flattened anchor JSON.
- `tst_calc_io_chart_anchors`: producer-shaped one/two/absolute anchors,
  `editAs`, fractional EMU offsets, unusual namespace prefixes, nested zero
  graphic transforms, top-level and inner MC choices, no fallback duplicates,
  changed dimensions and row insertion, two saves/reopens, native creation,
  copied frame hyperlinks/unknown locks, schema and relationship validation,
  inherited drawing-root compatibility declarations, and atomic save refusal
  for missing frame relationships or nested assets.
- `tst_calc_charts_ui::chartPlacementControls` at 1280 and 520: real placement
  controls, one-step undo/redo, dynamic and fixed grid frames, ratio-preserving
  resize, protected edits and recovery. `tst_calc_charts_sheet` additionally
  verifies stable selection after preceding/selected chart deletion.
- `tst_calc_print_ui::chartPrintingHonorsObjectFlags` checks PDF text for a
  printable chart and its absence when hidden or excluded from printing.

The checkpoint also reruns picture placement/carry, chart copying, classic and
native chart IO, chart sheets, chart mouse gestures and menu/export gates.
Verified on 2026-11-05: seven engine suites and thirteen IO/window targets
passed across the final runs, including ECMA/ChartEx schemas and the headless
LibreOffice chart gate. The initial run caught a lost inherited compatibility
declaration; its repair passed the new source-shaped IO gate. Two test fixtures
were corrected to choose explicit cell placement and a valid one-column
histogram, then their complete suites passed. Baseline structural fixtures and
menu export stayed green. Both 1280/520 placement captures were inspected;
controls are visible/readable at the narrow width. Native fallback-image
generation and the wider M110 scope remain open.

## M113 native template component (D-130)

`tst_calc_io_templates` checks native `.xltx`/`.xltm` content types (including
uppercase extensions), workbook/formula/theme preservation, macro-enabled
project byte retention and explicit macro-free export warnings. Every written
fixture is checked against the configured OOXML schemas.

`tst_calc_templates_ui` exercises the real OfficeApplication/CalcWindow path:
independent ordinary windows; source-file and dirty-origin preservation; Undo
and untitled recovery; ordinary Save after template creation; repeated template
Open beside an in-flight ordinary Open; failure feedback; local-source anchoring
without fetching or rewriting opaque targets; detached export history; and VBA
retention without automatic execution, stable colliding names and CSV starter
compatibility. The File ribbon and gallery are captured
at 1280 and 520 pixels as `M113_templates_{file,gallery}_{1280,520}.png`.
Run these with Calc UI/menu, DocumentHost, OfficeWindow and recovery-flow
regressions. The first five gates passed on 2026-11-05: native template IO
(with schemas), VBA IO, DocumentHost, OfficeWindow and recovery flow (89.96 s).
All component targets compile. The final template UI suite passes all nine
feature cases, including the shipped CSV-starter compatibility path. Gallery and
File captures were inspected at both widths; controls and file paths fit.


## M113 Quick Analysis and current-font follow-up (D-130)

`tst_calc_quick_analysis_ui` verifies numeric totals in both directions,
percentage values/formats as one Undo, cumulative totals, occupied/merged/
protected output refusal, detached preview pixels with source/undo/recovery
preservation, zero calls to a live counting UDF during previews, and native
conditional rules/charts/tables/sparklines after XLSX schema checking and reopen.
The actual selection button and all five popover categories are exercised at
1280 and 520 pixels; formatting/totals/live-preview captures use `M113_quick_*` names. Button bounds
are asserted inside the popover, including its initial category.
`tst_calc_workbook_ui::missingCurrentFontRemainsHonestInRibbon` checks that an
unavailable current font retains its real name in the Home picker and after Undo.
Calc UI/menu fixtures and the relevant formatting/chart/sparkline regressions
remain companion gates. All 14 selected suites passed across the final runs on
2026-11-05. The last four-suite rerun (Calc UI, menu export, templates and Quick
Analysis) passed in 132.35 s. Quick Analysis passes six feature cases; the
workbook UI passes nine, including unavailable-font display. Structural fixtures
add only the hidden selection button at each width. Inspected all 12 current
captures: File, template gallery, Quick Analysis formatting/totals/live preview,
and the main window at 1280/520. Initial popover clipping was repaired and the
final controls are contained; preview fills remain visible inside the selection
frame. Runtime checks use offscreen/software rendering and configured OOXML
schemas. No live-session application launch was used.

### M110 native series/data editing

`tst_chart_native_data` covers hidden/unmodelled entries, shared/literal data,
series identity, no-op/invalid-request atomicity, styled Pareto companions,
full unsigned data IDs, hierarchy size dimensions and cache metadata. Native
chart schema validation now applies the same ECMA markup-compatibility
preprocessing as classic chart validation. `storedSeriesDataRoundTrips` checks
two XLSX saves/reopens without losing hidden series or literal observations.
`tst_calc_chart_sources` covers scoped/chained names, dynamic ranges, array
constants, cached external values, visibility and cacheless native dimensions.
The cacheless `_xlchart` fixture follows the public LibreOffice chart2 native
fixtures and verifies live values before and after a schema-valid XLSX save.
The actual-window `nativeStoredDataEditing` rows at 1280/520 exercise the
stored-values hint, name edits, replacement by a defined name and an array,
no-op acceptance and undo/redo, with captures.
This component does not complete the remaining M110 fallback and rendering work.

Native-data checkpoint verified on 2026-11-05: seven shared/engine/IO suites
passed with the ChartEx schemas enabled (`tst_chart_native_data`,
`tst_chart_modern`, `tst_chart_modern_labels`, `tst_chart_doc`, `tst_chart_kinds`,
`tst_calc_chart_sources`, `tst_calc_io_modern_charts`). The final two source/IO
suites passed again after scalar-error validation. The focused real-window run
passed both stored-series sizes plus the classic Select Data regression; the
final placeholder polish passed both sizes again. The 1280/520 captures were
inspected: every field/action remains visible and the stored-values hint fits
at 520 pixels. A case-sensitive test assertion was corrected after the hint's
capitalization changed; no production failure was hidden.

The 2026-11-05 native-source read-only follow-up passed the complete
`tst_calc_chart_sources` suite after consuming the combined D153/D154/D155
shared drawing source. Its callback probe verifies zero enabled UDF calls
through direct expressions, names, named lambdas, live chart models and cache
refresh. Direct/named/lambda RAND-family expressions leave the global RNG
unchanged; cached worksheet results remain available.

### M110 chart-sheet primary identity and flags

The source-shaped `chartSheetPrimaryFlagsLinksAndConnector` case removes the
old worksheet's provenance, moves a native chart to a new chart sheet, and
writes a connector targeting its original unsigned drawing ID. It checks the
new primary ID, uniqueness, remapped connector endpoint, hyperlink and unknown
lock retention, fractional frame and visibility/protection/printing/aspect
flags through two saves. The second save changes flags on the imported
primary without changing its geometry. The shared writer also accepts the
full unsigned cNvPr ID range.

Verified on 2026-11-05: all six complete IO suites passed with ECMA/ChartEx
schemas (`tst_calc_io_chart_anchors`, `tst_calc_io_new_chartsheets`,
`tst_calc_io_modern_charts`, `tst_calc_io_shapes`, `tst_calc_io_xlcharts`,
`tst_calc_io_chart_copy`), including the headless LibreOffice chart gate.
No UI controls changed in this component. Fallback images and shared Show/Write
modern-chart editing remain active M110 work.

### M110 native compatibility images

`tst_calc_io_chart_fallbacks` verifies real PNGs for all seven native kinds,
correct `fallbackImg`/drawing relationships, one logical object ID across MC
branches, native reopen without extra pictures, producer-shaped nested/outer
alternatives, explicit worksheet dimensions, refreshed pixels and bounded media
counts through repeated edits. A child QCoreApplication verifies the no-font
warning contract. Unknown native features retain the existing image. The
headless LibreOffice case selects the ECMA fallback branch, exports PDF and
checks rendered color pixels. `tst_ooxml` separately verifies contextual
unqualified fallback relationship remapping. The schema fixture uses the
current Microsoft CT_ChartSpace optional version/featureList/fallbackImg fields.

The visual check inspected all seven exported chart images and the older-reader
LibreOffice PDF raster. It caught the funnel legend using one series color for
all stages; the reader now sets per-point colors and the dedicated legend gate
checks default and explicit point colors. Native model and anchor regressions
remain companion gates. No window chrome changed in this component.

Compatibility-image checkpoint verified on 2026-11-05: seven unique suites
passed across the final runs (`tst_ooxml`, `tst_chart_modern_labels`,
`tst_calc_io_chart_fallbacks`, `tst_calc_io_chart_anchors`,
`tst_calc_io_modern_charts`, `tst_calc_io_chart_copy`,
`tst_calc_io_new_chartsheets`). The final fallback suite includes the live
LibreOffice PDF raster gate and the unknown-feature preservation case. All
native IO gates used the current ECMA/ChartEx schemas. All seven PNGs plus the
LibreOffice page were inspected. The first compilation failure was confined
to a test include; production sources compiled cleanly.

## M113 editable Page Layout, native views and output preparation (D-130)

`tst_calc_pagelayout` compares separable editable page bands with actual print
pagination, including scaling, titles, manual breaks and multiple areas; the
XFD1048576 sparse fixture has millions of logical pages but only linear axis
storage. Blank sheets and cells beyond a print area remain editable without
changing actual printing. Existing print-layout and XLSX view suites remain
regression gates.

`tst_calc_display_ui` exercises a real cell editor on a later page, independent
per-mode zoom, offscreen range geometry/Zoom to Selection, Undo retaining the
current view, ruler visibility and margin changes. It checks native XLSX schemas,
reopen, Custom Views, and recovery for page mode/zooms/ruler/White Space and
workbook scrollbar/tab flags. `M113_page_layout_{1280,520}.png` and the updated
View-ribbon captures are the visual gates; structural fixtures include the two
hidden rulers in Normal view. Page paper, header/footer text and rulers were
inspected at both widths; narrow ribbon commands remain present.

`tst_calc_templates_ui` now exports pending cell and native DrawingML text
drafts and checks the reopened native template. Refused validation keeps the
draft and prevents template/Print output; correcting the entry permits PDF
output. `tst_document_host`, existing Calc UI/views/Print/native-shape suites,
Quick Analysis and menu export cover the shared hook and grid changes.

Remaining M113 work is tracked explicitly in `docs/plans/excel-parity.md`.

Checkpoint verification on 2026-11-05: all 11 targeted suites passed across the
final runs. The final six UI suites passed together in 172.42 seconds after the
QML font-binding repair. The 1280/520 Page Layout, View ribbon and normal-window
captures (six PNGs) were inspected; structural fixtures match. No live desktop
window was launched and no software was installed.

## M113 Options, AutoCorrect, proofing and personal templates (D-130)

`tst_calc_autocorrect` covers token/case behavior, Unicode positions, symbols,
capitalization exceptions, formula syntax/string literals, addresses and size
limits. `tst_calc_options_ui` covers atomic invalid-draft refusal and settings
reopen, dialog Cancel and propagation to two windows, formula-bar routing when
in-cell editing is disabled, Enter/Shift+Enter, fixed decimal input/Undo, wheel
zoom and personal-template command identity across folder changes. It captures
all four Options categories at 1280 and 520 as `M113_options_<page>_<width>.png`.

`tst_calc_spelling_ui` adds repeated-word deletion/Undo, shared dictionary add/
remove and AutoCorrect commands. Native DrawingML fixtures check immutable
published parts, preserved assets/body properties and formatting between two
corrections, plus object-protection refusal. Native editor-draft Change All is checked through
Spelling Undo and Ctrl+Z after the dialog closes, each restoring the original rich
text in one step. Invalid NumberField drafts block OK and reset on reopening.
The header-asset cache fixture
counts its loader calls across 100 frames, unchanged cells/equal source bytes,
worksheet source changes and replacement/cleared packages.

The existing templates, Quick Analysis, grid/menu, display/custom-view, print,
validation and formula-completion suites are regression gates for these input
and preference changes. Structural fixtures and all Options/Spelling captures
must be reviewed before committing. No live-session launch or software install
is part of this verification.

Verified 2026-11-05: all 13 targeted suites passed across their final runs:
AutoCorrect, Options, spelling, templates, Quick Analysis, Calc UI, menu export,
display, views, print, validation rules, completion and native shape editing.
The final full Options suite passed in 63.19 seconds; its final capture-only
pass took 18.031 seconds. The menu validator, ribbon squeeze and structural
fixtures pass. The eight Options-category images, two File-ribbon images and
eight dark/light Spelling images at 1280/520 were inspected under
`/home/cabewse/scratch/qqo/xl/m113`. Final run logs are
`/tmp/qinda-m113-options-{final,menu,reset,capture}-tests.log`; the reset and
capture runs supersede the earlier Options NumberField-reopen failure, and
the menu run supersedes the initial duplicate action/ribbon and spelling
expectation failures. No live-session launch or software install occurred.

Integration follow-up: the selector Page Layout gate exposed ruler visibility
binding loops during grid geometry updates. `pageLayoutRulersDoNotReenterVisibilityBindings`
now fails on binding-loop warnings and repeatedly changes mode, ruler visibility,
cursor and zoom at 1280/520, checking both rulers and restored normal margins.
Its dedicated mode notification repair is queued for the root combined build;
this follow-up has not been built or run in the M113 worktree.

## 2026-11-05 current-lane delivery integration

The current installation cutoff in `docs/plans/excel-parity.md` is integrated
through product commit `6924a2e`: D-153–D-156 native drawings, M110 native
data/frames/compatibility images, M112 native slicer/timeline controls, and
M113 Page Layout/views/Options/proofing/templates. Untouched milestone backlog
remains open; this delivery does not declare complete Excel parity.

Built QindaCalc and 36 selected integration targets together with the freshly
read configured `-j24 -l24`. All 36 suites passed together in 192.31 seconds,
with the ECMA, current ChartEx and five Microsoft selector extension schemas
enabled. The gate covers native selector/pivot/carry/modern-chart file IO,
selector model/painting, Page Layout, Options/AutoCorrect/proofing/templates,
Quick Analysis, full Calc UI and menu export, native shape editing, picture
and shape clipboard, mixed drawing stacking, printing and protection.
The dedicated repeated ruler/mode-toggle regression passes at 1280 and 520;
the final selector suite includes Normal/Page Layout movement and stacking,
sheet copies, preserved field-pane preferences and latent-cell transfer guards.

Reviewed the integrated 520px Page Layout, selector stacking and AutoCorrect
captures, in addition to the component-wide 1280/520 and PDF/image reviews
recorded above. Structural fixtures pass. The headless run used offscreen Qt
and software rendering; no live desktop window was launched. Local receipts:
`/tmp/qindacalc-release-build.log`, `/tmp/qindacalc-release-tests.log`, and
`/tmp/qindacalc-release-grabs/`. These source gates precede the separate
Portage package build, installation and installed-executable smoke test.


## QindaBooks accountant and agent control (D-157)

Automated gates: `tst_qindabooks_agent` (explicit public-service coverage,
ledger/payment/refund/credit paths, audit/lock/retry/revision/read contracts,
paging, file output and Save As), `tst_qindabooks_navigation` (all routes and
name-linked histories, modal protection/discard, human credit/refund dialogs
at 1280/520), and `tst_qindabooks_agent_transport` (real headless app process,
installed CLI and MCP, both launch grants, argument stdin and retry replay).
The Mercury/Stripe gates switch companies between remote effects and replies,
and between keyring writes and completion. Even a Save As copy with the same
UUID/row IDs receives no late posting/settings/link; old-file destruction and
already-created remote-link feedback are covered.
The existing Books engine, I/O, payroll, connection, menu/ribbon, dialog and
structural gates remain required. Review the saved center/refund PNGs as well
as the updated structural fixtures.

2026-11-11 qualification on qinda: all 50 Books/I-O/Payroll suites passed
against Portage-installed QindaTK r22; its four agent/scoped-agent suites also
passed. Reviewed customer/vendor centers and customer-refund forms at 1280 and
520 pixels, including full dates and money columns, narrow table scrolling,
selected-name context and accessible posting controls. The agent gate also
rejects nested decimal ID overflow before it can become a new-record request.

Manual adoption checks require explicit permission to launch into a live
session: accountant completion of the representative workflows; panel and
command-search navigation; keyboard access to every center; choosing a
register and report drill-down; grant/revoke from the native AI menu; actual
keyring/provider and printer behavior. Never substitute offline tests for live
bank transfers, tax filing, actual printed checks, or the entire advanced
QuickBooks capability catalog. Required remaining product work is tracked in
[the parity program](plans/books-parity.md).
