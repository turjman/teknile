// SPDX-License-Identifier: Apache-2.0
// A map handed over by another app (a chat, a mail, the files app), asked about before anything changes (MapInbox): the
// device it describes, how many registers it has and the file's name; what using it does now (the registers change on a
// link that is up, a recording ends, an older copy is replaced); Not now, or Use this map. A file that is no map says so
// here, with one button, and so does the very map that is open: a tap in the other app never ends in silence. Closed any other way (a pull down, a back, a
// tap beside it) it is Not now.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

Drawer {
    id: sheet
    property bool rtl: false
    readonly property MapInbox inbox: PhoneSession.inbox
    readonly property bool wrong: inbox.problem.length > 0
    // nothing to ask: it is no map, or the one open now
    readonly property bool told: wrong || inbox.same
    signal used()

    edge: Qt.BottomEdge
    interactive: opened
    height: Math.min(column.implicitHeight + 40, parent ? parent.height - 24 : 600)
    onClosed: inbox.dismiss()
    enter: Transition {
        NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
    }
    background: Rectangle {
        color: PhoneTheme.surface
        topLeftRadius: 16
        topRightRadius: 16
        border.color: PhoneTheme.border
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 10
            width: 32
            height: 4
            radius: 1
            color: PhoneTheme.control
        }
    }

    // a line of what using the map does now, with the warning's mark
    component Effect: RowLayout {
        id: effect
        property alias text: words.text
        Layout.fillWidth: true
        spacing: 10
        PhoneIcon {
            Layout.alignment: Qt.AlignTop
            kind: "warn"
            size: 18
            color: PhoneTheme.warn
            markColor: PhoneTheme.surface
        }
        Label {
            id: words
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.Wrap
            color: PhoneTheme.text
            font.pixelSize: 14
        }
    }

    Flickable {
        id: flick
        objectName: "mapSheetFlick"
        anchors.fill: parent
        anchors.topMargin: 24
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: SlimScrollBar { of: flick }

        ColumnLayout {
            id: column
            x: 16
            width: flick.width - 32
            spacing: 8
            LayoutMirroring.enabled: sheet.rtl
            LayoutMirroring.childrenInherit: true

            Label {
                objectName: "mapSheetTitle"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                text: sheet.wrong ? qsTr("Map not opened") : sheet.inbox.same ? qsTr("This map is open already") : qsTr("Use this map?")
                color: PhoneTheme.muted
                font.pixelSize: 14
            }
            // the device's name whole, on as many lines as it takes
            Label {
                objectName: "mapSheetDevice"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                visible: !sheet.wrong
                text: PhoneTheme.breakable(sheet.inbox.device.length > 0 ? sheet.inbox.device : sheet.inbox.fileName)
                wrapMode: Text.Wrap
                color: PhoneTheme.text
                font.pixelSize: 20
                font.weight: Font.DemiBold
            }
            Label {
                objectName: "mapSheetCount"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                visible: !sheet.wrong
                text: qsTr("registers: %1").arg(sheet.inbox.registers)
                color: PhoneTheme.text
                font.pixelSize: 14
            }
            Label {
                objectName: "mapSheetFile"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                text: PhoneTheme.breakable(sheet.inbox.fileName)
                wrapMode: Text.Wrap
                color: PhoneTheme.muted
                font.pixelSize: 13
            }
            Label {
                objectName: "mapSheetProblem"
                Layout.fillWidth: true
                Layout.topMargin: 4
                horizontalAlignment: Text.AlignLeft
                visible: sheet.wrong
                text: PhoneTheme.breakable(sheet.inbox.problem)
                wrapMode: Text.Wrap
                color: PhoneTheme.bad
                font.pixelSize: 14
            }
            Effect {
                objectName: "mapSheetRecording"
                visible: !sheet.told && PhoneSession.recording
                text: qsTr("The recording that runs now ends: its columns are the other map's.")
            }
            Effect {
                objectName: "mapSheetConnected"
                visible: !sheet.told && PhoneSession.connected
                text: qsTr("You are connected: the registers change to this map's at once, the link stays.")
            }
            Effect {
                objectName: "mapSheetReplaces"
                visible: !sheet.told && sheet.inbox.replaces
                text: qsTr("It takes the place of the copy of this file you added before.")
            }
            Label {
                objectName: "mapSheetFailed"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                visible: false
                text: qsTr("The map could not be kept: is the phone's storage full?")
                wrapMode: Text.Wrap
                color: PhoneTheme.bad
                font.pixelSize: 14
                id: failed
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8
                Layout.bottomMargin: 12
                spacing: 12
                Button {
                    objectName: "mapSheetNo"
                    Material.roundedScale: Material.SmallScale
                    Layout.fillWidth: true
                    // the two as wide as their words ask, the rest shared: halves cut the longer one's in Arabic
                    Layout.preferredWidth: implicitWidth
                    implicitHeight: 52
                    flat: !sheet.told
                    text: sheet.told ? qsTr("Close") : qsTr("Not now")
                    font.pixelSize: 15
                    onClicked: sheet.close()
                }
                Button {
                    objectName: "mapSheetUse"
                    Material.roundedScale: Material.SmallScale
                    Layout.fillWidth: true
                    Layout.preferredWidth: implicitWidth
                    implicitHeight: 52
                    visible: !sheet.told
                    highlighted: true
                    Material.accent: PhoneTheme.accentFill
                    text: qsTr("Use this map")
                    font.pixelSize: 15
                    onClicked: {
                        failed.visible = !PhoneSession.useOfferedMap()
                        if (failed.visible) return
                        sheet.close()
                        sheet.used()
                    }
                }
            }
        }
    }
    onAboutToShow: {
        failed.visible = false
        flick.contentY = 0
    }
}
