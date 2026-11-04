<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# QindaCalc: Solver, sparklines and everyday Excel tools

M114 / D-131 adds macros: VBA projects read and written, the Visual Basic
editor, a bounded VBA runtime over the Excel object model, macro security,
user-defined functions and the Developer tab
([below](#m114-macros-and-the-developer-tab)).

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
  ActiveSheet, Save, Saved, Protect, Unprotect and ProtectStructure.
- Worksheets and Sheets: Item, Count, Add, Delete, Copy, Move, Name,
  CodeName, Index, Visible, Activate, Select, Range, Cells, Rows, Columns,
  UsedRange, Protect, Unprotect, Calculate, Evaluate, Paste and
  ShowAllData.
- Range: Value, Value2, Formula, FormulaR1C1, FormulaLocal, Text,
  NumberFormat, HasFormula, Address (every argument), Row, Column, Rows,
  Columns, Cells, Count, Item, Offset, Resize, End, CurrentRegion,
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

## Verification

Synthetic test files contain no owner records. Run the calc_engine,
calc_io and qindacalc ctests headlessly with
`QQO_OOXML_SCHEMA_DIR=/home/cabewse/scratch/qqo/ecma-xsd` to activate the
ECMA schema gate. See [verification.md](verification.md) for exact results,
reviewed grabs and manual checks. No live desktop application is launched
by these tests.
