// SPDX-License-Identifier: Apache-2.0
// The Chart screen (STUDIO.md 25.6): the plotted lines over time, drawn by the GPU from nodes of the chart's own
// (ChartItem, chart_item.h), the time and value labels as Text beside it. From top to foot:
//   the bar      Live and Hold, the window (its length, its menu 10 s, 1 min, 5 min), then the icon buttons: Lanes, Cursors,
//                Measure and more (the Y range, Clear, Fast lines when the map has streams). Across, where the screen is the
//                whole window (fullScreen: Main.qml hides its rail), also the button that brings the tabs back (four corners,
//                a dot in the link's colour), the turn button and Record; upright the turn button is over the plot's top
//                end, and the header has Record.
//   the plot     Lanes on (PhoneSession.chartLanes, the start's choice): a lane per unit, each its header line (LaneHeader:
//                its lines' names and values, a tap opens a line's menu), its plot and its own Y range; more lanes than fit
//                scroll by a drag up or down and rest at a lane's top, a slim bar at the end while there are more. Lanes
//                off: one plot under the legend's row of chips (a tap hides or shows the line, the chevron opens its menu),
//                whole chips only, "+N" for the rest, which opens the Lines sheet. Nothing is written over the curves.
//   Measure      a strip under the plot (MeasureStrip), open with its button and with the cursors.
// A pinch zooms the time, a drag looks back (and holds), a double tap goes live again; upright a line says so until a
// finger has done one. The cursors: their button puts A and B where the lines have samples in view (a quarter and three
// quarters of that span) and holds the view; a line in every lane's plot and a lettered tag in the time axis' row, by
// which it is dragged (48 dp to the touch), so a tag never covers a curve or a value; two close tags stand side by side.
// The Lines button at the end of the first lane's header line (or the legend's row; before the turn button upright) opens the
// sheet of the registers that can be drawn, a tick each (PlotSheet).
// The turn button asks Android for landscape and gives it back (PhoneSession.chartTurned, Main.qml).
// Time runs left to right in Arabic too: the plot, its labels and the lines' names are never mirrored. The lines come from
// PhoneSession (the registers plotted on the Registers screen, the fast channels chosen here); with none, the plot says so,
// with a button to the same sheet. With demo (Main.qml's chartDemo) the chart's test feed draws 8 lines at 1,000 Hz (chart_demo.h).
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import EVRe.Phone

