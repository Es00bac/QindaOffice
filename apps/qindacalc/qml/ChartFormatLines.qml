// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The Format pane for a trendline and for error bars (M105, D-122). Trendline
// Options: the type (linear, exponential, logarithmic, polynomial with its
// order, power, moving average with its period), a forecast forward and
// backward, the intercept, and the equation and R² on the chart. Error Bars
// Options: direction (a scatter chart has X and Y), plus, minus or both, an
// end cap, and the amount — a fixed value, a percentage, standard deviations,
// standard error, or custom ranges of cells.
Tk.Flex {
    id: page

    property var form: ({})
    signal edited(var change)
    readonly property string kind: form.kind || ""
    readonly property var types: ["linear", "exp", "log", "poly", "power", "movingAvg"]
    readonly property var valueTypes: ["fixedVal", "percentage", "stdDev", "stdErr", "cust"]

    direction: Tk.Flex.Column
    gap: Tk.Theme.space.sm

    // ---- trendline ----
    Tk.PropertyRow {
        visible: page.kind === "trend"
        label: qsTr("Type")
        Tk.ComboBox {
            objectName: "chartTrendType"
            model: [qsTr("Linear"), qsTr("Exponential"), qsTr("Logarithmic"), qsTr("Polynomial"), qsTr("Power"), qsTr("Moving Average")]
            currentIndex: Math.max(0, page.types.indexOf(page.form.type))
            onActivated: function(i) { page.edited({ type: page.types[i] }) }
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "trend" && page.form.type === "poly"
        label: qsTr("Order")
        Tk.NumberField {
            objectName: "chartTrendOrder"
            from: 2; to: 6; stepSize: 1; decimals: 0
            value: page.form.order || 2
            onValueModified: function(v) { page.edited({ order: v }) }
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "trend" && page.form.type === "movingAvg"
        label: qsTr("Period")
        Tk.NumberField {
            objectName: "chartTrendPeriod"
            from: 2; to: 255; stepSize: 1; decimals: 0
            value: page.form.period || 2
            onValueModified: function(v) { page.edited({ period: v }) }
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "trend" && page.form.type !== "movingAvg"
        label: qsTr("Forecast forward")
        Tk.NumberField {
            objectName: "chartTrendForward"
            from: 0; to: 1e6; stepSize: 0.5; decimals: 1; suffix: qsTr(" periods")
            value: page.form.forward || 0
            onValueModified: function(v) { page.edited({ forward: v }) }
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "trend" && page.form.type !== "movingAvg"
        label: qsTr("Backward")
        Tk.NumberField {
            objectName: "chartTrendBackward"
            from: 0; to: 1e6; stepSize: 0.5; decimals: 1; suffix: qsTr(" periods")
            value: page.form.backward || 0
            onValueModified: function(v) { page.edited({ backward: v }) }
        }
    }
    Tk.Flex {
        visible: page.kind === "trend" && (page.form.type === "linear" || page.form.type === "exp" || page.form.type === "poly")
        direction: Tk.Flex.Row
        gap: Tk.Theme.space.xs
        align: Tk.Flex.Center
        Tk.CheckBox {
            objectName: "chartTrendIntercept"
            text: qsTr("Set intercept")
            checked: page.form.interceptSet === true
            onToggled: page.edited({ interceptSet: checked })
        }
        Tk.NumberField {
            objectName: "chartTrendInterceptValue"
            enabled: page.form.interceptSet === true
            decimals: 4; from: -1e15; to: 1e15
            value: page.form.intercept || 0
            onValueModified: function(v) { page.edited({ interceptSet: true, intercept: v }) }
        }
    }
    Tk.CheckBox {
        objectName: "chartTrendEquation"
        visible: page.kind === "trend" && page.form.type !== "movingAvg"
        text: qsTr("Display equation on chart")
        checked: page.form.equation === true
        onToggled: page.edited({ equation: checked })
    }
    Tk.CheckBox {
        objectName: "chartTrendRSquared"
        visible: page.kind === "trend" && page.form.type !== "movingAvg"
        text: qsTr("Display R-squared value on chart")
        checked: page.form.rSquared === true
        onToggled: page.edited({ rSquared: checked })
    }

    // ---- error bars ----
    Tk.PropertyRow {
        visible: page.kind === "errbars" && page.form.xy === true
        label: qsTr("Direction")
        Tk.Segmented {
            objectName: "chartErrDirection"
            model: [qsTr("Y"), qsTr("X")]
            currentIndex: page.form.direction === "x" ? 1 : 0
            onActivated: function(i) { page.edited({ direction: i === 1 ? "x" : "y" }) }
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "errbars"
        label: qsTr("Display")
        Tk.Segmented {
            objectName: "chartErrBarType"
            readonly property var values: ["both", "minus", "plus"]
            model: [qsTr("Both"), qsTr("Minus"), qsTr("Plus")]
            currentIndex: Math.max(0, values.indexOf(page.form.barType))
            onActivated: function(i) { page.edited({ barType: values[i] }) }
        }
    }
    Tk.CheckBox {
        objectName: "chartErrCap"
        visible: page.kind === "errbars"
        text: qsTr("Cap")
        checked: page.form.noEndCap !== true
        onToggled: page.edited({ noEndCap: !checked })
    }
    Tk.PropertyRow {
        visible: page.kind === "errbars"
        label: qsTr("Error amount")
        Tk.ComboBox {
            objectName: "chartErrValueType"
            model: [qsTr("Fixed value"), qsTr("Percentage"), qsTr("Standard deviation"), qsTr("Standard error"), qsTr("Custom")]
            currentIndex: Math.max(0, page.valueTypes.indexOf(page.form.valueType))
            onActivated: function(i) { page.edited({ valueType: page.valueTypes[i] }) }
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "errbars" && ["fixedVal", "percentage", "stdDev"].indexOf(page.form.valueType) >= 0
        label: qsTr("Value")
        Tk.NumberField {
            objectName: "chartErrValue"
            from: 0; to: 1e9; stepSize: 0.5; decimals: 3
            value: page.form.value === undefined ? 1 : page.form.value
            onValueModified: function(v) { page.edited({ value: v }) }
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "errbars" && page.form.valueType === "cust"
        label: qsTr("Positive error")
        Tk.TextField {
            objectName: "chartErrPlus"
            mono: true
            text: page.form.plusFormula || ""
            onAccepted: page.edited({ plusFormula: text })
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "errbars" && page.form.valueType === "cust"
        label: qsTr("Negative error")
        Tk.TextField {
            objectName: "chartErrMinus"
            mono: true
            text: page.form.minusFormula || ""
            onAccepted: page.edited({ minusFormula: text })
        }
    }
}
