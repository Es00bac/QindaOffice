// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaOffice.Calc
// Non-Item owner: OfficeWindow still seats exactly one content child.
QtObject {
    id: root
    required property CalcHost host
    property Item hostItem: null
    property ThreadCommentsDialog comments: ThreadCommentsDialog { host: root.host; hostItem: root.hostItem }
    property Connections requests: Connections {
        target: root.host.review
        function onCommentsRequested(id) { root.comments.load(id); root.comments.open() }
    }
}
