// SPDX-License-Identifier: Apache-2.0
// The Monitor screen (STUDIO.md 25.6): the frames on the link (PhoneSession.frames), as the desktop's Monitor tab
// shows them, newest last: each frame's time and direction (TX, RX: the protocol's words), its function's name as a
// label coloured by its kind (a read asked in the accent, a write in amber, an answer in green, an error answer in red:
// FrameLog's type and kind), then its bytes in a monospaced font, left to right in Arabic too (bytes and time read that
// way); a note the engine adds (a fast stream's name) beside them. A tap on a frame opens its sheet: the frame field by
// field as the desktop's Dump spells it (FrameSheet). The engine writes the frames only while this screen shows and
// Pause is off. TX and RX are filter chips with their counts (a RowFilter over the side, kept in phone/monitorSides;
// a note shows either way); Pause holds what is there, Clear empties it; the list follows the newest frame while it is
// at its end. Upright and across alike: a frame shows three lines of its bytes at most (upright 16 of them a line at 384 dp)
// and its size, the sheet has them all; the turn button asks Android for landscape (PhoneSession.monitorTurned). Empty, it says what comes here (and, with no link, offers the Connect drawer).
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

Item {
    id: screen
    readonly property int lines: PhoneSession.frames.count
    readonly property bool paused: PhoneSession.frames.paused
    readonly property alias sheet: frameSheet

    signal connectAsked()
    // a fixed-pitch family the phone has (PhoneTheme.monoFamily: "monospace" was drawn in Roboto on a Samsung phone,
    // the bytes out of line)
    readonly property string mono: PhoneTheme.monoFamily

    // a kind's colour and its soft tone behind the label
    function kindTone(kind) {
        return kind === "read" ? PhoneTheme.accent : kind === "write" ? PhoneTheme.warn
             : kind === "answer" ? PhoneTheme.good : kind === "error" ? PhoneTheme.bad : PhoneTheme.muted
    }
    function kindSoft(kind) {
        return kind === "read" ? PhoneTheme.accentSoft : kind === "write" ? PhoneTheme.warnSoft
             : kind === "answer" ? PhoneTheme.goodSoft : kind === "error" ? PhoneTheme.badSoft : PhoneTheme.surface2
    }

    // the engine writes the frames while they are seen
    Binding {
        target: PhoneSession
        property: "monitorShown"
        value: screen.visible
    }

    // the sides shown: sent, received, and the notes always
    RowFilter {
        id: sides
        objectName: "monitorFilter"
        sourceModel: PhoneSession.frames
        roleName: "side"
        shown: [0, 1, 2]
        settingsKey: "phone/monitorSides"
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // the sides' chips, the buttons beside them; under them, at the end, when the row is too narrow for both (a small
        // phone, a wide font: Clear was off the screen and took the frames with it)
        GridLayout {
            id: monitorBar
            objectName: "monitorBar"
            readonly property real pauseWidth: Math.ceil(Math.max(pauseWord.advanceWidth, resumeWord.advanceWidth))
            // no room for every word beside the chips: Clear is its bin alone
            readonly property bool compact: sideChips.implicitWidth + columnSpacing + Math.max(64, pauseWidth + 24) + 4
                                            + Math.max(64, Math.ceil(clearWord.advanceWidth) + 24) + 4 + 48 > width
            // nor for Pause's word (long in Arabic): its two bars, lit while paused, as the Chart's Hold
            readonly property bool pauseIcon: sideChips.implicitWidth + columnSpacing + Math.max(48, pauseWidth + 16) + 4 + 48
                                              + 4 + 48 > width
            readonly property bool oneRow: sideChips.implicitWidth + columnSpacing + pauseButton.implicitWidth + 4
                                           + clearButton.implicitWidth + 4 + 48 <= width
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            columns: oneRow ? 2 : 1
            columnSpacing: 4
            rowSpacing: 0

            Row {
                id: sideChips
                spacing: 4
                Repeater {
                    model: 2
                    FilterChip {
                        required property int index
                        objectName: index === 0 ? "monitorTx" : "monitorRx"
                        // the protocol's words, as the frames write them
                        label: index === 0 ? "TX" : "RX"
                        count: index === 0 ? PhoneSession.frames.sentCount : PhoneSession.frames.receivedCount
                        // the counts run on: room for six digits keeps both chips still
                        countDigits: 6
                        checked: sides.shown.indexOf(index) >= 0
                        onToggled: sides.setValueShown(index, checked)
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                Label {
                    objectName: "monitorCount"
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                    horizontalAlignment: Text.AlignLeft
                    visible: screen.paused
                    text: qsTr("paused")
                    color: PhoneTheme.warn
                    font.pixelSize: 13
                    // whole or not at all (upright the chips leave too little room: it read "paus…"); Resume, lit, says it
                    // too. Its room kept either way, so the row does not move
                    opacity: implicitWidth <= width + 0.5 ? 1 : 0
                }
                Item {
                    Layout.fillWidth: true
                    visible: !screen.paused
                }
                Button {
                    id: pauseButton
                    objectName: "monitorPause"
                    Material.roundedScale: Material.SmallScale
                    text: screen.paused ? qsTr("Resume") : qsTr("Pause")
                    flat: true
                    highlighted: screen.paused
                    Material.foreground: PhoneTheme.accent
                    // as wide as the longer of its two words: nothing moves as it changes
                    leftPadding: monitorBar.pauseIcon ? 0 : monitorBar.compact ? 8 : 12
                    rightPadding: leftPadding
                    implicitWidth: monitorBar.pauseIcon ? 48
                                   : Math.max(monitorBar.compact ? 48 : 64, monitorBar.pauseWidth + 2 * leftPadding)
                    Accessible.name: text
                    ToolTip.visible: pressed && monitorBar.pauseIcon
                    ToolTip.delay: 500
                    ToolTip.text: text
                    contentItem: Item {
                        Text {
                            anchors.centerIn: parent
                            visible: !monitorBar.pauseIcon
                            text: pauseButton.text
                            font: pauseButton.font
                            color: PhoneTheme.accent
                        }
                        PhoneIcon {
                            anchors.centerIn: parent
                            visible: monitorBar.pauseIcon
                            kind: "pause"
                            size: 20
                            color: PhoneTheme.accent
                        }
                    }
                    onClicked: PhoneSession.frames.paused = !screen.paused
                    TextMetrics {
                        id: pauseWord
                        font: pauseButton.font
                        text: qsTr("Pause")
                    }
                    TextMetrics {
                        id: resumeWord
                        font: pauseButton.font
                        text: qsTr("Resume")
                    }
                }
                Button {
                    id: clearButton
                    objectName: "monitorClear"
                    Material.roundedScale: Material.SmallScale
                    text: qsTr("Clear")
                    flat: true
                    leftPadding: monitorBar.compact ? 0 : 12
                    rightPadding: leftPadding
                    implicitWidth: monitorBar.compact ? 48 : Math.max(64, Math.ceil(clearWord.advanceWidth) + 24)
                    Material.foreground: PhoneTheme.accent
                    enabled: screen.lines > 0
                    Accessible.name: text
                    ToolTip.visible: pressed && monitorBar.compact
                    ToolTip.delay: 500
                    ToolTip.text: text
                    onClicked: PhoneSession.frames.clear()
                    contentItem: Item {
                        Text {
                            anchors.centerIn: parent
                            visible: !monitorBar.compact
                            text: clearButton.text
                            font: clearButton.font
                            color: clearButton.enabled ? PhoneTheme.accent : PhoneTheme.muted
                        }
                        PhoneIcon {
                            anchors.centerIn: parent
                            visible: monitorBar.compact
                            kind: "bin"
                            size: 20
                            color: clearButton.enabled ? PhoneTheme.accent : PhoneTheme.muted
                        }
                    }
                    TextMetrics {
                        id: clearWord
                        font: clearButton.font
                        text: qsTr("Clear")
                    }
                }
                // as the Chart's: Android asked for landscape, or let go of (Main.qml binds the orientation)
                AbstractButton {
                    id: turnButton
                    objectName: "monitorTurn"
                    readonly property string tip: PhoneSession.monitorTurned ? qsTr("Turn the Monitor back: as the phone is held")
                                                                             : qsTr("Turn the Monitor across")
                    implicitWidth: 48
                    implicitHeight: 48
                    focusPolicy: Qt.NoFocus
                    Accessible.name: tip
                    ToolTip.visible: pressed
                    ToolTip.delay: 500
                    ToolTip.text: tip
                    onClicked: PhoneSession.monitorTurned = !PhoneSession.monitorTurned
                    contentItem: Item {
                        Rectangle {
                            anchors.centerIn: parent
                            width: 36
                            height: 32
                            radius: 8
                            color: PhoneSession.monitorTurned ? PhoneTheme.accentSoft : "transparent"
                            PressTint { pressed: turnButton.pressed }
                            PhoneIcon {
                                anchors.centerIn: parent
                                kind: "turn"
                                size: 20
                                color: PhoneSession.monitorTurned ? PhoneTheme.accent : PhoneTheme.text
                            }
                        }
                    }
                }
            }
        }
        // the buttons apart from the frames
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: PhoneTheme.border
        }

        ListView {
            id: list
            objectName: "monitorList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: sides
            boundsBehavior: Flickable.StopAtBounds
            ScrollIndicator.vertical: ScrollIndicator {}
            // bytes and times read left to right in every language
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            property bool following: true
            onMovementEnded: following = atYEnd
            onCountChanged: if (following) Qt.callLater(list.positionViewAtEnd)

            delegate: ItemDelegate {
                id: frame
                required property string time
                required property string direction
                required property string bytes
                required property string note
                required property string type
                required property string kind
                objectName: "frameRow"
                width: ListView.view.width
                height: frameColumn.implicitHeight + 12
                padding: 0
                // a frame opens its sheet; a note alone (frames not shown) has nothing to spell out
                enabled: bytes.length > 0
                Accessible.name: qsTr("Frame %1 %2: show its fields").arg(direction).arg(type)
                onClicked: frameSheet.openFor(frame.time, frame.direction, frame.bytes, frame.note, frame.type, frame.kind)
                background: Rectangle {
                    color: frame.pressed ? PhoneTheme.surface2 : "transparent"
                }
                contentItem: Item {}

                ColumnLayout {
                    id: frameColumn
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.leftMargin: 16
                    // the chevron's room at the end: the bytes never run under it
                    anchors.rightMargin: 28
                    anchors.topMargin: 6
                    spacing: 2
                    Row {
                        spacing: 8
                        Text {
                            objectName: "frameTime"
                            anchors.verticalCenter: parent.verticalCenter
                            text: frame.time
                            visible: text.length > 0
                            color: PhoneTheme.muted
                            font.family: screen.mono
                            font.pixelSize: 12
                        }
                        Text {
                            objectName: "frameDirection"
                            anchors.verticalCenter: parent.verticalCenter
                            text: frame.direction
                            visible: text.length > 0
                            color: PhoneTheme.text
                            font.family: screen.mono
                            font.pixelSize: 12
                            font.bold: true
                        }
                        // the function's name on its kind's soft tone, in the kind's colour
                        Rectangle {
                            objectName: "frameTypeBox"
                            anchors.verticalCenter: parent.verticalCenter
                            visible: frame.type.length > 0
                            width: typeText.implicitWidth + 12
                            height: typeText.implicitHeight + 4
                            radius: 4
                            color: screen.kindSoft(frame.kind)
                            Text {
                                id: typeText
                                objectName: "frameType"
                                anchors.centerIn: parent
                                text: frame.type
                                color: screen.kindTone(frame.kind)
                                font.family: screen.mono
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }
                        // how long it is: three lines show the start of a long one
                        Text {
                            objectName: "frameSize"
                            anchors.verticalCenter: parent.verticalCenter
                            visible: frame.bytes.length > 0
                            text: (frame.bytes.length + 1) / 3 + " B"
                            color: PhoneTheme.muted
                            font.family: screen.mono
                            font.pixelSize: 12
                        }
                        Text {
                            objectName: "frameNote"
                            anchors.verticalCenter: parent.verticalCenter
                            text: frame.note
                            visible: text.length > 0 && frame.bytes.length > 0
                            color: PhoneTheme.muted
                            font.pixelSize: 12
                        }
                    }
                    Text {
                        objectName: "frameBytes"
                        Layout.fillWidth: true
                        // a note alone (frames not shown) in its place
                        text: frame.bytes.length > 0 ? frame.bytes : frame.note
                        color: frame.bytes.length > 0 ? PhoneTheme.text : PhoneTheme.warn
                        font.family: screen.mono
                        // upright 16 bytes to a line at 384 dp
                        font.pixelSize: frame.width < 500 ? 12 : 13
                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                        maximumLineCount: 3
                        elide: Text.ElideRight
                    }
                }
                // a frame opens: a chevron at its end says so
                PhoneIcon {
                    objectName: "frameChevron"
                    anchors.right: parent.right
                    anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    visible: frame.bytes.length > 0
                    kind: "next"
                    size: 16
                    color: PhoneTheme.muted
                }
                // the frames apart
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 16
                    anchors.bottom: parent.bottom
                    height: 1
                    color: PhoneTheme.border
                    opacity: 0.6
                }
            }
        }
    }

    ColumnLayout {
        objectName: "monitorEmptyState"
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 320)
        visible: list.count === 0
        spacing: 12
        PhoneIcon {
            Layout.alignment: Qt.AlignHCenter
            kind: "monitor"
            size: 48
            color: PhoneTheme.muted
        }
        Label {
            objectName: "monitorEmpty"
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: !PhoneSession.connected ? qsTr("Not connected: the frames on the link show here once it is up.")
                : screen.lines > 0 ? qsTr("TX and RX both off: turn one on to see its frames.")
                : screen.paused ? qsTr("Paused: Resume to see the frames again.")
                : qsTr("Waiting for frames…")
            color: PhoneTheme.muted
            font.pixelSize: 15
        }
        Button {
            objectName: "monitorConnect"
            Material.roundedScale: Material.SmallScale
            Layout.alignment: Qt.AlignHCenter
            visible: !PhoneSession.connected
            text: qsTr("Connect…")
            highlighted: true
            Material.accent: PhoneTheme.accentFill
            onClicked: screen.connectAsked()
        }
    }

    FrameSheet {
        id: frameSheet
        objectName: "frameSheet"
        rtl: Qt.application.layoutDirection === Qt.RightToLeft
        mono: screen.mono
        tone: screen.kindTone(frameSheet.kind)
        softTone: screen.kindSoft(frameSheet.kind)
        width: screen.Window.window ? screen.Window.window.width : screen.width
    }
}
