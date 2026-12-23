// SPDX-License-Identifier: Apache-2.0
// The Chart's Measure strip, under the plot and never over it (ChartScreen.qml): the desktop's measurements as a table, a
// row per shown line. With the cursors placed: its values at A and at B (their times in the columns' heads) and B - A, then
// min, max, mean, RMS, std dev and peak-peak between them; without them the six over the view. The numbers come from
// ChartItem::measureRows, at most four times a second and at each step of a cursor's drag.
// The columns are of one width, as many whole ones as fit beside the names, which stay; the rest a sideways swipe away, at
// rest always whole columns, with a slim bar under them that stays while there are more. The same downward for the rows:
// three across, five upright, a bar at the end. In Arabic the names are at the right and the columns run from there; the
// numbers with their units stay left to right.
import QtQuick
import QtQuick.Controls
import EVRe.Phone

Rectangle {
    id: strip
    property ChartItem chart: null
    property bool wide: false
    // how a length of time is written (ChartScreen's windowText)
    property var windowText: s => String(s)

    readonly property bool cursors: chart !== null && chart.cursorsOn
    // upright a head is in two lines (the letter, its time; a longer word's two): three columns fit beside the names at
    // 384 dp. Across the strip is low: three rows and three lanes over them at 760 x 354
    readonly property real headHeight: wide ? 22 : 38
    readonly property real rowHeight: wide ? 24 : 32
    readonly property int maxRows: wide ? 3 : 5
    readonly property int rowCount: names.count
    readonly property real rowsShown: Math.min(rowCount, maxRows)
    readonly property bool moreColumns: columns.count * columnWidth > columns.width + 0.5
    readonly property bool moreRows: rowCount > maxRows

    readonly property var keys: cursors ? ["atA", "atB", "delta", "min", "max", "mean", "rms", "std", "p2p"]
                                        : ["min", "max", "mean", "rms", "std", "p2p"]
    readonly property var heads: ({ min: qsTr("Min"), max: qsTr("Max"), mean: qsTr("Mean"), rms: qsTr("RMS"),
                                    std: qsTr("Std dev"), p2p: qsTr("Peak-peak"), atA: "A", atB: "B", delta: "B \u2212 A" })
    function under(key) {
        return chart === null ? "" : key === "atA" ? chart.cursorAText : key === "atB" ? chart.cursorBText
               : key === "delta" ? chart.cursorSpanText : ""
    }

    implicitHeight: 1 + 3 + headHeight + rowsShown * rowHeight + 7
    color: PhoneTheme.surface

    // the widest text of any column and a gap: the least a column may be; it only grows while the strip is open, so the
    // columns do not shift as the values change
    property real widest: 0
    property real nameWidth: 0
    readonly property real columnWidth: {
        const room = columns.width
        if (widest <= 0 || room <= 0) return 80
        const whole = Math.min(keys.length, Math.max(1, Math.floor(room / widest)))
        return room / whole
    }
    function measureWidths() {
        let name = title.implicitWidth
        for (let r = 0; r < names.count; ++r) if (names.itemAt(r)) name = Math.max(name, names.itemAt(r).implicitWidth)
        nameWidth = Math.ceil(name) + 14
        let most = widest
        for (let c = 0; c < columns.count; ++c) {
            const column = columns.itemAtIndex(c)
            if (column) most = Math.max(most, Math.ceil(column.need()) + 14)
        }
        widest = most
    }
    function start() {
        widest = 0
        columns.positionViewAtBeginning()
        rowsFlick.contentY = 0
        Qt.callLater(measureWidths)
    }
    onVisibleChanged: if (visible) start()
    onCursorsChanged: start()
    onWideChanged: start()
    Connections {
        target: strip.chart
        enabled: strip.visible
        function onMeasured() { Qt.callLater(strip.measureWidths) }
    }

    // the strip apart from the plot
    Rectangle {
        width: parent.width
        height: 1
        color: PhoneTheme.border
    }

    Flickable {
        id: rowsFlick
        objectName: "measureRowsView"
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        anchors.topMargin: 4
        anchors.bottomMargin: 7
        clip: true
        contentHeight: strip.headHeight + strip.rowCount * strip.rowHeight
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.StopAtBounds
        interactive: strip.moreRows
        // at rest whole rows
        onMovementStarted: rowSnap.stop()
        onMovementEnded: {
            rowSnap.to = Math.round(contentY / strip.rowHeight) * strip.rowHeight
            rowSnap.start()
        }
        NumberAnimation {
            id: rowSnap
            target: rowsFlick
            property: "contentY"
            duration: PhoneSession.motion ? 120 : 0
            easing.type: Easing.OutCubic
        }

        // the lines between the rows
        Repeater {
            model: strip.rowCount
            Rectangle {
                required property int index
                y: strip.headHeight + index * strip.rowHeight
                width: rowsFlick.width
                height: 1
                color: PhoneTheme.border
            }
        }

        // the names, which stay while the columns scroll
        Item {
            id: namesColumn
            objectName: "measureNames"
            anchors.left: parent.left
            width: Math.min(strip.nameWidth, rowsFlick.width * 0.42)
            height: rowsFlick.contentHeight
            Repeater {
                id: names
                model: strip.chart ? strip.chart.measureRows : null
                delegate: Item {
                    id: nameCell
                    required property int index
                    required property string name
                    required property color colour
                    required property var model
                    // no sample of the line in the range: said once, not a dash in every column
                    readonly property bool empty: strip.keys.every(key => model[key] === "—" || model[key] === "")
                    objectName: "measureNameCell"
                    y: strip.headHeight + index * strip.rowHeight
                    width: namesColumn.width
                    height: strip.rowHeight
                    implicitWidth: 16 + nameText.implicitWidth
                    Rectangle {
                        id: dot
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        width: 10
                        height: 10
                        radius: 2.5
                        color: nameCell.colour
                    }
                    Text {
                        id: nameText
                        objectName: "measureName"
                        anchors.left: dot.right
                        anchors.leftMargin: 6
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        text: nameCell.name
                        color: PhoneTheme.text
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        elide: Text.ElideMiddle
                        horizontalAlignment: Text.AlignLeft
                    }
                    Item {
                        visible: nameCell.empty
                        anchors.left: parent.right
                        width: columns.width
                        height: parent.height
                        Text {
                            objectName: "measureEmpty"
                            anchors.fill: parent
                            verticalAlignment: Text.AlignVCenter
                            horizontalAlignment: Text.AlignLeft
                            text: strip.cursors ? qsTr("No samples between A and B") : qsTr("No samples in view")
                            color: PhoneTheme.muted
                            font.pixelSize: 13
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }

        ListView {
            id: columns
            objectName: "measureValues"
            anchors.left: namesColumn.right
            anchors.right: parent.right
            height: rowsFlick.contentHeight
            orientation: ListView.Horizontal
            snapMode: ListView.SnapToItem
            boundsBehavior: Flickable.StopAtBounds
            interactive: strip.moreColumns
            clip: true
            // every column made at once, also those a swipe away: the widest text of all of them sets the width (a cache
            // buffer alone left the last four unmade in Arabic)
            displayMarginBeginning: 4000
            displayMarginEnd: 4000
            model: strip.keys
            delegate: Item {
                id: column
                required property int index
                required property string modelData
                objectName: "measureColumn"
                // the columns run from the names; a number and its head at the column's right in every language
                LayoutMirroring.enabled: false
                LayoutMirroring.childrenInherit: true
                width: strip.columnWidth
                height: columns.height
                function need() {
                    let most = head.need
                    for (let r = 0; r < cells.count; ++r) if (cells.itemAt(r)) most = Math.max(most, cells.itemAt(r).implicitWidth)
                    return most
                }
                Repeater {
                    id: cells
                    model: strip.chart ? strip.chart.measureRows : null
                    delegate: Text {
                        required property int index
                        required property var model
                        objectName: ({ atA: "measureA", atB: "measureB", delta: "measureDelta", min: "measureMin",
                                       max: "measureMax", mean: "measureMean", rms: "measureRms", std: "measureStd",
                                       p2p: "measureP2p" })[column.modelData]
                        readonly property bool none: names.itemAt(index) ? names.itemAt(index).empty : false
                        visible: !none
                        y: strip.headHeight + index * strip.rowHeight
                        width: column.width
                        height: strip.rowHeight
                        verticalAlignment: Text.AlignVCenter
                        horizontalAlignment: Text.AlignRight
                        text: model[column.modelData]
                        color: PhoneTheme.text
                        font.pixelSize: 13
                        font.features: { "tnum": 1 }
                    }
                }
                // the column's head, over the rows that scroll under it
                Rectangle {
                    id: head
                    y: rowsFlick.contentY
                    width: column.width
                    height: strip.headHeight
                    color: PhoneTheme.surface
                    readonly property string time: strip.under(column.modelData)
                    readonly property bool cursor: column.modelData === "atA" || column.modelData === "atB"
                    // upright a head of two words is in two lines: its longest word counts
                    readonly property bool wraps: !strip.wide && time.length === 0
                    readonly property real letterWidth: cursor ? 18
                        : wraps ? Math.max(...headText.text.split(" ").map(word => headMetrics.advanceWidth(word)))
                                : headText.implicitWidth
                    readonly property real need: time.length === 0 ? letterWidth
                                                 : strip.wide ? letterWidth + 5 + timeText.implicitWidth
                                                              : Math.max(letterWidth, timeText.implicitWidth)
                    FontMetrics {
                        id: headMetrics
                        font: headText.font
                    }
                    // a cursor's letter as its tag on the plot
                    Rectangle {
                        visible: head.cursor
                        x: headText.x - (width - headText.width) / 2
                        y: headText.y + (headText.height - height) / 2
                        width: 18
                        height: 16
                        radius: 4
                        color: PhoneTheme.accent
                    }
                    Text {
                        id: headText
                        objectName: "measureHead"
                        readonly property real side: head.cursor ? (18 - implicitWidth) / 2 : 0
                        width: head.wraps ? parent.width - 6 : implicitWidth
                        x: parent.width - width - side
                           - (strip.wide && head.time.length > 0 ? timeText.implicitWidth + 5 : 0)
                        horizontalAlignment: Text.AlignRight
                        wrapMode: head.wraps ? Text.WordWrap : Text.NoWrap
                        y: strip.wide || head.time.length === 0 ? (parent.height - height) / 2 : 3
                        text: strip.heads[column.modelData]
                        color: head.cursor ? PhoneTheme.bg : PhoneTheme.muted
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                    }
                    Text {
                        id: timeText
                        objectName: ({ atA: "measureTimeA", atB: "measureTimeB", delta: "measureSpan" })[column.modelData] ?? "measureNoTime"
                        visible: text.length > 0
                        x: parent.width - implicitWidth
                        y: strip.wide ? (parent.height - height) / 2 : parent.height - height - 3
                        text: head.time
                        color: PhoneTheme.muted
                        font.pixelSize: 12
                        font.features: { "tnum": 1 }
                    }
                }
            }
        }

        // the head of the names: what is measured
        Rectangle {
            y: rowsFlick.contentY
            anchors.left: parent.left
            width: namesColumn.width
            height: strip.headHeight
            color: PhoneTheme.surface
            Text {
                id: title
                objectName: "measureTitle"
                anchors.fill: parent
                anchors.rightMargin: 8
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignLeft
                // the range's length a number and its unit: one piece left to right in every language
                text: strip.cursors ? qsTr("A to B")
                      : qsTr("In view, %1").arg("\u2066" + strip.windowText(strip.chart ? strip.chart.measureSeconds : 0) + "\u2069")
                color: PhoneTheme.muted
                font.pixelSize: 12
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }
    }

    // more columns, or more rows: a slim bar that stays, its length the part in view
    Rectangle {
        objectName: "measureColumnsBar"
        visible: strip.moreColumns
        readonly property real room: columns.width
        x: rowsFlick.x + columns.x + columns.visibleArea.xPosition * room
        y: parent.height - 6
        width: columns.visibleArea.widthRatio * room
        height: 4
        radius: 1.5
        color: PhoneTheme.control
    }
    Rectangle {
        objectName: "measureRowsBar"
        visible: strip.moreRows
        readonly property real room: strip.rowsShown * strip.rowHeight
        readonly property real most: Math.max(1, rowsFlick.contentHeight - rowsFlick.height)
        x: Qt.application.layoutDirection === Qt.RightToLeft ? 6 : parent.width - 10
        y: 4 + strip.headHeight + rowsFlick.contentY / most * (room - height)
        width: 4
        height: room * strip.rowsShown / Math.max(1, strip.rowCount)
        radius: 1.5
        color: PhoneTheme.control
    }
}