Item {
    id: screen
    property bool demo: false
    // a recording's chart (RecordingScreen.qml): its lines come from the file, not from the session
    property RecordingView viewer: null
    readonly property bool apart: demo || viewer !== null
    signal columnsAsked()
    readonly property alias chart: chart

    // what the soft keyboard covers of the window (Main.qml), for the sheet with a search
    property real keyboardLift: 0

    // the window choice's lengths, seconds, and their names (a unit stays as it is in every language)
    // (a recording's: the three longest it holds)
    readonly property var windows: viewer ? [1, 10, 60, 300, 3600].filter(s => s < viewer.seconds).slice(-3) : [10, 60, 300]
    readonly property var windowNames: windows.map(s => windowText(s))

    // a number for the Y range's button and fields: four significant digits, Western digits in every language
    function shortNumber(v) { return String(Number(v.toPrecision(4))) }

    // a cursor's handle is being dragged: the view stays where it is
    property bool cursorDragging: false

    // across: the rail hidden (Main.qml); the bars button at the controls' start asks for it back (or away again)
    property bool fullScreen: false
    signal barsAsked(bool shown)

    // the window's length as its button writes it: "10 s", "1 min", or a pinch's "27.3 s" (units in Latin)
    function windowText(seconds) {
        if (seconds >= 3600) return String(Number((seconds / 3600).toPrecision(3))) + " h"
        if (seconds >= 60) return String(Number((seconds / 60).toPrecision(3))) + " min"
        return String(Number(seconds.toPrecision(3))) + " s"
    }

    // across: the bar on one row with all of it, the measure strip's rows lower, no line saying what a finger does
    readonly property bool wide: width > height
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    // the legend's row over the one plot: the chips drawn 28 high in it (their touch 48, into the plot's top)
    readonly property real legendHeight: 34
    // what a back closes here, the topmost first (Main.qml): the Y sheet and a line's menu open over the Lines sheet
    readonly property var popups: [ySheet, chipMenu, windowMenu, moreMenu, fastMenu, mathSheet, plotSheet, linesSheet]

    // the Measure strip under the plot: its button's, or opened by the cursors (it goes with them then)
    property bool measureOpen: false
    property bool openedByCursors: false
    readonly property bool cursorsOn: chart.cursorsOn
    onCursorsOnChanged: {
        if (cursorsOn && !measureOpen) {
            measureOpen = true
            openedByCursors = true
        } else if (!cursorsOn && openedByCursors) {
            measureOpen = false
        }
    }
    onMeasureOpenChanged: openedByCursors = false

    // a lane's name, by its unit
    function laneName(unit) { return unit.length > 0 ? unit : qsTr("no unit") }
    // a Y range as its menus' item says it
    // the same as a menu's row shows it at its end, beside its name
    function rangeValue(automatic, lo, hi) {
        return automatic ? qsTr("Auto") : qsTr("%1 to %2").arg(shortNumber(lo)).arg(shortNumber(hi))
    }

    // across on a small phone (568 or 640 dp, less with the rail): the bar's buttons closer
    readonly property bool tight: wide && width < 600

    // a button of the bar: a face 40 high in a 48 dp target, a rounded square; chosen, in the accent on its soft tone. With
    // an icon alone it says what it does on a long press (a phone has no hover) and to a screen reader
    component BarButton: AbstractButton {
        id: barButton
        property string iconKind: ""
        property bool chosen: false
        property bool boxed: iconKind.length === 0
        property string tip: ""
        readonly property color tone: !enabled ? PhoneTheme.muted : chosen ? PhoneTheme.accent : PhoneTheme.text
        // 44 at the least; across there is room for 48 (a small phone's bar: 42)
        implicitWidth: iconKind.length > 0 ? (screen.tight ? 42 : screen.wide ? 48 : 44) : Math.max(48, barLabel.implicitWidth + 24)
        implicitHeight: 48
        opacity: enabled ? 1 : 0.5
        focusPolicy: Qt.NoFocus
        Accessible.name: tip.length > 0 ? tip : text
        ToolTip.visible: pressed && tip.length > 0
        ToolTip.delay: 500
        ToolTip.text: tip
        background: Item {
            Rectangle {
                objectName: "barFace"
                anchors.fill: parent
                anchors.margins: barButton.boxed ? 0 : 2
                anchors.topMargin: 4
                anchors.bottomMargin: 4
                radius: 8
                color: barButton.chosen ? PhoneTheme.accentSoft : barButton.boxed ? PhoneTheme.surface2 : "transparent"
                border.width: barButton.boxed ? 1 : 0
                border.color: barButton.chosen ? PhoneTheme.accent : PhoneTheme.border
                PressTint { pressed: barButton.pressed }
            }
        }
        contentItem: Item {
            PhoneIcon {
                objectName: "barIcon"
                visible: barButton.iconKind.length > 0
                anchors.centerIn: parent
                kind: barButton.iconKind
                color: barButton.tone
            }
            Label {
                id: barLabel
                objectName: "barLabel"
                visible: barButton.iconKind.length === 0
                anchors.centerIn: parent
                text: barButton.text
                color: barButton.tone
                font.pixelSize: 14
                font.weight: Font.Medium
            }
        }
    }

    // the turn button: Android asked for landscape, or let go of (Main.qml binds the orientation)
    function turn() { PhoneSession.chartTurned = !PhoneSession.chartTurned }
    readonly property string turnTip: PhoneSession.chartTurned ? qsTr("Turn the chart back: as the phone is held")
                                                               : qsTr("Turn the chart across")

    function showNotice(text) {
        noticeText.text = PhoneTheme.breakable(text)
        notice.opacity = 1
        noticeTimer.restart()
    }

    // the session feeds this chart (not the demo's: it has its own clock and lines)
    Component.onCompleted: {
        if (viewer) viewer.chart = chart
        else if (!demo) PhoneSession.chart = chart
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // the bar and, upright, the line saying what a finger does
        ColumnLayout {
            id: topRows
            objectName: "chartTop"
            Layout.fillWidth: true
            spacing: 0

            Rectangle {
                id: bar
                objectName: "chartControls"
                Layout.fillWidth: true
                implicitHeight: 49
                color: PhoneTheme.surface
                // the bar apart from the plot
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 1
                    color: PhoneTheme.border
                }
                // the view's buttons at the start, the tools at the end
                Row {
                    id: viewGroup
                    anchors.left: parent.left
                    anchors.leftMargin: 4
                    // upright at 384 dp, in Arabic with a pinch's long window ("4.83 min"), the tools keep their 44
                    spacing: screen.wide ? 4 : 2
                    // across: the tabs back, or away again (four corners in, or out); the link's state a dot on it
                    BarButton {
                        id: barsButton
                        objectName: "barsButton"
                        visible: screen.wide && !screen.viewer
                        iconKind: screen.fullScreen ? "shrink" : "expand"
                        tip: screen.fullScreen ? qsTr("Show the tabs and the link")
                                               : qsTr("Hide the tabs: the chart on the whole screen")
                        onClicked: screen.barsAsked(screen.fullScreen)
                        Rectangle {
                            objectName: "barsLinkDot"
                            visible: screen.fullScreen
                            x: parent.width / 2 + 7
                            y: parent.height / 2 - 13
                            width: 9
                            height: 9
                            radius: 2.25
                            border.width: 1.5
                            border.color: PhoneTheme.surface
                            color: PhoneSession.state === PhoneSession.Connected
                                   ? (PhoneSession.linkTroubled ? PhoneTheme.warn : PhoneTheme.good)
                                   : PhoneSession.state === PhoneSession.Closed ? PhoneTheme.bad
                                   : PhoneSession.state === PhoneSession.Off ? PhoneTheme.muted : PhoneTheme.warn
                        }
                    }
                    // Live / Hold: the view follows now, or stays where it is. They show what is chosen and are no
                    // toggles: a tap on the one chosen keeps it chosen
                    BarButton {
                        objectName: "allButton"
                        visible: screen.viewer !== null
                        text: qsTr("All")
                        tip: qsTr("The whole recording")
                        chosen: chart.allShown
                        onClicked: chart.showAll()
                    }
                    BarButton {
                        objectName: "liveButton"
                        visible: !screen.viewer
                        text: qsTr("Live")
                        chosen: chart.live
                        onClicked: chart.live = true
                    }
                    BarButton {
                        objectName: "holdButton"
                        visible: !screen.viewer
                        iconKind: "pause"
                        tip: qsTr("Hold")
                        chosen: !chart.live
                        onClicked: chart.live = false
                    }
                    // the window: its length now (a pinch's too), its menu the three lengths
                    BarButton {
                        id: windowButton
                        objectName: "windowButton"
                        text: screen.windowText(chart.windowSeconds)
                        Accessible.name: qsTr("Window: %1").arg(text)
                        implicitWidth: windowLabel.implicitWidth + 4 + 14 + 22
                        chosen: windowMenu.visible
                        onClicked: windowMenu.openUnder(windowButton)
                        contentItem: Item {
                            LayoutMirroring.enabled: false
                            LayoutMirroring.childrenInherit: true
                            Label {
                                id: windowLabel
                                objectName: "menuButtonLabel"
                                x: 11
                                anchors.verticalCenter: parent.verticalCenter
                                text: windowButton.text
                                color: PhoneTheme.text
                                font.pixelSize: 14
                                font.weight: Font.Medium
                            }
                            PhoneIcon {
                                x: windowLabel.x + windowLabel.width + 4
                                anchors.verticalCenter: parent.verticalCenter
                                kind: "down"
                                size: 14
                                color: PhoneTheme.muted
                            }
                        }
                    }
                }
                Row {
                    id: toolsGroup
                    objectName: "chartTools"
                    anchors.right: parent.right
                    anchors.rightMargin: screen.wide ? 8 : 2
                    // a very narrow phone: the four a little closer than 44, never over the view's
                    readonly property real room: bar.width - viewGroup.width - viewGroup.anchors.leftMargin - anchors.rightMargin - 2
                    // across Turn too, and Record where it is shown: on a small phone they lay over the window's button
                    readonly property real iconWidth: screen.wide
                            ? Math.min(screen.tight ? 42 : 48, (room - (recordButton.visible ? recordButton.width + 2 : 0)) / 5)
                            : Math.min(44, room / 4)
                    BarButton {
                        objectName: "lanesButton"
                        width: toolsGroup.iconWidth
                        iconKind: "lanes"
                        tip: PhoneSession.chartLanes ? qsTr("Lanes: a plot per unit (tap: one plot)")
                                                     : qsTr("Lanes: one plot (tap: a plot per unit)")
                        chosen: PhoneSession.chartLanes
                        onClicked: PhoneSession.chartLanes = !PhoneSession.chartLanes
                    }
                    // A and B on the view, or off it
                    BarButton {
                        objectName: "cursorsButton"
                        width: toolsGroup.iconWidth
                        iconKind: "cursors"
                        tip: qsTr("Cursors")
                        chosen: chart.cursorsOn
                        onClicked: chart.cursorsOn ? chart.clearCursors() : chart.placeCursors()
                    }
                    // the desktop's measurements under the plot (over the view, or A to B with the cursors)
                    BarButton {
                        objectName: "measureButton"
                        width: toolsGroup.iconWidth
                        iconKind: "measure"
                        tip: qsTr("Measure")
                        enabled: chart.lineCount > 0
                        chosen: measureStrip.visible
                        onClicked: screen.measureOpen = !screen.measureOpen
                    }
                    BarButton {
                        id: moreButton
                        objectName: "chartMore"
                        width: toolsGroup.iconWidth
                        iconKind: "more"
                        tip: qsTr("More: the Y range, Clear")
                        chosen: moreMenu.visible
                        onClicked: moreMenu.openUnder(moreButton)
                    }
                    BarButton {
                        objectName: "turnButton"
                        width: toolsGroup.iconWidth
                        visible: screen.wide
                        iconKind: "turn"
                        tip: screen.turnTip
                        chosen: PhoneSession.chartTurned
                        onClicked: screen.turn()
                    }
                    // Record's box fills its width: as far from the icon before it as the icons' faces are apart
                    Item {
                        visible: recordButton.visible
                        width: 2
                        height: 1
                    }
                    // across the header, and Record in it, is away. Beside the rail, which has one, only with the room
                    RecordButton {
                        id: recordButton
                        objectName: "chartRecord"
                        visible: screen.wide && !screen.apart && (screen.fullScreen || !screen.tight)
                    }
                }
            }
            // what a finger does on the plot (no hover on a phone: said where it is seen); upright only, the
            // plot's height goes first across (Help says it too); once a finger has pinched, dragged or double tapped
            // the plot the row goes to the plot for good (PhoneSession.chartHintSeen)
            Label {
                id: chartHint
                objectName: "chartHint"
                visible: !screen.wide && !PhoneSession.chartHintSeen
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.topMargin: 6
                text: screen.viewer ? qsTr("Pinch: zoom the time · Drag: move · Double tap: all of it")
                      : chart.lanesOverflow
                      ? qsTr("Pinch: zoom the time · Drag: look back, up: the next lanes · Double tap: live")
                      : qsTr("Pinch: zoom the time · Drag: look back · Double tap: live")
                color: PhoneTheme.muted
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }
            // fast lines on the chart whose stream is not on in the device: at a start they come back as they were left, but
            // the app switches nothing on by itself
            Rectangle {
                id: fastOffBar
                objectName: "fastOffBar"
                visible: PhoneSession.fastOff.length > 0 && !screen.apart
                Layout.fillWidth: true
                Layout.topMargin: chartHint.visible ? 6 : 0
                implicitHeight: 49
                color: PhoneTheme.surface
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 1
                    color: PhoneTheme.border
                }
                Label {
                    objectName: "fastOffText"
                    anchors.left: parent.left
                    anchors.right: fastOffButton.left
                    anchors.leftMargin: 16
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    horizontalAlignment: Text.AlignLeft
                    // the names left to right in every language
                    text: qsTr("Fast stream off: %1").arg("\u2066" + PhoneSession.fastOff + "\u2069")
                    color: PhoneTheme.text
                    font.pixelSize: 14
                    elide: Text.ElideRight
                }
                Button {
                    id: fastOffButton
                    objectName: "fastOffButton"
                    Material.roundedScale: Material.SmallScale
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    height: 48
                    flat: true
                    Material.foreground: PhoneTheme.accent
                    enabled: PhoneSession.connected
                    text: qsTr("Turn on")
                    onClicked: PhoneSession.turnFastOn()
                }
            }
        }

        Item {
            id: plotArea
            objectName: "chartArea"
            Layout.fillWidth: true
            Layout.fillHeight: true
            // time runs left to right in any language (as the desktop's chart, chart_widget.cpp)
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true

            ChartItem {
                id: chart
                objectName: "chartItem"
                anchors.fill: parent
                gridColor: PhoneTheme.grid
                // the line between two lanes a control's edge (3:1 to the page, as the desktop's); a plot's frame fainter
                frameColor: chart.lanesShown ? PhoneTheme.control : PhoneTheme.border
                colours: PhoneTheme.series
                lanes: PhoneSession.chartLanes
                // over the one plot the legend's row (its chips never over a line); a lane has its header line of its own.
                // Upright with no line: room for the turn button
                topPad: chart.lanesShown ? 3 : chart.lineCount > 0 || !screen.wide ? screen.legendHeight : 8
            }

            // the legend over the plot's top, as the desktop's: a chip per line (its colour, name, latest value in view
            // and a "▾" for its menu), left to right in every language, whole chips only. When they do not all fit:
            // the first ones that do, and a "+N" chip that opens the Lines sheet (every line): a chip is never cut
            Item {
                id: legendStrip
                objectName: "legendStrip"
                visible: chart.lineCount > 0 && !chart.lanesShown
                // over the value labels' column too (none is that high), so a narrow
                // phone has room for one more chip; the Lines button and, upright, the turn button at its end
                x: 8
                width: Math.max(0, (addLines.visible ? addLines.x + addLines.faceX - 6
                                                     : chart.width - 8 - (turnUpright.visible ? 40 : 0)) - x)
                height: screen.legendHeight
                // the chips shown (the first `shown`), set by fit()
                property int shown: 0
                readonly property int hidden: chipRepeater.count - shown
                // the width every chip would take whole, however wide the row is
                property real needs: 0
                // the "+N" chip's width for the most it could say: the same whatever N is, so fit() knows it first
                readonly property real moreWidth: Math.max(48, moreMetrics.advanceWidth + 24)
                function fit() {
                    const n = chipRepeater.count
                    let all = 0, whole = 0
                    for (let i = 0; i < n; ++i) {
                        const item = chipRepeater.itemAt(i)
                        all += (item ? item.implicitWidth : 0) + (i > 0 ? chipRow.spacing : 0)
                        whole += (item ? item.natural : 0) + (i > 0 ? chipRow.spacing : 0)
                    }
                    needs = whole
                    if (all <= width + 0.5) {
                        shown = n
                        return
                    }
                    const room = width - moreWidth - chipRow.spacing
                    let used = 0, k = 0
                    while (k < n) {
                        const item = chipRepeater.itemAt(k)
                        const next = used + (item ? item.implicitWidth : 0) + (k > 0 ? chipRow.spacing : 0)
                        if (next > room + 0.5) break
                        used = next
                        ++k
                    }
                    shown = k
                }
                onWidthChanged: Qt.callLater(fit)
                TextMetrics {
                    id: moreMetrics
                    font.pixelSize: 13
                    font.bold: true
                    text: "+" + chipRepeater.count
                }

                Row {
                    id: chipRow
                    objectName: "legendRow"
                    spacing: 6
                    LayoutMirroring.enabled: false
                    LayoutMirroring.childrenInherit: true
                    Repeater {
                        id: chipRepeater
                        model: chart.legend
                        onCountChanged: Qt.callLater(legendStrip.fit)
                        // a chip: drawn 28 dp high (its face), 48 dp to the touch; the "▾" at its end a button of
                        // its own (48 x 48), set apart by a thin line as a split button
                        delegate: Item {
                            id: chip
                            required property int index
                            required property int lineId
                            required property string name
                            required property string value
                            required property string unit
                            required property color colour
                            required property bool shown
                            objectName: "legendChip"
                            visible: index < legendStrip.shown
                            // the value's room: from the start the widest the legend writes but its rare exponents
                            // (ChartData::number: five figures and a sign, "-12345", "-0.123", in figures of one
                            // width) with the unit, and it only grows: a live value that gets longer does not widen
                            // the chip, so the chips shown change only with the lines or the width (the owner's
                            // phone: four chips, then three and "+1" as a value grew, and back)
                            property real valueRoom: 0
                            readonly property real valueWidth: Math.max(valueRoom, Math.ceil(valueMetrics.advanceWidth))
                            TextMetrics {
                                id: valueMetrics
                                font: chipValue.font
                                text: "-00000" + (chip.unit.length > 0 ? " " + chip.unit : "")
                            }
                            // a long name gives way in its middle: the first chip and "+N" always fit (the chip of a name
                            // wider than the row was not shown at all, "+1" alone)
                            readonly property real besideName: 10 + 10 + 6 + 6 + valueWidth + 6 + chipArrowRoom
                            readonly property real nameWidth: Math.min(Math.ceil(chipName.implicitWidth), Math.max(48,
                                    legendStrip.width - legendStrip.moreWidth - chipRow.spacing - besideName))
                            implicitWidth: besideName + nameWidth
                            readonly property real natural: besideName + Math.ceil(chipName.implicitWidth)
                            onNaturalChanged: Qt.callLater(legendStrip.fit)
                            readonly property real chipArrowRoom: 28
                            width: implicitWidth
                            height: 48
                            onImplicitWidthChanged: Qt.callLater(legendStrip.fit)

                            Rectangle {
                                objectName: "chipFace"
                                y: 3
                                width: parent.width
                                height: 28
                                radius: 8
                                color: chipMenu.visible && chipMenu.lineId === chip.lineId ? PhoneTheme.accentSoft
                                       : chipToggle.pressed ? PhoneTheme.surface2 : PhoneTheme.surface
                                // a hidden line's chip: its border and text muted, its dot hollow
                                border.width: 1
                                border.color: chip.shown ? chip.colour : PhoneTheme.border
                                // the menu's part apart
                                Rectangle {
                                    objectName: "chipSplit"
                                    x: parent.width - chip.chipArrowRoom
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 1
                                    height: 16
                                    color: PhoneTheme.border
                                }
                            }
                            // a tap on the chip (its "▾" apart, over it) hides or shows its line: a button, so every
                            // tap counts (two quick taps are two, not a double tap)
                            AbstractButton {
                                id: chipToggle
                                objectName: "chipToggle"
                                anchors.fill: parent
                                Accessible.name: chip.shown ? qsTr("Hide %1").arg(chip.name)
                                                            : qsTr("Show %1").arg(chip.name)
                                onClicked: chart.setLineShown(chip.lineId, !chip.shown)
                            }
                            Rectangle {
                                objectName: "chipDot"
                                x: 10
                                y: 3 + 14 - 5
                                width: 10
                                height: 10
                                radius: 2.5
                                color: chip.shown ? chip.colour : "transparent"
                                border.width: 2
                                border.color: chip.colour
                            }
                            Text {
                                id: chipName
                                objectName: "chipName"
                                x: 26
                                y: 3 + 14 - height / 2
                                width: chip.nameWidth
                                elide: Text.ElideMiddle
                                text: chip.name
                                color: chip.shown ? PhoneTheme.text : PhoneTheme.muted
                                font.pixelSize: 13
                                font.strikeout: !chip.shown
                            }
                            Text {
                                id: chipValue
                                objectName: "chipValue"
                                x: chipName.x + chipName.width + 6
                                y: 3 + 14 - height / 2
                                width: chip.valueWidth
                                horizontalAlignment: Text.AlignRight
                                text: chip.value
                                visible: text.length > 0
                                color: chip.shown ? PhoneTheme.text : PhoneTheme.muted
                                font.pixelSize: 13
                                font.bold: true
                                font.features: { "tnum": 1 }
                                onImplicitWidthChanged: if (implicitWidth > chip.valueRoom) chip.valueRoom = Math.ceil(implicitWidth)
                                Component.onCompleted: chip.valueRoom = Math.ceil(implicitWidth)
                            }
                            // the chip's menu: a drawn chevron at its end, 48 x 48 to the touch, highlighted pressed
                            AbstractButton {
                                id: chipMore
                                objectName: "chipMore"
                                x: parent.width - 48
                                width: 48
                                height: 48
                                Accessible.name: qsTr("More: Hide, Take off the chart")
                                // said on a long press (a phone has no hover), and to a screen reader
                                ToolTip.visible: pressed
                                ToolTip.delay: 500
                                ToolTip.text: Accessible.name
                                onClicked: chipMenu.openFor(chip.lineId, chip.name, chip.shown, chipMore, chip.unit, chip)
                                Rectangle {
                                    x: 48 - chip.chipArrowRoom
                                    y: 4
                                    width: chip.chipArrowRoom - 1
                                    height: 26
                                    topRightRadius: 7
                                    bottomRightRadius: 7
                                    color: chipMore.pressed ? PhoneTheme.border : "transparent"
                                }
                                PhoneIcon {
                                    objectName: "chipArrow"
                                    x: 48 - chip.chipArrowRoom + (chip.chipArrowRoom - 14) / 2 - 1
                                    y: 3 + 14 - 7
                                    kind: "down"
                                    size: 14
                                    color: PhoneTheme.text
                                }
                            }
                        }
                    }
                    // more lines than room: "+N", every line in the Lines sheet
                    AbstractButton {
                        id: legendMore
                        objectName: "legendMore"
                        visible: legendStrip.hidden > 0
                        width: legendStrip.moreWidth
                        height: 48
                        Accessible.name: qsTr("All lines: %1 more").arg(legendStrip.hidden)
                        // said on a long press (a phone has no hover), and to a screen reader
                        ToolTip.visible: pressed
                        ToolTip.delay: 500
                        ToolTip.text: qsTr("All the lines, with their values")
                        onClicked: linesSheet.open()
                        Rectangle {
                            objectName: "legendMoreFace"
                            y: 3
                            width: parent.width
                            height: 28
                            radius: 8
                            color: legendMore.pressed ? PhoneTheme.border : PhoneTheme.surface2
                            border.width: 1
                            border.color: PhoneTheme.control
                            Text {
                                objectName: "legendMoreText"
                                anchors.centerIn: parent
                                text: "+" + legendStrip.hidden
                                color: PhoneTheme.text
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }
                    }
                }
            }
            // the lanes' header lines and the value labels left of the plots: cut at the plots' ends only while the lanes
            // move past them (at rest a lane is whole)
            Item {
                id: beside
                objectName: "chartBeside"
                width: plotArea.width
                height: chart.plotRect.y + chart.plotRect.height
                clip: chart.lanesOverflow
                Repeater {
                    id: laneHeaders
                    // counts the headers made: the first one asked for again when it is another
                    property int made: 0
                    onItemAdded: ++made
                    model: chart.laneModel
                    LaneHeader {
                        id: laneHeader
                        required property int index
                        required property real laneY
                        required property real laneHeight
                        required property bool folded
                        required property bool yAuto
                        objectName: "laneHeader"
                        x: chart.plotRect.x
                        y: laneY
                        // the Lines button and the turn button at the end of the line on top: any, once they scroll
                        width: index !== 0 && !chart.lanesOverflow ? chart.plotRect.width
                               : addLines.visible ? Math.min(chart.plotRect.width, addLines.x + addLines.faceX - 8 - x)
                                                  : chart.plotRect.width - (turnUpright.visible ? 34 : 0)
                        height: folded ? 44 : 22
                        touchHeight: Math.min(48, laneHeight)
                        manual: !yAuto
                        // out of view it takes no touch and is not drawn
                        visible: laneY + laneHeight > chart.plotRect.y + 0.5 && laneY < beside.height - 0.5
                        menuLine: chipMenu.visible ? chipMenu.lineId : -1
                        onMenuAsked: (id, name, shown, from, line) => chipMenu.openFor(id, name, shown, from, laneHeader.unit, line)
                        onAllAsked: linesSheet.open()
                        onRangeAsked: ySheet.openFor(laneHeader.unit)
                    }
                }
                Repeater {
                    model: chart.valueTicks
                    Text {
                        required property real at
                        required property string label
                        // its plot's top and foot: the label stays between them
                        required property real low
                        required property real high
                        objectName: "valueLabel"
                        text: label
                        x: chart.plotRect.x - width - 6
                        y: Math.max(low, Math.min(high - height, at - height / 2))
                        visible: x >= 0 && y + height > chart.plotRect.y && y < beside.height
                        color: PhoneTheme.muted
                        font.pixelSize: 11
                    }
                }
            }
            Repeater {
                model: chart.timeTicks
                Text {
                    required property real at
                    required property string label
                    // a cursor's tag in this row (24 wide): a label under it, or closer than 6, gives way (the strip
                    // says the cursors' times)
                    function under(tag) { return !isNaN(tag) && Math.abs(at - tag) < width / 2 + 12 + 6 }
                    objectName: "timeLabel"
                    text: label
                    x: at - width / 2
                    y: chart.plotRect.y + chart.plotRect.height + 5
                    visible: x >= 0 && x + width <= plotArea.width && !under(cursorTags.xA) && !under(cursorTags.xB)
                    color: PhoneTheme.muted
                    font.pixelSize: 11
                }
            }
            // more lanes than fit: a slim bar at the end that stays, its length the part in view
            Rectangle {
                objectName: "laneBar"
                visible: chart.lanesOverflow
                x: plotArea.width - 7
                y: chart.plotRect.y + chart.laneScroll / Math.max(1, chart.laneContentHeight) * chart.plotRect.height
                width: 4
                height: chart.plotRect.height / Math.max(1, chart.laneContentHeight) * chart.plotRect.height
                radius: 1.5
                color: laneDrag.active ? PhoneTheme.accent : PhoneTheme.control
            }

            // two fingers: the time zoomed by their spread, around the view's end
            PinchHandler {
                id: pinch
                objectName: "chartPinch"
                target: null
                property real lastScale: 1
                onActiveChanged: {
                    lastScale = 1
                    if (active && !screen.demo) PhoneSession.chartHintSeen = true
                }
                onActiveScaleChanged: {
                    if (!active) return
                    chart.zoomTime(activeScale / lastScale)
                    lastScale = activeScale
                }
            }
            // one finger: the time dragged along (to the right: older), the view held
            DragHandler {
                id: drag
                objectName: "chartDrag"
                target: null
                minimumPointCount: 1
                maximumPointCount: 1
                yAxis.enabled: false
                property real lastX: 0
                // a cursor's handle keeps its finger: the view is not taken from it, nor moved under it
                grabPermissions: PointerHandler.CanTakeOverFromItems | PointerHandler.ApprovesTakeOverByAnything
                onActiveChanged: {
                    lastX = 0
                    if (active && !screen.cursorDragging && !screen.demo) PhoneSession.chartHintSeen = true
                }
                onActiveTranslationChanged: {
                    if (!active || screen.cursorDragging) return
                    chart.panPixels(activeTranslation.x - lastX)
                    lastX = activeTranslation.x
                }
            }
            // one finger up or down: the lanes scrolled, when more than fit; let go they rest at a lane's top, the next one
            // on the drag's way
            DragHandler {
                id: laneDrag
                objectName: "laneDrag"
                target: null
                minimumPointCount: 1
                maximumPointCount: 1
                xAxis.enabled: false
                enabled: chart.lanesOverflow
                property real lastY: 0
                property real from: 0
                grabPermissions: PointerHandler.CanTakeOverFromItems | PointerHandler.ApprovesTakeOverByAnything
                onActiveChanged: {
                    laneRest.stop()
                    if (active) {
                        lastY = 0
                        from = chart.laneScroll
                        if (!screen.demo) PhoneSession.chartHintSeen = true
                        return
                    }
                    const moved = chart.laneScroll - from
                    laneRest.to = chart.laneSnap(chart.laneScroll, moved > 16 ? 1 : moved < -16 ? -1 : 0)
                    laneRest.start()
                }
                onActiveTranslationChanged: {
                    if (!active || screen.cursorDragging) return
                    chart.laneScroll -= activeTranslation.y - lastY
                    lastY = activeTranslation.y
                }
            }
            NumberAnimation {
                id: laneRest
                target: chart
                property: "laneScroll"
                duration: PhoneSession.motion ? 180 : 0
                easing.type: Easing.OutCubic
            }
            TapHandler {
                objectName: "chartTap"
                onDoubleTapped: {
                    chart.live = true
                    if (!screen.demo) PhoneSession.chartHintSeen = true
                }
            }

            // where the cursors' tags stand in the time axis' row: under their lines, or side by side when those are
            // closer than two tags (A on the side its line is); NaN: off the view
            QtObject {
                id: cursorTags
                readonly property real apart: 28
                readonly property real a: chart.cursorAX
                readonly property real b: chart.cursorBX
                readonly property bool close: !isNaN(a) && !isNaN(b) && Math.abs(b - a) < apart
                readonly property real middle: Math.max(chart.plotRect.x + apart / 2,
                                                        Math.min(chart.plotRect.x + chart.plotRect.width - apart / 2, (a + b) / 2))
                readonly property real side: b >= a ? 1 : -1
                readonly property real xA: close ? middle - side * apart / 2 : a
                readonly property real xB: close ? middle + side * apart / 2 : b
            }
            // the cursors: a line in each lane's plot (not over its header line) and a tag to drag it by, a rounded square
            // with the cursor's letter, 48 dp to the touch
            Repeater {
                id: cursorRepeater
                model: 2
                Item {
                    id: cursor
                    required property int index
                    readonly property real cx: index === 0 ? chart.cursorAX : chart.cursorBX
                    objectName: index === 0 ? "cursorA" : "cursorB"
                    visible: chart.cursorsOn && !isNaN(cx)
                    x: (isNaN(cx) ? 0 : cx) - 24
                    width: 48
                    height: plotArea.height
                    // on whole device pixels: A's and B's of one width
                    readonly property real lineWidth: Math.round(1.5 * Screen.devicePixelRatio) / Screen.devicePixelRatio
                    readonly property real lineX: Math.round((cx - lineWidth / 2) * Screen.devicePixelRatio)
                                                  / Screen.devicePixelRatio - x
                    Rectangle {
                        objectName: "cursorLine"
                        visible: !chart.lanesShown
                        x: cursor.lineX
                        y: chart.plotRect.y
                        width: cursor.lineWidth
                        height: chart.plotRect.height
                        color: PhoneTheme.accent
                    }
                    Repeater {
                        model: chart.laneModel
                        Rectangle {
                            required property real plotY
                            required property real plotHeight
                            readonly property real seenTop: Math.max(plotY, chart.plotRect.y)
                            readonly property real seenFoot: Math.min(plotY + plotHeight, chart.plotRect.y + chart.plotRect.height)
                            objectName: "cursorLine"
                            visible: seenFoot > seenTop
                            x: cursor.lineX
                            y: seenTop
                            width: cursor.lineWidth
                            height: Math.max(0, seenFoot - seenTop)
                            color: PhoneTheme.accent
                        }
                    }
                    Item {
                        id: cursorHandle
                        objectName: cursor.index === 0 ? "cursorHandleA" : "cursorHandleB"
                        readonly property real tag: cursor.index === 0 ? cursorTags.xA : cursorTags.xB
                        readonly property real other: cursor.index === 0 ? cursorTags.xB : cursorTags.xA
                        // beside a close tag the touch goes the other way: each finger finds its own
                        readonly property real near: isNaN(other) ? 48 : Math.abs(other - tag) / 2
                        readonly property bool otherRight: other > tag || (other === tag && cursor.index === 0)
                        readonly property real leftHalf: otherRight || near >= 24 ? Math.max(24, 48 - near) : near
                        x: (isNaN(tag) ? 0 : tag) - cursor.x - leftHalf
                        width: 48
                        height: 48
                        y: plotArea.height - 48
                        Rectangle {
                            x: cursorHandle.leftHalf - 12
                            y: 48 - 24 /* the axis row */ + 2
                            objectName: "cursorFace"
                            width: 24
                            height: 20
                            radius: 5
                            color: PhoneTheme.accent
                            Text {
                                objectName: "cursorName"
                                anchors.centerIn: parent
                                text: cursor.index === 0 ? "A" : "B"
                                color: PhoneTheme.bg
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }
                        // a drag moves the cursor along the time, inside the plot (not the view: the chart's own drag);
                        // the finger's place in the chart, less where it took the tag: the cursor does not jump
                        DragHandler {
                            id: cursorDrag
                            objectName: cursor.index === 0 ? "cursorDragA" : "cursorDragB"
                            target: null
                            yAxis.enabled: false
                            grabPermissions: PointerHandler.CanTakeOverFromAnything
                            property real offset: 0
                            function fingerX() {
                                return chart.mapFromItem(null, centroid.scenePosition.x, centroid.scenePosition.y).x
                            }
                            onActiveChanged: {
                                screen.cursorDragging = active
                                // from where the finger came down: the drag's threshold is not lost
                                if (active) offset = chart.mapFromItem(null, centroid.scenePressPosition.x,
                                                                       centroid.scenePressPosition.y).x - cursor.cx
                            }
                            onCentroidChanged: if (active) chart.moveCursor(cursor.index, fingerX() - offset)
                        }
                    }
                }
            }

            // upright: the turn button at the end of the first lane's header line (or the legend's row), over no curve;
            // its touch 48 dp
            AbstractButton {
                id: turnUpright
                objectName: "turnUpright"
                visible: !screen.wide
                x: plotArea.width - width
                width: 48
                height: 48
                focusPolicy: Qt.NoFocus
                Accessible.name: screen.turnTip
                ToolTip.visible: pressed
                ToolTip.delay: 500
                ToolTip.text: screen.turnTip
                onClicked: screen.turn()
                contentItem: Item {
                    Rectangle {
                        x: 14
                        y: chart.lanesShown ? 3 : 4
                        width: 26
                        height: 24
                        radius: 5
                        color: PhoneSession.chartTurned ? PhoneTheme.accentSoft : "transparent"
                        PressTint { pressed: turnUpright.pressed }
                        PhoneIcon {
                            anchors.centerIn: parent
                            kind: "turn"
                            size: 20
                            color: PhoneSession.chartTurned ? PhoneTheme.accent : PhoneTheme.text
                        }
                    }
                }
            }

            // the registers' lines chosen here: at the end of the first lane's header line (or the legend's row), before the
            // turn button, over no name and no curve; its touch 48 dp. The plus alone on a narrow phone, and where the names beside
            // it are whole only so
            AbstractButton {
                id: addLines
                objectName: "addLines"
                readonly property real faceEnd: plotArea.width - (turnUpright.visible ? 40 : 8)
                readonly property real wordRoom: addText.implicitWidth + 6
                // what is left beside the plus alone, and what the first lane's names (or the chips) want
                readonly property real besidePlus: chart.lanesShown ? faceEnd - addIcon.width - 12 - 8 - chart.plotRect.x
                                                                    : faceEnd - addIcon.width - 12 - 6 - legendStrip.x
                readonly property real wanted: !chart.lanesShown ? legendStrip.needs
                                               : laneHeaders.made > 0 && laneHeaders.count > 0 && laneHeaders.itemAt(0) ? laneHeaders.itemAt(0).needs : 0
                readonly property bool worded: plotArea.width >= 360 && (wanted <= besidePlus - wordRoom || wanted > besidePlus)
                // where its face starts in it
                readonly property real faceX: addFace.x
                visible: chart.lineCount > 0 && !screen.demo
                x: faceEnd - width
                width: Math.max(48, addFace.width)
                height: 48
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Lines: choose what is on the chart")
                ToolTip.visible: pressed
                ToolTip.delay: 500
                ToolTip.text: Accessible.name
                onClicked: screen.viewer ? screen.columnsAsked() : plotSheet.open()
                contentItem: Item {
                    Rectangle {
                        id: addFace
                        objectName: "addLinesFace"
                        x: parent.width - width
                        y: chart.lanesShown ? 3 : 4
                        width: addIcon.width + 12 + (addLines.worded ? addLines.wordRoom : 0)
                        height: chart.lanesShown ? 22 : 26
                        radius: 5
                        color: PhoneTheme.surface2
                        border.width: 1
                        border.color: PhoneTheme.control
                        PressTint { pressed: addLines.pressed }
                        PhoneIcon {
                            id: addIcon
                            x: 6
                            anchors.verticalCenter: parent.verticalCenter
                            kind: "add"
                            size: 14
                            color: PhoneTheme.accent
                        }
                        Text {
                            id: addText
                            objectName: "addLinesText"
                            visible: addLines.worded
                            x: addIcon.x + addIcon.width + 4
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Lines")
                            color: PhoneTheme.text
                            font.pixelSize: 13
                            font.weight: Font.Medium
                        }
                    }
                }
            }

            // why the chart stands still: the link lost or silent, and since when; on a panel over the plot's foot, after a
            // second, so a link that drops and comes straight back does not blink. Not after a Disconnect: that was asked for
            Rectangle {
                id: linkNote
                objectName: "chartLinkNote"
                readonly property string since: screen.apart || chart.lineCount === 0 ? "" : chart.stoppedText
                readonly property bool lost: PhoneSession.state === PhoneSession.Reconnecting || PhoneSession.state === PhoneSession.Closed
                readonly property bool wanted: since.length > 0 && (lost || PhoneSession.silent)
                property bool due: false
                onWantedChanged: if (!wanted) due = false
                Timer {
                    running: linkNote.wanted && !linkNote.due
                    interval: 1000
                    onTriggered: linkNote.due = true
                }
                visible: wanted && due
                // the words read in the screen's language (the plot under it does not mirror)
                LayoutMirroring.enabled: screen.rtl
                LayoutMirroring.childrenInherit: true
                x: chart.plotRect.x + (chart.plotRect.width - width) / 2
                y: chart.plotRect.y + chart.plotRect.height - height - 8
                width: Math.min(chart.plotRect.width - 16, linkNoteText.implicitWidth + 18 + 8 + 24)
                height: linkNoteText.implicitHeight + 14
                radius: 8
                color: PhoneTheme.surface2
                border.color: PhoneTheme.warn
                PhoneIcon {
                    id: linkNoteIcon
                    anchors.left: parent.left
                    anchors.leftMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    kind: "warn"
                    size: 18
                    color: PhoneTheme.warn
                    markColor: PhoneTheme.surface2
                }
                Label {
                    id: linkNoteText
                    objectName: "chartLinkNoteText"
                    anchors.left: linkNoteIcon.right
                    anchors.right: parent.right
                    anchors.leftMargin: 8
                    anchors.rightMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                    // a link that never was up is not lost: the header's words
                    text: linkNote.lost && !PhoneSession.wasUp ? PhoneSession.pillText
                          : PhoneSession.state === PhoneSession.Reconnecting ? qsTr("Link lost at %1: trying again…").arg(linkNote.since)
                          : linkNote.lost ? qsTr("Link lost at %1").arg(linkNote.since)
                          : qsTr("No answer since %1").arg(linkNote.since)
                    color: PhoneTheme.text
                    font.pixelSize: 14
                }
            }

            // no line: the chart's icon, what to do, and a button to the sheet of lines; on a panel inside the
            // plot, so no text lies over the grid and the axes' labels stay whole
            Rectangle {
                id: empty
                objectName: "chartEmpty"
                visible: chart.lineCount === 0 && !screen.demo && (!screen.viewer || screen.viewer.ready)
                // the text reads in the screen's language (the plot under it does not mirror)
                LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
                LayoutMirroring.childrenInherit: true
                width: Math.min(chart.plotRect.width - 24, 340)
                // across, the plot is low: less padding and a smaller icon
                readonly property real pad: chart.plotRect.height >= 300 ? 20 : 12
                height: Math.min(emptyState.implicitHeight + 2 * pad, chart.plotRect.height - 16)
                x: chart.plotRect.x + (chart.plotRect.width - width) / 2
                y: chart.plotRect.y + (chart.plotRect.height - height) / 2
                radius: 12
                color: PhoneTheme.surface
                border.color: PhoneTheme.border
                EmptyState {
                    id: emptyState
                    prefix: "chartEmpty"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: empty.pad
                    icon: "chart"
                    iconSize: chart.plotRect.height >= 300 ? 48 : 32
                    title: qsTr("No lines yet")
                    text: screen.viewer ? qsTr("Choose the recording's columns to draw.")
                          : PhoneSession.fastChannels.length > 0
                          ? qsTr("Choose the registers to draw. A stream's channels are under Fast lines, in the more menu.")
                          : qsTr("Choose the registers to draw. A register's own page has Plot too.")
                    action: qsTr("Choose lines")
                    onActed: screen.viewer ? screen.columnsAsked() : plotSheet.open()
                }
            }
        }

        MeasureStrip {
            id: measureStrip
            objectName: "measureStrip"
            Layout.fillWidth: true
            visible: screen.measureOpen && chart.lineCount > 0
            chart: screen.chart
            wide: screen.wide
            windowText: screen.windowText
        }
        Binding {
            target: chart
            property: "measuring"
            value: measureStrip.visible
        }
    }

    // a chip's "..." menu (opened from the legend, which is never mirrored: its items read in the screen's language)
    PhoneMenu {
        id: chipMenu
        objectName: "chipMenu"
        property int lineId: -1
        property string name: ""
        property bool shown: true
        // its Y range: the lane's, by its unit, or the one plot's
        property string unit: ""
        property string rangeText: ""
        // the line's own item (a chip, a lane's entry, a row of the Lines sheet), for its colour and its value as it moves
        property Item line: null
        function openFor(id, name, shown, from, unit, line) {
            chipMenu.line = line
            chipMenu.unit = unit
            chipMenu.rangeText = chart.lanesShown
                                 ? screen.rangeValue(chart.laneAuto(unit), chart.laneLow(unit), chart.laneHigh(unit))
                                 : screen.rangeValue(chart.yAuto, chart.yLow, chart.yHigh)
            chipMenu.lineId = id
            chipMenu.name = name
            chipMenu.shown = shown
            chipMenu.openUnder(from)
        }
        // which line it is: its colour, its name and its value (left to right in every language, as the legend)
        Item {
            objectName: "chipMenuHead"
            implicitWidth: 240
            height: 44
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            Rectangle {
                objectName: "chipMenuDot"
                x: 21
                anchors.verticalCenter: parent.verticalCenter
                width: 12
                height: 12
                radius: 3
                color: chipMenu.line && chipMenu.shown ? chipMenu.line.colour : "transparent"
                border.width: 2
                border.color: chipMenu.line ? chipMenu.line.colour : PhoneTheme.control
            }
            Text {
                objectName: "chipMenuName"
                x: 52
                width: Math.min(implicitWidth, parent.width - x - headValue.width - 28)
                anchors.verticalCenter: parent.verticalCenter
                text: chipMenu.name
                color: PhoneTheme.text
                font.pixelSize: 15
                font.bold: true
                elide: Text.ElideMiddle
            }
            Text {
                id: headValue
                objectName: "chipMenuValue"
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                text: chipMenu.line ? chipMenu.line.value : ""
                color: PhoneTheme.muted
                font.pixelSize: 15
                font.features: { "tnum": 1 }
            }
        }
        MenuRow {
            objectName: "chipMenuShow"
            kind: "eye"
            text: chipMenu.shown ? qsTr("Hide") : qsTr("Show")
            onTriggered: chart.setLineShown(chipMenu.lineId, !chipMenu.shown)
        }
        MenuRow {
            objectName: "chipMenuRange"
            kind: "range"
            text: qsTr("Y range")
            value: chipMenu.rangeText
            opens: true
            onTriggered: ySheet.openFor(chipMenu.unit)
        }
        MenuRow {
            objectName: "chipMenuFormula"
            readonly property int at: screen.apart ? -1 : PhoneSession.mathIndex(chipMenu.lineId)
            visible: at >= 0
            height: visible ? implicitHeight : 0
            kind: "math"
            text: qsTr("Change the formula")
            opens: true
            onTriggered: {
                const row = PhoneSession.math.index(at, 0)
                mathSheet.openLine(at, PhoneSession.math.data(row, Qt.UserRole + 1), PhoneSession.math.data(row, Qt.UserRole + 2),
                                   PhoneSession.math.data(row, Qt.UserRole + 3))
            }
        }
        MenuRow {
            objectName: "chipMenuUnplot"
            kind: "remove"
            text: qsTr("Take off the chart")
            danger: true
            footCorner: 11
            onTriggered: {
                if (screen.viewer) screen.viewer.setPlotted(chipMenu.lineId - 1, false)
                else PhoneSession.unplotLine(chipMenu.lineId)
                screen.showNotice(qsTr("%1 off the chart").arg(chipMenu.name))
            }
        }
    }

    // a sheet's title and its close cross (the words in the language's direction)
    component SheetTitle: RowLayout {
        id: sheetTitle
        property alias text: titleLabel.text
        property string prefix
        signal closeAsked()
        Layout.fillWidth: true
        Layout.leftMargin: 16
        Layout.rightMargin: 4
        spacing: 8
        Label {
            id: titleLabel
            objectName: sheetTitle.prefix + "Title"
            Layout.fillWidth: true
            color: PhoneTheme.text
            font.pixelSize: 17
            font.bold: true
            wrapMode: Text.Wrap
        }
        ToolButton {
            objectName: sheetTitle.prefix + "Close"
            // a press: a rounded square's flat tint, not Material's circle
            background: Item {
                implicitWidth: 48
                implicitHeight: 48
                PressTint {
                    anchors.margins: 4
                    radius: 8
                    pressed: parent.parent ? parent.parent.down : false
                }
            }
            Layout.preferredWidth: 48
            Layout.preferredHeight: 48
            Accessible.name: qsTr("Close")
            onClicked: sheetTitle.closeAsked()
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

    // the registers to draw, a tick each
    MathSheet {
        id: mathSheet
        objectName: "mathSheet"
        rtl: screen.rtl
        width: screen.Window.window ? screen.Window.window.width : screen.width
        keyboardLift: screen.keyboardLift
    }
    PlotSheet {
        id: plotSheet
        onMathAsked: {
            plotSheet.close()
            mathSheet.openList()
        }
        objectName: "plotSheet"
        rtl: screen.rtl
        width: parent ? parent.width : screen.width
        keyboardLift: screen.keyboardLift
    }

    // every line, from the legend's "+N": its colour, name and value, a switch to show it, and its menu (the chip's)
    Drawer {
        id: linesSheet
        objectName: "linesSheet"
        edge: Qt.BottomEdge
        interactive: opened
        width: parent ? parent.width : screen.width
        // Material keeps 16 dp at a sheet's top: without it the list scrolled by a hair
        topPadding: 0
        height: Math.min(linesColumn.implicitHeight + 24 + 8, parent ? parent.height - 24 : 600)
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
        Flickable {
            id: linesFlick
            objectName: "linesFlick"
            anchors.fill: parent
            anchors.topMargin: 24
            contentHeight: linesColumn.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: SlimScrollBar { of: linesFlick }
            ColumnLayout {
                id: linesColumn
                width: linesFlick.width
                spacing: 0
                LayoutMirroring.enabled: screen.rtl
                LayoutMirroring.childrenInherit: true
                SheetTitle {
                    prefix: "linesSheet"
                    text: qsTr("Lines: %1").arg(chart.lineCount)
                    onCloseAsked: linesSheet.close()
                }
                Repeater {
                    model: chart.legend
                    delegate: RowLayout {
                        id: lineRow
                        required property int lineId
                        required property string name
                        required property string value
                        required property string unit
                        required property color colour
                        required property bool shown
                        objectName: "linesSheetRow"
                        Layout.fillWidth: true
                        Layout.leftMargin: 16
                        Layout.rightMargin: 4
                        Layout.preferredHeight: 48
                        spacing: 10
                        Rectangle {
                            objectName: "linesSheetDot"
                            width: 12
                            height: 12
                            radius: 3
                            color: lineRow.shown ? lineRow.colour : "transparent"
                            border.width: 2
                            border.color: lineRow.colour
                        }
                        // the line's name and value as the chip writes them (left to right in every language)
                        // the name, its value at the row's other end; on a narrow phone under it: beside a long unit
                        // the name was cut to a letter or two
                        GridLayout {
                            Layout.fillWidth: true
                            columns: linesFlick.width < 480 ? 1 : 2
                            columnSpacing: 10
                            rowSpacing: 0
                            Text {
                                objectName: "linesSheetName"
                                Layout.fillWidth: true
                                // at the start edge, by the dot (a Latin name alone sat at the left of its room in Arabic,
                                // in the row's middle)
                                horizontalAlignment: Text.AlignLeft
                                text: lineRow.name
                                color: lineRow.shown ? PhoneTheme.text : PhoneTheme.muted
                                font.pixelSize: 15
                                font.strikeout: !lineRow.shown
                                elide: Text.ElideMiddle
                            }
                            Text {
                                objectName: "linesSheetValue"
                                text: lineRow.value
                                color: lineRow.shown ? PhoneTheme.text : PhoneTheme.muted
                                font.pixelSize: linesFlick.width < 480 ? 13 : 15
                                font.bold: true
                            }
                        }
                        Switch {
                            id: shownSwitch
                            objectName: "linesSheetShown"
                            // off, in the app's grey, as the settings' switches
                            Binding {
                                target: shownSwitch.indicator
                                property: "color"
                                when: !shownSwitch.checked
                                value: PhoneTheme.surface2
                            }
                            checked: lineRow.shown
                            Accessible.name: lineRow.shown ? qsTr("Hide %1").arg(lineRow.name) : qsTr("Show %1").arg(lineRow.name)
                            onToggled: chart.setLineShown(lineRow.lineId, checked)
                        }
                        ToolButton {
                            id: lineMore
                            objectName: "linesSheetMore"
                            // a press: a rounded square's flat tint, not Material's circle
                            background: Item {
                                implicitWidth: 48
                                implicitHeight: 48
                                PressTint {
                                    anchors.margins: 4
                                    radius: 8
                                    pressed: parent.parent ? parent.parent.down : false
                                }
                            }
                            Layout.preferredWidth: 48
                            Layout.preferredHeight: 48
                            Accessible.name: qsTr("More: Hide, Take off the chart")
                            onClicked: chipMenu.openFor(lineRow.lineId, lineRow.name, lineRow.shown, lineMore, lineRow.unit, lineRow)
                            contentItem: Item {
                                PhoneIcon {
                                    anchors.centerIn: parent
                                    kind: "down"
                                    size: 16
                                    color: PhoneTheme.text
                                }
                            }
                        }
                    }
                }
                Item { implicitHeight: 8 }
            }
        }
    }

    // the bar's more: the Y range (the one plot's; with lanes the sheet that has a choice of them), the fast lines when the
    // map has streams, and Clear
    PhoneMenu {
        id: moreMenu
        objectName: "moreMenu"
        MenuRow {
            objectName: "yButton"
            kind: "range"
            first: true
            topCorner: 11
            text: qsTr("Y range")
            // held, the range itself (an automatic one moves at every frame); each lane has its own
            value: chart.lanesShown ? "" : screen.rangeValue(chart.yAuto, chart.yLow, chart.yHigh)
            opens: true
            onTriggered: ySheet.openFor("")
        }
        MenuRow {
            objectName: "fastLinesButton"
            readonly property bool offered: PhoneSession.fastChannels.length > 0 && !screen.apart
            kind: "fast"
            visible: offered
            height: offered ? implicitHeight : 0
            text: qsTr("Fast lines")
            value: qsTr("%1 of %2").arg(PhoneSession.fastChannels.filter(c => c.plotted).length).arg(PhoneSession.fastChannels.length)
            opens: true
            onTriggered: fastMenu.open()
        }
        MenuRow {
            objectName: "mathLinesButton"
            // a recording's chart draws its own columns only
            visible: !screen.apart
            height: visible ? implicitHeight : 0
            kind: "math"
            text: qsTr("Math lines")
            value: PhoneSession.math.count > 0 ? String(PhoneSession.math.shownCount) : ""
            opens: true
            onTriggered: mathSheet.openList()
        }
        MenuRow {
            objectName: "chartClear"
            kind: "bin"
            footCorner: 11
            // a recording is not cleared
            visible: !screen.viewer
            height: visible ? implicitHeight : 0
            enabled: chart.lineCount > 0
            text: qsTr("Clear the chart")
            onTriggered: chart.clear()
        }
    }

    // the window's lengths side by side, the one shown lit (none after a pinch to another)
    PhoneMenu {
        id: windowMenu
        objectName: "windowMenu"
        readonly property real tileWidth: 76
        least: windows.length * tileWidth + (windows.length - 1) * 8
        readonly property var windows: screen.windows
        leftPadding: 12
        rightPadding: 12
        topPadding: 36
        bottomPadding: 12
        contentItem: ListView {
            implicitHeight: 48
            orientation: ListView.Horizontal
            spacing: 8
            interactive: false
            model: windowMenu.contentModel
            currentIndex: windowMenu.currentIndex
            LayoutMirroring.enabled: windowMenu.rtl
            Label {
                objectName: "windowMenuTitle"
                parent: windowMenu.background
                x: windowMenu.rtl ? parent.width - width - 14 : 14
                y: 10
                text: qsTr("Time shown")
                color: PhoneTheme.muted
                font.pixelSize: 13
            }
        }
        Instantiator {
            model: screen.windows.length
            delegate: MenuRow {
                required property int index
                objectName: "window" + screen.windows[index]
                tile: true
                width: windowMenu.tileWidth
                text: screen.windowNames[index]
                checkable: true
                checked: Math.abs(chart.windowSeconds - screen.windows[index]) < 1e-6
                onTriggered: {
                    chart.windowSeconds = screen.windows[index]
                    checked = Qt.binding(() => Math.abs(chart.windowSeconds - screen.windows[index]) < 1e-6)
                }
            }
            onObjectAdded: (index, object) => windowMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => windowMenu.removeItem(object)
        }
    }

    // the map's streams' channels, each on the chart or not (its stream switched on with its first channel): a sheet that
    // stays while several are ticked
    Drawer {
        id: fastMenu
        objectName: "fastMenu"
        edge: Qt.BottomEdge
        interactive: opened
        width: parent ? parent.width : screen.width
        topPadding: 0
        height: Math.min(fastColumn.implicitHeight + 24 + 8, parent ? parent.height - 24 : 600)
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
        Flickable {
            id: fastFlick
            anchors.fill: parent
            anchors.topMargin: 24
            contentHeight: fastColumn.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: SlimScrollBar { of: fastFlick }
            ColumnLayout {
                id: fastColumn
                width: fastFlick.width
                spacing: 0
                LayoutMirroring.enabled: screen.rtl
                LayoutMirroring.childrenInherit: true
                SheetTitle {
                    prefix: "fastMenu"
                    text: qsTr("Fast lines")
                    onCloseAsked: fastMenu.close()
                }
                Repeater {
                    // by their number: the list is a new one at every tick, and its rows with it would lose the press
                    model: PhoneSession.fastChannels.length
                    delegate: AbstractButton {
                        id: channel
                        required property int index
                        readonly property var of: PhoneSession.fastChannels[index] ?? ({ name: "", unit: "", plotted: false, colour: "black" })
                        objectName: "fastChannel"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 50
                        leftPadding: 16
                        rightPadding: 16
                        text: of.unit.length > 0 ? of.name + " (" + of.unit + ")" : of.name
                        checkable: true
                        checked: of.plotted
                        Accessible.role: Accessible.CheckBox
                        onClicked: {
                            PhoneSession.setFastPlot(of.stream, of.channel, !of.plotted)
                            checked = Qt.binding(() => channel.of.plotted)
                        }
                        background: Item {
                            PressTint { pressed: channel.down }
                            MenuLine {}
                        }
                        contentItem: RowLayout {
                            spacing: 14
                            Rectangle {
                                objectName: "fastChannelTick"
                                implicitWidth: 22
                                implicitHeight: 22
                                radius: 6
                                color: channel.of.plotted ? channel.of.colour : "transparent"
                                border.width: 2
                                border.color: channel.of.plotted ? channel.of.colour : PhoneTheme.control
                                PhoneIcon {
                                    anchors.centerIn: parent
                                    visible: channel.of.plotted
                                    kind: "check"
                                    size: 16
                                    color: PhoneTheme.surface
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignLeft
                                text: channel.of.name
                                color: PhoneTheme.text
                                font.pixelSize: 16
                                elide: Text.ElideMiddle
                            }
                            Text {
                                text: channel.of.unit
                                color: PhoneTheme.muted
                                font.pixelSize: 15
                            }
                        }
                    }
                }
            }
        }
    }

    // the manual Y range: two fields, near the top (the soft keyboard comes up from the foot)
    Popup {
        id: ySheet
        objectName: "ySheet"
        modal: true
        // the screen behind darkened as behind the drawer (Material's grey wash lightened the dark theme)
        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, 0.5)
        }
        x: (screen.width - width) / 2
        y: 8
        // across both fields on one row: the soft keyboard leaves little height
        width: Math.min(screen.width - 32, screen.wide ? 480 : 360)
        // on a small phone never past its foot: the fields scroll, the buttons stay
        height: Math.min(implicitHeight, screen.height - 16)
        padding: 16
        // down from the top edge, where it stays; none when Android's animations are removed
        enter: Transition {
            NumberAnimation { property: "y"; from: -ySheet.height; to: 8; duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: PhoneSession.motion ? 150 : 0 }
        }
        exit: Transition {
            NumberAnimation { property: "y"; from: 8; to: -ySheet.height; duration: PhoneSession.motion ? 180 : 0; easing.type: Easing.InCubic }
            NumberAnimation { property: "opacity"; from: 1; to: 0; duration: PhoneSession.motion ? 180 : 0 }
        }
        property string error: ""
        // with lanes: the lane whose range it is, by its unit
        property bool lane: false
        property string unit: ""
        property bool automatic: true
        // unit: a lane's; one that is not on the chart: the first lane
        function openFor(unit) {
            lane = chart.lanesShown
            const units = laneChoices.units()
            choose(units.includes(unit) || units.length === 0 ? unit : units[0])
            ySheet.open()
        }
        function choose(unit) {
            ySheet.unit = unit
            automatic = lane ? chart.laneAuto(unit) : chart.yAuto
            minField.text = screen.shortNumber(lane ? chart.laneLow(unit) : chart.yLow)
            maxField.text = screen.shortNumber(lane ? chart.laneHigh(unit) : chart.yHigh)
            ySheet.error = ""
        }
        function setAuto() {
            if (lane) chart.setLaneAuto(unit)
            else chart.yAuto = true
            ySheet.close()
        }
        function apply() {
            const loText = PhoneSession.plainNumber(minField.text.trim()), hiText = PhoneSession.plainNumber(maxField.text.trim())
            const lo = Number(loText), hi = Number(hiText)
            if (loText.length === 0 || hiText.length === 0 || !isFinite(lo) || !isFinite(hi)) {
                ySheet.error = qsTr("Type a number in both fields.")
                return
            }
            if (!(lane ? chart.setLaneRange(unit, lo, hi) : chart.setYRange(lo, hi))) {
                ySheet.error = qsTr("Max must be above min.")
                return
            }
            ySheet.close()
        }
        background: Rectangle {
            color: PhoneTheme.surface
            border.color: PhoneTheme.border
            radius: 12
        }

        onErrorChanged: if (error.length > 0) Qt.callLater(() => { yFlick.contentY = Math.max(0, yFlick.contentHeight - yFlick.height) })
        contentItem: Item {
            implicitHeight: yFields.implicitHeight + 8 + yButtons.implicitHeight
            LayoutMirroring.enabled: screen.rtl
            LayoutMirroring.childrenInherit: true
            Flickable {
                id: yFlick
                objectName: "ySheetFlick"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: yButtons.top
                anchors.bottomMargin: 8
                contentHeight: yFields.implicitHeight
                interactive: contentHeight > height + 0.5
                clip: interactive
                boundsBehavior: Flickable.StopAtBounds
                // in the sheet's margin, beside the fields
                ScrollBar.vertical: SlimScrollBar {
                    of: yFlick
                    parent: yFlick.parent
                    x: screen.rtl ? -width - 2 : yFlick.width + 2
                    y: yFlick.y
                    height: yFlick.height
                }
                ColumnLayout {
                    id: yFields
                    width: yFlick.width
                    spacing: 8
                    Label {
                        objectName: "ySheetTitle"
                        text: qsTr("Y range")
                        color: PhoneTheme.text
                        font.pixelSize: 18
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: !(screen.wide && laneChoices.count > 1)
                        text: ySheet.lane && laneChoices.count === 1
                              ? qsTr("Lane %1. Auto follows the values in view. Or type a range: the value axis stays between these.")
                                    .arg("\u2066" + screen.laneName(ySheet.unit) + "\u2069")
                              : qsTr("Auto follows the values in view. Or type a range: the value axis stays between these.")
                        color: PhoneTheme.muted
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                    }
                    // more lanes than one: which lane's, by its unit
                    Flow {
                        objectName: "ySheetLanes"
                        Layout.fillWidth: true
                        visible: ySheet.lane && laneChoices.count > 1
                        spacing: 6
                        Repeater {
                            id: laneChoices
                            model: chart.laneModel
                            function units() {
                                const all = []
                                for (let i = 0; i < count; ++i) all.push(itemAt(i).unit)
                                return all
                            }
                            BarButton {
                                required property string unit
                                objectName: "ySheetLane"
                                text: screen.laneName(unit)
                                chosen: ySheet.unit === unit
                                onClicked: ySheet.choose(unit)
                            }
                        }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: screen.wide ? 4 : 2
                        columnSpacing: 12
                        Label {
                            text: qsTr("Min")
                            color: PhoneTheme.text
                            font.pixelSize: 15
                        }
                        TextField {
                            id: minField
                            objectName: "yMinField"
                            Layout.fillWidth: true
                            inputMethodHints: Qt.ImhFormattedNumbersOnly
                            LayoutMirroring.enabled: false
                            onAccepted: maxField.forceActiveFocus()
                        }
                        Label {
                            text: qsTr("Max")
                            color: PhoneTheme.text
                            font.pixelSize: 15
                        }
                        TextField {
                            id: maxField
                            objectName: "yMaxField"
                            Layout.fillWidth: true
                            inputMethodHints: Qt.ImhFormattedNumbersOnly
                            LayoutMirroring.enabled: false
                            onAccepted: ySheet.apply()
                        }
                    }
                    Label {
                        objectName: "ySheetError"
                        Layout.fillWidth: true
                        visible: ySheet.error.length > 0
                        text: ySheet.error
                        color: PhoneTheme.bad
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                    }
                }
            }
            RowLayout {
                id: yButtons
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                spacing: 8
                // Auto: the values in view again, at once
                Button {
                    objectName: "ySheetAuto"
                    Material.roundedScale: Material.SmallScale
                    text: qsTr("Auto")
                    flat: true
                    highlighted: ySheet.automatic
                    onClicked: ySheet.setAuto()
                }
                Item { Layout.fillWidth: true }
                Button {
                    objectName: "ySheetCancel"
                    Material.roundedScale: Material.SmallScale
                    text: qsTr("Cancel")
                    flat: true
                    onClicked: ySheet.close()
                }
                Button {
                    objectName: "ySheetApply"
                    Material.roundedScale: Material.SmallScale
                    text: qsTr("Apply")
                    highlighted: true
                    Material.accent: PhoneTheme.accentFill
                    onClicked: ySheet.apply()
                }
            }
        }
    }

    // what Take off the chart or a refused fast line did, a moment over the plot's foot
    Rectangle {
        id: notice
        objectName: "chartNotice"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        // over the Measure strip, not on its columns
        anchors.bottomMargin: 40 + (measureStrip.visible ? measureStrip.height : 0)
        width: Math.min(parent.width - 32, noticeText.implicitWidth + 32)
        height: noticeText.implicitHeight + 20
        radius: 8
        color: PhoneTheme.surface2
        border.color: PhoneTheme.border
        opacity: 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
        Label {
            id: noticeText
            objectName: "chartNoticeText"
            anchors.fill: parent
            anchors.margins: 10
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            color: PhoneTheme.text
            font.pixelSize: 14
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        Timer {
            id: noticeTimer
            interval: 4000
            onTriggered: notice.opacity = 0
        }
    }
    Connections {
        target: PhoneSession
        enabled: screen.visible
        function onNotice(text) { screen.showNotice(text) }
    }

    ChartDemo {
        objectName: "chartDemo"
        chart: chart
        running: screen.demo
        colours: PhoneTheme.series
    }
}
