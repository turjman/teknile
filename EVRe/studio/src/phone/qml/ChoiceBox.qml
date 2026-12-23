// SPDX-License-Identifier: Apache-2.0
// A choice in the drawers (the map, the baud rate, the language): a box with the choice made, which opens a sheet from
// the window's foot: its title, a note, then every choice in a row of its own, a thin line between two, the one chosen
// ticked on the accent's soft tone; or, for short ones, side by side in squares (`tiles`: the baud rates, all in view).
// notes: a second line per choice. footText: a last row that is no choice (a map's Open a file...), footAsked its tap.
// It stays a ComboBox (its popup is the sheet), so a screen reader and a keyboard find a list of choices. The box's
// text is a plain label in place of Material's text field (in Arabic that one's text ran over the box's right edge).
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

ComboBox {
    id: box
    property string textName: ""
    property string title: ""
    property string note: ""
    property var notes: []
    property bool tiles: false
    property string footText: ""
    signal footAsked()
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft

    implicitHeight: 48
    Accessible.name: title
    contentItem: Label {
        objectName: box.textName
        leftPadding: 12
        rightPadding: 12
        horizontalAlignment: Text.AlignLeft
        text: box.displayText
        color: PhoneTheme.text
        font.pixelSize: 15
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    delegate: MenuItem {
        id: choice
        required property int index
        required property var model
        readonly property bool picked: box.currentIndex === index
        readonly property string note: box.notes.length > index ? box.notes[index] : ""
        objectName: "choiceItem"
        width: GridView.view ? GridView.view.cellWidth : implicitWidth
        height: GridView.view ? GridView.view.cellHeight : implicitHeight
        text: box.textRole.length > 0 ? model[box.textRole] : String(model.modelData)
        highlighted: box.highlightedIndex === index
        LayoutMirroring.enabled: box.rtl
        LayoutMirroring.childrenInherit: true
        padding: 0
        leftPadding: box.tiles ? 8 : 16
        rightPadding: box.tiles ? 8 : 16
        background: Item {
            Rectangle {
                objectName: "choiceFace"
                anchors.fill: parent
                anchors.margins: box.tiles ? 4 : 0
                radius: box.tiles ? 8 : 0
                color: choice.picked ? PhoneTheme.accentSoft : "transparent"
                border.width: box.tiles ? 1 : 0
                border.color: choice.picked ? PhoneTheme.accent : PhoneTheme.border
                PressTint { pressed: choice.down }
            }
            MenuLine { visible: !box.tiles }
        }
        contentItem: RowLayout {
            spacing: 12
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text {
                    objectName: "choiceText"
                    Layout.fillWidth: true
                    horizontalAlignment: box.tiles ? Text.AlignHCenter : Text.AlignLeft
                    text: choice.text
                    color: box.tiles && choice.picked ? PhoneTheme.accent : PhoneTheme.text
                    font.pixelSize: 16
                    font.weight: choice.picked ? Font.Medium : Font.Normal
                    elide: Text.ElideRight
                }
                Text {
                    objectName: "choiceNote"
                    Layout.fillWidth: true
                    visible: text.length > 0
                    horizontalAlignment: Text.AlignLeft
                    text: choice.note
                    color: PhoneTheme.muted
                    font.pixelSize: 13
                    elide: Text.ElideMiddle
                }
            }
            PhoneIcon {
                objectName: "choiceTick"
                visible: choice.picked && !box.tiles
                kind: "check"
                size: 20
                color: PhoneTheme.accent
            }
        }
    }

    popup: Popup {
        id: sheet
        objectName: "choiceSheet"
        parent: Overlay.overlay
        // how far below its place it is while it comes in and goes out (its own place never leaves the window: Qt would
        // turn a list that does over)
        property real slide: 0
        readonly property real across: parent ? parent.width : 384
        width: Math.min(across, 560)
        height: Math.min(column.implicitHeight + 24 + 8, parent ? parent.height - 24 : 600)
        x: (across - width) / 2
        y: parent ? parent.height - height : 0
        margins: 0
        padding: 0
        topPadding: 0
        bottomPadding: 0
        modal: true
        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, 0.5)
        }
        // a ComboBox closes its list on a press outside its parent, which is the whole window here
        Component.onCompleted: closePolicy = Popup.CloseOnEscape | Popup.CloseOnPressOutside
        enter: Transition {
            NumberAnimation { property: "slide"; from: sheet.height; to: 0; duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
        }
        exit: Transition {
            NumberAnimation { property: "slide"; from: 0; to: sheet.height; duration: PhoneSession.motion ? 180 : 0; easing.type: Easing.InCubic }
        }
        onAboutToShow: {
            slide = 0
            if (box.currentIndex >= 0) Qt.callLater(() => view.positionViewAtIndex(box.currentIndex, GridView.Contain))
        }
        background: SheetFace {
            transform: Translate { y: sheet.slide }
        }
        contentItem: Item {
            transform: Translate { y: sheet.slide }
            LayoutMirroring.enabled: box.rtl
            LayoutMirroring.childrenInherit: true
            ColumnLayout {
                id: column
                anchors.fill: parent
                anchors.topMargin: 24
                anchors.bottomMargin: 8
                spacing: 0
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 4
                    Label {
                        objectName: "choiceTitle"
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignLeft
                        text: box.title
                        color: PhoneTheme.text
                        font.pixelSize: 17
                        font.bold: true
                        elide: Text.ElideRight
                    }
                    ToolButton {
                        id: cross
                        objectName: "choiceClose"
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 48
                        Accessible.name: qsTr("Close")
                        onClicked: sheet.close()
                        background: Item {
                            PressTint {
                                anchors.margins: 4
                                radius: 8
                                pressed: cross.down
                            }
                        }
                        contentItem: Item {
                            PhoneIcon {
                                anchors.centerIn: parent
                                kind: "clear"
                                size: 20
                                color: PhoneTheme.muted
                            }
                        }
                    }
                }
                Label {
                    objectName: "choiceSheetNote"
                    visible: text.length > 0
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.bottomMargin: 8
                    horizontalAlignment: Text.AlignLeft
                    text: box.note
                    color: PhoneTheme.muted
                    font.pixelSize: 14
                    wrapMode: Text.Wrap
                }
                GridView {
                    id: view
                    objectName: "choiceView"
                    readonly property int across: box.tiles ? (width > 480 ? 5 : 3) : 1
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.leftMargin: box.tiles ? 12 : 0
                    Layout.rightMargin: box.tiles ? 12 : 0
                    implicitHeight: Math.ceil(count / across) * cellHeight
                    cellWidth: Math.floor(width / across)
                    cellHeight: box.tiles ? 56 : box.notes.length > 0 ? 60 : 52
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: box.delegateModel
                    layoutDirection: Qt.LeftToRight
                    currentIndex: box.highlightedIndex
                    highlightMoveDuration: 0
                    ScrollBar.vertical: SlimScrollBar { of: view }
                }
                // the last row, no choice of the list: what else can be done here
                AbstractButton {
                    id: foot
                    objectName: "choiceFoot"
                    visible: box.footText.length > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: 52
                    text: box.footText
                    leftPadding: 16
                    rightPadding: 16
                    onClicked: {
                        sheet.close()
                        box.footAsked()
                    }
                    background: Item {
                        PressTint { pressed: foot.down }
                        MenuLine {}
                    }
                    contentItem: RowLayout {
                        spacing: 14
                        PhoneIcon {
                            kind: "folder"
                            size: 22
                            color: PhoneTheme.accent
                        }
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            text: foot.text
                            color: PhoneTheme.accent
                            font.pixelSize: 16
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }
}
