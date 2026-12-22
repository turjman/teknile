// SPDX-License-Identifier: Apache-2.0
// The base of the Connect and the Settings drawers: a page over the whole window that slides in from an edge and can be
// dragged back to it, closed by its cross or by Android's back (Main.qml). A bar with its title and the cross, under it
// the content in groups (Group: a name over a card), scrolled when it is taller than the window. Upright one column;
// across two side by side (startColumn, endColumn), each at most a phone's width. A field typed in is scrolled above the
// soft keyboard (keyboardLift, Main.qml). The parts both use are here: Group, Caption, Note, SwitchRow, ChoiceBox,
// OutlinedButton.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

Drawer {
    id: page
    property bool rtl: false
    property real keyboardLift: 0
    property string title: ""
    // the names of the title, the flick and the cross for the tests: each drawer its own
    property string prefix: "drawer"
    property alias flick: flick
    // the two columns' children: under one another upright, side by side across
    property alias startColumn: startBox.data
    property alias endColumn: endBox.data
    // across: a phone's 384 dp of height, less its status bar
    readonly property bool low: height < 500

    interactive: opened
    // the bar from the window's very top: Material's drawer keeps 16 dp there
    padding: 0
    topPadding: 0
    bottomPadding: 0
    background: Rectangle { color: PhoneTheme.bg }
    // its slide (Material's takes about as long); at once when Android's animations are removed
    enter: Transition {
        NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
    }

    // the page's lists of choices (ChoiceBox): a back closes an open one first
    property var choiceLists: []
    function closeList() {
        for (const box of choiceLists) {
            if (!box.popup.visible) continue
            box.popup.close()
            return true
        }
        return false
    }

    // an item of the content scrolled into the view, `room` dp kept around it
    function show(item, room) {
        const top = item.mapToItem(flick.contentItem, 0, 0).y - room
        const bottom = item.mapToItem(flick.contentItem, 0, item.height).y + room / 2
        const most = Math.max(0, flick.contentHeight - flick.height)
        let y = flick.contentY
        if (bottom - y > flick.height) y = bottom - flick.height
        if (top < y) y = top
        flick.contentY = Math.max(0, Math.min(y, most))
    }
    // the field typed in, above the keyboard
    property Item typing: null
    function reveal() {
        if (page.typing && page.typing.activeFocus) page.show(page.typing, 32)
    }
    onKeyboardLiftChanged: Qt.callLater(reveal)

    // a group: its name, then its rows on a card of their own
    component Group: ColumnLayout {
        id: group
        property alias text: groupName.text
        // no card: rows that are cards themselves
        property bool bare: false
        default property alias rows: rowsColumn.data
        Layout.fillWidth: true
        spacing: 8
        Label {
            id: groupName
            objectName: "drawerSection"
            Layout.fillWidth: true
            visible: text.length > 0
            horizontalAlignment: Text.AlignLeft
            color: PhoneTheme.muted
            font.pixelSize: 13
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: rowsColumn.implicitHeight + (group.bare ? 0 : 24)
            radius: 10
            color: group.bare ? "transparent" : PhoneTheme.surface
            border.width: group.bare ? 0 : 1
            border.color: PhoneTheme.border
            ColumnLayout {
                id: rowsColumn
                anchors.fill: parent
                anchors.margins: group.bare ? 0 : 12
                spacing: 8
            }
        }
    }
    // a title over a control: muted, small
    component Caption: Label {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignLeft
        color: PhoneTheme.muted
        font.pixelSize: 13
        elide: Text.ElideRight
    }
    // a line of text that wraps
    component Note: Label {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignLeft
        color: PhoneTheme.muted
        font.pixelSize: 13
        wrapMode: Text.Wrap
    }
    // a setting's name and its switch at the end edge, the name a target too (48 high or more). A name longer than its
    // room wraps to a second line, never cut ("Keep the screen on while connected" across), the switch at the end in
    // the middle of the two
    component SwitchRow: Item {
        id: switchRow
        property alias text: name.text
        property alias checked: toggle.checked
        property alias switchName: toggle.objectName
        property alias glowName: glow.objectName
        signal toggled(bool on)
        // the row lit for a moment: a sheet sent the finger here
        function flash() { glowMotion.restart() }
        Layout.fillWidth: true
        implicitHeight: switchLine.implicitHeight
        Rectangle {
            id: glow
            anchors.fill: parent
            anchors.margins: -5
            radius: 8
            color: PhoneTheme.accentSoft
            border.color: PhoneTheme.accent
            opacity: 0
            SequentialAnimation {
                id: glowMotion
                NumberAnimation { target: glow; property: "opacity"; to: 1; duration: PhoneSession.motion ? 250 : 0 }
                PauseAnimation { duration: 1600 }
                NumberAnimation { target: glow; property: "opacity"; to: 0; duration: PhoneSession.motion ? 700 : 0 }
            }
        }
        RowLayout {
            id: switchLine
            anchors.fill: parent
            spacing: 8
            Label {
                id: name
                objectName: "switchRowName"
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(48, implicitHeight)
                topPadding: 6
                bottomPadding: 6
                horizontalAlignment: Text.AlignLeft
                verticalAlignment: Text.AlignVCenter
                color: PhoneTheme.text
                font.pixelSize: 16
                wrapMode: Text.Wrap
                TapHandler {
                    onTapped: {
                        toggle.toggle()
                        switchRow.toggled(toggle.checked)
                    }
                }
            }
            Switch {
                id: toggle
                Layout.rightMargin: -6
                Accessible.name: name.text
                onToggled: switchRow.toggled(checked)
                // off, in the app's grey (Material's is a pink one in the light theme)
                Binding {
                    target: toggle.indicator
                    property: "color"
                    when: !toggle.checked
                    value: PhoneTheme.surface2
                }
            }
        }
    }
    // a list of choices: its text a plain label in place of Material's text field (in Arabic that one's text ran over
    // the box's right edge), an item of its popup read in the app's direction (the popup is not a child of the drawer's
    // items, and in Arabic Material's items sat at its left edge), the one chosen in the accent
    component ChoiceBox: ComboBox {
        id: choiceBox
        property string textName: ""
        implicitHeight: 48
        delegate: MenuItem {
            required property int index
            required property var model
            objectName: "choiceItem"
            width: ListView.view ? ListView.view.width : implicitWidth
            text: choiceBox.textRole.length > 0 ? model[choiceBox.textRole] : String(model.modelData)
            highlighted: choiceBox.highlightedIndex === index
            Material.foreground: choiceBox.currentIndex === index ? PhoneTheme.accent : PhoneTheme.text
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        }
        contentItem: Label {
            objectName: choiceBox.textName
            leftPadding: 12
            rightPadding: 12
            horizontalAlignment: Text.AlignLeft
            text: choiceBox.displayText
            color: PhoneTheme.text
            font.pixelSize: 15
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }
    // the second kind of action, under a primary one: an outline, the accent's text
    component OutlinedButton: Button {
        id: outlined
        Layout.fillWidth: true
        flat: true
        Material.foreground: PhoneTheme.accent
        background: Rectangle {
            implicitHeight: 40
            y: (parent.height - height) / 2
            height: 40
            radius: 8
            color: outlined.down ? PhoneTheme.surface2 : "transparent"
            border.color: PhoneTheme.control
        }
    }

    Item {
        anchors.fill: parent
        // a popup is not a child of the window's items: it mirrors by its own
        LayoutMirroring.enabled: page.rtl
        LayoutMirroring.childrenInherit: true

        Rectangle {
            id: bar
            anchors.left: parent.left
            anchors.right: parent.right
            height: page.low ? 48 : 56
            color: PhoneTheme.surface
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: PhoneTheme.border
            }
            Label {
                objectName: page.prefix + "Title"
                anchors.left: parent.left
                anchors.right: cross.left
                anchors.leftMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignLeft
                text: page.title
                color: PhoneTheme.text
                font.pixelSize: 20
                font.weight: Font.Medium
                elide: Text.ElideRight
            }
            ToolButton {
                id: cross
                objectName: page.prefix + "Close"
                anchors.right: parent.right
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                width: 48
                height: 48
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Close")
                onClicked: page.close()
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

        Flickable {
            id: flick
            objectName: page.prefix + "Flick"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: bar.bottom
            anchors.bottom: parent.bottom
            // the keyboard's part of the drawer stays empty
            anchors.bottomMargin: page.keyboardLift
            contentWidth: width
            contentHeight: columns.height + (page.low ? 24 : 40)
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollIndicator.vertical: ScrollIndicator {}

            GridLayout {
                id: columns
                readonly property int count: page.low && page.width >= 640 ? 2 : 1
                width: Math.min(flick.width - 32, count === 2 ? 960 : 560)
                x: (flick.width - width) / 2
                y: page.low ? 12 : 16
                columns: count
                columnSpacing: 20
                rowSpacing: 20
                readonly property real part: count === 2 ? (width - columnSpacing) / 2 : width
                ColumnLayout {
                    id: startBox
                    Layout.preferredWidth: columns.part
                    Layout.maximumWidth: columns.part
                    Layout.alignment: Qt.AlignTop
                    spacing: 20
                }
                ColumnLayout {
                    id: endBox
                    Layout.preferredWidth: columns.part
                    Layout.maximumWidth: columns.part
                    Layout.alignment: Qt.AlignTop
                    spacing: 20
                }
            }
        }
    }
}
