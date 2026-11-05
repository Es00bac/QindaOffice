// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Shell
import QindaOffice.Calc

// QindaCalc's ribbon (D-041): File · Home · Insert · Data · Review · Sheet ·
// View (Review since M66, D-075: notes and protection; Insert's Tables
// group since M69, D-078: Insert Table, Total Row), and since M74 (D-083)
// Insert ▸ PivotTable with the contextual PivotTable Analyze and Design
// tabs the "pivot" context shows while the cursor is in a PivotTable. M78
// (D-087): Home ▸ Styles ▸ Conditional Formatting, Insert ▸ Header &
// Footer, the Page Layout tab (Page Setup, Scale to Fit with its Width /
// Height / Scale slots, Sheet Options), Data ▸ Data Tools and Forecast
// (What-If Analysis), View ▸ Workbook Views and the Freeze Panes variants.
// Every string is an ActionEntry id (AGENTS.md rule 5); icons given here
// only fill in for entries whose menu rows carry none. The slots are the
// window's font, size, colour and number-format widgets.
QtObject {
    id: layout

    // M78 (D-087): the host the Page Layout tab's slots and paper sizes read.
    property CalcHost host: null
    property Component fontSlot: null
    property Component sizeSlot: null
    property Component textColorSlot: null
    property Component fillColorSlot: null
    property Component numberFormatSlot: null

    // Scale to Fit (M78): Width and Height in pages (Automatic = 0) and
    // the Scale percent, over the active sheet's Page Setup.
    readonly property var pageCounts: [qsTr("Automatic"), qsTr("1 page"), qsTr("2 pages"), qsTr("3 pages"), qsTr("4 pages"),
                                       qsTr("5 pages"), qsTr("6 pages"), qsTr("7 pages"), qsTr("8 pages"), qsTr("9 pages")]
    property Component scaleWidthSlot: Component {
        Tk.ComboBox {
            objectName: "scaleWidthCombo"
            small: true
            implicitWidth: 104
            tooltip: qsTr("Width: pages wide")
            model: layout.pageCounts
            currentIndex: layout.host !== null ? Math.min(9, layout.host.scaling.fitToWidth) : 0
            onActivated: function(index) { layout.host.setFitTo(index, layout.host.scaling.fitToHeight) }
        }
    }
    property Component scaleHeightSlot: Component {
        Tk.ComboBox {
            objectName: "scaleHeightCombo"
            small: true
            implicitWidth: 104
            tooltip: qsTr("Height: pages tall")
            model: layout.pageCounts
            currentIndex: layout.host !== null ? Math.min(9, layout.host.scaling.fitToHeight) : 0
            onActivated: function(index) { layout.host.setFitTo(layout.host.scaling.fitToWidth, index) }
        }
    }
    property Component scalePercentSlot: Component {
        Tk.NumberField {
            objectName: "scalePercentField"
            small: true
            implicitWidth: 92
            from: 10
            to: 400
            stepSize: 5
            suffix: "%"
            tooltip: qsTr("Scale (Adjust to; Automatic width and height)")
            enabled: layout.host !== null && !layout.host.scaling.fitToPage
            value: layout.host !== null ? layout.host.scaling.scale : 100
            onValueModified: function(v) { layout.host.setScalePercent(Math.round(v)) }
        }
    }

    // M90 (D-098): Table Design's Table Name box — Enter renames the table
    // (every reference follows); Excel's refusal shows in the status bar.
    property Component tableNameSlot: Component {
        Tk.TextField {
            objectName: "tableNameField"
            implicitWidth: 120
            tooltip: qsTr("Table Name")
            text: layout.host !== null ? layout.host.tableName : ""
            onAccepted: if (layout.host !== null && text !== layout.host.tableName) layout.host.renameTableTo(text)
        }
    }

    // M104 (D-121): the Formulas tab. A function drop-down lists the functions
    // of a category as the app's calcFunction_* actions and ends, as Excel's do,
    // with the entry that opens Insert Function on that category (the panel's
    // Function Library item: calcFunctionCategory_<Category>); Recently Used and
    // Use in Formula are drop-downs over live lists (the functions last used, the
    // names a formula can use), so they are slots, like the font box.
    function functionMenu(category) {
        if (layout.host === null) return []
        const opener = "calcFunctionCategory_" + category.replace(/\s*&\s*/g, "").replace(/\s+/g, "")
        return layout.host.formulas.categoryActionIds(category).concat(["|", opener])
    }
    property Component recentSlot: Component {
        Tk.RibbonButton {
            id: button
            objectName: "recentFunctionsButton"
            size: "small"
            iconName: "history"
            hasMenu: true
            text: qsTr("Recently Used")
            enabled: layout.host !== null && layout.host.formulas.recentFunctions.length > 0
            onClicked: menu.popup(button, Qt.point(0, button.height))
            Tk.Menu {
                id: menu
                Repeater {
                    model: layout.host !== null ? layout.host.formulas.recentFunctions : []
                    Tk.MenuItem {
                        required property string modelData
                        objectName: "recentFunction_" + modelData
                        text: modelData
                        onTriggered: layout.host.formulas.openFunction(modelData)
                    }
                }
            }
        }
    }
    property Component useNameSlot: Component {
        Tk.RibbonButton {
            id: button
            objectName: "useInFormulaButton"
            size: "small"
            iconName: "clipboard-paste"
            hasMenu: true
            text: qsTr("Use in Formula")
            onClicked: menu.popup(button, Qt.point(0, button.height))
            Tk.Menu {
                id: menu
                Repeater {
                    model: layout.host !== null ? layout.host.formulas.nameChoices : []
                    Tk.MenuItem {
                        required property var modelData
                        objectName: "useName_" + modelData.name
                        text: modelData.name
                        onTriggered: layout.host.formulas.useName(modelData.name)
                    }
                }
                Tk.MenuSeparator { visible: layout.host !== null && layout.host.formulas.nameChoices.length > 0 }
                Tk.MenuItem {
                    objectName: "useNamePasteNames"
                    text: qsTr("Paste Names…")
                    shortcut: "F3"
                    onTriggered: layout.host.actions.trigger("calcPasteNamesAction")
                }
            }
        }
    }
    // M105 (D-122): the Format tab's Current Selection box, and Size's Height
    // and Width (the chart's pixels at 100 %), over the chart controller.
    property Component chartElementSlot: Component {
        Tk.ComboBox {
            objectName: "chartRibbonElement"
            implicitWidth: 190
            small: true
            model: layout.host !== null ? layout.host.chartTools.elements : []
            textRole: "label"
            currentIndex: {
                const list = layout.host !== null ? layout.host.chartTools.elements : []
                const at = list.findIndex(function(e) { return e.id === layout.host.chartTools.element })
                return at < 0 ? 0 : at
            }
            onActivated: function(i) { layout.host.chartTools.selectElement(layout.host.chartTools.elements[i].id) }
        }
    }
    property Component chartHeightSlot: Component {
        Tk.NumberField {
            objectName: "chartRibbonHeight"
            label: qsTr("Height")
            small: true
            from: 40; to: 4000; decimals: 0; suffix: " px"
            value: layout.host !== null ? layout.host.chartTools.geometry.heightPx || 0 : 0
            onValueModified: function(v) { layout.host.chartTools.setSize(layout.host.chartTools.geometry.widthPx, v) }
        }
    }
    property Component chartWidthSlot: Component {
        Tk.NumberField {
            objectName: "chartRibbonWidth"
            label: qsTr("Width")
            small: true
            from: 60; to: 4000; decimals: 0; suffix: " px"
            value: layout.host !== null ? layout.host.chartTools.geometry.widthPx || 0 : 0
            onValueModified: function(v) { layout.host.chartTools.setSize(v, layout.host.chartTools.geometry.heightPx) }
        }
    }
    // Home ▸ Paste's gallery (M106): a fresh paste each way, then Paste Special….
    readonly property var pasteGalleryIds: ["calcPasteChoice_paste", "calcPasteChoice_formulas",
        "calcPasteChoice_formulasNumberFormat", "calcPasteChoice_keepSource", "calcPasteChoice_noBorders",
        "calcPasteChoice_keepWidths", "calcPasteChoice_transpose", "|", "calcPasteChoice_values",
        "calcPasteChoice_valuesNumberFormat", "calcPasteChoice_valuesSource", "|", "calcPasteChoice_formatting",
        "calcPasteChoice_link", "|", "calcPasteSpecialAction"]

    readonly property var tabs: [
        StandardRibbon.fileTab([
            { id: "workbookProperties", label: qsTr("Workbook"), items: [
                { action: "calcPropertiesAction", size: "large", label: qsTr("Properties") },
                { action: "calcNewFromTemplateAction", label: qsTr("Templates") },
                { action: "calcSaveTemplateAction", label: qsTr("Save Template") },
                { action: "calcOptionsAction", label: qsTr("Options"), iconName: "settings" }] }
        ], layout.host && layout.host.templateActionIds.length
            ? layout.host.templateActionIds.concat(["|", "calcNewFromTemplateAction", "calcBrowseTemplateAction"])
            : ["calcNewFromTemplateAction", "calcBrowseTemplateAction"], []),
        { id: "home", label: qsTr("Home"), keyTip: "H", groups: [
            StandardRibbon.historyGroup(),
            // Excel's Clipboard: Paste with its gallery and Paste Special (M106), Cut,
            // Copy and the Format Painter (M107).
            { id: "clipboard", label: qsTr("Clipboard"), items: [
                { id: "editPasteAction", action: "editPasteAction", split: true, size: "large", menu: layout.pasteGalleryIds },
                "editCutAction", "editCopyAction",
                { action: "calcFormatPainterAction", iconName: "paintbrush" }] },
            { id: "font", label: qsTr("Font"), rows: [
                [{ id: "fontFamily", component: fontSlot }, { id: "fontSize", component: sizeSlot },
                 { action: "calcIncreaseFontSizeAction", size: "icon" }, { action: "calcDecreaseFontSizeAction", size: "icon" }],
                [{ action: "formatBoldAction", size: "icon" }, { action: "formatItalicAction", size: "icon" },
                 // M99 (D-115): Underline with Excel's Double Underline beside it.
                 { id: "formatUnderlineAction", action: "formatUnderlineAction", split: true, size: "icon",
                   menu: ["formatUnderlineAction", "calcUnderlineDoubleAction"] },
                 { action: "formatStrikeOutAction", size: "icon" },
                 // Excel's Borders list; the line it draws is chosen beside it.
                 { id: "borders", label: qsTr("Borders"), iconName: "grid-2x2", size: "icon",
                   menu: ["calcBorderBottomAction", "calcBorderTopAction", "calcBorderLeftAction", "calcBorderRightAction",
                          "|", "calcBordersNoneAction", "calcBordersAllAction", "calcBordersOutlineAction",
                          "calcBorderThickOutsideAction", "|", "calcBorderBottomDoubleAction", "calcBorderBottomThickAction",
                          "calcBorderTopBottomAction", "calcBorderTopThickBottomAction", "calcBorderTopDoubleBottomAction"] },
                 { id: "borderStyle", label: qsTr("Border Line Style"), iconName: "minus", size: "icon",
                   menu: ["calcBorderStyle_thin", "calcBorderStyle_hair", "calcBorderStyle_dotted", "calcBorderStyle_dashDotDot",
                          "calcBorderStyle_dashDot", "calcBorderStyle_dashed", "calcBorderStyle_medium",
                          "calcBorderStyle_mediumDashDotDot", "calcBorderStyle_mediumDashDot", "calcBorderStyle_mediumDashed",
                          "calcBorderStyle_thick", "calcBorderStyle_double", "calcBorderStyle_slantDashDot"] },
                 { id: "borderColor", label: qsTr("Border Line Color"), iconName: "pipette", size: "icon",
                   menu: ["calcBorderColor_auto", "calcBorderColor_black", "calcBorderColor_gray", "calcBorderColor_darkRed",
                          "calcBorderColor_red", "calcBorderColor_orange", "calcBorderColor_yellow", "calcBorderColor_lightGreen",
                          "calcBorderColor_green", "calcBorderColor_lightBlue", "calcBorderColor_blue", "calcBorderColor_darkBlue",
                          "calcBorderColor_purple", "calcBorderColorMoreAction"] },
                 { id: "textColor", component: textColorSlot }, { id: "fillColor", component: fillColorSlot },
                 { action: "calcFormatCellsFontAction", size: "icon" }]] },
            { id: "alignment", label: qsTr("Alignment"), rows: [
                [{ action: "calcAlignTopAction", size: "icon" }, { action: "calcAlignMiddleAction", size: "icon" },
                 { action: "calcAlignBottomAction", size: "icon" },
                 { id: "orientation", label: qsTr("Orientation"), iconName: "rotate-ccw", size: "icon",
                   menu: ["calcOrientCounterclockwiseAction", "calcOrientClockwiseAction", "calcOrientVerticalAction",
                          "calcOrientUpAction", "calcOrientDownAction"] },
                 { action: "calcWrapTextAction", size: "icon" }],
                [{ action: "formatAlignLeftAction", size: "icon" }, { action: "formatAlignCenterAction", size: "icon" },
                 { action: "formatAlignRightAction", size: "icon" },
                 { action: "calcIndentDecreaseAction", size: "icon" }, { action: "calcIndentIncreaseAction", size: "icon" },
                 // Excel keeps these in Format Cells ▸ Alignment; the dialog is a later lane.
                 { id: "horizontalAlignment", label: qsTr("More Alignment"), iconName: "align-justify", size: "icon",
                   menu: ["calcAlignGeneralAction", "calcAlignFillAction", "calcAlignJustifyAction", "calcAlignCenterAcrossAction",
                          "calcAlignDistributedAction", "|", "calcAlignVJustifyAction", "calcAlignVDistributedAction", "|",
                          "calcShrinkToFitAction"] },
                 { action: "calcMergeCellsAction", iconName: "table-cells-merge" },
                 { action: "calcUnmergeCellsAction", size: "icon", iconName: "table-cells-split" },
                 { action: "calcFormatCellsAlignmentAction", size: "icon" }]] },
            { id: "number", label: qsTr("Number"), rows: [
                [{ id: "numberFormat", component: numberFormatSlot }],
                // M107 (D-124): Excel's Number group — Accounting (with its currency choices),
                // Percent, Comma, Increase / Decrease Decimal — and the group launcher.
                [{ id: "accountingFormat", action: "calcAccountingFormatAction", split: true, size: "icon",
                   menu: ["calcAccountingSymbol_1", "calcAccountingSymbol_6", "calcAccountingSymbol_4", "calcAccountingSymbol_8",
                          "calcAccountingSymbol_11", "|", "calcThousandsFormatAction", "calcMoreNumberFormatsAction"] },
                 { action: "calcPercentStyleAction", size: "icon" }, { action: "calcCommaStyleAction", size: "icon" },
                 { action: "calcIncreaseDecimalAction", size: "icon" }, { action: "calcDecreaseDecimalAction", size: "icon" },
                 { action: "calcFormatCellsNumberAction", size: "icon" }]] },
            { id: "styles", label: qsTr("Styles"), items: [
                { id: "condFormatMenu", label: qsTr("Conditional Formatting"), iconName: "paint-bucket", size: "large",
                  menu: ["calcCondFormatTop10Action", "calcCondFormatAboveAverageAction", "calcCondFormatDuplicatesAction", "|",
                         "calcCondFormatDataBarsAction", "calcCondFormatColorScaleAction", "calcCondFormatIconSetAction", "|",
                         "calcCondFormatNewRuleAction", "calcCondFormatClearSelectionAction", "calcCondFormatClearSheetAction", "|",
                         "calcCondFormatAction"] },
                // M107 (D-124): the Table Styles and Cell Styles galleries.
                { action: "calcTableStylesAction", size: "large", label: qsTr("Format as Table"), iconName: "grid-3x3" },
                { action: "calcCellStylesAction", size: "large", label: qsTr("Cell Styles"), iconName: "palette" }] },
            { id: "cells", label: qsTr("Cells"), items: [
                { action: "calcInsertRowsAction", label: qsTr("Insert rows") },
                { action: "calcInsertColumnsAction", label: qsTr("Insert columns") },
                { action: "calcDeleteRowsAction", label: qsTr("Delete rows") },
                { action: "calcDeleteColumnsAction", label: qsTr("Delete columns") },
                // M106 (D-123): Excel's Insert / Delete Cells (shift right or down, left or up).
                { id: "insertCellsMenu", label: qsTr("Insert cells"), iconName: "between-horizontal-start",
                  menu: ["calcInsertCellsAction", "calcInsertCopiedCellsAction", "calcInsertCutCellsAction"] },
                { action: "calcDeleteCellsAction", label: qsTr("Delete cells"), iconName: "between-horizontal-end" },
                { id: "cellSize", label: qsTr("Size"), iconName: "move-horizontal",
                  menu: ["calcRowHeightAction", "calcColumnWidthAction", "calcOptimalWidthAction"] },
                { id: "cellVisibility", label: qsTr("Hide & unhide"), iconName: "eye-off",
                  menu: ["calcHideRowsAction", "calcUnhideRowsAction", "calcHideColumnsAction", "calcUnhideColumnsAction"] },
                // M107 (D-124): Excel's Format menu (the ribbon's menus are flat lists).
                { id: "cellFormat", label: qsTr("Format"), iconName: "settings-2", size: "large",
                  menu: ["calcRowHeightAction", "calcAutoFitRowHeightAction", "calcColumnWidthAction", "calcOptimalWidthAction",
                         "calcDefaultWidthAction", "|", "calcHideRowsAction", "calcUnhideRowsAction", "calcHideColumnsAction",
                         "calcUnhideColumnsAction", "calcSheetHideAction", "calcSheetUnhideAction", "|",
                         "calcSheetRenameAction", "calcSheetMoveCopyAction", "calcTabColorDialogAction", "|",
                         "calcProtectSheetAction", "calcLockCellAction", "calcFormatCellsAction"] }] },
            { id: "editing", label: qsTr("Editing"), items: [
                { action: "calcAutoSumAction", size: "large" },
                // M106 (D-123): Excel's Fill (with Series, Justify, Across Worksheets) beside Clear
                // and Find & Select (Go To, Go To Special).
                { id: "fillMenu", label: qsTr("Fill"), iconName: "arrow-down-to-line", size: "large",
                  menu: ["calcFillDownAction", "calcFillRightAction", "calcFillUpAction", "calcFillLeftAction",
                         "calcFillAcrossSheetsAction", "|", "calcFillSeriesAction", "calcFillJustifyAction", "|",
                         "calcEditCustomListsAction"] },
                { action: "calcSortAscendingAction" },
                { action: "calcSortDescendingAction" },
                // Clear after the sorts: the two labelled buttons share a column, the icons the next.
                { id: "clearMenu", label: qsTr("Clear"), iconName: "eraser", size: "large",
                  menu: ["calcClearAllAction", "calcClearFormatsAction", "calcClearContentsAction", "calcClearNotesAction",
                         "calcClearHyperlinksAction", "calcRemoveHyperlinksAction"] },
                // M108 (D-125): Excel's Sort & Filter drop-down, with Custom Sort.
                { id: "sortFilterMenu", label: qsTr("Sort & Filter"), iconName: "arrow-up-down",
                  menu: ["calcSortAscendingAction", "calcSortDescendingAction", "calcSortCustomAction", "calcAutoFilterAction",
                         "calcFilterClearAction", "calcFilterReapplyAction", "|", "calcFilterSelectedValueAction",
                         "calcFilterSelectedFillAction", "calcFilterSelectedFontAction", "calcFilterSelectedIconAction"] },
                { id: "findSelectMenu", label: qsTr("Find & Select"), iconName: "search", size: "large",
                  menu: ["editFindAction", "editReplaceAction", "|", "calcGoToAction", "calcGoToSpecialAction", "|",
                         "calcSelectFormulasAction", "calcSelectConstantsAction", "calcSelectNotesAction",
                         "calcSelectConditionalFormatsAction", "calcSelectValidationAction", "|",
                         "calcSelectionAddModeAction", "editSelectAllAction"] }] }
        ] },
        { id: "insert", label: qsTr("Insert"), keyTip: "N", groups: [
            { id: "tables", label: qsTr("Tables"), items: [
                { action: "calcInsertPivotTableAction", size: "large", iconName: "table-2" },
                { action: "calcRecommendedPivotsAction", size: "large", label: qsTr("Recommended PivotTables"), iconName: "table-2" },
                { action: "calcInsertTableAction", size: "large", iconName: "table" },
                { action: "calcTableTotalRowAction", iconName: "sigma" }] },
            { id: "charts", label: qsTr("Charts"), items: [
                { action: "insertChartAction", size: "large" },
                { action: "calcQuickAnalysisAction", label: qsTr("Quick Analysis") }] },
            { id: "selectors", label: qsTr("Filters"), items: ["calcInsertSlicerAction", "calcInsertTimelineAction"] },
            { id: "illustrations", label: qsTr("Illustrations"), items: [
                { action: "insertImageAction", size: "large", iconName: "image" },
                { action: "calcInsertShapeAction", size: "large" }, { action: "calcInsertTextBoxAction", size: "large" }] },
            // M90 (D-098): Excel's Sparklines group.
            { id: "sparklines", label: qsTr("Sparklines"), items: [
                { action: "calcInsertSparklineLineAction", label: qsTr("Line") },
                { action: "calcInsertSparklineColumnAction", label: qsTr("Column") },
                { action: "calcInsertSparklineWinLossAction", label: qsTr("Win/Loss") }] },
            { id: "links", label: qsTr("Links"), items: [
                { action: "insertHyperlinkAction", size: "large" },
                "calcEditHyperlinkAction", "calcOpenHyperlinkAction", "calcRemoveHyperlinkAction"] },
            { id: "comments", label: qsTr("Comments"), items: [
                { action: "calcCommentAction", size: "large" },
                { action: "calcDeleteCommentAction", iconName: "message-square-x" }] },
            { id: "sheets", label: qsTr("Sheets"), items: [{ action: "insertSheetAction", size: "large", iconName: "sheet" }] },
            { id: "insertText", label: qsTr("Text"), items: [{ action: "calcHeaderFooterAction", size: "large" }] }
        ] },
        // ---- Page Layout (M78, D-087): Excel's tab ----
        { id: "pageLayout", label: qsTr("Page Layout"), keyTip: "P", groups: [
            { id: "documentThemes", label: qsTr("Themes"), items: [
                { id: "themeMenu", action: "calcThemesAction", split: true, size: "large", label: qsTr("Themes"),
                  menu: ["calcThemesAction", "calcThemeOfficeDefaultAction", "calcThemeOfficeEffectsAction", "calcBrowseThemesAction", "calcSaveThemeAction"] },
                "calcThemeColorsAction", "calcThemeFontsAction", "calcThemeEffectsAction"] },
            { id: "sheetBackground", label: qsTr("Background"), items: [
                { action: "calcBackgroundAction", size: "large" }, "calcDeleteBackgroundAction"] },

            { id: "pageSetup", label: qsTr("Page Setup"), items: [
                { id: "margins", label: qsTr("Margins"), iconName: "square-dashed", size: "large",
                  menu: ["calcMarginsNormalAction", "calcMarginsWideAction", "calcMarginsNarrowAction", "|", "calcMarginsCustomAction"] },
                { id: "orientation", label: qsTr("Orientation"), iconName: "rotate-cw", size: "large",
                  menu: ["calcOrientationPortraitAction", "calcOrientationLandscapeAction"] },
                { id: "paperSize", label: qsTr("Size"), iconName: "file", size: "large",
                  menu: (layout.host !== null ? layout.host.paperSizeIds : []).concat(["|", "calcPaperSizeMoreAction"]) },
                { id: "printArea", label: qsTr("Print Area"), iconName: "frame",
                  menu: ["calcSetPrintAreaAction", "calcClearPrintAreaAction"] },
                { id: "breaks", label: qsTr("Breaks"), iconName: "separator-horizontal",
                  menu: ["calcInsertPageBreakAction", "calcRemovePageBreakAction", "calcResetPageBreaksAction"] },
                { action: "calcPrintTitlesAction" },
                { action: "calcPageSetupAction", iconName: "layout-template" }] },
            { id: "scaleToFit", label: qsTr("Scale to Fit"), rows: [
                [{ id: "scaleWidth", component: scaleWidthSlot }, { id: "scaleHeight", component: scaleHeightSlot }],
                [{ id: "scalePercent", component: scalePercentSlot },
                 { id: "scaling", label: qsTr("Scaling"), iconName: "scaling",
                   menu: ["calcScaleNoneAction", "calcScaleFitSheetAction", "calcScaleFitColumnsAction", "calcScaleFitRowsAction"] }]] },
            { id: "sheetOptions", label: qsTr("Sheet Options"), items: [
                "calcPrintGridlinesAction", "calcPrintHeadingsAction"] }
        ] },
        // ---- Formulas (M104, D-121): Excel's tab ----
        { id: "formulas", label: qsTr("Formulas"), keyTip: "M", groups: [
            { id: "functionLibrary", label: qsTr("Function Library"), items: [
                { action: "calcInsertFunctionAction", size: "large", label: qsTr("Insert Function") },
                { id: "autoSum", action: "calcAutoSumAction", split: true, size: "large", label: qsTr("AutoSum"), iconName: "sigma",
                  menu: ["calcAutoSumAction", "calcAutoSumAverageAction", "calcAutoSumCountAction", "calcAutoSumMaxAction",
                         "calcAutoSumMinAction", "|", "calcAutoSumMoreAction"] },
                { id: "recentFunctions", component: recentSlot },
                { id: "fnFinancial", label: qsTr("Financial"), iconName: "banknote", menu: layout.functionMenu("Financial") },
                { id: "fnLogical", label: qsTr("Logical"), iconName: "circle-help", menu: layout.functionMenu("Logical") },
                { id: "fnText", label: qsTr("Text"), iconName: "type", menu: layout.functionMenu("Text") },
                { id: "fnDate", label: qsTr("Date && Time"), iconName: "calendar-clock", menu: layout.functionMenu("Date & Time") },
                { id: "fnLookup", label: qsTr("Lookup && Reference"), iconName: "search", menu: layout.functionMenu("Lookup & Reference") },
                { id: "fnMath", label: qsTr("Math && Trig"), iconName: "percent", menu: layout.functionMenu("Math & Trig") },
                { id: "fnStatistical", label: qsTr("Statistical"), iconName: "chart-column", menu: layout.functionMenu("Statistical") },
                { id: "fnEngineering", label: qsTr("Engineering"), iconName: "wrench", menu: layout.functionMenu("Engineering") },
                { id: "fnDatabase", label: qsTr("Database"), iconName: "table-2", menu: layout.functionMenu("Database") },
                { id: "fnInformation", label: qsTr("Information"), iconName: "info", menu: layout.functionMenu("Information") },
                { id: "fnCompatibility", label: qsTr("Compatibility"), iconName: "history", menu: layout.functionMenu("Compatibility") },
                { id: "fnWeb", label: qsTr("Web"), iconName: "link", menu: layout.functionMenu("Web") }] },
            { id: "definedNames", label: qsTr("Defined Names"), items: [
                { action: "calcNameManagerAction", size: "large", label: qsTr("Name Manager") },
                { action: "calcDefineNameAction", label: qsTr("Define Name"), iconName: "text-cursor-input" },
                { id: "useInFormula", action: "calcPasteNamesAction", component: useNameSlot },
                { action: "calcCreateNamesAction", label: qsTr("Create from Selection"), iconName: "table-cells-split" }] },
            { id: "formulaAuditing", label: qsTr("Formula Auditing"), items: [
                { action: "calcTracePrecedentsAction" },
                { action: "calcTraceDependentsAction" },
                { id: "removeArrows", action: "calcRemoveArrowsAction", split: true, label: qsTr("Remove Arrows"), iconName: "eraser",
                  menu: ["calcRemoveArrowsAction", "calcRemovePrecedentArrowsAction", "calcRemoveDependentArrowsAction"] },
                { action: "calcShowFormulasAction", iconName: "file-text" },
                { id: "errorChecking", action: "calcErrorCheckingAction", split: true, label: qsTr("Error Checking"), iconName: "circle-alert",
                  menu: ["calcErrorCheckingAction", "calcTraceErrorAction", "calcCircularReferencesAction"] },
                { action: "calcEvaluateFormulaAction" },
                { action: "calcWatchWindowAction" }] },
            { id: "calculation", label: qsTr("Calculation"), items: [
                { id: "calcOptions", label: qsTr("Calculation Options"), iconName: "calculator", size: "large",
                  menu: ["calcCalcAutomaticAction", "calcCalcExceptTablesAction", "calcCalcManualAction", "|", "calcFormulaOptionsAction"] },
                { action: "calcCalculateNowAction", iconName: "refresh-cw" },
                { action: "calcCalculateSheetAction", iconName: "list-restart" }] }
        ] },
        { id: "data", label: qsTr("Data"), keyTip: "D", groups: [
            { id: "sortFilter", label: qsTr("Sort & filter"), items: [
                { action: "calcAutoFilterAction", size: "large" },
                "calcSortAscendingAction", "calcSortDescendingAction",
                // M108 (D-125): Sort…, Clear, Reapply and Advanced.
                { action: "calcSortCustomAction", size: "large" },
                "calcFilterClearAction", "calcFilterReapplyAction", "calcAdvancedFilterAction"] },
            { id: "dataTools", label: qsTr("Data tools"), items: [
                { action: "calcTextToColumnsAction", size: "large" },
                { action: "calcFlashFillAction" },
                { action: "calcRemoveDuplicatesAction" },
                { id: "dataValidation", action: "calcValidationAction", split: true, label: qsTr("Data Validation"),
                  iconName: "list-checks", menu: ["calcValidationAction", "calcCircleInvalidAction", "calcClearCirclesAction"] },
                { action: "calcConsolidateAction" }] },
            { id: "forecast", label: qsTr("Forecast"), items: [
                { id: "whatIf", label: qsTr("What-If Analysis"), iconName: "wand", size: "large",
                  menu: ["calcScenarioManagerAction", "calcGoalSeekAction", "calcDataTableAction"] },
                { action: "calcForecastSheetAction", size: "large" }] },
            { id: "fill", label: qsTr("Fill"), items: [
                { action: "calcFillDownAction", iconName: "arrow-down-to-line" },
                { action: "calcFillRightAction", iconName: "arrow-right" }] },
            { id: "outline", label: qsTr("Outline"), items: [
                // M108 (D-125): Group and Ungroup carry Auto Outline and Clear Outline.
                { id: "groupMenu", action: "calcGroupAction", split: true, label: qsTr("Group"), iconName: "group", size: "large",
                  menu: ["calcGroupAction", "calcAutoOutlineAction"] },
                { id: "ungroupMenu", action: "calcUngroupAction", split: true, label: qsTr("Ungroup"), iconName: "ungroup", size: "large",
                  menu: ["calcUngroupAction", "calcClearOutlineAction"] },
                { action: "calcSubtotalAction", size: "large" },
                "calcShowDetailAction", "calcHideDetailAction", "calcOutlineSettingsAction"] },
            // M90 (D-098): Excel's Analyze group (the Solver add-in).
            { id: "analyze", label: qsTr("Analyze"), items: [
                { action: "calcDataAnalysisAction", size: "large" },
                { action: "calcSolverAction", size: "large" }] },
            // M108 (D-125): Get & Transform Data - From Text/CSV, which leaves a
            // connection Refresh All reads again.
            { id: "getData", label: qsTr("Get & Transform Data"), items: [
                { action: "calcFromTextCsvAction", size: "large" }] },
            // M103 (D-119): Excel's Queries & Connections group, which holds Edit Links;
            // M108: Refresh All (with Refresh) and Connections.
            { id: "queriesConnections", label: qsTr("Queries & Connections"), items: [
                { id: "refreshMenu", action: "calcRefreshAllAction", split: true, label: qsTr("Refresh All"), iconName: "refresh-cw", size: "large",
                  menu: ["calcRefreshAllAction", "calcRefreshAction"] },
                { action: "calcConnectionsAction" },
                { action: "calcEditLinksAction", size: "large", iconName: "link-2" }] }
        ] },
        { id: "review", label: qsTr("Review"), keyTip: "R", groups: [
            { id: "reviewProofing", label: qsTr("Proofing"), items: [
                { action: "calcSpellingAction", size: "large" },
                { action: "calcCheckAccessibilityAction", size: "large" },
                { action: "calcWorkbookStatisticsAction", size: "large" }] },
            { id: "reviewComments", label: qsTr("Comments"), items: [
                { action: "calcNewCommentAction", size: "large" },
                { action: "calcShowCommentsAction", size: "large" },
                "calcPreviousCommentAction", "calcNextCommentAction", "calcConvertNotesAction",
                "calcResolveCommentAction", "calcReopenCommentAction", "calcDeleteThreadAction"] },
            { id: "reviewNotes", label: qsTr("Notes"), items: [
                { action: "calcCommentAction", size: "large" },
                { action: "calcDeleteCommentAction", iconName: "message-square-x" }] },
            { id: "protect", label: qsTr("Protect"), items: [
                { action: "calcAllowEditRangesAction", size: "large" },
                { action: "calcProtectSheetAction", size: "large" },
                { action: "calcProtectWorkbookAction", size: "large" },
                "calcUnprotectSheetAction", "calcUnprotectWorkbookAction",
                "calcLockCellAction", "calcHideFormulaAction"] }
        ] },
        { id: "sheet", label: qsTr("Sheet"), keyTip: "S", groups: [
            { id: "sheetManage", label: qsTr("Sheets"), items: [
                { action: "insertSheetAction", size: "large", iconName: "sheet" },
                { action: "calcSheetRenameAction", iconName: "pencil" },
                { action: "calcSheetDuplicateAction", iconName: "copy-plus" },
                { action: "calcSheetDeleteAction", iconName: "trash-2" }] },
            { id: "sheetOrder", label: qsTr("Order"), items: [
                { action: "calcSheetMoveLeftAction", iconName: "arrow-left" },
                { action: "calcSheetMoveRightAction", iconName: "arrow-right" },
                { action: "calcSheetMoveCopyAction", iconName: "copy-plus" }] },
            { id: "sheetVisibility", label: qsTr("Visibility"), items: [
                { action: "calcSheetHideAction", iconName: "eye-off" },
                { action: "calcSheetUnhideAction", iconName: "eye" }] },
            // M106 (D-123): Ctrl+click / Shift+click on the tabs groups sheets.
            { id: "sheetGroup", label: qsTr("Group"), items: [
                { action: "calcSelectAllSheetsAction", iconName: "layers" },
                { action: "calcUngroupSheetsAction", iconName: "ungroup" }] },
            // M99 (D-115): Excel's Tab Color.
            { id: "sheetTabColor", label: qsTr("Tab Color"), items: [
                { id: "tabColor", label: qsTr("Tab Color"), iconName: "palette", size: "large",
                  menu: ["calcTabColor_darkRed", "calcTabColor_red", "calcTabColor_orange", "calcTabColor_yellow",
                         "calcTabColor_lightGreen", "calcTabColor_green", "calcTabColor_lightBlue", "calcTabColor_blue",
                         "calcTabColor_darkBlue", "calcTabColor_purple", "calcTabColorNoneAction", "calcTabColorMoreAction"] }] }
        ] },
        StandardRibbon.viewTab([
            { id: "workbookViews", label: qsTr("Workbook Views"), items: [
                { action: "calcViewNormalAction", size: "large" },
                { action: "calcViewPageLayoutAction", size: "large" },
                { action: "calcViewPageBreakPreviewAction", size: "large" },
                { action: "calcCustomViewsAction", size: "large", label: qsTr("Custom Views") }] },
            { id: "viewShow", label: qsTr("Worksheet Display"), items: [
                "calcViewGridlinesAction", "calcViewHeadingsAction", "calcViewFormulaBarAction", "calcViewZerosAction",
                "calcViewRulerAction", "calcViewWhiteSpaceAction",
                { id: "workbookDisplay", label: qsTr("Workbook Display"), iconName: "panels-top-left",
                  menu: ["calcViewHorizontalScrollAction", "calcViewVerticalScrollAction", "calcViewSheetTabsAction"] }] },
            { id: "selectionView", label: qsTr("Selection"), items: [
                { action: "calcZoomSelectionAction", size: "large" },
                { id: "statusStatistics", label: qsTr("Status Bar"), iconName: "sigma",
                  menu: ["calcStatusAverageAction", "calcStatusCountAction", "calcStatusNumbersAction",
                         "calcStatusMinimumAction", "calcStatusMaximumAction", "calcStatusSumAction"] }] },
            { id: "freeze", label: qsTr("Window"), items: [
                { id: "freezeMenu", action: "calcFreezePanesAction", split: true, size: "large", iconName: "snowflake",
                  label: qsTr("Freeze Panes"),
                  menu: ["calcFreezePanesAction", "calcFreezeTopRowAction", "calcFreezeFirstColumnAction"] },
                "calcViewSplitAction", "calcViewNewWindowAction"] },
            StandardRibbon.assistantGroup([])
        ]),
        // ---- M114 (D-131): the Developer tab (Excel's key tip L) ----
        { id: "developer", label: qsTr("Developer"), keyTip: "L", groups: [
            { id: "developerCode", label: qsTr("Code"), items: [
                { action: "calcVisualBasicAction", size: "large" },
                { action: "calcMacrosAction", size: "large" },
                "calcMacroSecurityAction"] }
        ] },
        // ---- M90 (D-098): Excel's contextual Sparkline and Table Design tabs ----
        { id: "sparkline", label: qsTr("Sparkline"), keyTip: "JS", contextId: "sparkline", groups: [
            { id: "sparklineEdit", label: qsTr("Sparkline"), items: [
                { id: "sparklineEditData", action: "calcSparklineEditDataAction", split: true, size: "large",
                  label: qsTr("Edit Data"), iconName: "square-pen",
                  menu: ["calcSparklineEditDataAction", "calcSparklineEditSingleAction", "|",
                         "calcSparklineHiddenEmptyAction"] }] },
            { id: "sparklineType", label: qsTr("Type"), items: [
                "calcSparklineTypeLineAction", "calcSparklineTypeColumnAction", "calcSparklineTypeWinLossAction"] },
            { id: "sparklineShow", label: qsTr("Show"), rows: [
                ["calcSparklineHighPointAction", "calcSparklineLowPointAction", "calcSparklineNegativePointsAction"],
                ["calcSparklineFirstPointAction", "calcSparklineLastPointAction", "calcSparklineMarkersAction"]] },
            { id: "sparklineStyle", label: qsTr("Style"), items: [
                { action: "calcSparklineColorsAction", size: "large", label: qsTr("Colors") }] },
            { id: "sparklineGroup", label: qsTr("Group"), items: [
                { id: "sparklineAxis", label: qsTr("Axis"), iconName: "ruler", size: "large",
                  menu: ["calcSparklineAxisGeneralAction", "calcSparklineAxisDateAction", "calcSparklineAxisShowAction",
                         "calcSparklineAxisRightToLeftAction", "|", "calcSparklineMinAutoAction",
                         "calcSparklineMinSameAction", "calcSparklineMinCustomAction", "|",
                         "calcSparklineMaxAutoAction", "calcSparklineMaxSameAction", "calcSparklineMaxCustomAction"] },
                "calcSparklineGroupAction", "calcSparklineUngroupAction",
                { id: "sparklineClear", label: qsTr("Clear"), iconName: "eraser",
                  menu: ["calcSparklineClearAction", "calcSparklineClearGroupAction"] }] }
        ] },
        // ---- M105 (D-122): Excel's contextual Chart Design and Format tabs ----
        // AGENT-NOTE: QindaTK's ribbon dropdowns are flat lists, so Add Chart
        // Element's cascading menu is a row of dropdowns (Axes … Up/Down Bars) —
        // the same entries the Chart menu nests; the galleries are dropdowns
        // of the app-scoped calcChartLayout_*, calcChartColors_* and
        // calcChartStyle_* ids, like the PivotTable styles.
        { id: "chartDesign", label: qsTr("Chart Design"), keyTip: "JC", contextId: "chart", groups: [
            { id: "chartElements", label: qsTr("Add Chart Element"), rows: [
                [{ id: "chartAxes", label: qsTr("Axes"), iconName: "ruler",
                   menu: ["calcChartAxisPrimaryHAction", "calcChartAxisPrimaryVAction", "calcChartAxisSecondaryHAction",
                          "calcChartAxisSecondaryVAction", "|", "calcChartMoreAxesAction"] },
                 { id: "chartAxisTitles", label: qsTr("Axis Titles"), iconName: "type",
                   menu: ["calcChartAxisTitlePrimaryHAction", "calcChartAxisTitlePrimaryVAction",
                          "calcChartAxisTitleSecondaryHAction", "calcChartAxisTitleSecondaryVAction", "|",
                          "calcChartMoreAxisTitlesAction"] },
                 { id: "chartTitle", label: qsTr("Chart Title"), iconName: "type",
                   menu: ["calcChartTitleNoneAction", "calcChartTitleAboveAction", "calcChartTitleOverlayAction", "|",
                          "calcChartMoreTitleAction"] },
                 { id: "chartDataLabels", label: qsTr("Data Labels"), iconName: "tag",
                   menu: ["calcChartLabelsNoneAction", "calcChartLabelsCenterAction", "calcChartLabelsInsideEndAction",
                          "calcChartLabelsInsideBaseAction", "calcChartLabelsOutsideEndAction", "calcChartLabelsBestFitAction",
                          "calcChartLabelsLeftAction", "calcChartLabelsRightAction", "calcChartLabelsAboveAction",
                          "calcChartLabelsBelowAction", "|", "calcChartMoreDataLabelsAction"] },
                 { id: "chartDataTable", label: qsTr("Data Table"), iconName: "table-2",
                   menu: ["calcChartTableNoneAction", "calcChartTableKeysAction", "calcChartTableNoKeysAction", "|",
                          "calcChartMoreDataTableAction"] },
                 { id: "chartErrorBars", label: qsTr("Error Bars"), iconName: "sigma",
                   menu: ["calcChartErrorNoneAction", "calcChartErrorStdErrAction", "calcChartErrorPercentageAction",
                          "calcChartErrorStdDevAction", "|", "calcChartMoreErrorBarsAction"] }],
                [{ id: "chartGridlines", label: qsTr("Gridlines"), iconName: "grid-3x3",
                   menu: ["calcChartGridMajorHAction", "calcChartGridMajorVAction", "calcChartGridMinorHAction",
                          "calcChartGridMinorVAction", "|", "calcChartMoreGridlinesAction"] },
                 { id: "chartLegend", label: qsTr("Legend"), iconName: "list",
                   menu: ["calcChartLegendNoneAction", "calcChartLegendRightAction", "calcChartLegendTopAction",
                          "calcChartLegendLeftAction", "calcChartLegendBottomAction", "|", "calcChartMoreLegendAction"] },
                 { id: "chartLines", label: qsTr("Lines"), iconName: "minus",
                   menu: ["calcChartLinesNoneAction", "calcChartDropLinesAction", "calcChartHighLowLinesAction",
                          "calcChartSeriesLinesAction"] },
                 { id: "chartTrendline", label: qsTr("Trendline"), iconName: "trending-up",
                   menu: ["calcChartTrendNoneAction", "calcChartTrendLinearAction", "calcChartTrendExponentialAction",
                          "calcChartTrendForecastAction", "calcChartTrendMovingAverageAction", "|",
                          "calcChartMoreTrendlineAction"] },
                 { id: "chartUpDown", label: qsTr("Up/Down Bars"), iconName: "arrow-up-down",
                   menu: ["calcChartUpDownNoneAction", "calcChartUpDownBarsAction"] }]] },
            { id: "chartLayouts", label: qsTr("Chart Layouts"), items: [
                { id: "chartQuickLayout", label: qsTr("Quick Layout"), iconName: "layout-template", size: "large",
                  menu: ["calcChartLayout_1", "calcChartLayout_2", "calcChartLayout_3", "calcChartLayout_4", "calcChartLayout_5",
                         "calcChartLayout_6", "calcChartLayout_7", "calcChartLayout_8", "calcChartLayout_9",
                         "calcChartLayout_10", "calcChartLayout_11"] }] },
            { id: "chartStyles", label: qsTr("Chart Styles"), items: [
                { id: "chartChangeColors", label: qsTr("Change Colors"), iconName: "palette", size: "large",
                  menu: ["calcChartColors_1", "calcChartColors_2", "calcChartColors_3", "calcChartColors_4", "|",
                         "calcChartColors_5", "calcChartColors_6", "calcChartColors_7", "calcChartColors_8", "calcChartColors_9",
                         "calcChartColors_10", "calcChartColors_11"] },
                { id: "chartStyleGallery", label: qsTr("Styles"), iconName: "paintbrush", size: "large",
                  menu: ["calcChartStyle_1", "calcChartStyle_2", "calcChartStyle_3", "calcChartStyle_4", "calcChartStyle_5",
                         "calcChartStyle_6", "calcChartStyle_7", "calcChartStyle_8", "calcChartStyle_9", "calcChartStyle_10",
                         "calcChartStyle_11", "calcChartStyle_12", "calcChartStyle_13", "calcChartStyle_14"] }] },
            { id: "chartData", label: qsTr("Data"), items: [
                { action: "calcChartSwitchRowColumnAction", size: "large" },
                { action: "calcChartSelectDataAction", size: "large" }] },
            { id: "chartType", label: qsTr("Type"), items: [{ action: "calcChartChangeTypeAction", size: "large" }] },
            { id: "chartLocation", label: qsTr("Location"), items: [{ action: "calcChartMoveAction", size: "large" }] }
        ] },
        { id: "chartFormat", label: qsTr("Format"), keyTip: "JF", contextId: "chart", groups: [
            { id: "chartSelection", label: qsTr("Current Selection"), rows: [
                [{ id: "chartElement", component: chartElementSlot }],
                ["calcChartFormatSelectionAction", "calcChartResetStyleAction"]] },
            { id: "chartSize", label: qsTr("Size"), rows: [
                [{ id: "chartHeight", component: chartHeightSlot }],
                [{ id: "chartWidth", component: chartWidthSlot }]] },
            { id: "chartObject", label: qsTr("Chart"), items: [{ action: "calcChartDeleteAction", size: "large" }] }
        ] },
        { id: "shapeFormat", label: qsTr("Shape Format"), keyTip: "JS", contextId: "shape", groups: [
            { id: "shapeProperties", label: qsTr("Shape"), items: [{ action: "calcShapeFormatAction", size: "large" }] },
            { id: "shapeText", label: qsTr("Text"), items: [{ action: "calcShapeEditTextAction", size: "large" }] },
            { id: "shapeObject", label: qsTr("Object"), items: [{ action: "calcShapeDeleteAction", size: "large" }] }
        ] },
        { id: "pictureFormat", label: qsTr("Picture Format"), keyTip: "JP", contextId: "picture", groups: [
            { id: "pictureProperties", label: qsTr("Picture"), items: [{ action: "calcPictureFormatAction", size: "large" }] },
            { id: "pictureTransform", label: qsTr("Rotate and Flip"), rows: [
                ["calcPictureRotateLeftAction", "calcPictureRotateRightAction"],
                ["calcPictureFlipHorizontalAction", "calcPictureFlipVerticalAction"]] },
            { id: "pictureCrop", label: qsTr("Crop"), items: [{ action: "calcPictureResetCropAction", size: "large" }] },
            { id: "pictureObject", label: qsTr("Object"), items: [{ action: "calcPictureDeleteAction", size: "large" }] }
        ] },
        { id: "tableDesign", label: qsTr("Table Design"), keyTip: "JT", contextId: "table", groups: [
            { id: "tableProperties", label: qsTr("Properties"), rows: [
                [{ id: "tableName", component: tableNameSlot }],
                ["calcTableRenameAction", "calcTableResizeAction"]] },
            // M107 (D-124): Excel's Table Style Options and the Table Styles gallery.
            { id: "tableStyleOptions", label: qsTr("Table Style Options"), rows: [
                [{ action: "calcTableHeaderRowAction" }, { action: "calcTableFirstColumnAction" },
                 { action: "calcTableBandedRowsAction" }, { action: "calcTableFilterButtonAction" }],
                [{ action: "calcTableTotalRowAction" }, { action: "calcTableLastColumnAction" },
                 { action: "calcTableBandedColumnsAction" }]] },
            { id: "tableStyles", label: qsTr("Table Styles"), items: [
                { action: "calcTableStylesAction", size: "large", label: qsTr("Quick Styles"), iconName: "grid-3x3" },
                { action: "calcNewTableStyleAction" }, { action: "calcClearTableStyleAction" }] }
        ] },
        { id: "selectorTools", label: qsTr("Slicer / Timeline"), keyTip: "JS", contextId: "selector", groups: [
            { id: "selectorSettings", label: qsTr("Selector"), items: ["calcSelectorSettingsAction", "calcSelectorConnectionsAction"] },
            { id: "selectorFilter", label: qsTr("Filter"), items: ["calcSelectorClearAction", "calcSelectorDeleteAction"] }
        ] },
        // ---- PivotTables (M74, D-083): Excel's two contextual tabs ----
        { id: "pivotAnalyze", label: qsTr("PivotTable Analyze"), keyTip: "JT", contextId: "pivot", groups: [
            { id: "pivotTable", label: qsTr("PivotTable"), items: [
                { action: "calcPivotOptionsAction", size: "large", label: qsTr("Options") }] },
            { id: "pivotActiveField", label: qsTr("Active Field"), items: [
                { action: "calcPivotFieldSettingsAction", label: qsTr("Field Settings") },
                { action: "calcPivotValueFieldSettingsAction", label: qsTr("Value Field Settings") }] },
            { id: "pivotCalculations", label: qsTr("Calculations"), items: ["calcPivotCalculatedFieldAction", "calcPivotCalculatedItemAction", "calcPivotSolveOrderAction", "calcPivotListFormulasAction"] },
            { id: "pivotGroup", label: qsTr("Group"), items: ["calcPivotGroupAction", "calcPivotUngroupAction"] },
            { id: "pivotSelectors", label: qsTr("Filters"), items: ["calcInsertSlicerAction", "calcInsertTimelineAction"] },
            { id: "pivotSortFilter", label: qsTr("Sort & Filter"), items: [
                "calcPivotSortAscendingAction", "calcPivotSortDescendingAction",
                "calcPivotFilterAction", "calcPivotClearFilterAction"] },
            { id: "pivotData", label: qsTr("Data"), items: [
                { id: "pivotRefresh", action: "calcPivotRefreshAction", split: true, size: "large", label: qsTr("Refresh"),
                  iconName: "refresh-cw", menu: ["calcPivotRefreshAction", "calcPivotRefreshAllAction"] },
                { action: "calcPivotChangeSourceAction", size: "large", label: qsTr("Change Data Source") }] },
            { id: "pivotActions", label: qsTr("Actions"), items: [
                "calcPivotChartAction",
                "calcPivotReportPagesAction",
                { action: "calcPivotClearAction", label: qsTr("Clear") },
                { action: "calcPivotMoveAction", label: qsTr("Move PivotTable") }] },
            { id: "pivotShow", label: qsTr("Show"), items: [
                { action: "calcPivotFieldListAction", size: "large" }, "calcPivotShowDetailsAction"] }
        ] },
        { id: "pivotDesign", label: qsTr("Design"), keyTip: "JY", contextId: "pivot", groups: [
            { id: "pivotLayout", label: qsTr("Layout"), items: [
                { id: "pivotSubtotals", label: qsTr("Subtotals"), iconName: "rows-3", size: "large",
                  menu: ["calcPivotSubtotalsOffAction", "calcPivotSubtotalsBottomAction", "calcPivotSubtotalsTopAction"] },
                { id: "pivotGrandTotals", label: qsTr("Grand Totals"), iconName: "sigma", size: "large",
                  menu: ["calcPivotGrandTotalsOffAction", "calcPivotGrandTotalsOnAction", "calcPivotGrandTotalsRowsAction",
                         "calcPivotGrandTotalsColumnsAction"] },
                { id: "pivotReportLayout", label: qsTr("Report Layout"), iconName: "layout-list", size: "large",
                  menu: ["calcPivotLayoutCompactAction", "calcPivotLayoutOutlineAction", "calcPivotLayoutTabularAction", "|",
                         "calcPivotRepeatLabelsAction", "calcPivotNoRepeatLabelsAction"] },
                { id: "pivotBlankRows", label: qsTr("Blank Rows"), iconName: "rows-2", size: "large",
                  menu: ["calcPivotBlankRowsOnAction", "calcPivotBlankRowsOffAction"] }] },
            { id: "pivotStyleOptions", label: qsTr("Style Options"), items: [
                "calcPivotRowHeadersAction", "calcPivotColumnHeadersAction",
                "calcPivotBandedRowsAction", "calcPivotBandedColumnsAction"] },
            // AGENT-NOTE: QindaTK has no style gallery (D-083's gap list): the
            // styles are a dropdown of the app-scoped calcPivotStyle_* ids.
            { id: "pivotStyles", label: qsTr("PivotTable Styles"), items: [
                { id: "pivotStyleGallery", label: qsTr("Styles"), iconName: "palette", size: "large",
                  menu: ["calcPivotStyle_PivotStyleLight15", "calcPivotStyle_PivotStyleLight16",
                         "calcPivotStyle_PivotStyleLight17", "calcPivotStyle_PivotStyleLight18",
                         "calcPivotStyle_PivotStyleLight19", "calcPivotStyle_PivotStyleLight20",
                         "calcPivotStyle_PivotStyleLight21", "|", "calcPivotStyle_PivotStyleMedium2",
                         "calcPivotStyle_PivotStyleMedium9", "|", "calcPivotStyle_None"] }] }
        ] }
    ]
}
