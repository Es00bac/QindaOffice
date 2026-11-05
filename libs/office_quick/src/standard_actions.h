// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>


namespace QindaOffice::Quick {

// The suite-standard action objectNames (menu-export activation identity).
//
// AGENT-CONTRACT: these strings are how the panel's dbusmenu endpoint and any
// saved keybindings address a command; they must never be renamed or reused
// for a different command (mirror: text-editor.md action table). Add new
// ids for new commands.
namespace ActionId {
inline const char kFileNew[] = "fileNewAction";
inline const char kFileOpen[] = "fileOpenAction";
inline const char kFileCloseWindow[] = "fileCloseWindowAction";
inline const char kFileSave[] = "fileSaveAction";
inline const char kFileSaveAs[] = "fileSaveAsAction";
// D-114: Google Drive Open / Save, in every document app (libs/office_cloud).
inline const char kFileOpenFromDrive[] = "fileOpenFromDriveAction";
inline const char kFileSaveToDrive[] = "fileSaveToDriveAction";
inline const char kFilePrint[] = "filePrintAction";
inline const char kFilePrintPreview[] = "filePrintPreviewAction";
inline const char kFileQuit[] = "fileQuitAction";
inline const char kEditUndo[] = "editUndoAction";
inline const char kEditRedo[] = "editRedoAction";
inline const char kEditCut[] = "editCutAction";
inline const char kEditCopy[] = "editCopyAction";
inline const char kEditPaste[] = "editPasteAction";
inline const char kEditSelectAll[] = "editSelectAllAction";
inline const char kEditFind[] = "editFindAction";
inline const char kEditReplace[] = "editReplaceAction";
inline const char kEditFindNext[] = "editFindNextAction";
inline const char kEditFindPrevious[] = "editFindPreviousAction";
inline const char kViewZoomIn[] = "viewZoomInAction";
inline const char kViewZoomOut[] = "viewZoomOutAction";
inline const char kViewZoomReset[] = "viewZoomResetAction";
inline const char kViewShowMenuBar[] = "viewShowMenuBarAction";
inline const char kViewShowToolBars[] = "viewShowToolBarsAction";
inline const char kViewShowStatusBar[] = "viewShowStatusBarAction";
// M40 (D-041): the ribbon's one-row mode, and the command search.
inline const char kViewCompactRibbon[] = "viewCompactRibbonAction";
inline const char kHelpSearchCommands[] = "helpSearchCommandsAction";
inline const char kAiAssistant[] = "aiAssistantAction";
inline const char kAgentDisconnect[] = "agentDisconnect";
inline const char kAgentRead[] = "agentRead";
inline const char kAgentEdit[] = "agentEdit";
inline const char kSettingsPreferences[] = "settingsPreferencesAction";
inline const char kSettingsRestorePrevious[] = "settingsRestorePreviousAction";
inline const char kHelpAbout[] = "helpAboutAction";
inline const char kHelpAboutQt[] = "helpAboutQtAction";

// Rich-text formatting commands (QindaWrite; shared with any text host).
inline const char kFormatBold[] = "formatBoldAction";
inline const char kFormatItalic[] = "formatItalicAction";
inline const char kFormatUnderline[] = "formatUnderlineAction";
inline const char kFormatStrikeOut[] = "formatStrikeOutAction";
inline const char kFormatTextColor[] = "formatTextColorAction";
inline const char kCalcFillColor[] = "calcFillColorAction";
inline const char kFormatClearFormat[] = "formatClearFormatAction";
inline const char kFormatAlignLeft[] = "formatAlignLeftAction";
inline const char kFormatAlignCenter[] = "formatAlignCenterAction";
inline const char kFormatAlignRight[] = "formatAlignRightAction";
inline const char kFormatAlignJustify[] = "formatAlignJustifyAction";
inline const char kFormatListBullet[] = "formatListBulletAction";
inline const char kFormatListNumbered[] = "formatListNumberedAction";
inline const char kFormatIndentMore[] = "formatIndentMoreAction";
inline const char kFormatIndentLess[] = "formatIndentLessAction";
inline const char kFormatHighlight[] = "formatHighlightAction";
inline const char kFormatSuperscript[] = "formatSuperscriptAction";
inline const char kFormatSubscript[] = "formatSubscriptAction";
inline const char kFormatGrowFont[] = "formatGrowFontAction";
inline const char kFormatShrinkFont[] = "formatShrinkFontAction";
inline const char kFormatLineSpacingSingle[] = "formatLineSpacingSingleAction";
inline const char kFormatLineSpacingOneHalf[] = "formatLineSpacingOneHalfAction";
inline const char kFormatLineSpacingDouble[] = "formatLineSpacingDoubleAction";

// Document-building commands (QindaWrite inserts; app-specific inserts
// keep their own stable ids below).
inline const char kInsertTable[] = "insertTableAction";
inline const char kInsertImage[] = "insertImageAction";
inline const char kInsertColumns[] = "insertColumnsAction";
inline const char kInsertPageBreak[] = "insertPageBreakAction";
inline const char kInsertDate[] = "insertDateAction";
inline const char kInsertTime[] = "insertTimeAction";
inline const char kInsertSymbol[] = "insertSymbolAction";
inline const char kInsertHorizontalRule[] = "insertHorizontalRuleAction";
inline const char kInsertHyperlink[] = "insertHyperlinkAction";
inline const char kToolsWordCount[] = "toolsWordCountAction";
inline const char kInsertFootnote[] = "insertFootnoteAction";
inline const char kInsertToc[] = "insertTocAction";
inline const char kUpdateToc[] = "updateTocAction";
inline const char kReviewTrackChanges[] = "reviewTrackChangesAction";
inline const char kReviewAcceptChange[] = "reviewAcceptChangeAction";
inline const char kReviewRejectChange[] = "reviewRejectChangeAction";
inline const char kReviewAcceptAll[] = "reviewAcceptAllAction";
inline const char kReviewRejectAll[] = "reviewRejectAllAction";
inline const char kReviewNextChange[] = "reviewNextChangeAction";

// QindaWrite table commands (M14).
inline const char kTableInsertRowAbove[] = "tableInsertRowAboveAction";
inline const char kTableInsertRowBelow[] = "tableInsertRowBelowAction";
inline const char kTableInsertColumnLeft[] = "tableInsertColumnLeftAction";
inline const char kTableInsertColumnRight[] = "tableInsertColumnRightAction";
inline const char kTableDeleteRow[] = "tableDeleteRowAction";
inline const char kTableDeleteColumn[] = "tableDeleteColumnAction";
inline const char kTableMergeCells[] = "tableMergeCellsAction";
inline const char kTableSplitCell[] = "tableSplitCellAction";

// QindaCalc commands.
inline const char kInsertChart[] = "insertChartAction";
inline const char kInsertSheet[] = "insertSheetAction";
inline const char kCalcInsertRows[] = "calcInsertRowsAction";
inline const char kCalcInsertColumns[] = "calcInsertColumnsAction";
inline const char kCalcDeleteRows[] = "calcDeleteRowsAction";
inline const char kCalcDeleteColumns[] = "calcDeleteColumnsAction";
inline const char kCalcClearContents[] = "calcClearContentsAction";
inline const char kCalcRowHeight[] = "calcRowHeightAction";
inline const char kCalcColumnWidth[] = "calcColumnWidthAction";
inline const char kCalcOptimalWidth[] = "calcOptimalWidthAction";
inline const char kCalcMergeCells[] = "calcMergeCellsAction";
inline const char kCalcUnmergeCells[] = "calcUnmergeCellsAction";
inline const char kCalcWrapText[] = "calcWrapTextAction";
inline const char kCalcBordersAll[] = "calcBordersAllAction";
inline const char kCalcBordersOutline[] = "calcBordersOutlineAction";
inline const char kCalcBordersNone[] = "calcBordersNoneAction";
inline const char kCalcSortAscending[] = "calcSortAscendingAction";
inline const char kCalcSortDescending[] = "calcSortDescendingAction";
inline const char kCalcFillDown[] = "calcFillDownAction";
inline const char kCalcFillRight[] = "calcFillRightAction";
inline const char kCalcAutoSum[] = "calcAutoSumAction";
inline const char kCalcFreezePanes[] = "calcFreezePanesAction";
inline const char kCalcSheetRename[] = "calcSheetRenameAction";
inline const char kCalcSheetDelete[] = "calcSheetDeleteAction";
inline const char kCalcSheetDuplicate[] = "calcSheetDuplicateAction";
inline const char kCalcSheetMoveLeft[] = "calcSheetMoveLeftAction";
inline const char kCalcSheetMoveRight[] = "calcSheetMoveRightAction";
inline const char kCalcSheetHide[] = "calcSheetHideAction";
inline const char kCalcSheetUnhide[] = "calcSheetUnhideAction";
inline const char kCalcCondFormat[] = "calcCondFormatAction";
inline const char kCalcValidation[] = "calcValidationAction";
inline const char kCalcAutoFilter[] = "calcAutoFilterAction";
inline const char kCalcComment[] = "calcCommentAction";
inline const char kCalcDeleteComment[] = "calcDeleteCommentAction";
// M111: dictionary-backed proofing and its persistent dialog commands.
inline const char kCalcSpelling[] = "calcSpellingAction";
inline const char kCalcWorkbookStatistics[] = "calcWorkbookStatisticsAction";
inline const char kCalcCheckAccessibility[] = "calcCheckAccessibilityAction";
inline const char kCalcAllowEditRanges[] = "calcAllowEditRangesAction";
inline const char kCalcEditRangesRefresh[] = "calcEditRangesRefreshAction";
inline const char kCalcEditRangeNew[] = "calcEditRangeNewAction";
inline const char kCalcEditRangeModify[] = "calcEditRangeModifyAction";
inline const char kCalcEditRangeDelete[] = "calcEditRangeDeleteAction";
inline const char kCalcEditRangeSave[] = "calcEditRangeSaveAction";
inline const char kCalcEditRangeCancelEdit[] = "calcEditRangeCancelEditAction";
inline const char kCalcEditRangeUseSelection[] = "calcEditRangeUseSelectionAction";
inline const char kCalcEditRangeUnlock[] = "calcEditRangeUnlockAction";
inline const char kCalcEditRangesRelock[] = "calcEditRangesRelockAction";
inline const char kCalcEditRangeSubmitPassword[] = "calcEditRangeSubmitPasswordAction";
inline const char kCalcEditRangeCancelUnlock[] = "calcEditRangeCancelUnlockAction";
inline const char kCalcEditRangePermissions[] = "calcEditRangePermissionsAction";
inline const char kCalcEditRangePermissionAllow[] = "calcEditRangePermissionAllowAction";
inline const char kCalcEditRangePermissionDeny[] = "calcEditRangePermissionDenyAction";
inline const char kCalcEditRangePermissionRemove[] = "calcEditRangePermissionRemoveAction";
inline const char kCalcEditRangePermissionResolve[] = "calcEditRangePermissionResolveAction";
inline const char kCalcEditRangePermissionsAccept[] = "calcEditRangePermissionsAcceptAction";
inline const char kCalcEditRangePermissionsCancel[] = "calcEditRangePermissionsCancelAction";
inline const char kCalcEditRangesIdentity[] = "calcEditRangesIdentityAction";
inline const char kCalcAccessibilityRefresh[] = "calcAccessibilityRefreshAction";
inline const char kCalcAccessibilityGoTo[] = "calcAccessibilityGoToAction";
inline const char kCalcAccessibilityApply[] = "calcAccessibilityApplyAction";
inline const char kCalcAccessibilityPrevious[] = "calcAccessibilityPreviousAction";
inline const char kCalcAccessibilityNext[] = "calcAccessibilityNextAction";
inline const char kCalcSpellIgnoreOnce[] = "calcSpellIgnoreOnceAction";
inline const char kCalcSpellIgnoreAll[] = "calcSpellIgnoreAllAction";
inline const char kCalcSpellAddWord[] = "calcSpellAddWordAction";
inline const char kCalcSpellChange[] = "calcSpellChangeAction";
inline const char kCalcSpellChangeAll[] = "calcSpellChangeAllAction";
inline const char kCalcSpellUndo[] = "calcSpellUndoAction";
inline const char kCalcSpellRestart[] = "calcSpellRestartAction";
// M111: modern threaded comments; the older comment IDs stay legacy notes.
inline const char kCalcNewComment[] = "calcNewCommentAction";
inline const char kCalcShowComments[] = "calcShowCommentsAction";
inline const char kCalcPreviousComment[] = "calcPreviousCommentAction";
inline const char kCalcNextComment[] = "calcNextCommentAction";
inline const char kCalcConvertNotes[] = "calcConvertNotesAction";
inline const char kCalcResolveComment[] = "calcResolveCommentAction";
inline const char kCalcReopenComment[] = "calcReopenCommentAction";
inline const char kCalcDeleteCommentReply[] = "calcDeleteCommentReplyAction";
inline const char kCalcDeleteThread[] = "calcDeleteThreadAction";
// M66 (D-075): links (Insert ▸ Link is the shared kInsertHyperlink),
// outlines and hidden lines, protection.
inline const char kCalcEditHyperlink[] = "calcEditHyperlinkAction";
inline const char kCalcOpenHyperlink[] = "calcOpenHyperlinkAction";
inline const char kCalcRemoveHyperlink[] = "calcRemoveHyperlinkAction";
inline const char kCalcGroup[] = "calcGroupAction";
inline const char kCalcUngroup[] = "calcUngroupAction";
inline const char kCalcShowDetail[] = "calcShowDetailAction";
inline const char kCalcHideDetail[] = "calcHideDetailAction";
inline const char kCalcHideRows[] = "calcHideRowsAction";
inline const char kCalcUnhideRows[] = "calcUnhideRowsAction";
inline const char kCalcHideColumns[] = "calcHideColumnsAction";
inline const char kCalcUnhideColumns[] = "calcUnhideColumnsAction";
inline const char kCalcProtectSheet[] = "calcProtectSheetAction";
inline const char kCalcUnprotectSheet[] = "calcUnprotectSheetAction";
inline const char kCalcProtectWorkbook[] = "calcProtectWorkbookAction";
inline const char kCalcUnprotectWorkbook[] = "calcUnprotectWorkbookAction";
inline const char kCalcLockCell[] = "calcLockCellAction";
inline const char kCalcHideFormula[] = "calcHideFormulaAction";
// M69 (D-078): Excel tables — Insert ▸ Table and the Total Row.
inline const char kCalcInsertTable[] = "calcInsertTableAction";
inline const char kCalcTableTotalRow[] = "calcTableTotalRowAction";
// M74 (D-083): PivotTables — Insert ▸ PivotTable and the contextual
// PivotTable Analyze and Design tabs (Data ▸ PivotTable in the menus). The
// styles are app-scoped "calcPivotStyle_<Excel's name>" (and _None).
inline const char kCalcInsertPivotTable[] = "calcInsertPivotTableAction";
inline const char kCalcPivotRefresh[] = "calcPivotRefreshAction";
inline const char kCalcPivotRefreshAll[] = "calcPivotRefreshAllAction";
inline const char kCalcPivotChangeSource[] = "calcPivotChangeSourceAction";
inline const char kCalcPivotClear[] = "calcPivotClearAction";
inline const char kCalcPivotMove[] = "calcPivotMoveAction";
inline const char kCalcPivotOptions[] = "calcPivotOptionsAction";
inline const char kCalcPivotFieldList[] = "calcPivotFieldListAction";
inline const char kCalcPivotFieldSettings[] = "calcPivotFieldSettingsAction";
inline const char kCalcPivotValueFieldSettings[] = "calcPivotValueFieldSettingsAction";
inline const char kCalcPivotGroup[] = "calcPivotGroupAction";
inline const char kCalcPivotUngroup[] = "calcPivotUngroupAction";
inline const char kCalcPivotSortAscending[] = "calcPivotSortAscendingAction";
inline const char kCalcPivotSortDescending[] = "calcPivotSortDescendingAction";
inline const char kCalcPivotFilter[] = "calcPivotFilterAction";
inline const char kCalcPivotClearFilter[] = "calcPivotClearFilterAction";
inline const char kCalcPivotShowDetails[] = "calcPivotShowDetailsAction";
inline const char kCalcPivotLayoutCompact[] = "calcPivotLayoutCompactAction";
inline const char kCalcPivotLayoutOutline[] = "calcPivotLayoutOutlineAction";
inline const char kCalcPivotLayoutTabular[] = "calcPivotLayoutTabularAction";
inline const char kCalcPivotRepeatLabels[] = "calcPivotRepeatLabelsAction";
inline const char kCalcPivotNoRepeatLabels[] = "calcPivotNoRepeatLabelsAction";
inline const char kCalcPivotSubtotalsOff[] = "calcPivotSubtotalsOffAction";
inline const char kCalcPivotSubtotalsBottom[] = "calcPivotSubtotalsBottomAction";
inline const char kCalcPivotSubtotalsTop[] = "calcPivotSubtotalsTopAction";
inline const char kCalcPivotGrandTotalsOff[] = "calcPivotGrandTotalsOffAction";
inline const char kCalcPivotGrandTotalsOn[] = "calcPivotGrandTotalsOnAction";
inline const char kCalcPivotGrandTotalsRows[] = "calcPivotGrandTotalsRowsAction";
inline const char kCalcPivotGrandTotalsColumns[] = "calcPivotGrandTotalsColumnsAction";
inline const char kCalcPivotBlankRowsOn[] = "calcPivotBlankRowsOnAction";
inline const char kCalcPivotBlankRowsOff[] = "calcPivotBlankRowsOffAction";
inline const char kCalcPivotRowHeaders[] = "calcPivotRowHeadersAction";
inline const char kCalcPivotColumnHeaders[] = "calcPivotColumnHeadersAction";
inline const char kCalcPivotBandedRows[] = "calcPivotBandedRowsAction";
inline const char kCalcPivotBandedColumns[] = "calcPivotBandedColumnsAction";
// M78 (D-087): Excel's Page Layout tab and Page Setup, View ▸ Page Break
// Preview, Freeze Top Row / First Column, Data ▸ What-If Analysis and Data
// Tools, Circle Invalid Data, and the conditional-format commands. Paper
// sizes are app-scoped "calcPaperSize_<Excel's paperSize code>".
inline const char kCalcPageSetup[] = "calcPageSetupAction";
inline const char kCalcMarginsNormal[] = "calcMarginsNormalAction";
inline const char kCalcMarginsWide[] = "calcMarginsWideAction";
inline const char kCalcMarginsNarrow[] = "calcMarginsNarrowAction";
inline const char kCalcMarginsCustom[] = "calcMarginsCustomAction";
inline const char kCalcOrientationPortrait[] = "calcOrientationPortraitAction";
inline const char kCalcOrientationLandscape[] = "calcOrientationLandscapeAction";
inline const char kCalcPaperSizeMore[] = "calcPaperSizeMoreAction";
inline const char kCalcSetPrintArea[] = "calcSetPrintAreaAction";
inline const char kCalcClearPrintArea[] = "calcClearPrintAreaAction";
inline const char kCalcInsertPageBreak[] = "calcInsertPageBreakAction";
inline const char kCalcRemovePageBreak[] = "calcRemovePageBreakAction";
inline const char kCalcResetPageBreaks[] = "calcResetPageBreaksAction";
inline const char kCalcPrintTitles[] = "calcPrintTitlesAction";
inline const char kCalcHeaderFooter[] = "calcHeaderFooterAction";
inline const char kCalcScaleNone[] = "calcScaleNoneAction";
inline const char kCalcScaleFitSheet[] = "calcScaleFitSheetAction";
inline const char kCalcScaleFitColumns[] = "calcScaleFitColumnsAction";
inline const char kCalcScaleFitRows[] = "calcScaleFitRowsAction";
inline const char kCalcPrintGridlines[] = "calcPrintGridlinesAction";
inline const char kCalcPrintHeadings[] = "calcPrintHeadingsAction";
inline const char kCalcViewNormal[] = "calcViewNormalAction";
inline const char kCalcViewPageBreakPreview[] = "calcViewPageBreakPreviewAction";
inline const char kCalcFreezeTopRow[] = "calcFreezeTopRowAction";
inline const char kCalcFreezeFirstColumn[] = "calcFreezeFirstColumnAction";
inline const char kCalcGoalSeek[] = "calcGoalSeekAction";
inline const char kCalcScenarioManager[] = "calcScenarioManagerAction";
inline const char kCalcDataTable[] = "calcDataTableAction";
inline const char kCalcTextToColumns[] = "calcTextToColumnsAction";
inline const char kCalcFlashFill[] = "calcFlashFillAction";
inline const char kCalcRemoveDuplicates[] = "calcRemoveDuplicatesAction";
inline const char kCalcConsolidate[] = "calcConsolidateAction";
inline const char kCalcCircleInvalid[] = "calcCircleInvalidAction";
inline const char kCalcClearCircles[] = "calcClearCirclesAction";
inline const char kCalcCondFormatNewRule[] = "calcCondFormatNewRuleAction";
inline const char kCalcCondFormatDataBars[] = "calcCondFormatDataBarsAction";
inline const char kCalcCondFormatColorScale[] = "calcCondFormatColorScaleAction";
inline const char kCalcCondFormatIconSet[] = "calcCondFormatIconSetAction";
inline const char kCalcCondFormatTop10[] = "calcCondFormatTop10Action";
inline const char kCalcCondFormatAboveAverage[] = "calcCondFormatAboveAverageAction";
inline const char kCalcCondFormatDuplicates[] = "calcCondFormatDuplicatesAction";
inline const char kCalcCondFormatClearSelection[] = "calcCondFormatClearSelectionAction";
inline const char kCalcCondFormatClearSheet[] = "calcCondFormatClearSheetAction";
// M82 (D-091): View ▸ Window's Split and New Window, View ▸ Workbook Views'
// Custom Views.
// M113: workbook metadata, document themes and worksheet backgrounds.
inline const char kCalcQuickAnalysis[] = "calcQuickAnalysisAction";
inline const char kCalcNewFromTemplate[] = "calcNewFromTemplateAction";
inline const char kCalcBrowseTemplate[] = "calcBrowseTemplateAction";
inline const char kCalcSaveTemplate[] = "calcSaveTemplateAction";
inline const char kCalcProperties[] = "calcPropertiesAction";
inline const char kCalcThemes[] = "calcThemesAction";
inline const char kCalcThemeColors[] = "calcThemeColorsAction";
inline const char kCalcThemeFonts[] = "calcThemeFontsAction";
inline const char kCalcThemeEffects[] = "calcThemeEffectsAction";
inline const char kCalcThemeOfficeEffects[] = "calcThemeOfficeEffectsAction";
inline const char kCalcThemeOfficeDefault[] = "calcThemeOfficeDefaultAction";
inline const char kCalcBrowseThemes[] = "calcBrowseThemesAction";
inline const char kCalcSaveTheme[] = "calcSaveThemeAction";
inline const char kCalcBackground[] = "calcBackgroundAction";
inline const char kCalcDeleteBackground[] = "calcDeleteBackgroundAction";
// M113 (D-130): worksheet display and selection statistics.
inline const char kCalcOptions[] = "calcOptionsAction";
inline const char kCalcSpellAutoCorrect[] = "calcSpellAutoCorrectAction";
inline const char kCalcViewPageLayout[] = "calcViewPageLayoutAction";
inline const char kCalcViewRuler[] = "calcViewRulerAction";
inline const char kCalcViewWhiteSpace[] = "calcViewWhiteSpaceAction";
inline const char kCalcViewHorizontalScroll[] = "calcViewHorizontalScrollAction";
inline const char kCalcViewVerticalScroll[] = "calcViewVerticalScrollAction";
inline const char kCalcViewSheetTabs[] = "calcViewSheetTabsAction";
inline const char kCalcViewGridlines[] = "calcViewGridlinesAction";
inline const char kCalcViewHeadings[] = "calcViewHeadingsAction";
inline const char kCalcViewZeros[] = "calcViewZerosAction";
inline const char kCalcViewFormulaBar[] = "calcViewFormulaBarAction";
inline const char kCalcZoomSelection[] = "calcZoomSelectionAction";
inline const char kCalcStatusAverage[] = "calcStatusAverageAction";
inline const char kCalcStatusCount[] = "calcStatusCountAction";
inline const char kCalcStatusNumbers[] = "calcStatusNumbersAction";
inline const char kCalcStatusMinimum[] = "calcStatusMinimumAction";
inline const char kCalcStatusMaximum[] = "calcStatusMaximumAction";
inline const char kCalcStatusSum[] = "calcStatusSumAction";
inline const char kCalcViewSplit[] = "calcViewSplitAction";
inline const char kCalcViewNewWindow[] = "calcViewNewWindowAction";
inline const char kCalcCustomViews[] = "calcCustomViewsAction";
// M90 (D-098): Data ▸ Analyze ▸ Solver; Insert ▸ Sparklines and the
// contextual Sparkline tab; Table Design's Rename and Resize Table;
// PivotTable Analyze ▸ Fields, Items & Sets ▸ Calculated Field.
inline const char kCalcSolver[] = "calcSolverAction";
inline const char kCalcInsertSparklineLine[] = "calcInsertSparklineLineAction";
inline const char kCalcInsertSparklineColumn[] = "calcInsertSparklineColumnAction";
inline const char kCalcInsertSparklineWinLoss[] = "calcInsertSparklineWinLossAction";
inline const char kCalcSparklineEditData[] = "calcSparklineEditDataAction";
inline const char kCalcSparklineEditSingle[] = "calcSparklineEditSingleAction";
inline const char kCalcSparklineHiddenEmpty[] = "calcSparklineHiddenEmptyAction";
inline const char kCalcSparklineTypeLine[] = "calcSparklineTypeLineAction";
inline const char kCalcSparklineTypeColumn[] = "calcSparklineTypeColumnAction";
inline const char kCalcSparklineTypeWinLoss[] = "calcSparklineTypeWinLossAction";
inline const char kCalcSparklineHighPoint[] = "calcSparklineHighPointAction";
inline const char kCalcSparklineLowPoint[] = "calcSparklineLowPointAction";
inline const char kCalcSparklineNegativePoints[] = "calcSparklineNegativePointsAction";
inline const char kCalcSparklineFirstPoint[] = "calcSparklineFirstPointAction";
inline const char kCalcSparklineLastPoint[] = "calcSparklineLastPointAction";
inline const char kCalcSparklineMarkers[] = "calcSparklineMarkersAction";
inline const char kCalcSparklineColors[] = "calcSparklineColorsAction";
inline const char kCalcSparklineAxisGeneral[] = "calcSparklineAxisGeneralAction";
inline const char kCalcSparklineAxisDate[] = "calcSparklineAxisDateAction";
inline const char kCalcSparklineAxisShow[] = "calcSparklineAxisShowAction";
inline const char kCalcSparklineAxisRightToLeft[] = "calcSparklineAxisRightToLeftAction";
inline const char kCalcSparklineMinAuto[] = "calcSparklineMinAutoAction";
inline const char kCalcSparklineMinSame[] = "calcSparklineMinSameAction";
inline const char kCalcSparklineMinCustom[] = "calcSparklineMinCustomAction";
inline const char kCalcSparklineMaxAuto[] = "calcSparklineMaxAutoAction";
inline const char kCalcSparklineMaxSame[] = "calcSparklineMaxSameAction";
inline const char kCalcSparklineMaxCustom[] = "calcSparklineMaxCustomAction";
inline const char kCalcSparklineGroup[] = "calcSparklineGroupAction";
inline const char kCalcSparklineUngroup[] = "calcSparklineUngroupAction";
inline const char kCalcSparklineClear[] = "calcSparklineClearAction";
inline const char kCalcSparklineClearGroup[] = "calcSparklineClearGroupAction";
inline const char kCalcTableRename[] = "calcTableRenameAction";
inline const char kCalcTableResize[] = "calcTableResizeAction";
inline const char kCalcPivotCalculatedField[] = "calcPivotCalculatedFieldAction";
inline const char kCalcPivotCalculatedItem[] = "calcPivotCalculatedItemAction";
inline const char kCalcPivotSolveOrder[] = "calcPivotSolveOrderAction";
inline const char kCalcPivotListFormulas[] = "calcPivotListFormulasAction";
inline const char kCalcRecommendedPivots[] = "calcRecommendedPivotsAction";
inline const char kCalcPivotReportPages[] = "calcPivotReportPagesAction";
inline const char kCalcPivotChart[] = "calcPivotChartAction";
inline const char kCalcInsertSlicer[] = "calcInsertSlicerAction";
inline const char kCalcInsertTimeline[] = "calcInsertTimelineAction";
inline const char kCalcSelectorSettings[] = "calcSelectorSettingsAction";
inline const char kCalcSelectorConnections[] = "calcSelectorConnectionsAction";
inline const char kCalcSelectorClear[] = "calcSelectorClearAction";
inline const char kCalcSelectorDelete[] = "calcSelectorDeleteAction";
// M103 (D-119): Data ▸ Queries & Connections ▸ Edit Links.
inline const char kCalcEditLinks[] = "calcEditLinksAction";
// M104 (D-121): the Formulas tab. A function of the Function Library's
// drop-downs is calcFunction_<NAME with '.' as '_'>, and the panel's Function
// Library entries are calcFunctionCategory_<Financial|Logical|Text|DateTime|
// LookupReference|MathTrig|Statistical|Engineering|Database|Information|
// Compatibility|Web>: app-scoped literals (calcPivotStyle_* is the precedent).
inline const char kCalcInsertFunction[] = "calcInsertFunctionAction";
inline const char kCalcAutoSumAverage[] = "calcAutoSumAverageAction";
inline const char kCalcAutoSumCount[] = "calcAutoSumCountAction";
inline const char kCalcAutoSumMax[] = "calcAutoSumMaxAction";
inline const char kCalcAutoSumMin[] = "calcAutoSumMinAction";
inline const char kCalcAutoSumMore[] = "calcAutoSumMoreAction";
inline const char kCalcNameManager[] = "calcNameManagerAction";
inline const char kCalcDefineName[] = "calcDefineNameAction";
inline const char kCalcPasteNames[] = "calcPasteNamesAction";
inline const char kCalcCreateNames[] = "calcCreateNamesAction";
inline const char kCalcTracePrecedents[] = "calcTracePrecedentsAction";
inline const char kCalcTraceDependents[] = "calcTraceDependentsAction";
inline const char kCalcRemoveArrows[] = "calcRemoveArrowsAction";
inline const char kCalcRemovePrecedentArrows[] = "calcRemovePrecedentArrowsAction";
inline const char kCalcRemoveDependentArrows[] = "calcRemoveDependentArrowsAction";
inline const char kCalcShowFormulas[] = "calcShowFormulasAction";
inline const char kCalcErrorChecking[] = "calcErrorCheckingAction";
inline const char kCalcTraceError[] = "calcTraceErrorAction";
inline const char kCalcCircularReferences[] = "calcCircularReferencesAction";
inline const char kCalcEvaluateFormula[] = "calcEvaluateFormulaAction";
inline const char kCalcWatchWindow[] = "calcWatchWindowAction";
inline const char kCalcCalcAutomatic[] = "calcCalcAutomaticAction";
inline const char kCalcCalcExceptTables[] = "calcCalcExceptTablesAction";
inline const char kCalcCalcManual[] = "calcCalcManualAction";
inline const char kCalcCalculateNow[] = "calcCalculateNowAction";
inline const char kCalcCalculateSheet[] = "calcCalculateSheetAction";
inline const char kCalcFormulaOptions[] = "calcFormulaOptionsAction";
// M114 (D-131): the Developer tab's Code group — Visual Basic (Alt+F11),
// Macros (Alt+F8), Macro Security.
inline const char kCalcVisualBasic[] = "calcVisualBasicAction";
inline const char kCalcMacros[] = "calcMacrosAction";
inline const char kCalcMacroSecurity[] = "calcMacroSecurityAction";

// M105 (D-122): Excel's charts — the contextual Chart Design and Format tabs.
// Add Chart Element (Axes, Axis Titles, Chart Title, Data Labels, Data Table,
// Error Bars, Gridlines, Legend, Lines, Trendline, Up/Down Bars, each with its
// "More … Options"), Switch Row/Column, Select Data, Change Chart Type, Move
// Chart, Format Selection, Reset to Match Style, Delete. The galleries are
// app-scoped literal families: calcChartLayout_1..11 (Quick Layout),
// calcChartColors_1..11 (Change Colors) and calcChartStyle_1..14 (Chart Styles).
inline const char kCalcChartAxisPrimaryH[] = "calcChartAxisPrimaryHAction";
inline const char kCalcChartAxisPrimaryV[] = "calcChartAxisPrimaryVAction";
inline const char kCalcChartAxisSecondaryH[] = "calcChartAxisSecondaryHAction";
inline const char kCalcChartAxisSecondaryV[] = "calcChartAxisSecondaryVAction";
inline const char kCalcChartAxisTitlePrimaryH[] = "calcChartAxisTitlePrimaryHAction";
inline const char kCalcChartAxisTitlePrimaryV[] = "calcChartAxisTitlePrimaryVAction";
inline const char kCalcChartAxisTitleSecondaryH[] = "calcChartAxisTitleSecondaryHAction";
inline const char kCalcChartAxisTitleSecondaryV[] = "calcChartAxisTitleSecondaryVAction";
inline const char kCalcChartTitleNone[] = "calcChartTitleNoneAction";
inline const char kCalcChartTitleAbove[] = "calcChartTitleAboveAction";
inline const char kCalcChartTitleOverlay[] = "calcChartTitleOverlayAction";
inline const char kCalcChartLabelsNone[] = "calcChartLabelsNoneAction";
inline const char kCalcChartLabelsCenter[] = "calcChartLabelsCenterAction";
inline const char kCalcChartLabelsInsideEnd[] = "calcChartLabelsInsideEndAction";
inline const char kCalcChartLabelsInsideBase[] = "calcChartLabelsInsideBaseAction";
inline const char kCalcChartLabelsOutsideEnd[] = "calcChartLabelsOutsideEndAction";
inline const char kCalcChartLabelsBestFit[] = "calcChartLabelsBestFitAction";
inline const char kCalcChartLabelsLeft[] = "calcChartLabelsLeftAction";
inline const char kCalcChartLabelsRight[] = "calcChartLabelsRightAction";
inline const char kCalcChartLabelsAbove[] = "calcChartLabelsAboveAction";
inline const char kCalcChartLabelsBelow[] = "calcChartLabelsBelowAction";
inline const char kCalcChartTableNone[] = "calcChartTableNoneAction";
inline const char kCalcChartTableKeys[] = "calcChartTableKeysAction";
inline const char kCalcChartTableNoKeys[] = "calcChartTableNoKeysAction";
inline const char kCalcChartErrorNone[] = "calcChartErrorNoneAction";
inline const char kCalcChartErrorStdErr[] = "calcChartErrorStdErrAction";
inline const char kCalcChartErrorPercentage[] = "calcChartErrorPercentageAction";
inline const char kCalcChartErrorStdDev[] = "calcChartErrorStdDevAction";
inline const char kCalcChartGridMajorH[] = "calcChartGridMajorHAction";
inline const char kCalcChartGridMajorV[] = "calcChartGridMajorVAction";
inline const char kCalcChartGridMinorH[] = "calcChartGridMinorHAction";
inline const char kCalcChartGridMinorV[] = "calcChartGridMinorVAction";
inline const char kCalcChartLegendNone[] = "calcChartLegendNoneAction";
inline const char kCalcChartLegendRight[] = "calcChartLegendRightAction";
inline const char kCalcChartLegendTop[] = "calcChartLegendTopAction";
inline const char kCalcChartLegendLeft[] = "calcChartLegendLeftAction";
inline const char kCalcChartLegendBottom[] = "calcChartLegendBottomAction";
inline const char kCalcChartLinesNone[] = "calcChartLinesNoneAction";
inline const char kCalcChartDropLines[] = "calcChartDropLinesAction";
inline const char kCalcChartHighLowLines[] = "calcChartHighLowLinesAction";
inline const char kCalcChartSeriesLines[] = "calcChartSeriesLinesAction";
inline const char kCalcChartTrendNone[] = "calcChartTrendNoneAction";
inline const char kCalcChartTrendLinear[] = "calcChartTrendLinearAction";
inline const char kCalcChartTrendExponential[] = "calcChartTrendExponentialAction";
inline const char kCalcChartTrendForecast[] = "calcChartTrendForecastAction";
inline const char kCalcChartTrendMovingAverage[] = "calcChartTrendMovingAverageAction";
inline const char kCalcChartUpDownNone[] = "calcChartUpDownNoneAction";
inline const char kCalcChartUpDownBars[] = "calcChartUpDownBarsAction";
inline const char kCalcChartMoreAxes[] = "calcChartMoreAxesAction";
inline const char kCalcChartMoreAxisTitles[] = "calcChartMoreAxisTitlesAction";
inline const char kCalcChartMoreTitle[] = "calcChartMoreTitleAction";
inline const char kCalcChartMoreDataLabels[] = "calcChartMoreDataLabelsAction";
inline const char kCalcChartMoreDataTable[] = "calcChartMoreDataTableAction";
inline const char kCalcChartMoreErrorBars[] = "calcChartMoreErrorBarsAction";
inline const char kCalcChartMoreGridlines[] = "calcChartMoreGridlinesAction";
inline const char kCalcChartMoreLegend[] = "calcChartMoreLegendAction";
inline const char kCalcChartMoreTrendline[] = "calcChartMoreTrendlineAction";
inline const char kCalcChartSwitchRowColumn[] = "calcChartSwitchRowColumnAction";
inline const char kCalcChartSelectData[] = "calcChartSelectDataAction";
inline const char kCalcChartChangeType[] = "calcChartChangeTypeAction";
inline const char kCalcChartMove[] = "calcChartMoveAction";
inline const char kCalcChartFormatSelection[] = "calcChartFormatSelectionAction";
inline const char kCalcChartResetStyle[] = "calcChartResetStyleAction";
inline const char kCalcChartDelete[] = "calcChartDeleteAction";

// M109: native shape tools (D-153) and floating-picture tools (D-151).
inline const char kCalcInsertShape[] = "calcInsertShapeAction";
inline const char kCalcInsertTextBox[] = "calcInsertTextBoxAction";
inline const char kCalcShapeFormat[] = "calcShapeFormatAction";
inline const char kCalcShapeEditText[] = "calcShapeEditTextAction";
inline const char kCalcShapeDelete[] = "calcShapeDeleteAction";
inline const char kCalcPictureFormat[] = "calcPictureFormatAction";
inline const char kCalcPictureRotateLeft[] = "calcPictureRotateLeftAction";
inline const char kCalcPictureRotateRight[] = "calcPictureRotateRightAction";
inline const char kCalcPictureFlipH[] = "calcPictureFlipHorizontalAction";
inline const char kCalcPictureFlipV[] = "calcPictureFlipVerticalAction";
inline const char kCalcPictureResetCrop[] = "calcPictureResetCropAction";
inline const char kCalcPictureDelete[] = "calcPictureDeleteAction";

// M106 (D-123): everyday editing — Paste Special and the Paste gallery, the
// fill handle's AutoFill Options, the Fill menu, Insert / Delete Cells, Go
// To, the Clear menu, sheet grouping. The gallery's entries are
// "calcPasteChoice_<id>" (a fresh paste), the Paste Options button's
// "calcPasteOption_<id>" (the last paste made again that way, a radio group)
// and AutoFill Options' "calcFillOption_<kind>"; <id> is calc_paste.h's.
inline const char kCalcPasteSpecial[] = "calcPasteSpecialAction";
inline const char kCalcPasteChoicePrefix[] = "calcPasteChoice_";
inline const char kCalcPasteOptionPrefix[] = "calcPasteOption_";
inline const char kCalcFillOptionPrefix[] = "calcFillOption_";
inline const char kCalcFillUp[] = "calcFillUpAction";
inline const char kCalcFillLeft[] = "calcFillLeftAction";
inline const char kCalcFillAcrossSheets[] = "calcFillAcrossSheetsAction";
inline const char kCalcFillSeries[] = "calcFillSeriesAction";
inline const char kCalcFillJustify[] = "calcFillJustifyAction";
inline const char kCalcEditCustomLists[] = "calcEditCustomListsAction";
inline const char kCalcInsertCells[] = "calcInsertCellsAction";
inline const char kCalcDeleteCells[] = "calcDeleteCellsAction";
inline const char kCalcInsertCopiedCells[] = "calcInsertCopiedCellsAction";
inline const char kCalcInsertCutCells[] = "calcInsertCutCellsAction";
inline const char kCalcGoTo[] = "calcGoToAction";
inline const char kCalcGoToSpecial[] = "calcGoToSpecialAction";
inline const char kCalcSelectFormulas[] = "calcSelectFormulasAction";
inline const char kCalcSelectConstants[] = "calcSelectConstantsAction";
inline const char kCalcSelectNotes[] = "calcSelectNotesAction";
inline const char kCalcSelectConditionalFormats[] = "calcSelectConditionalFormatsAction";
inline const char kCalcSelectValidation[] = "calcSelectValidationAction";
inline const char kCalcSelectionAddMode[] = "calcSelectionAddModeAction";
inline const char kCalcClearAll[] = "calcClearAllAction";
inline const char kCalcClearFormats[] = "calcClearFormatsAction";
inline const char kCalcClearNotes[] = "calcClearNotesAction";
inline const char kCalcClearHyperlinks[] = "calcClearHyperlinksAction";
inline const char kCalcRemoveHyperlinks[] = "calcRemoveHyperlinksAction";
inline const char kCalcUngroupSheets[] = "calcUngroupSheetsAction";
inline const char kCalcSelectAllSheets[] = "calcSelectAllSheetsAction";
// M108 (D-125): Data ▸ Sort & Filter (Sort…, Clear, Reapply, Advanced), Outline
// (Subtotal, Auto Outline, Clear Outline, Settings), Forecast, Analysis and
// Get & Transform Data (From Text/CSV, Refresh, Connections).
inline const char kCalcSortCustom[] = "calcSortCustomAction";
inline const char kCalcFilterClear[] = "calcFilterClearAction";
inline const char kCalcFilterReapply[] = "calcFilterReapplyAction";
inline const char kCalcFilterSelectedValue[] = "calcFilterSelectedValueAction";
inline const char kCalcFilterSelectedFill[] = "calcFilterSelectedFillAction";
inline const char kCalcFilterSelectedFont[] = "calcFilterSelectedFontAction";
inline const char kCalcFilterSelectedIcon[] = "calcFilterSelectedIconAction";
inline const char kCalcAdvancedFilter[] = "calcAdvancedFilterAction";
inline const char kCalcSubtotal[] = "calcSubtotalAction";
inline const char kCalcAutoOutline[] = "calcAutoOutlineAction";
inline const char kCalcClearOutline[] = "calcClearOutlineAction";
inline const char kCalcOutlineSettings[] = "calcOutlineSettingsAction";
inline const char kCalcForecastSheet[] = "calcForecastSheetAction";
inline const char kCalcDataAnalysis[] = "calcDataAnalysisAction";
inline const char kCalcFromTextCsv[] = "calcFromTextCsvAction";
inline const char kCalcRefresh[] = "calcRefreshAction";
inline const char kCalcRefreshAll[] = "calcRefreshAllAction";
inline const char kCalcConnections[] = "calcConnectionsAction";

// QindaShow commands.
inline const char kShowFillColor[] = "showFillColorAction";
inline const char kShowStrokeColor[] = "showStrokeColorAction";
inline const char kShowInsertTextBox[] = "showInsertTextBoxAction";
inline const char kShowInsertRectangle[] = "showInsertRectangleAction";
inline const char kShowInsertEllipse[] = "showInsertEllipseAction";
inline const char kShowInsertLine[] = "showInsertLineAction";
inline const char kShowInsertArrow[] = "showInsertArrowAction";
inline const char kShowInsertImage[] = "showInsertImageAction";
inline const char kSlideNew[] = "slideNewAction";
inline const char kSlideDuplicate[] = "slideDuplicateAction";
inline const char kSlideDelete[] = "slideDeleteAction";
inline const char kSlideStartShow[] = "slideStartShowAction";
inline const char kShowBringToFront[] = "showBringToFrontAction";
inline const char kShowBringForward[] = "showBringForwardAction";
inline const char kShowSendBackward[] = "showSendBackwardAction";
inline const char kShowSendToBack[] = "showSendToBackAction";
inline const char kShowDuplicateShape[] = "showDuplicateShapeAction";
inline const char kShowDeleteShape[] = "showDeleteShapeAction";
inline const char kShowAlignLeft[] = "showAlignLeftAction";
inline const char kShowAlignHCenter[] = "showAlignHCenterAction";
inline const char kShowAlignRight[] = "showAlignRightAction";
inline const char kShowAlignTop[] = "showAlignTopAction";
inline const char kShowAlignVCenter[] = "showAlignVCenterAction";
inline const char kShowAlignBottom[] = "showAlignBottomAction";
inline const char kShowDistributeH[] = "showDistributeHorizontallyAction";
inline const char kShowDistributeV[] = "showDistributeVerticallyAction";
inline const char kShowSlideMoveUp[] = "showSlideMoveUpAction";
inline const char kShowSlideMoveDown[] = "showSlideMoveDownAction";
inline const char kShowGroup[] = "showGroupAction";
inline const char kShowUngroup[] = "showUngroupAction";
inline const char kShowSnapToGuides[] = "showSnapToGuidesAction";
inline const char kShowMasters[] = "showMastersAction";
inline const char kShowApplyMaster[] = "showApplyMasterAction";
} // namespace ActionId
} // namespace QindaOffice::Quick

// The shared command set of every document window, as ActionModel entries
// (plan docs/plans/qindatk-conversion.md §3.2). Commands a host has not
// wired yet are created DISABLED rather than omitted (D-011/D-012): the
// menus keep their stable shape and a stub is never a live button.
namespace QindaOffice::Quick {
class ActionModel;
struct MenuNode;

void addStandardActions(ActionModel *model, const QString &appDisplayName);

// File / Edit / View / AI / Settings / Help with the anchors apps insert
// against: menu ids "fileMenu", "editMenu", "viewMenu", "aiMenu",
// "settingsMenu", "helpMenu"; the File menu's app-entry anchor is the
// action id ActionId::kFileCloseWindow (insert BEFORE it, never append —
// appending is what put "New from Template" under Quit); the Open Recent
// submenu is "fileRecentMenu".
[[nodiscard]] QList<MenuNode> standardMenuTree();

// Ids of the commands a document host enables once it owns a document.
[[nodiscard]] QStringList documentCommandIds();
} // namespace QindaOffice::Quick
