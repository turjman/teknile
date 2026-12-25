// SPDX-License-Identifier: Apache-2.0
// A pinned register's tile over the Registers screen's list (PinList's roles, a row's own): its name, in its line's
// colour while it is on the chart; its value large with its unit, an enum by its name, shrunk to fit rather than cut;
// its last values as a line across its foot (TrendLine; none for a value that holds still). Greyed when the value is not
// refreshed, red with "not available" when the device refuses it. A tap opens the register's sheet, a long press unpins
// it (the sheet has Unpin too). 104 high upright; across (compact) 76.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import EVRe.Phone

Item {
    id: tile
    required property string name
    required property string value
    required property string unit
    required property string named
    required property bool plotted
    required property int series
    required property string error
    required property bool stale
    required property int source
    property var seriesColours: []
    property bool compact: false
    // in the list's view
    property bool inView: true

    signal opened(int source)
    signal held(int source)

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool failed: error.length > 0
    readonly property color lineColour: plotted && series >= 0 && seriesColours.length > 0
                                        ? seriesColours[series % seriesColours.length] : PhoneTheme.muted

    objectName: "pin_" + name
    implicitHeight: compact ? 76 : 104

    Rectangle {
        id: face
        objectName: "pinFace"
        anchors.fill: parent
        radius: 10
        color: PhoneTheme.surface
        border.color: tile.failed ? PhoneTheme.bad : PhoneTheme.border
        PressTint {
            pressed: tap.pressed
        }
        Label {
            id: nameText
            objectName: "pinName"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            y: tile.compact ? 7 : 10
            horizontalAlignment: Text.AlignLeft
            text: tile.name
            // darker on the light theme: the lines' colours are for lines, too light there for small letters
            color: !tile.plotted ? PhoneTheme.muted : PhoneTheme.dark ? tile.lineColour : Qt.darker(tile.lineColour, 1.4)
            font.pixelSize: 13
            font.weight: Font.DemiBold
            elide: Text.ElideMiddle
        }
        // the value and its unit, left to right in every language, at the start edge
        Item {
            id: valueRow
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            readonly property real room: tile.width - 24
            readonly property real unitRoom: unitText.text.length > 0 ? 4 + unitText.implicitWidth : 0
            x: tile.rtl ? 12 + room - valueText.contentWidth - unitRoom : 12
            y: nameText.y + nameText.height + (tile.compact ? 0 : 2)
            width: room
            height: tile.compact ? 28 : 34
            Label {
                id: valueText
                objectName: "pinValue"
                width: valueRow.room - valueRow.unitRoom
                height: parent.height
                horizontalAlignment: Text.AlignLeft
                verticalAlignment: Text.AlignVCenter
                text: tile.named.length > 0 ? tile.named : tile.value
                color: tile.failed ? PhoneTheme.bad : tile.stale ? PhoneTheme.muted : PhoneTheme.text
                font.pixelSize: tile.compact ? 21 : 26
                font.weight: Font.DemiBold
                font.features: { "tnum": 1 }
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 13
                // a number's exponent stays: "-1.23…" of -1.23e+30 read as another number
                elide: tile.named.length === 0 && /e[+-]\d+$/.test(tile.value) ? Text.ElideMiddle : Text.ElideRight
            }
            Label {
                id: unitText
                objectName: "pinUnit"
                x: valueText.contentWidth + 4
                anchors.baseline: valueText.baseline
                text: tile.named.length > 0 ? "(" + tile.value + ")" : tile.unit
                color: PhoneTheme.muted
                font.pixelSize: 14
            }
        }
        TrendLine {
            objectName: "pinTrend"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            anchors.bottomMargin: tile.compact ? 7 : 10
            height: tile.compact ? 14 : 26
            registers: PhoneSession.registerList
            source: tile.source
            active: tile.inView
            color: PhoneTheme.unitTones[PhoneTheme.unitFamily(tile.unit)]
            opacity: tile.stale ? 0.5 : 1
            visible: varies && !tile.failed
        }
    }

    Accessible.role: Accessible.Button
    Accessible.name: tile.name + " " + valueText.text + (unitText.text.length > 0 ? " " + unitText.text : "")
                     + (tile.plotted ? ", " + qsTr("on the chart") : "")
    Accessible.onPressAction: tile.opened(tile.source)

    TapHandler {
        id: tap
        onTapped: tile.opened(tile.source)
        onLongPressed: tile.held(tile.source)
    }
}
