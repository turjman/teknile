// SPDX-License-Identifier: Apache-2.0
// A lane's header line on the Chart (ChartScreen.qml; the lanes: chart_item.h): each of its lines' colour, name and latest
// value in view, over the lane's plot and never on it. A tap on a line (its name with a small chevron: it looks like the
// menu it opens) asks for its menu; a hidden line's dot is hollow, its name struck through. Whole lines only: when they do
// not all fit, the first ones and "+N", which asks for every line. A line's value keeps the room of the widest it
// has had, so the lines after it stay still while it changes; a long name gives way ("..." in its middle) before its value does. A lane
// whose Y range is held says "Manual" at the end, in the warning's colour, as the desktop's lanes: a tap opens its range.
// Left to right in every language, as the plot. 22 dp high, or 44 for a lane folded to its header; 48 dp to the touch,
// as much as the lane is high.
import QtQuick
import QtQuick.Controls
import EVRe.Phone

Item {
    id: header
    // the lane's lines (ChartLines)
    required property var lines
    required property string unit
    property bool manual: false
    // the line whose menu is open, lit under it (-1: none)
    property int menuLine: -1
    // how far down a tap counts: into the lane's plot, not into the next lane
    property real touchHeight: 44

    // line: the entry itself, whose value and colour the menu shows
    signal menuAsked(int lineId, string name, bool shown, Item from, Item line)
    signal allAsked()
    signal rangeAsked()

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true

    readonly property real gap: 10
    readonly property real tagRoom: manual ? tag.width + gap : 0
    readonly property real moreWidth: Math.max(44, moreMetrics.advanceWidth + 16)
    // the lines shown (the first `fitted`), set by fit()
    property int fitted: 0
    readonly property int hiddenCount: entries.count - fitted
    // the width every line of it would take whole, however wide it is (the Lines button gives way to it)
    property real needs: 0

    function fit() {
        const n = entries.count
        const room = width - tagRoom
        let all = 0
        for (let i = 0; i < n; ++i) all += (entries.itemAt(i) ? entries.itemAt(i).natural : 0) + (i > 0 ? gap : 0)
        needs = all + tagRoom
        if (all <= room + 0.5) {
            fitted = n
            return
        }
        let used = 0, k = 0
        while (k < n) {
            const next = used + (entries.itemAt(k) ? entries.itemAt(k).natural : 0) + (k > 0 ? gap : 0)
            if (next > room - gap - moreWidth + 0.5) break
            used = next
            ++k
        }
        fitted = Math.min(n, Math.max(1, k))
    }
    onWidthChanged: Qt.callLater(fit)
    onTagRoomChanged: Qt.callLater(fit)

    TextMetrics {
        id: moreMetrics
        font.pixelSize: 13
        font.bold: true
        text: "+" + entries.count
    }

    Row {
        id: row
        spacing: header.gap
        Repeater {
            id: entries
            model: header.lines
            onCountChanged: Qt.callLater(header.fit)
            delegate: AbstractButton {
                id: entry
                required property int index
                required property int lineId
                required property string name
                required property string value
                required property string unit
                required property color colour
                required property bool shown
                objectName: "laneLine"
                visible: index < header.fitted
                // the value's room: three figures and a sign with the unit, as most values are, and it only grows (as a
                // legend chip's)
                property real valueRoom: 0
                readonly property real valueWidth: Math.max(valueRoom, Math.ceil(valueMetrics.advanceWidth))
                readonly property real besideName: 10 + 6 + 2 + 12 + 5 + valueWidth
                readonly property real natural: besideName + Math.ceil(nameText.implicitWidth)
                // alone in the lane it may be as wide as the header; the first of several leaves "+N" its room
                readonly property real most: header.width - header.tagRoom
                                             - (header.hiddenCount > 0 ? header.gap + header.moreWidth : 0)
                width: Math.min(natural, most)
                height: header.touchHeight
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("%1: hide it, take it off the chart, its Y range").arg(name)
                onNaturalChanged: Qt.callLater(header.fit)
                onClicked: header.menuAsked(lineId, name, shown, under, entry)
                TextMetrics {
                    id: valueMetrics
                    font: valueText.font
                    text: "-0.00" + (entry.unit.length > 0 ? " " + entry.unit : "")
                }
                background: Item {
                    Rectangle {
                        x: -4
                        width: Math.min(parent.width + 8, valueText.x + valueText.implicitWidth + 8)
                        height: header.height
                        radius: 5
                        color: header.menuLine === entry.lineId ? PhoneTheme.accentSoft : "transparent"
                        border.width: header.menuLine === entry.lineId ? 1 : 0
                        border.color: PhoneTheme.accent
                        PressTint { pressed: entry.pressed }
                    }
                }
                contentItem: Item {
                    // the menu hangs under the header line, not under the touch's foot
                    Item {
                        id: under
                        width: parent.width
                        height: header.height
                    }
                    Rectangle {
                        objectName: "laneDot"
                        y: (header.height - height) / 2
                        width: 10
                        height: 10
                        radius: 2.5
                        color: entry.shown ? entry.colour : "transparent"
                        border.width: 2
                        border.color: entry.colour
                    }
                    Text {
                        id: nameText
                        objectName: "laneName"
                        x: 16
                        y: (header.height - height) / 2
                        width: Math.min(implicitWidth, Math.max(0, entry.width - entry.besideName))
                        text: entry.name
                        color: entry.shown ? PhoneTheme.text : PhoneTheme.muted
                        font.pixelSize: 13
                        font.strikeout: !entry.shown
                        elide: Text.ElideMiddle
                    }
                    PhoneIcon {
                        x: nameText.x + nameText.width + 2
                        y: (header.height - height) / 2 + 0.5
                        kind: "down"
                        size: 12
                        color: PhoneTheme.muted
                    }
                    Text {
                        id: valueText
                        objectName: "laneValue"
                        x: nameText.x + nameText.width + 2 + 12 + 5
                        y: (header.height - height) / 2
                        text: entry.value
                        color: entry.shown ? PhoneTheme.text : PhoneTheme.muted
                        font.pixelSize: 13
                        font.bold: true
                        font.features: { "tnum": 1 }
                        onImplicitWidthChanged: if (implicitWidth > entry.valueRoom) entry.valueRoom = Math.ceil(implicitWidth)
                        Component.onCompleted: entry.valueRoom = Math.ceil(implicitWidth)
                    }
                }
            }
        }
        AbstractButton {
            id: more
            objectName: "laneMore"
            visible: header.hiddenCount > 0
            width: header.moreWidth
            height: header.touchHeight
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("All lines: %1 more").arg(header.hiddenCount)
            onClicked: header.allAsked()
            contentItem: Item {
                Rectangle {
                    y: 2
                    width: parent.width
                    height: header.height - 4
                    radius: 5
                    color: more.pressed ? PhoneTheme.border : PhoneTheme.surface2
                    border.width: 1
                    border.color: PhoneTheme.control
                }
                Text {
                    objectName: "laneMoreText"
                    x: (parent.width - width) / 2
                    y: (header.height - height) / 2
                    text: "+" + header.hiddenCount
                    color: PhoneTheme.text
                    font.pixelSize: 12
                    font.bold: true
                }
            }
        }
    }
    AbstractButton {
        id: tag
        objectName: "laneManual"
        visible: header.manual
        anchors.right: parent.right
        width: Math.max(44, tagText.implicitWidth + 14)
        height: header.touchHeight
        focusPolicy: Qt.NoFocus
        Accessible.name: qsTr("The Y range is manual: change it")
        onClicked: header.rangeAsked()
        contentItem: Item {
            Rectangle {
                y: 2
                width: parent.width
                height: header.height - 4
                radius: 5
                color: tag.pressed ? PhoneTheme.border : PhoneTheme.warnSoft
                border.width: 1
                border.color: PhoneTheme.warn
            }
            Text {
                id: tagText
                objectName: "laneManualText"
                x: (parent.width - width) / 2
                y: (header.height - height) / 2
                text: qsTr("Manual")
                color: PhoneTheme.warn
                font.pixelSize: 11
                font.weight: Font.DemiBold
            }
        }
    }
}
