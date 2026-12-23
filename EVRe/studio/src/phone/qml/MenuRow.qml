// SPDX-License-Identifier: Apache-2.0
// A row of the phone's menus (PhoneMenu; STUDIO.md 25.6): its icon, its words, at its other end what it is set to
// (`value`: "Auto") and, for one that opens a sheet, a chevron. A thin line over it parts it from the row above (the
// owner: small separate lines between the rows); none over a menu's first row (`first`). `danger`: one that takes
// something away, in red. A tile (`tile`): one of a few choices side by side, its words alone in a rounded square, the
// one chosen in the accent on its soft tone. Its press is a flat tint in the row's own shape.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

MenuItem {
    id: row
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    property string kind: ""
    property string value: ""
    property bool opens: false
    property bool danger: false
    property bool first: false
    property bool tile: false
    // the menu's corners, for the press of its first and its last row
    property real topCorner: 0
    property real footCorner: 0
    readonly property color tone: !enabled ? PhoneTheme.muted : danger ? PhoneTheme.bad : PhoneTheme.text

    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true
    padding: 0
    leftPadding: tile ? 4 : 16
    rightPadding: tile ? 4 : 16
    implicitHeight: tile ? 48 : 50
    implicitWidth: leftPadding + rightPadding + words.implicitWidth
    Accessible.name: value.length > 0 ? text + ": " + value : text
    // no box of Material's for a choice: a tile shows it by its colour
    indicator: null
    arrow: null

    background: Rectangle {
        objectName: "menuRowFace"
        radius: row.tile ? 8 : 0
        color: row.tile && row.checked ? PhoneTheme.accentSoft : "transparent"
        border.width: row.tile ? 1 : 0
        border.color: row.checked ? PhoneTheme.accent : PhoneTheme.border
        PressTint {
            radius: row.tile ? 8 : 0
            topLeftRadius: row.tile ? 8 : row.topCorner
            topRightRadius: row.tile ? 8 : row.topCorner
            bottomLeftRadius: row.tile ? 8 : row.footCorner
            bottomRightRadius: row.tile ? 8 : row.footCorner
            pressed: row.down
        }
        MenuLine { visible: !row.first && !row.tile }
    }
    contentItem: RowLayout {
        id: words
        spacing: 14
        PhoneIcon {
            objectName: "menuRowIcon"
            visible: row.kind.length > 0
            kind: row.kind
            size: 22
            color: row.danger && row.enabled ? PhoneTheme.bad : PhoneTheme.muted
        }
        Text {
            objectName: "menuRowText"
            Layout.fillWidth: true
            horizontalAlignment: row.tile ? Text.AlignHCenter : Text.AlignLeft
            text: row.text
            color: row.tile && row.checked ? PhoneTheme.accent : row.tone
            font.pixelSize: 16
            font.weight: row.tile && row.checked ? Font.Medium : Font.Normal
            elide: Text.ElideRight
        }
        Text {
            objectName: "menuRowValue"
            visible: row.value.length > 0
            text: row.value
            color: PhoneTheme.muted
            font.pixelSize: 15
        }
        PhoneIcon {
            visible: row.opens
            Layout.leftMargin: -6
            kind: row.rtl ? "back" : "next"
            size: 16
            color: PhoneTheme.muted
        }
    }
}
