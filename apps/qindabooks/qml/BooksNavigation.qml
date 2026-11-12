// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Books.App

Tk.NavigationRail {
    objectName: "booksRail"
    property BooksHost host: null
    property bool compact: false
    expanded: !compact
    expandedWidth: Tk.Theme.size.panelMinWidth * 1.2
    currentId: host !== null ? host.currentDestination : "home"
    tooltip: qsTr("Accounting centers and lists")
    groups: {
        const result = []
        const routes = host !== null ? host.navigationDestinations : []
        for (const route of routes) {
            let group = result.find(function(g) { return g.label === route.group })
            if (group === undefined) {
                group = { id: route.group, label: route.group, entries: [] }
                result.push(group)
            }
            group.entries.push({ id: route.id, label: route.label, destination: route.action, iconName: route.iconName })
        }
        return result
    }
    onDestinationRequested: function(id, destination) {
        if (host !== null) host.actions.trigger(destination)
    }
}
