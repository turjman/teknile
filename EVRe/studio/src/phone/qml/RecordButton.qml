// SPDX-License-Identifier: Apache-2.0
// Record, in the header and (stacked) on the rail: a red rounded square and "Record"; a tap records every logged
// register into a CSV in the app's folder. While it records, the time so far in place of the word (PhoneSession.recordTime,
// "00:12"), on the danger's soft tone: a tap stops it, and a word at the screen's foot says what was saved (PhoneSession's
// notice). Not connected there is nothing to record: the button is off, muted, and the link's line beside it says
// why; a recording under way can be stopped with the link down too. Its width is kept as the word gives way to the
// time, so nothing beside it moves.
import QtQuick
import QtQuick.Controls
import EVRe.Phone

AbstractButton {
    id: button
    // the rail's: the square over the word
    property bool stacked: false
    readonly property bool recording: PhoneSession.recording

    enabled: recording || PhoneSession.connected
    text: recording ? PhoneSession.recordTime : qsTr("Record")
    Accessible.name: recording ? qsTr("Stop recording") : qsTr("Record")
    focusPolicy: Qt.NoFocus
    implicitHeight: 48
    implicitWidth: stacked ? 72 : 12 + 12 + 8 + Math.ceil(Math.max(word.advanceWidth, time.advanceWidth)) + 14
    onClicked: recording ? PhoneSession.stopRecord() : PhoneSession.startRecord()

    TextMetrics {
        id: word
        font: label.font
        text: qsTr("Record")
    }
    TextMetrics {
        id: time
        font: label.font
        // a time over an hour takes the room it needs
        text: button.recording && PhoneSession.recordTime.length > 5 ? "0:00:00" : "00:00"
    }

    background: Item {
        Rectangle {
            objectName: "recordFace"
            anchors.fill: parent
            // 40 high in a 48 high target
            anchors.topMargin: button.stacked ? 1 : 4
            anchors.bottomMargin: button.stacked ? 1 : 4
            radius: 8
            color: button.recording ? PhoneTheme.badSoft : button.stacked ? "transparent" : PhoneTheme.surface2
            border.width: button.stacked && !button.recording ? 0 : 1
            border.color: button.recording ? PhoneTheme.bad : PhoneTheme.border
            PressTint {
                pressed: button.pressed
            }
        }
    }
    contentItem: Item {
        Rectangle {
            id: square
            objectName: "recordSquare"
            // the square, then the word toward the end edge
            readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
            readonly property real pair: width + 8 + label.width
            x: button.stacked ? (parent.width - width) / 2
                              : (rtl ? (parent.width + pair) / 2 - width : (parent.width - pair) / 2)
            y: button.stacked ? 9 : (parent.height - height) / 2
            width: 12
            height: 12
            radius: 3
            color: button.enabled ? PhoneTheme.bad : PhoneTheme.muted
        }
        Label {
            id: label
            objectName: "recordLabel"
            x: button.stacked ? (parent.width - width) / 2 : square.rtl ? square.x - 8 - width : square.x + square.width + 8
            y: button.stacked ? 25 : (parent.height - height) / 2
            width: Math.min(implicitWidth, parent.width - (button.stacked ? 4 : 28))
            text: button.text
            color: button.enabled ? PhoneTheme.text : PhoneTheme.muted
            font.pixelSize: button.stacked ? 12 : 14
            font.weight: Font.Medium
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
