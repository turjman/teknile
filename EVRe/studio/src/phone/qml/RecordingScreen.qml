// SPDX-License-Identifier: Apache-2.0
// A recording opened on the phone, a page over the whole window: its name and length and Share at the top, under them the Chart
// screen with the recording as its lines (ChartScreen's viewer, RecordingView): lanes, cursors, Measure, the Y range and the
// touch as on the live chart; "All" in place of Live and Hold shows the whole of it again. Lines opens the file's columns,
// a tick each, with a search. While the file is read a bar says how far it is; a file that cannot be read says why. The link
// goes on meanwhile.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

Popup {
    id: page
    property bool rtl: false
    readonly property RecordingView viewer: PhoneSession.viewer
    readonly property var screen: loader.item

    parent: Overlay.overlay
    x: 0
    y: 0
    width: parent ? parent.width : 412
    height: parent ? parent.height : 915
    padding: 0
    topInset: 0
    bottomInset: 0
    modal: true
    dim: false
    closePolicy: Popup.NoAutoClose
    onClosed: viewer.close()
    background: Rectangle { color: PhoneTheme.bg }

    // a back here: what is open in it first
    function back() {
        if (columns.visible) {
            columns.close()
            return
        }
        if (screen) {
            for (const popup of screen.popups) {
                if (popup.visible) {
                    popup.close()
                    return
                }
            }
        }
        page.close()
    }

    contentItem: ColumnLayout {
        spacing: 0
        LayoutMirroring.enabled: page.rtl
        LayoutMirroring.childrenInherit: true
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 4
            Layout.rightMargin: 4
            spacing: 0
            component HeadButton: AbstractButton {
                id: headButton
                property alias kind: headIcon.kind
                property alias tone: headIcon.color
                implicitWidth: 48
                implicitHeight: 48
                focusPolicy: Qt.NoFocus
                background: Item {
                    PressTint {
                        anchors.margins: 4
                        radius: 8
                        pressed: headButton.pressed
                    }
                }
                contentItem: Item {
                    PhoneIcon {
                        id: headIcon
                        anchors.centerIn: parent
                        size: 22
                        color: PhoneTheme.text
                    }
                }
            }
            HeadButton {
                objectName: "recordingBack"
                kind: "back"
                rotation: page.rtl ? 180 : 0
                Accessible.name: qsTr("Back")
                onClicked: page.close()
            }
            // the length close under the name, the two in the bar's middle
            ColumnLayout {
                Layout.fillWidth: true
                Layout.topMargin: page.height < 500 ? 4 : 8
                Layout.bottomMargin: Layout.topMargin
                Layout.alignment: Qt.AlignVCenter
                spacing: 0
                Label {
                    objectName: "recordingTitle"
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    text: page.viewer.name
                    color: PhoneTheme.text
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    elide: Text.ElideMiddle
                }
                Label {
                    objectName: "recordingLength"
                    Layout.fillWidth: true
                    visible: text.length > 0
                    horizontalAlignment: Text.AlignLeft
                    text: page.viewer.detail
                    color: PhoneTheme.muted
                    font.pixelSize: 13
                    elide: Text.ElideRight
                }
            }
            HeadButton {
                objectName: "recordingViewShare"
                visible: PhoneSession.canShare
                kind: "share"
                tone: PhoneTheme.accent
                Accessible.name: qsTr("Share")
                onClicked: PhoneSession.shareRecording(page.viewer.path)
            }
        }
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            // made with the page: a second Chart screen costs nothing while no recording is open
            Loader {
                id: loader
                objectName: "recordingLoader"
                anchors.fill: parent
                active: page.visible
                sourceComponent: ChartScreen {
                    viewer: page.viewer
                    onColumnsAsked: columns.open()
                }
            }
            // over the empty chart, while the file is read or when it could not be
            Rectangle {
                anchors.fill: parent
                visible: !page.viewer.ready
                color: PhoneTheme.bg
                ColumnLayout {
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 48, 360)
                    spacing: 12
                    Label {
                        objectName: "recordingState"
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: page.viewer.error.length > 0 ? qsTr("Not opened: %1").arg(page.viewer.error) : qsTr("Reading the recording…")
                        color: page.viewer.error.length > 0 ? PhoneTheme.bad : PhoneTheme.text
                        font.pixelSize: 15
                    }
                    ProgressBar {
                        objectName: "recordingProgress"
                        Layout.fillWidth: true
                        visible: page.viewer.loading
                        value: page.viewer.progress
                    }
                }
            }
        }
    }

    // the file's columns, a tick each
    Drawer {
        id: columns
        objectName: "columnsSheet"
        edge: Qt.BottomEdge
        interactive: opened
        width: page.width
        height: Math.min(page.height - 24, Math.max(page.height * 0.65, 260))
        onClosed: columnSearch.text = ""
        enter: Transition {
            NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
        }
        exit: Transition {
            NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
        }
        Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.5) }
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
        property bool full: false
        onAboutToShow: full = false
        ColumnLayout {
            anchors.fill: parent
            anchors.topMargin: 24
            spacing: 6
            LayoutMirroring.enabled: page.rtl
            LayoutMirroring.childrenInherit: true
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                horizontalAlignment: Text.AlignLeft
                text: columns.full ? qsTr("At most %1 lines: take one off first").arg(8) : qsTr("Lines on the chart")
                color: columns.full ? PhoneTheme.warn : PhoneTheme.text
                font.pixelSize: 17
                font.bold: true
                wrapMode: Text.Wrap
            }
            TextField {
                id: columnSearch
                objectName: "columnSearch"
                Layout.fillWidth: true
                Layout.leftMargin: 12
                Layout.rightMargin: 12
                implicitHeight: 48
                topPadding: 8
                bottomPadding: 8
                // not Material's placeholder, which floats over the frame: a name for a screen reader, a hint while it is empty
                Accessible.name: qsTr("Search: name, unit")
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                onTextChanged: page.viewer.search = text
                Label {
                    anchors.fill: parent
                    leftPadding: 16
                    rightPadding: 16
                    verticalAlignment: Text.AlignVCenter
                    horizontalAlignment: Text.AlignLeft
                    visible: columnSearch.length === 0 && columnSearch.preeditText.length === 0
                    text: qsTr("Search: name, unit")
                    color: PhoneTheme.muted
                    font.pixelSize: 15
                    elide: Text.ElideRight
                }
            }
            ListView {
                id: columnList
                objectName: "columnList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: page.viewer
                ScrollBar.vertical: SlimScrollBar { of: columnList }
                delegate: AbstractButton {
                    id: columnRow
                    required property int column
                    required property string name
                    required property string unit
                    required property bool plotted
                    required property int series
                    objectName: "columnRow"
                    readonly property color colour: series >= 0 ? PhoneTheme.series[series % PhoneTheme.series.length] : PhoneTheme.accent
                    width: ListView.view.width
                    height: 48
                    leftPadding: 16
                    rightPadding: 16
                    focusPolicy: Qt.NoFocus
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: name
                    Accessible.checked: plotted
                    onClicked: columns.full = !page.viewer.setPlotted(column, !plotted)
                    background: Item {
                        PressTint { pressed: columnRow.down }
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
                            implicitWidth: 22
                            implicitHeight: 22
                            radius: 6
                            color: columnRow.plotted ? columnRow.colour : "transparent"
                            border.width: 2
                            border.color: columnRow.plotted ? columnRow.colour : PhoneTheme.control
                            PhoneIcon {
                                anchors.centerIn: parent
                                visible: columnRow.plotted
                                kind: "check"
                                size: 16
                                color: PhoneTheme.surface
                            }
                        }
                        Text {
                            objectName: "columnName"
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            text: columnRow.name
                            color: PhoneTheme.text
                            font.pixelSize: 15
                            font.weight: Font.Medium
                            elide: Text.ElideMiddle
                        }
                        Text {
                            text: columnRow.unit
                            color: PhoneTheme.muted
                            font.pixelSize: 14
                        }
                    }
                }
                Label {
                    anchors.centerIn: parent
                    visible: columnList.count === 0
                    text: qsTr("No match")
                    color: PhoneTheme.muted
                    font.pixelSize: 15
                }
            }
        }
    }
}
