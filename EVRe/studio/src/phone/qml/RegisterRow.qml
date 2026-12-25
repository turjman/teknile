// SPDX-License-Identifier: Apache-2.0
// One register on the Registers screen, a row 48 high: its name at the start edge, a small live trend of its last values
// (TrendLine; a plain number that moves), its value and unit together at the end edge in tabular digits. An enum shows
// the value's name with the number after it, muted ("blink (2)"). A second, smaller line under the name only when there
// is more to say: "not refreshed", the decoded text (the bit fields, a special value's name) or the error. While the
// register is on the chart, a bar at the row's start in its line's colour; the trend has its unit's. A thin line under each
// row; the screen's sections give the groups. A tap opens the register's sheet (its value large, its address, its
// trend with numbers, Plot, Pin, Copy and Write); a long press pins it over the list. Across (compact, the Registers screen in landscape) a row is one line
// 42 high: what the second line says goes between the name and the trend, so five rows and their groups' headers show at
// 760 x 384.
// A changed value glows as on the desktop: the row tinted toward the accent and a bar at its very edge, fading over
// GLOW_MS (RegisterModel), with an arrow up or down for a plain number before the value. A value not refreshed for a
// while is greyed and the second line says so; a register the device refused, or a read that failed, shows its value
// and its error in red with a red bar at its edge. A press tints the row's own rectangle at once and fades on
// the release (PressTint): no ripple's circle (an unclipped one grew over the rows around a long press).
// The value and its unit run left to right in Arabic too (10.5): the row mirrors (the name at the right, the value at
// the left). The map's names (Latin) are aligned to the start edge by hand: a text left to its own letters would sit at
// the left. The trend runs left to right in both, as time does on the chart.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

