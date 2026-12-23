// SPDX-License-Identifier: Apache-2.0
// The header's start: the screen's name, and under it the link's line: a dot in the state's colour (PhoneSession: grey
// off, amber on the way, green connected, red closed with a reason) and, in the same colour, the device's name with
// the poll rate while connected, else the state's words. A long name is cut at its end, the rate stays whole. The whole
// block, the header's height, is one button: a tap opens the Connect drawer, where the whole story is; a small
// chevron after the line says it opens something.
import QtQuick
import QtQuick.Controls
import EVRe.Phone

AbstractButton {
    id: pill
    property alias title: titleText.text
    // text: the device's name, or the state's words
    // "10 Hz"; empty: none (not connected, or not polling)
    property alias rate: rateText.text
    // "good", "busy", "bad" or "off"
    property string tone: "off"
    readonly property color toneColor: tone === "good" ? PhoneTheme.good : tone === "bad" ? PhoneTheme.bad
                                       : tone === "busy" ? PhoneTheme.warn : PhoneTheme.muted
    focusPolicy: Qt.NoFocus

    implicitWidth: 12 + Math.max(titleText.implicitWidth, 14 + label.implicitWidth + rateRoom + 18) + 8
    implicitHeight: 56
    // what the dot, the rate and its own dot take of the line
    readonly property real rateRoom: rateText.visible ? 14 + rateText.implicitWidth : 0
    Accessible.name: PhoneSession.pillText + (PhoneSession.connected ? ": " + label.text : "")
                     + (rate.length > 0 ? ", " + rate : "")

    background: Item {
        PressTint {
            anchors.margins: 4
            radius: 8
            pressed: pill.pressed
        }
    }
    contentItem: Item {
        Label {
            id: titleText
            objectName: "screenTitle"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 12
            anchors.rightMargin: 8
            // by its line of writing: a font with tall Arabic letters put the name on the line under it
            y: Math.min(6, 26 - baselineOffset)
            horizontalAlignment: Text.AlignLeft
            color: PhoneTheme.text
            font.pixelSize: 18
            font.weight: Font.Medium
            elide: Text.ElideRight
        }
        // the line's parts placed by anchors, not a Row: a Row places its children at the next frame, and the text changes
        // twice a second (the rate), so for a frame the text stood past its room
        Item {
            id: line
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 12
            anchors.rightMargin: 8
            y: 30
            height: 19

            Rectangle {
                id: dot
                objectName: "linkPillDot"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 8
                height: 8
                radius: 2
                color: pill.toneColor
            }
            Label {
                id: label
                objectName: "linkPillText"
                text: pill.text
                anchors.left: dot.right
                anchors.leftMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, Math.min(implicitWidth, line.width - 14 - pill.rateRoom - 18))
                horizontalAlignment: Text.AlignLeft
                color: pill.toneColor
                font.pixelSize: 13
                font.weight: Font.Medium
                elide: Text.ElideRight
            }
            Label {
                id: between
                anchors.left: label.right
                anchors.verticalCenter: parent.verticalCenter
                width: 14
                visible: rateText.visible
                horizontalAlignment: Text.AlignHCenter
                text: "\u00b7"
                color: pill.toneColor
                font.pixelSize: 13
                font.weight: Font.Medium
            }
            Label {
                id: rateText
                objectName: "linkPillRate"
                anchors.left: between.right
                anchors.verticalCenter: parent.verticalCenter
                visible: text.length > 0
                color: pill.toneColor
                font.pixelSize: 13
                font.weight: Font.Medium
                font.features: { "tnum": 1 }
            }
            PhoneIcon {
                objectName: "linkPillChevron"
                anchors.left: rateText.visible ? rateText.right : label.right
                anchors.leftMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                kind: "down"
                size: 14
                color: PhoneTheme.muted
            }
        }
    }
}
