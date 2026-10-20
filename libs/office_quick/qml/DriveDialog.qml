// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Shell

// File ▸ Open from Google Drive… / Save to Google Drive… (D-114, docs/drive.md).
// One dialog for both: an account chooser (only with more than one Google
// account), the places My Drive / Shared with me / Recent / Starred, a
// search field, a breadcrumb, the folder's files (folders first; the app's
// own file types and the Google Docs/Sheets/Slides it can import), and in
// save mode a name field. Opening downloads the file and shows progress with
// Cancel; sign-in, consent, offline and "no account" are notices with the
// button that fixes them. All state lives in `host.drive` (DriveBrowser).
//
// AGENT-GUARD (D-113): T.Dialog emits accepted() BEFORE it closes. Nothing
// here reopens the dialog from its own handler: Save is only enabled when the
// browser can accept it, so accepted() never needs to put an error up.
Tk.Dialog {
    id: dialog

    property DocumentHost host: null
    readonly property DriveBrowser browser: host !== null ? host.drive : null
    readonly property bool saving: browser !== null && browser.mode === "save"
    // Open mode: a click on a file selects it; double-click or Open opens it
    // (a folder still opens on one click, which costs nothing).
    property int selectedRow: -1
    property bool finished: false
    readonly property var selectedItem: browser !== null && selectedRow >= 0 && selectedRow < browser.items.length
                                        ? browser.items[selectedRow] : null
    readonly property var places: [
        { text: qsTr("My Drive"), iconName: "cloud", value: "mydrive" },
        { text: qsTr("Shared with me"), iconName: "users", value: "shared" },
        { text: qsTr("Recent"), iconName: "clock", value: "recent" },
        { text: qsTr("Starred"), iconName: "star", value: "starred" }
    ]

    objectName: "driveDialog"
    title: saving ? qsTr("Save to Google Drive") : qsTr("Open from Google Drive")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.4
    primaryText: saving ? qsTr("Save") : qsTr("Open")
    secondaryText: qsTr("Cancel")
    primaryEnabled: saving ? browser !== null && browser.canSaveHere && !browser.transferring
                             && nameField.text.trim().length > 0 && nameField.text.indexOf("/") < 0
                           : selectedItem !== null && selectedItem.enabled && !browser.transferring

    onAboutToShow: {
        if (finished) return
        if (!browser || !browser.transferring) nameField.text = browser !== null ? browser.suggestedName : ""
    }
    onOpened: finished = false
    onAccepted: {
        if (saving) {
            browser.confirmSave(nameField.text)
            return
        }
        // AGENT-GUARD (D-113): T.Dialog closes after accepted(); the download
        // shows its progress here, so reopen on the next turn unless the
        // file is already open.
        openRow(selectedRow)
        Qt.callLater(function() { if (!dialog.finished) dialog.open() })
    }
    function openRow(row) {
        if (browser === null || row < 0) return
        browser.activate(row)
    }
    onClosed: if (browser !== null) browser.end()

    Connections {
        target: dialog.browser
        function onFileReady() { dialog.finished = true; dialog.close() }
        function onItemsChanged() { dialog.selectedRow = -1 }
    }

    Tk.Flex {
        objectName: "driveContent"
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm

        Tk.Notice {
            objectName: "driveNotice"
            visible: dialog.browser !== null && dialog.browser.notice.kind !== undefined && dialog.browser.notice.kind.length > 0
            variant: dialog.browser === null ? "info"
                     : dialog.browser.notice.kind === "offline" || dialog.browser.notice.kind === "noAccounts" ? "warning"
                     : dialog.browser.notice.kind === "signIn" || dialog.browser.notice.kind === "consent" ? "info" : "danger"
            text: dialog.browser !== null && dialog.browser.notice.text !== undefined ? dialog.browser.notice.text : ""
            Tk.Flex.alignSelf: Tk.Flex.Stretch
            actions: [
                Tk.Button {
                    objectName: "driveNoticeAction"
                    visible: dialog.browser !== null && dialog.browser.notice.actionLabel !== undefined
                             && dialog.browser.notice.actionLabel.length > 0
                    text: dialog.browser !== null && dialog.browser.notice.actionLabel !== undefined ? dialog.browser.notice.actionLabel : ""
                    variant: "accent"
                    onClicked: dialog.browser.runNoticeAction()
                }
            ]
        }

        Tk.PropertyRow {
            objectName: "driveAccountRow"
            visible: dialog.browser !== null && dialog.browser.accounts.length > 1
            label: qsTr("Account")
            Tk.ComboBox {
                objectName: "driveAccount"
                model: dialog.browser !== null ? dialog.browser.accounts : []
                textRole: "label"
                currentIndex: dialog.browser !== null ? dialog.browser.accountIndex : -1
                onActivated: function(index) { dialog.browser.selectAccount(index) }
            }
        }

        Tk.Flex {
            objectName: "driveToolbar"
            visible: dialog.browser !== null && dialog.browser.accounts.length > 0
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.sm
            align: Tk.Flex.Center
            wrap: Tk.Flex.Wrap
            Tk.Flex.alignSelf: Tk.Flex.Stretch
            Tk.Segmented {
                objectName: "drivePlaces"
                small: true
                model: dialog.places
                currentIndex: {
                    if (dialog.browser === null) return 0
                    for (let i = 0; i < dialog.places.length; ++i)
                        if (dialog.places[i].value === dialog.browser.place) return i
                    return 0
                }
                onActivated: function(index) { dialog.browser.selectPlace(dialog.places[index].value) }
            }
            Tk.SearchField {
                objectName: "driveSearch"
                Tk.Flex.grow: 1
                Tk.Flex.basis: 0
                Tk.Flex.minWidth: Tk.Theme.size.controlLg * 4
                placeholderText: qsTr("Search Drive")
                onSearched: function(text) { dialog.browser.search(text) }
            }
        }

        Tk.Flex {
            objectName: "driveBreadcrumb"
            visible: dialog.browser !== null && dialog.browser.accounts.length > 0
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            align: Tk.Flex.Center
            wrap: Tk.Flex.Wrap
            Tk.Flex.alignSelf: Tk.Flex.Stretch
            Repeater {
                model: dialog.browser !== null ? dialog.browser.breadcrumb : []
                delegate: Tk.Flex {
                    id: crumb
                    required property int index
                    required property var modelData
                    direction: Tk.Flex.Row
                    gap: Tk.Theme.space.xs
                    align: Tk.Flex.Center
                    Tk.Icon {
                        visible: crumb.index > 0
                        name: "chevron-right"
                        size: Tk.Theme.size.iconSm
                        color: Tk.Theme.color.textMuted
                    }
                    Tk.Button {
                        objectName: "driveCrumb_" + crumb.index
                        small: true
                        variant: "ghost"
                        text: crumb.modelData.name
                        enabled: dialog.browser !== null && !dialog.browser.transferring
                        onClicked: dialog.browser.goToCrumb(crumb.index)
                    }
                }
            }
            Tk.Caption {
                visible: dialog.browser !== null && dialog.browser.searchText.length > 0
                text: qsTr("Search results for “%1”").arg(dialog.browser !== null ? dialog.browser.searchText : "")
            }
        }

        Tk.Box {
            objectName: "driveListFrame"
            visible: dialog.browser !== null && dialog.browser.accounts.length > 0
            Tk.Flex.alignSelf: Tk.Flex.Stretch
            implicitHeight: Tk.Theme.size.controlLg * 8
            color: Tk.Theme.color.inputBg
            borderColor: Tk.Theme.color.inputBorder
            borderWidth: Tk.Theme.size.border
            radius: Tk.Theme.radius.sm
            clipContent: true

            Tk.Scroll {
                id: scroll
                objectName: "driveList"
                overflowX: Tk.Scroll.Hidden
                Tk.Flex {
                    direction: Tk.Flex.Column
                    gap: 0
                    width: scroll.width - Tk.Theme.space.sm
                    Repeater {
                        model: dialog.browser !== null ? dialog.browser.items : []
                        delegate: Tk.ListRow {
                            id: fileRow
                            required property int index
                            required property var modelData
                            objectName: "driveRow_" + fileRow.index
                            Tk.Flex.alignSelf: Tk.Flex.Stretch
                            small: true
                            enabled: fileRow.modelData.enabled
                            selected: !dialog.saving && dialog.selectedRow === fileRow.index
                            text: fileRow.modelData.name
                            iconName: fileRow.modelData.iconName
                            tooltip: fileRow.modelData.name
                            trailing: [
                                Item {
                                    implicitWidth: Tk.Theme.size.controlLg * 3
                                    implicitHeight: kindText.implicitHeight
                                    Tk.Caption { id: kindText; width: parent.width; text: fileRow.modelData.kind; elide: Text.ElideRight }
                                },
                                Item {
                                    implicitWidth: Tk.Theme.size.controlLg * 2.5
                                    implicitHeight: modifiedText.implicitHeight
                                    Tk.Caption { id: modifiedText; width: parent.width; text: fileRow.modelData.modified; elide: Text.ElideRight }
                                },
                                Item {
                                    implicitWidth: Tk.Theme.size.controlLg * 2
                                    implicitHeight: sizeText.implicitHeight
                                    Tk.Caption { id: sizeText; width: parent.width; text: fileRow.modelData.size; horizontalAlignment: Text.AlignRight }
                                }
                            ]
                            onClicked: {
                                if (dialog.saving || fileRow.modelData.isFolder) dialog.browser.activate(fileRow.index)
                                else dialog.selectedRow = fileRow.index
                            }
                            onDoubleClicked: if (!dialog.saving && !fileRow.modelData.isFolder) dialog.openRow(fileRow.index)
                        }
                    }
                    Tk.Button {
                        objectName: "driveLoadMore"
                        visible: dialog.browser !== null && dialog.browser.hasMore
                        text: qsTr("Load more")
                        variant: "ghost"
                        small: true
                        enabled: dialog.browser !== null && !dialog.browser.busy
                        onClicked: dialog.browser.loadMore()
                    }
                    Tk.Flex {
                        visible: dialog.browser !== null && dialog.browser.busy
                        direction: Tk.Flex.Row
                        gap: Tk.Theme.space.sm
                        align: Tk.Flex.Center
                        padding: Tk.Theme.space.sm
                        Tk.Spinner { running: true }
                        Tk.Caption { text: qsTr("Loading…") }
                    }
                    Tk.Caption {
                        objectName: "driveEmpty"
                        visible: dialog.browser !== null && dialog.browser.items.length === 0 && dialog.browser.emptyText.length > 0
                        text: dialog.browser !== null ? dialog.browser.emptyText : ""
                        padding: Tk.Theme.space.sm
                    }
                }
            }
        }

        Tk.PropertyRow {
            visible: dialog.browser !== null && !dialog.saving && dialog.browser.accounts.length > 0
            label: qsTr("Show")
            Tk.ComboBox {
                objectName: "driveFilter"
                model: dialog.browser !== null ? dialog.browser.filters : []
                currentIndex: dialog.browser !== null ? dialog.browser.filterIndex : 0
                onActivated: function(index) { dialog.browser.setFilterIndex(index) }
            }
        }
        Tk.PropertyRow {
            visible: dialog.saving && dialog.browser !== null && dialog.browser.accounts.length > 0
            label: qsTr("Name")
            hint: dialog.browser !== null && !dialog.browser.canSaveHere
                  ? qsTr("Open a folder in My Drive to save into.") : ""
            Tk.TextField {
                id: nameField
                objectName: "driveName"
                placeholderText: qsTr("File name")
            }
        }

        Tk.Flex {
            objectName: "driveTransfer"
            visible: dialog.browser !== null && dialog.browser.transferring
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.xs
            Tk.Flex.alignSelf: Tk.Flex.Stretch
            Tk.Caption { text: dialog.browser !== null ? dialog.browser.transferText : ""; elide: Text.ElideMiddle; Tk.Flex.alignSelf: Tk.Flex.Stretch }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.sm
                align: Tk.Flex.Center
                Tk.ProgressBar {
                    objectName: "driveProgress"
                    Tk.Flex.grow: 1
                    Tk.Flex.basis: 0
                    indeterminate: dialog.browser !== null && dialog.browser.progress < 0
                    value: dialog.browser !== null && dialog.browser.progress >= 0 ? dialog.browser.progress : 0
                }
                Tk.Button {
                    objectName: "driveCancelTransfer"
                    text: qsTr("Cancel download")
                    small: true
                    onClicked: dialog.browser.cancelTransfer()
                }
            }
        }
    }
}