Item {
    id: row
    required property string name
    required property string value
    required property string unit
    required property string decoded
    required property real glow
    required property int direction
    required property bool plotted
    required property string error
    required property bool stale
    // ... and the row says so: not while the link is down (the header does), so no row changes its lines then
    required property bool staleTold
    required property int source
    required property string group
    required property int series
    required property string named
    // the chart's line colours (PhoneTheme.series), one list for all the rows
    property var seriesColours: []
    // in the list's view: only then is its trend made again with each value
    property bool inView: true
    // one line, 42 high (across)
    property bool compact: false
    // its group folded on the Registers screen: no height, not drawn; foldMotion: the fold a tap's, its height moves
    property bool folded: false
    property bool foldMotion: false

    signal opened(int source)
    // a long press: the screen pins the register, or unpins it
    signal held(int source)

    objectName: "row_" + name
    implicitHeight: compact ? 42 : 48
    height: implicitHeight
    visible: height > 0
    clip: height < implicitHeight
    // folded: no height, its content faded. A tap's fold in two steps, so no row is ever seen cut through its letters
    // (the owner's phone: every row of the group shrinking at once showed thin slices of each): folding, the rows fade
    // out and then their room closes; opening, their room opens and then they fade in. A transition per way (a
    // Behavior's durations bound to `folded` were read before it changed, the steps the other way round)
    states: State {
        name: "folded"
        when: row.folded
        PropertyChanges { row.height: 0; panel.opacity: 0 }
    }
    transitions: [
        Transition {
            to: "folded"
            enabled: row.foldMotion
            SequentialAnimation {
                NumberAnimation { target: panel; property: "opacity"; duration: 110; easing.type: Easing.InOutQuad }
                NumberAnimation { target: row; property: "height"; duration: 180; easing.type: Easing.OutCubic }
            }
        },
        Transition {
            from: "folded"
            enabled: row.foldMotion
            SequentialAnimation {
                NumberAnimation { target: row; property: "height"; duration: 180; easing.type: Easing.OutCubic }
                NumberAnimation { target: panel; property: "opacity"; duration: 160; easing.type: Easing.InOutQuad }
            }
        }
    ]

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool failed: error.length > 0
    // an enum's name is the value itself: not said twice
    readonly property string more: named.length > 0 ? "" : decoded
    readonly property bool secondLine: failed || staleTold || more.length > 0
    readonly property color seriesColour: series >= 0 && seriesColours.length > 0
                                          ? seriesColours[series % seriesColours.length] : PhoneTheme.accent

    // the glow's colour at full strength: the desktop's tint (ValueDelegate::GLOW_TINT) and the accent
    readonly property real tintAlpha: 0.12
    readonly property color accent: PhoneTheme.accent

    // the glow from its strength now (1 just changed .. 0) to nothing, eased as RegisterModel::glowStrength fades:
    // (1 - k)^2 over GLOW_MS, so a row that comes into view mid-glow takes up the rest of it
    function startGlow() {
        fade.stop()
        if (row.glow <= 0) {
            tint.color = Qt.rgba(accent.r, accent.g, accent.b, 0)
            bar.opacity = 0
            return
        }
        const left = Math.sqrt(row.glow)
        tintFade.from = Qt.rgba(accent.r, accent.g, accent.b, row.tintAlpha * row.glow)
        tintFade.to = Qt.rgba(accent.r, accent.g, accent.b, 0)
        barFade.from = row.glow
        fade.duration = PhoneSession.registerList.glowMs * left
        fade.restart()
    }
    onGlowChanged: startGlow()
    Component.onCompleted: startGlow()
    ListView.onReused: startGlow()

    ParallelAnimation {
        id: fade
        property int duration: 1500
        ColorAnimation {
            id: tintFade
            target: tint
            property: "color"
            duration: fade.duration
            easing.type: Easing.OutQuad
        }
        NumberAnimation {
            id: barFade
            target: bar
            property: "opacity"
            to: 0
            duration: fade.duration
            easing.type: Easing.OutQuad
        }
    }

    // what the second line says: "not refreshed", the decoded text or the error. `suffix` names the inline copy's parts
    // apart from the second line's
    component SecondLine: RowLayout {
        property string suffix: ""
        spacing: 6
        Rectangle {
            objectName: "regStaleTag" + parent.suffix
            visible: row.staleTold
            implicitWidth: staleText.implicitWidth + 12
            implicitHeight: 18
            radius: 5
            color: PhoneTheme.warnSoft
            Label {
                id: staleText
                objectName: "regStale" + parent.parent.suffix
                anchors.centerIn: parent
                text: qsTr("not refreshed")
                color: PhoneTheme.warn
                font.pixelSize: 11
                font.weight: Font.Medium
            }
        }
        Label {
            objectName: "regDecoded" + parent.suffix
            horizontalAlignment: Text.AlignLeft
            Layout.fillWidth: true
            visible: !row.failed && text.length > 0
            text: row.more
            color: PhoneTheme.muted
            font.pixelSize: 12
            elide: Text.ElideRight
        }
        Label {
            objectName: "regError" + parent.suffix
            horizontalAlignment: Text.AlignLeft
            Layout.fillWidth: true
            visible: row.failed
            text: row.error
            color: PhoneTheme.bad
            font.pixelSize: 12
            elide: Text.ElideRight
        }
        // the tag alone: it keeps to the start edge
        Item {
            Layout.fillWidth: true
            visible: !row.failed && row.more.length === 0
        }
    }

    // its full height, from the row's top, whatever the row's: while a fold moves the row's height the row cuts it
    // (clip) and it fades, so the rows of a folding group slide under one another instead of squeezing their text
    // onto lines a few pixels apart (the owner's phone)
    Rectangle {
        id: panel
        objectName: "rowPanel"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: row.implicitHeight
        color: PhoneTheme.surface

        PressTint {
            pressed: tap.pressed
        }
        // on the chart: its line's colour, inside the edge the glow and an error have
        Rectangle {
            objectName: "rowSeriesBar"
            anchors.left: parent.left
            anchors.leftMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            width: 4
            height: parent.height - 18
            radius: 1.5
            visible: row.plotted
            color: row.seriesColour
        }
        Rectangle {
            id: tint
            objectName: "rowTint"
            anchors.fill: parent
            color: "transparent"
        }
        // the glow's bar, and an error's, at the start edge
        Rectangle {
            id: bar
            objectName: "rowGlowBar"
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.topMargin: 6
            anchors.bottomMargin: 6
            width: 3
            radius: 1.5
            color: PhoneTheme.accent
            opacity: 0
        }
        Rectangle {
            objectName: "rowErrorBar"
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.topMargin: 6
            anchors.bottomMargin: 6
            width: 3
            radius: 1.5
            visible: row.failed
            color: PhoneTheme.bad
        }
        // the thin line under the row
        Rectangle {
            objectName: "rowSeparator"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 20
            height: 1
            color: PhoneTheme.border
        }

        // the name, over the second line or in the row's middle; it gives way to the value, never to the trend (a
        // name that would reach it takes its room)
        Label {
            id: nameText
            objectName: "regName"
            anchors.left: parent.left
            anchors.leftMargin: 20
            readonly property bool over: row.secondLine && !row.compact
            readonly property real room: panel.width - 20 - 16 - valueBox.width - 8
            y: over ? 6 : (panel.height - height) / 2
            width: Math.min(implicitWidth, row.compact && row.secondLine ? room * 0.5 : room)
            horizontalAlignment: Text.AlignLeft
            text: row.name
            color: PhoneTheme.text
            font.pixelSize: 15
            font.weight: Font.Medium
            elide: Text.ElideMiddle // registers' names differ at their ends (..._1, ..._2)
        }
        // the second line, only when there is more to say: under the name upright, after it across
        SecondLine {
            objectName: "rowSecond"
            anchors.left: nameText.left
            anchors.right: trend.visible ? trend.left : valueBox.left
            anchors.rightMargin: 8
            y: 26
            height: 18
            visible: row.secondLine && !row.compact
        }
        SecondLine {
            objectName: "rowSecondInline"
            suffix: "Inline"
            anchors.left: nameText.right
            anchors.right: trend.visible ? trend.left : valueBox.left
            anchors.leftMargin: 10
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            visible: row.secondLine && row.compact
        }

        // the last values, in a column of their own; not when the name or the value needs the room
        TrendLine {
            id: trend
            objectName: "rowTrend"
            readonly property real slot: 108
            anchors.right: parent.right
            anchors.rightMargin: 16 + slot
            anchors.verticalCenter: parent.verticalCenter
            width: 64
            height: 24
            registers: PhoneSession.registerList
            source: row.source
            active: row.inView && !row.folded
            // its unit's colour, on the chart too: the bar at the row's start alone has the line's colour there (a current in
            // the chart's first blue looked like the voltage over it)
            color: PhoneTheme.unitTones[PhoneTheme.unitFamily(row.unit)]
            opacity: row.stale ? 0.5 : 1
            visible: varies && !row.failed && valueBox.width <= slot - 4
                     && 20 + nameText.implicitWidth + 8 <= panel.width - 16 - slot - width
        }

        // the value and its unit, left to right in every language, ending at the row's end edge: the arrow, the value,
        // the unit (an enum: its number)
        Item {
            id: valueBox
            objectName: "valueBox"
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            x: row.rtl ? 4 : panel.width - 16 - width
            width: valueText.x + valueText.width + (unitText.text.length > 0 ? 4 + unitText.implicitWidth : 0)
            height: valueText.implicitHeight
            anchors.verticalCenter: parent.verticalCenter

            // the glowing change's way: a triangle up or down (a square turned, half of it shown), before the number
            Item {
                id: arrow
                objectName: "glowArrow"
                x: 0
                anchors.verticalCenter: valueText.verticalCenter
                width: 10
                height: 6
                clip: true
                visible: row.direction !== 0
                opacity: bar.opacity
                rotation: row.direction < 0 ? 180 : 0
                Rectangle {
                    width: 7
                    height: 7
                    x: 1.5
                    y: 2.5
                    rotation: 45
                    color: PhoneTheme.accent
                }
            }
            Label {
                id: valueText
                objectName: "regValue"
                x: 12
                width: Math.min(implicitWidth, panel.width * 0.55)
                horizontalAlignment: Text.AlignLeft
                text: row.named.length > 0 ? row.named : row.value
                color: row.failed ? PhoneTheme.bad : row.stale ? PhoneTheme.muted : PhoneTheme.text
                font.pixelSize: 16
                font.weight: Font.DemiBold
                // tabular digits: a value that moves keeps its width, digit under digit
                font.features: { "tnum": 1 }
                // a number's exponent stays: "-1.23…" of -1.23e+30 read as another number
                elide: row.named.length === 0 && /e[+-]\d+$/.test(row.value) ? Text.ElideMiddle : Text.ElideRight
            }
            Label {
                id: unitText
                objectName: "regUnit"
                x: valueText.x + valueText.width + 4
                anchors.baseline: valueText.baseline
                horizontalAlignment: Text.AlignLeft
                text: row.named.length > 0 ? "(" + row.value + ")" : row.unit
                color: PhoneTheme.muted
                font.pixelSize: 13
            }
        }
    }

    Accessible.role: Accessible.Button
    Accessible.name: row.name + " " + valueText.text + (unitText.text.length > 0 ? " " + unitText.text : "")
                     + (row.plotted ? ", " + qsTr("on the chart") : "")
    Accessible.onPressAction: row.opened(row.source)

    TapHandler {
        id: tap
        onTapped: row.opened(row.source)
        onLongPressed: row.held(row.source)
    }
}
