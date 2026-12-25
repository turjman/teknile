// SPDX-License-Identifier: Apache-2.0
// "Lines on the chart": the registers that can be drawn, chosen without leaving the Chart (its Lines button, or the empty
// Chart's; before, each line took the Registers screen, the register's sheet, Plot, and the way back). A sheet from the
// foot, the chart in sight over it upright: a search as the Registers' (its own: that screen's stays as it is), the
// registers in their groups with their values now, each with a tick in its line's colour; a tap puts the line on the chart or
// takes it off, the sheet stays for the next. The protocol's own registers come last (PhoneSession.plotList). The limit of
// lines refuses as Plot in a register's sheet does, its words at the sheet's foot. The fast lines have a sheet of their own.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

Drawer {
    id: sheet
    property bool rtl: false
    // what the soft keyboard covers of the window (Main.qml)
    property real keyboardLift: 0
    readonly property var registers: PhoneSession.plotList
    // why the last tap did nothing
    property string said: ""
    signal mathAsked()

    edge: Qt.BottomEdge
    interactive: opened
    // Material keeps 16 dp at a sheet's top
    topPadding: 0
    bottomPadding: 0
    readonly property real room: parent ? parent.height - 24 : 600
    // about two thirds of an upright window, the same whatever the search finds; across all there is
    height: Math.min(room, Math.max(420, (room + 24) * 0.68) + keyboardLift)
    enter: Transition {
        NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
    }
    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.5)
    }
    background: SheetFace {}

    onAboutToShow: {
        said = ""
        searchField.text = ""
        list.positionViewAtBeginning()
    }
    function toggle(source, on) {
        said = "" // before: a refusal says why at once (onNotice)
        PhoneSession.setPlot(source, on)
    }
    Connections {
        target: PhoneSession
        enabled: sheet.visible
        function onNotice(text) { sheet.said = text }
    }

    ColumnLayout {
        anchors.fill: parent
        // under the drag handle
        anchors.topMargin: 20
        anchors.bottomMargin: sheet.keyboardLift
        spacing: 0
        // a popup is not a child of the window's items: it mirrors by its own
        LayoutMirroring.enabled: sheet.rtl
        LayoutMirroring.childrenInherit: true

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 4
            spacing: 8
            Label {
                objectName: "plotSheetTitle"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                text: qsTr("Lines on the chart")
                color: PhoneTheme.text
                font.pixelSize: 17
                font.bold: true
                elide: Text.ElideRight
            }
            // a line made from a formula
            Button {
                objectName: "plotSheetMath"
                Material.roundedScale: Material.SmallScale
                flat: true
                focusPolicy: Qt.NoFocus
                Material.foreground: PhoneTheme.accent
                text: qsTr("ƒ Math")
                Accessible.name: qsTr("Math lines")
                onClicked: sheet.mathAsked()
            }
            ToolButton {
                id: cross
                objectName: "plotSheetClose"
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
                focusPolicy: Qt.NoFocus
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

        // the search, as the Registers screen's
        Rectangle {
            objectName: "plotSearchBox"
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.bottomMargin: 6
            implicitHeight: 48
            radius: 8
            color: PhoneTheme.surface2
            border.color: searchField.activeFocus ? PhoneTheme.accent : PhoneTheme.border
            border.width: searchField.activeFocus ? 2 : 1
            PhoneIcon {
                anchors.left: parent.left
                anchors.leftMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                kind: "search"
                size: 22
                color: PhoneTheme.muted
            }
            TextInput {
                id: searchField
                objectName: "plotSearch"
                anchors.left: parent.left
                anchors.right: clearButton.visible ? clearButton.left : parent.right
                anchors.leftMargin: 48
                anchors.rightMargin: clearButton.visible ? 0 : 16
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignLeft
                color: PhoneTheme.text
                selectionColor: PhoneTheme.accentFill
                selectedTextColor: "white"
                font.pixelSize: 16
                clip: true
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                onTextChanged: sheet.registers.search = text
                Accessible.role: Accessible.EditableText
                Accessible.name: placeholder.text
            }
            // the whole box takes the finger, not only the text's line
            TapHandler {
                onTapped: searchField.forceActiveFocus()
            }
            Label {
                id: placeholder
                objectName: "plotSearchPlaceholder"
                anchors.left: searchField.left
                anchors.right: searchField.right
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignLeft
                visible: searchField.text.length === 0
                text: qsTr("Search: name, unit, address")
                color: PhoneTheme.muted
                font.pixelSize: 16
                elide: Text.ElideRight
            }
            ToolButton {
                id: clearButton
                objectName: "plotSearchClear"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 48
                height: 48
                visible: searchField.text.length > 0
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Clear")
                onClicked: searchField.text = ""
                background: Item {
                    PressTint {
                        anchors.margins: 4
                        radius: 8
                        pressed: clearButton.down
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

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            ListView {
                id: list
                objectName: "plotSheetList"
                anchors.fill: parent
                clip: true
                // none while the sheet is closed: nothing to keep up with
                model: sheet.visible ? sheet.registers : null
                reuseItems: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: SlimScrollBar { of: list }

                section.property: "group"
                section.criteria: ViewSection.FullString
                section.delegate: Rectangle {
                    required property string section
                    objectName: "plotGroupHead"
                    width: ListView.view.width
                    height: section.length > 0 ? 34 : 4
                    color: PhoneTheme.bg
                    Label {
                        objectName: "plotGroup"
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignLeft
                        text: parent.section
                        color: PhoneTheme.muted
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                }

                delegate: AbstractButton {
                    id: row
                    required property int index
                    required property int source
                    required property string name
                    required property string value
                    required property string named
                    required property string unit
                    required property bool plotted
                    required property bool stale
                    required property int series
                    objectName: "plotRow"
                    readonly property color colour: series >= 0 ? PhoneTheme.series[series % PhoneTheme.series.length] : PhoneTheme.accent
                    width: ListView.view.width
                    height: 48
                    leftPadding: 16
                    rightPadding: 16
                    focusPolicy: Qt.NoFocus
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: row.name
                    Accessible.checked: row.plotted
                    onClicked: sheet.toggle(row.source, !row.plotted)
                    background: Item {
                        PressTint { pressed: row.down }
                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.leftMargin: 52
                            height: 1
                            color: PhoneTheme.border
                        }
                    }
                    contentItem: RowLayout {
                        spacing: 14
                        Rectangle {
                            objectName: "plotTick"
                            implicitWidth: 22
                            implicitHeight: 22
                            radius: 6
                            color: row.plotted ? row.colour : "transparent"
                            border.width: 2
                            border.color: row.plotted ? row.colour : PhoneTheme.control
                            PhoneIcon {
                                anchors.centerIn: parent
                                visible: row.plotted
                                kind: "check"
                                size: 16
                                color: PhoneTheme.surface
                            }
                        }
                        Text {
                            objectName: "plotRowName"
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            text: row.name
                            color: PhoneTheme.text
                            font.pixelSize: 15
                            font.weight: Font.Medium
                            elide: Text.ElideMiddle // registers' names differ at their ends
                        }
                        // the value and its unit, left to right in every language
                        Row {
                            spacing: 4
                            LayoutMirroring.enabled: false
                            LayoutMirroring.childrenInherit: true
                            Text {
                                id: valueText
                                objectName: "plotRowValue"
                                width: Math.min(implicitWidth, row.width * 0.4)
                                text: row.named.length > 0 ? row.named : row.value
                                color: row.stale ? PhoneTheme.muted : PhoneTheme.text
                                font.pixelSize: 15
                                font.weight: Font.DemiBold
                                font.features: { "tnum": 1 }
                                elide: Text.ElideRight
                            }
                            Text {
                                objectName: "plotRowUnit"
                                anchors.baseline: valueText.baseline
                                visible: text.length > 0
                                text: row.named.length > 0 ? "" : row.unit
                                color: PhoneTheme.muted
                                font.pixelSize: 13
                            }
                        }
                    }
                }
            }

            // a search with no match, or no map
            EmptyState {
                prefix: "plotSheetEmpty"
                anchors.centerIn: parent
                width: Math.min(parent.width - 48, 320)
                visible: sheet.visible && sheet.registers.count === 0
                icon: "search"
                iconSize: list.height >= 240 ? 48 : 28
                title: searchField.text.length > 0 ? qsTr("No match") : qsTr("No registers")
                text: searchField.text.length > 0 ? qsTr("No register matches \"%1\".").arg(searchField.text)
                                                  : qsTr("Choose a map in the Connect drawer.")
                action: searchField.text.length > 0 ? qsTr("Clear the search") : ""
                onActed: searchField.text = ""
            }
        }

        // the limit of lines: what Plot says. At the foot: no row moves under the finger
        Rectangle {
            objectName: "plotSaid"
            Layout.fillWidth: true
            visible: sheet.said.length > 0
            implicitHeight: saidText.implicitHeight + 20
            color: PhoneTheme.warnSoft
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: PhoneTheme.warn
            }
            Label {
                id: saidText
                objectName: "plotSaidText"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignLeft
                text: PhoneTheme.breakable(sheet.said)
                color: PhoneTheme.text
                font.pixelSize: 14
                wrapMode: Text.Wrap
            }
        }
    }
}
