// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Format Cells ▸ Number (M107, D-124): Excel's categories — General, Number,
// Currency, Accounting, Date, Time, Percentage, Fraction, Scientific, Text,
// Special, Custom — each with its options (decimal places, 1000 separator,
// negative numbers, symbol, type, locale), a live Sample of the active cell's
// value, and Custom's editable Type field validated by the engine's number
// format parser, with every code in use in the workbook and Excel's built-ins
// in its list and Delete for a code the workbook added. A choice writes the
// code Excel itself writes for it (CalcFormatCells.numberCode); the draft's
// `numberFormat` is that code.
Loader {
    id: tab

    required property var dialog

    active: tab.dialog.visible
    sourceComponent: Component {
        Tk.Flex {
            id: page
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.md
            readonly property var cells: tab.dialog.cells
            readonly property bool mixed: tab.dialog.isMixed("numberFormat")
            // The dialog's reading of the draft's code: category and options.
            property var choice: page.cells.numberChoice(tab.dialog.values.numberFormat || "General")
            readonly property string code: tab.dialog.values.numberFormat || "General"
            readonly property var sample: page.cells.numberSample(page.code)
            readonly property var types: page.cells.numberTypes(page.choice)
            readonly property var negatives: page.cells.negativeStyles(page.choice)
            readonly property var symbols: page.cells.currencySymbols()
            readonly property var locales: page.cells.dateLocales()
            readonly property int category: page.choice.category
            property var customCodes: page.cells.customCodes()

            function pick(id) {
                const next = Object.assign({}, page.choice)
                next.category = id
                // A category starts from its own defaults, as in Excel: two decimal places, the first
                // negative style and type.
                if (id !== page.category) {
                    next.decimals = 2
                    next.negative = 0
                    next.type = 0
                }
                // Excel offers the system currency symbol the first time: $ (the list's second entry).
                if ((id === 2 || id === 3) && next.symbol === 0) next.symbol = 1
                if (id === 11) next.custom = page.code
                page.update(next)
            }
            function change(key, value) {
                const next = Object.assign({}, page.choice)
                next[key] = value
                page.update(next)
            }
            function update(next) {
                page.choice = next
                tab.dialog.set("numberFormat", page.cells.numberCode(next))
            }

            Tk.Scroll {
                Tk.Flex.shrink: 0
                implicitWidth: 150
                implicitHeight: 280
                Tk.Flex {
                    direction: Tk.Flex.Column
                    Repeater {
                        model: page.cells.categories()
                        Tk.ListRow {
                            required property var modelData
                            objectName: "numberCategory_" + modelData.label
                            text: modelData.label
                            selected: page.category === modelData.id && !page.mixed
                            onClicked: page.pick(modelData.id)
                        }
                    }
                }
            }
            Tk.Flex {
                Tk.Flex.grow: 1
                Tk.Flex.basis: 0
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.sm
                Tk.PropertyRow {
                    label: qsTr("Sample")
                    Tk.Mono {
                        objectName: "numberSample"
                        text: page.mixed ? "" : page.sample.text
                        color: page.sample.red ? "#d21c1c" : Tk.Theme.color.text
                    }
                }
                Tk.Caption {
                    visible: page.category === 0
                    text: qsTr("General format cells have no specific number format.")
                }
                Tk.Caption {
                    visible: page.category === 9
                    text: qsTr("Text format cells are treated as text even when a number is in the cell. The cell is displayed exactly as entered.")
                }
                // Decimal places: Number, Currency, Accounting, Percentage, Scientific.
                Tk.PropertyRow {
                    visible: [1, 2, 3, 6, 8].indexOf(page.category) >= 0
                    label: qsTr("Decimal places")
                    Tk.NumberField {
                        objectName: "numberDecimals"
                        from: 0
                        to: 30
                        value: page.choice.decimals
                        onValueModified: function(v) { page.change("decimals", Math.round(v)) }
                    }
                }
                Tk.CheckBox {
                    objectName: "numberThousands"
                    visible: page.category === 1
                    text: qsTr("Use 1000 Separator (,)")
                    checked: page.choice.thousands
                    onToggled: page.change("thousands", checked)
                }
                Tk.PropertyRow {
                    visible: page.category === 2 || page.category === 3
                    label: qsTr("Symbol")
                    Tk.ComboBox {
                        objectName: "numberSymbol"
                        model: page.symbols
                        currentIndex: page.choice.symbol
                        onActivated: function(index) { page.change("symbol", index) }
                    }
                }
                Tk.PropertyRow {
                    visible: page.category === 4 || page.category === 5
                    label: qsTr("Locale (location)")
                    Tk.ComboBox {
                        objectName: "numberLocale"
                        model: page.locales
                        currentIndex: page.choice.locale
                        onActivated: function(index) { page.change("locale", index) }
                    }
                }
                Tk.PropertyRow {
                    visible: page.category === 10
                    label: qsTr("Locale (location)")
                    Tk.ComboBox {
                        objectName: "numberSpecialLocale"
                        model: [page.locales[0]]
                        currentIndex: 0
                    }
                }
                // Negative numbers: Number and Currency.
                Tk.SectionHeader { visible: page.category === 1 || page.category === 2; title: qsTr("Negative numbers") }
                Tk.Scroll {
                    visible: page.category === 1 || page.category === 2
                    implicitHeight: 100
                    Tk.Flex {
                        direction: Tk.Flex.Column
                        Repeater {
                            model: page.negatives
                            Tk.ListRow {
                                required property var modelData
                                required property int index
                                objectName: "numberNegative_" + index
                                text: modelData.sample
                                secondaryText: modelData.red ? qsTr("in red") : ""
                                selected: page.choice.negative === index
                                onClicked: page.change("negative", index)
                            }
                        }
                    }
                }
                // Types: Date, Time, Fraction, Special.
                Tk.SectionHeader { visible: [4, 5, 7, 10].indexOf(page.category) >= 0; title: qsTr("Type") }
                Tk.Scroll {
                    visible: [4, 5, 7, 10].indexOf(page.category) >= 0
                    implicitHeight: 170
                    Tk.Flex {
                        direction: Tk.Flex.Column
                        Repeater {
                            model: page.types
                            Tk.ListRow {
                                required property var modelData
                                required property int index
                                objectName: "numberType_" + index
                                text: modelData.sample
                                selected: page.choice.type === index
                                onClicked: page.change("type", index)
                            }
                        }
                    }
                }
                // Custom: the Type field, the list and Delete.
                Tk.PropertyRow {
                    visible: page.category === 11
                    label: qsTr("Type")
                    Tk.TextField {
                        id: typeField
                        objectName: "numberCustomType"
                        mono: true
                        text: page.choice.custom
                        onTextEdited: page.change("custom", text)
                    }
                }
                Tk.Notice {
                    objectName: "numberCustomProblem"
                    visible: page.category === 11 && page.cells.numberProblem(page.choice.custom).length > 0
                    variant: "danger"
                    text: page.cells.numberProblem(page.choice.custom)
                }
                Tk.Scroll {
                    visible: page.category === 11
                    implicitHeight: 150
                    Tk.Flex {
                        direction: Tk.Flex.Column
                        Repeater {
                            model: page.customCodes
                            Tk.ListRow {
                                required property string modelData
                                objectName: "numberCode_" + modelData
                                text: modelData
                                selected: modelData === page.choice.custom
                                onClicked: page.change("custom", modelData)
                            }
                        }
                    }
                }
                Tk.Button {
                    objectName: "numberCustomDelete"
                    visible: page.category === 11
                    text: qsTr("Delete")
                    enabled: page.cells.codeIsDeletable(page.choice.custom)
                    onClicked: {
                        page.cells.deleteCustomCode(page.choice.custom)
                        page.customCodes = page.cells.customCodes()
                        tab.dialog.base = page.cells.state()
                        page.pick(0)
                    }
                }
            }
        }
    }
}
