// SPDX-License-Identifier: Apache-2.0
// The recordings on the phone (RecordingList), a sheet from the window's foot, opened from Settings and by the word that says
// what was saved: a row each, newest first, with its name over when it began, how long it is and its size. At a row's end
// Share, which hands the file to any app of the phone (Android's share sheet), and a bin that asks first, in the row itself:
// a deleted recording does not come back. The one being written now has neither.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

Drawer {
    id: sheet
    property bool rtl: false
    // the row asked about, -1: none
    property int asking: -1
    // one to be looked at in the chart
    signal chosen(string path)

    edge: Qt.BottomEdge
    interactive: opened
    // the header, the line under it, the rows and the foot with its margins: a few dp short, and a scroll bar stood beside rows
    // that all fit
    height: Math.min(parent ? parent.height - 24 : 600,
                     topPadding + bottomPadding + 20 + 48 + 1 + (list.count > 0 ? list.contentHeight : 120) + (foot.visible ? foot.height + 24 : 0))
    onAboutToShow: {
        asking = -1
        PhoneSession.recordings.refresh()
        list.positionViewAtBeginning()
    }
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

    component IconButton: AbstractButton {
        id: iconButton
        property alias kind: glyph.kind
        property alias tone: glyph.color
        implicitWidth: 48
        implicitHeight: 48
        focusPolicy: Qt.NoFocus
        background: Item {
            PressTint {
                anchors.margins: 4
                radius: 8
                pressed: iconButton.pressed
            }
        }
        contentItem: Item {
            PhoneIcon {
                id: glyph
                anchors.centerIn: parent
                size: 22
                color: PhoneTheme.muted
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 20
        spacing: 0
        LayoutMirroring.enabled: sheet.rtl
        LayoutMirroring.childrenInherit: true

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 4
            Label {
                objectName: "recordingsTitle"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                text: qsTr("Recordings")
                color: PhoneTheme.text
                font.pixelSize: 17
                font.bold: true
                elide: Text.ElideRight
            }
            IconButton {
                objectName: "recordingsClose"
                kind: "clear"
                Accessible.name: qsTr("Close")
                onClicked: sheet.close()
            }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: PhoneTheme.border
        }
        ListView {
            id: list
            objectName: "recordingsList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: PhoneSession.recordings
            ScrollBar.vertical: SlimScrollBar { of: list }
            delegate: Item {
                id: row
                required property int index
                required property string name
                required property string detail
                required property string path
                required property bool running
                readonly property bool asked: sheet.asking === index
                objectName: "recordingRow"
                width: ListView.view.width
                height: Math.max(64, (asked ? question.implicitHeight : words.implicitHeight) + 20)

                AbstractButton {
                    objectName: "recordingOpen"
                    anchors.left: parent.left
                    anchors.right: actions.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    visible: !row.asked && !row.running
                    focusPolicy: Qt.NoFocus
                    Accessible.name: qsTr("Open %1").arg(row.name)
                    onClicked: sheet.chosen(row.path)
                    background: PressTint {
                        radius: 0
                        pressed: parent ? parent.pressed : false
                    }
                }
                Column {
                    id: words
                    objectName: "recordingWords"
                    visible: !row.asked
                    anchors.left: parent.left
                    anchors.leftMargin: 16
                    anchors.right: actions.left
                    anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Label {
                        objectName: "recordingName"
                        width: parent.width
                        horizontalAlignment: Text.AlignLeft
                        text: PhoneTheme.breakable(row.name)
                        wrapMode: Text.Wrap
                        color: PhoneTheme.text
                        font.pixelSize: 15
                    }
                    Label {
                        objectName: "recordingDetail"
                        width: parent.width
                        horizontalAlignment: Text.AlignLeft
                        text: row.detail
                        wrapMode: Text.Wrap
                        color: row.running ? PhoneTheme.bad : PhoneTheme.muted
                        font.pixelSize: 13
                    }
                }
                Row {
                    id: actions
                    anchors.right: parent.right
                    anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !row.asked && !row.running
                    width: visible ? implicitWidth : 0
                    IconButton {
                        objectName: "recordingShare"
                        visible: PhoneSession.canShare
                        kind: "share"
                        tone: PhoneTheme.accent
                        Accessible.name: qsTr("Share %1").arg(row.name)
                        onClicked: PhoneSession.shareRecording(row.path)
                    }
                    IconButton {
                        objectName: "recordingDelete"
                        kind: "bin"
                        Accessible.name: qsTr("Delete %1").arg(row.name)
                        onClicked: sheet.asking = row.index
                    }
                }
                // the question in the row's own place: what it is about stays under the finger
                ColumnLayout {
                    id: question
                    visible: row.asked
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 16
                    anchors.rightMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 0
                    Label {
                        objectName: "recordingQuestion"
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignLeft
                        text: PhoneTheme.breakable(qsTr("Delete %1? It does not come back.").arg(row.name))
                        wrapMode: Text.Wrap
                        color: PhoneTheme.text
                        font.pixelSize: 14
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Item { Layout.fillWidth: true }
                        Button {
                            objectName: "recordingKeep"
                            Material.roundedScale: Material.SmallScale
                            flat: true
                            text: qsTr("Cancel")
                            onClicked: sheet.asking = -1
                        }
                        Button {
                            objectName: "recordingDeleteNow"
                            Material.roundedScale: Material.SmallScale
                            highlighted: true
                            Material.accent: PhoneTheme.badFill
                            text: qsTr("Delete")
                            onClicked: {
                                sheet.asking = -1
                                PhoneSession.recordings.remove(row.index)
                            }
                        }
                    }
                }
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
            Label {
                objectName: "recordingsEmpty"
                anchors.centerIn: parent
                width: parent.width - 48
                visible: list.count === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: qsTr("No recordings yet: Record at the top makes one.")
                color: PhoneTheme.muted
                font.pixelSize: 15
            }
        }
        Label {
            id: foot
            objectName: "recordingsFoot"
            Layout.fillWidth: true
            Layout.margins: 12
            Layout.leftMargin: 16
            visible: list.count > 0
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.Wrap
            text: qsTr("Tap a recording to see it in the chart.")
                  + (PhoneSession.canShare ? " " + qsTr("Share sends the file to a mail, a chat, a drive or any app of the phone.") : "")
            color: PhoneTheme.muted
            font.pixelSize: 13
        }
    }
}
